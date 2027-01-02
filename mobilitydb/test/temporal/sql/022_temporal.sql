-------------------------------------------------------------------------------
-- Utility functions
-------------------------------------------------------------------------------

SELECT mobilitydbVersion() LIKE 'MobilityDB%';
SELECT left(mobilitydbFullVersion(), 10) = 'MobilityDB';
SELECT mobilitydbFullVersion() LIKE '%, MEOS %';
SELECT meosVersion() LIKE 'MEOS %';
SELECT left(meosFullVersion(), 5) = 'MEOS ';
SELECT substr(mobilitydbVersion(), 12) = substr(meosVersion(), 6);

-------------------------------------------------------------------------------
-- Input/output functions
-------------------------------------------------------------------------------
-- Temporal instant

SELECT tbool 'TRUE@2012-01-01 08:00:00';
SELECT tbool 'FALSE@2012-01-01 08:00:00';
SELECT tint '1@2012-01-01 08:00:00';
SELECT tint '2@2012-01-01 08:00:00';
SELECT tbigint '1@2012-01-01 08:00:00';
SELECT tbigint '2@2012-01-01 08:00:00';
SELECT tint '2147483646@2012-01-01 08:00:00';
SELECT tbigint '9223372036854775806@2012-01-01 08:00:00';
SELECT tfloat '1@2012-01-01 08:00:00';
SELECT tfloat '2@2012-01-01 08:00:00';
SELECT ttext 'AAA@2012-01-01 08:00:00';
SELECT ttext 'BBB@2012-01-01 08:00:00';
/* Errors */
SELECT tbool '2@2012-01-01 08:00:00';
SELECT tint 'TRUE@2012-01-01 08:00:00';
SELECT tbigint 'TRUE@2012-01-01 08:00:00';
SELECT tfloat 'ABC@2012-01-01 08:00:00';
SELECT tfloat '25';
SELECT tfloat '2@2012-01-01 08:00:00,';
-- A temporal integer holds no value at the maximum of its base type
SELECT tint '2147483647@2012-01-01 08:00:00';
SELECT tbigint '9223372036854775807@2012-01-01 08:00:00';
SELECT tint '{1@2001-01-01, 2147483647@2001-01-02}';
SELECT tint '[1@2001-01-01, 2147483647@2001-01-02]';
SELECT tint '{[2147483647@2001-01-01], [1@2001-01-02]}';
-- A temporal value holds finite timestamps only
SELECT tfloat '1@infinity';
SELECT tfloat '[1@2001-01-01, 2@infinity]';
SELECT tfloat '{1@-infinity, 2@2001-01-01}';

-------------------------------------------------------------------------------
-- Temporal discrete sequence

SELECT tbool ' { true@2001-01-01 08:00:00 , false@2001-01-01 08:05:00 , true@2001-01-01 08:06:00 } ';
SELECT tbool '{true@2001-01-01 08:00:00,false@2001-01-01 08:05:00,true@2001-01-01 08:06:00}';
SELECT tint ' { 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 } ';
SELECT tint '{1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00}';
SELECT tbigint ' { 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 } ';
SELECT tbigint '{1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00}';
SELECT tfloat ' { 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 } ';
SELECT tfloat '{1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00}';
SELECT ttext ' { A@2001-01-01 08:00:00 , B@2001-01-01 08:05:00 , C@2001-01-01 08:06:00 } ';
SELECT ttext '{A@2001-01-01 08:00:00,B@2001-01-01 08:05:00,C@2001-01-01 08:06:00}';
/* Errors */
SELECT tboolSeq(tbool '{true@2001-01-01, true@2001-01-03, false@2001-01-02, false@2001-01-04}', 'discrete');
SELECT tintSeq(tint '{1@2001-01-01, 2@2001-01-03, 1@2001-01-02, 2@2001-01-04}', 'discrete');
SELECT tintSeq(tbigint '{1@2001-01-01, 2@2001-01-03, 1@2001-01-02, 2@2001-01-04}', 'discrete');
SELECT tfloatSeq(tfloat '{1@2001-01-01, 2@2001-01-03, 1@2001-01-02, 2@2001-01-04}', 'discrete');
SELECT ttextSeq(ttext '{AA@2001-01-01, BB@2001-01-03, AA@2001-01-02, BB@2001-01-04}', 'discrete');
SELECT tint '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03},';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03},';

-------------------------------------------------------------------------------
-- Temporal continuous sequence

SELECT tbool ' [ true@2001-01-01 08:00:00 , false@2001-01-01 08:05:00 , true@2001-01-01 08:06:00 ] ';
SELECT tbool '[true@2001-01-01 08:00:00,false@2001-01-01 08:05:00,true@2001-01-01 08:06:00]';
SELECT tint ' [ 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 ] ';
SELECT tint '[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT tint 'Interp=Step;[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT tbigint ' [ 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 ] ';
SELECT tbigint '[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT tbigint 'Interp=Step;[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT tfloat ' [ 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 ] ';
SELECT tfloat '[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT tfloat 'Interp=Step;[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT tfloat 'Interp=Linear;[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT ttext ' [ A@2001-01-01 08:00:00 , B@2001-01-01 08:05:00 , C@2001-01-01 08:06:00 ] ';
SELECT ttext '[A@2001-01-01 08:00:00,B@2001-01-01 08:05:00,C@2001-01-01 08:06:00]';
/* Errors */
SELECT tbool '[true@2001-01-01 08:00:00)';
SELECT tbool '[true@2001-01-01 08:00:00, true@2001-01-01 08:00:00)';
SELECT tbool '[true@2001-01-01 08:00:00, false@2001-01-01 08:05:00, true@2001-01-01 08:06:00)';
SELECT tbool '[true@2001-01-01, true@2001-01-02';
SELECT tbool '[true@2001-01-01, true@2001-01-02],';
SELECT tbool 'Interp=Linear;[true@2001-01-01 08:00:00,false@2001-01-01 08:05:00]';
SELECT tint 'Interp=Linear;[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT tbigint 'Interp=Linear;[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00]';
SELECT ttext 'Interp=Linear;[A@2001-01-01 08:00:00,B@2001-01-01 08:05:00,C@2001-01-01 08:06:00]';

-------------------------------------------------------------------------------
-- Temporal sequence set

SELECT tbool '  { [ true@2001-01-01 08:00:00 , false@2001-01-01 08:05:00 , true@2001-01-01 08:06:00 ],
 [ true@2001-01-01 09:00:00 , false@2001-01-01 09:05:00 , true@2001-01-01 09:06:00 ] } ';
SELECT tbool '{[true@2001-01-01 08:00:00,false@2001-01-01 08:05:00,true@2001-01-01 08:06:00],
 [true@2001-01-01 09:00:00,false@2001-01-01 09:05:00,true@2001-01-01 09:06:00]}';

SELECT tint '  { [ 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 ],
 [ 1@2001-01-01 09:00:00 , 2@2001-01-01 09:05:00 , 1@2001-01-01 09:06:00 ] } ';
SELECT tint '{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00],
 [1@2001-01-01 09:00:00,2@2001-01-01 09:05:00,1@2001-01-01 09:06:00]}';
SELECT tint 'Interp=Step;{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00],
 [1@2001-01-01 09:00:00,2@2001-01-01 09:05:00,1@2001-01-01 09:06:00]}';

SELECT tbigint '  { [ 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 ],
 [ 1@2001-01-01 09:00:00 , 2@2001-01-01 09:05:00 , 1@2001-01-01 09:06:00 ] } ';
SELECT tbigint '{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00],
 [1@2001-01-01 09:00:00,2@2001-01-01 09:05:00,1@2001-01-01 09:06:00]}';
SELECT tbigint 'Interp=Step;{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00],
 [1@2001-01-01 09:00:00,2@2001-01-01 09:05:00,1@2001-01-01 09:06:00]}';

SELECT tfloat '  { [ 1@2001-01-01 08:00:00 , 2@2001-01-01 08:05:00 , 3@2001-01-01 08:06:00 ],
 [ 1@2001-01-01 09:00:00 , 2@2001-01-01 09:05:00 , 1@2001-01-01 09:06:00 ] } ';
SELECT tfloat '{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00],
 [1@2001-01-01 09:00:00,2@2001-01-01 09:05:00,1@2001-01-01 09:06:00]}';
SELECT tfloat 'Interp=Step;{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00],
 [1@2001-01-01 09:00:00,2@2001-01-01 09:05:00,1@2001-01-01 09:06:00]}';
SELECT tfloat 'Interp=Linear;{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00,3@2001-01-01 08:06:00],
 [1@2001-01-01 09:00:00,2@2001-01-01 09:05:00,1@2001-01-01 09:06:00]}';

SELECT tfloatSeqSet(tfloat '[1@2001-01-01, 1@2001-01-02]', 'step');

-- A subtype cast keeps the interpolation of the value with one argument and
-- takes the one stated with two; the casts are strict, so a NULL interpolation
-- answers NULL
SELECT interp(tfloatSeq(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02]'));
SELECT interp(tfloatSeq(tfloat '1@2001-01-01'));
SELECT interp(tfloatSeqSet(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02]'));
SELECT interp(tfloatSeq(tfloat '1@2001-01-01', 'step'));
SELECT tintSeq(tint '1@2001-01-01', NULL) IS NULL;
SELECT tfloatSeqSet(tfloat '[1@2001-01-01, 2@2001-01-02]', NULL) IS NULL;
SELECT tgeompointSeq(tgeompoint 'Point(1 1)@2001-01-01', NULL) IS NULL;

SELECT ttext '  { [ AAA@2001-01-01 08:00:00 , BBB@2001-01-01 08:05:00 , CCC@2001-01-01 08:06:00 ],
 [ AAA@2001-01-01 09:00:00 , BBB@2001-01-01 09:05:00 , CCC@2001-01-01 09:06:00 ] } ';
SELECT ttext '{[AAA@2001-01-01 08:00:00,BBB@2001-01-01 08:05:00,CCC@2001-01-01 08:06:00],
 [AAA@2001-01-01 09:00:00,BBB@2001-01-01 09:05:00,CCC@2001-01-01 09:06:00]}';

/* Errors */
SELECT tboolSeqSet(tbool '{[true@2001-01-01, true@2001-01-03], [false@2001-01-02, false@2001-01-04]}');
SELECT tintSeqSet(tint '{[1@2001-01-01, 1@2001-01-03], [2@2001-01-02, 2@2001-01-04]}');
SELECT tintSeqSet(tbigint '{[1@2001-01-01, 1@2001-01-03], [2@2001-01-02, 2@2001-01-04]}');
SELECT tfloatSeqSet(tfloat '{[1@2001-01-01, 2@2001-01-03], [2@2001-01-02, 1@2001-01-04]}');
SELECT ttextSeqSet(ttext '{[AA@2001-01-01, AA@2001-01-03], [AA@2001-01-02, AA@2001-01-04]}');
SELECT tfloatSeqSet(tfloat '{[1@2001-01-01, 2@2001-01-03], [2@2001-01-02, 1@2001-01-04]');
SELECT tfloatSeqSet(tfloat '{[1@2001-01-01, 2@2001-01-03], [2@2001-01-02, 1@2001-01-04]},');
SELECT tint 'Interp=Linear;{[1@2001-01-01 08:00:00,2@2001-01-01 08:05:00],[1@2001-01-01 09:00:00]}';
SELECT tfloatSeqSet(tfloat '{1@2001-01-01, 2@2001-01-02}', 'Discrete');

-------------------------------------------------------------------------------
-- typmod
-------------------------------------------------------------------------------

SELECT format_type(oid, -1) FROM (SELECT oid FROM pg_type WHERE typname = 'tfloat') t;
SELECT format_type(oid, temporal_typmod_in(ARRAY[cstring 'Instant']))
FROM (SELECT oid FROM pg_type WHERE typname = 'tfloat') t;
/* Errors */
SELECT temporal_typmod_in(ARRAY[[cstring 'Instant']]);
SELECT temporal_typmod_in(ARRAY[cstring 'Instant', NULL]);
SELECT tfloat('') '1@2001-01-01';
SELECT tfloat(Instant, Sequence) '1@2001-01-01';

SELECT tbool 'true@2001-01-01';
SELECT tbool '{true@2001-01-01, false@2001-01-02}';
SELECT tbool '[true@2001-01-01, false@2001-01-02]';
SELECT tbool '{[true@2001-01-01, false@2001-01-02], [true@2001-01-03, false@2001-01-04]}';
SELECT tbool(Instant) 'true@2001-01-01';
SELECT tbool(Sequence) '{true@2001-01-01, false@2001-01-02}';
SELECT tbool(Sequence) '[true@2001-01-01, false@2001-01-02]';
SELECT tbool(SequenceSet) '{[true@2001-01-01, false@2001-01-02], [true@2001-01-03, false@2001-01-04]}';

-- Coverage: Input of Boolean values
SELECT tbool ' t @2001-01-01';
SELECT tbool 'y@2001-01-01';
SELECT tbool 'n@2001-01-01';
SELECT tbool 'on@2001-01-01';
SELECT tbool 'off@2001-01-01';
SELECT tbool '1@2001-01-01';
SELECT tbool '0@2001-01-01';

/* Errors */
SELECT tbool(Instan) 'true@2001-01-01';
SELECT tbool(Sequence) 'true@2001-01-01';
SELECT tbool(Sequence) 'true@2001-01-01';
SELECT tbool(SequenceSet) 'true@2001-01-01';
SELECT tbool(Instant) '{true@2001-01-01, false@2001-01-02}';
SELECT tbool(SequenceSet) '{true@2001-01-01, false@2001-01-02}';
SELECT tbool(Instant) '[true@2001-01-01, false@2001-01-02]';
SELECT tbool(SequenceSet) '[true@2001-01-01, false@2001-01-02]';
SELECT tbool(Instant) '{[true@2001-01-01, false@2001-01-02], [true@2001-01-03, false@2001-01-04]}';
SELECT tbool(Sequence) '{[true@2001-01-01, false@2001-01-02], [true@2001-01-03, false@2001-01-04]}';
SELECT tbool(Sequence) '{[true@2001-01-01, false@2001-01-02], [true@2001-01-03, false@2001-01-04]}';

SELECT tint '1@2001-01-01';
SELECT tint '{1@2001-01-01, 2@2001-01-02}';
SELECT tint '[1@2001-01-01, 2@2001-01-02]';
SELECT tint '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tint(Instant) '1@2001-01-01';
SELECT tint(Sequence) '{1@2001-01-01, 2@2001-01-02}';
SELECT tint(Sequence) '[1@2001-01-01, 2@2001-01-02]';
SELECT tint(SequenceSet) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
/* Errors */
SELECT tint(Sequence) '1@2001-01-01';
SELECT tint(Sequence) '1@2001-01-01';
SELECT tint(SequenceSet) '1@2001-01-01';
SELECT tint(Instant) '{1@2001-01-01, 2@2001-01-02}';
SELECT tint(SequenceSet) '{1@2001-01-01, 2@2001-01-02}';
SELECT tint(Instant) '[1@2001-01-01, 2@2001-01-02]';
SELECT tint(SequenceSet) '[1@2001-01-01, 2@2001-01-02]';
SELECT tint(Instant) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tint(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tint(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';

SELECT tbigint '1@2001-01-01';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02]';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tbigint(Instant) '1@2001-01-01';
SELECT tbigint(Sequence) '{1@2001-01-01, 2@2001-01-02}';
SELECT tbigint(Sequence) '[1@2001-01-01, 2@2001-01-02]';
SELECT tbigint(SequenceSet) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
/* Errors */
SELECT tbigint(Sequence) '1@2001-01-01';
SELECT tbigint(Sequence) '1@2001-01-01';
SELECT tbigint(SequenceSet) '1@2001-01-01';
SELECT tbigint(Instant) '{1@2001-01-01, 2@2001-01-02}';
SELECT tbigint(SequenceSet) '{1@2001-01-01, 2@2001-01-02}';
SELECT tbigint(Instant) '[1@2001-01-01, 2@2001-01-02]';
SELECT tbigint(SequenceSet) '[1@2001-01-01, 2@2001-01-02]';
SELECT tbigint(Instant) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tbigint(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tbigint(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';

SELECT tfloat '1@2001-01-01';
SELECT tfloat '{1@2001-01-01, 2@2001-01-02}';
SELECT tfloat '[1@2001-01-01, 2@2001-01-02]';
SELECT tfloat '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tfloat(Instant) '1@2001-01-01';
SELECT tfloat(Sequence) '{1@2001-01-01, 2@2001-01-02}';
SELECT tfloat(Sequence) '[1@2001-01-01, 2@2001-01-02]';
SELECT tfloat(SequenceSet) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
/* Errors */
SELECT tfloat(Sequence) '1@2001-01-01';
SELECT tfloat(Sequence) '1@2001-01-01';
SELECT tfloat(SequenceSet) '1@2001-01-01';
SELECT tfloat(Instant) '{1@2001-01-01, 2@2001-01-02}';
SELECT tfloat(SequenceSet) '{1@2001-01-01, 2@2001-01-02}';
SELECT tfloat(Instant) '[1@2001-01-01, 2@2001-01-02]';
SELECT tfloat(SequenceSet) '[1@2001-01-01, 2@2001-01-02]';
SELECT tfloat(Instant) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tfloat(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT tfloat(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';

SELECT ttext '1@2001-01-01';
SELECT ttext '{1@2001-01-01, 2@2001-01-02}';
SELECT ttext '[1@2001-01-01, 2@2001-01-02]';
SELECT ttext '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT ttext(Instant) '1@2001-01-01';
SELECT ttext(Sequence) '{1@2001-01-01, 2@2001-01-02}';
SELECT ttext(Sequence) '[1@2001-01-01, 2@2001-01-02]';
SELECT ttext(SequenceSet) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
/* Errors */
SELECT ttext(Sequence) '1@2001-01-01';
SELECT ttext(Sequence) '1@2001-01-01';
SELECT ttext(SequenceSet) '1@2001-01-01';
SELECT ttext(Instant) '{1@2001-01-01, 2@2001-01-02}';
SELECT ttext(SequenceSet) '{1@2001-01-01, 2@2001-01-02}';
SELECT ttext(Instant) '[1@2001-01-01, 2@2001-01-02]';
SELECT ttext(SequenceSet) '[1@2001-01-01, 2@2001-01-02]';
SELECT ttext(Instant) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT ttext(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';
SELECT ttext(Sequence) '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}';

-------------------------------------------------------------------------------
-- Constructor functions
-------------------------------------------------------------------------------

SELECT tbool(true, timestamptz '2012-01-01 08:00:00');
SELECT tint(1, timestamptz '2012-01-01 08:00:00');
SELECT tbigint(1, timestamptz '2012-01-01 08:00:00');
SELECT tfloat(1, timestamptz '2012-01-01 08:00:00');
SELECT ttext('AAA', timestamptz '2001-01-01 08:00:00');
-- NULL
SELECT tbool(NULL, timestamptz '2012-01-01 08:00:00');
SELECT tint(NULL, timestamptz '2012-01-01 08:00:00');
SELECT tbigint(NULL, timestamptz '2012-01-01 08:00:00');
SELECT tfloat(NULL, timestamptz '2012-01-01 08:00:00');

SELECT tbool(true, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT tint(1, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT tbigint(1, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT tfloat(1.5, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT ttext('AAA', tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
-- NULL
SELECT tbool(NULL, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT tint(NULL, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT tbigint(NULL, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT tfloat(NULL, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');
SELECT ttext(NULL, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}');

SELECT tbool(true, tstzspan '[2012-01-01, 2012-01-03]');
SELECT tint(1, tstzspan '[2012-01-01, 2012-01-03]');
SELECT tbigint(1, tstzspan '[2012-01-01, 2012-01-03]');
SELECT tfloat(1.5, tstzspan '[2012-01-01, 2012-01-01]');
SELECT tfloat(1.5, tstzspan '[2012-01-01, 2012-01-03]');
SELECT tfloat(1.5, tstzspan '[2012-01-01, 2012-01-03]', 'step');
SELECT ttext('AAA', tstzspan '[2012-01-01, 2012-01-03]');
-- NULL
SELECT tbool(NULL, tstzspan '[2012-01-01, 2012-01-03]');
SELECT tint(NULL, tstzspan '[2012-01-01, 2012-01-03]');
SELECT tbigint(NULL, tstzspan '[2012-01-01, 2012-01-03]');
SELECT tfloat(NULL, tstzspan '[2012-01-01, 2012-01-03]');
SELECT ttext(NULL, tstzspan '[2012-01-01, 2012-01-03]');

SELECT tbool(true, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT tint(1, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT tbigint(1, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT tfloat(1.5, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT tfloat(1.5, tstzspanset '{[2012-01-01, 2012-01-03]}', 'step');
SELECT ttext('AAA', tstzspanset '{[2012-01-01, 2012-01-03]}');
-- NULL
SELECT tbool(NULL, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT tint(NULL, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT tbigint(NULL, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT tfloat(NULL, tstzspanset '{[2012-01-01, 2012-01-03]}');
SELECT ttext(NULL, tstzspanset '{[2012-01-01, 2012-01-03]}');

-------------------------------------------------------------------------------

SELECT tboolSeq(ARRAY[
tbool(true, timestamptz '2012-01-01 08:00:00'),
tbool(true, timestamptz '2012-01-01 08:10:00'),
tbool(true, timestamptz '2012-01-01 08:20:00')
], 'discrete');
SELECT tintSeq(ARRAY[
tint(1, timestamptz '2012-01-01 08:00:00'),
tint(2, timestamptz '2012-01-01 08:10:00'),
tint(3, timestamptz '2012-01-01 08:20:00')
], 'discrete');
SELECT tbigintSeq(ARRAY[
tbigint(1, timestamptz '2012-01-01 08:00:00'),
tbigint(2, timestamptz '2012-01-01 08:10:00'),
tbigint(3, timestamptz '2012-01-01 08:20:00')
], 'discrete');
SELECT tfloatSeq(ARRAY[
tfloat(1, timestamptz '2012-01-01 08:00:00'),
tfloat(2, timestamptz '2012-01-01 08:10:00'),
tfloat(3, timestamptz '2012-01-01 08:20:00')
], 'discrete');
SELECT ttextSeq(ARRAY[
ttext('A', timestamptz '2012-01-01 08:00:00'),
ttext('B', timestamptz '2012-01-01 08:10:00'),
ttext('C', timestamptz '2012-01-01 08:20:00')
], 'discrete');

/* Errors */
SELECT tboolSeq('{}'::tbool[], 'discrete');
SELECT tintSeq('{}'::tint[], 'discrete');
SELECT tbigintSeq('{}'::tbigint[], 'discrete');
SELECT tfloatSeq('{}'::tfloat[], 'discrete');
SELECT ttextSeq('{}'::ttext[], 'discrete');
SELECT tboolSeq(ARRAY[tbool '1@2001-01-01', '1@2001-01-02', '1@2001-01-03'], 'xxxx');
SELECT tboolSeq(ARRAY[tbool '1@2001-01-01', '1@2001-01-02', '1@2001-01-03'], 'linear');
SELECT tboolSeq(ARRAY[tbool '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]'], 'discrete');
SELECT tintSeq(ARRAY[tint '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]'], 'discrete');
SELECT tbigintSeq(ARRAY[tbigint '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]'], 'discrete');
SELECT tfloatSeq(ARRAY[tfloat '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]'], 'discrete');
SELECT ttextSeq(ARRAY[ttext 'AA@2001-01-01', '[BB@2001-01-02,BB@2001-01-03]'], 'discrete');

-------------------------------------------------------------------------------

SELECT tboolSeq(ARRAY[
tbool(true, timestamptz '2012-01-01 08:00:00'),
tbool(true, timestamptz '2012-01-01 08:10:00'),
tbool(true, timestamptz '2012-01-01 08:20:00')
]);
SELECT tintSeq(ARRAY[
tint(1, timestamptz '2012-01-01 08:00:00'),
tint(2, timestamptz '2012-01-01 08:10:00'),
tint(3, timestamptz '2012-01-01 08:20:00')
]);
SELECT tbigintSeq(ARRAY[
tbigint(1, timestamptz '2012-01-01 08:00:00'),
tbigint(2, timestamptz '2012-01-01 08:10:00'),
tbigint(3, timestamptz '2012-01-01 08:20:00')
]);
SELECT tfloatSeq(ARRAY[
tfloat(1, timestamptz '2012-01-01 08:00:00'),
tfloat(2, timestamptz '2012-01-01 08:10:00'),
tfloat(3, timestamptz '2012-01-01 08:20:00')
]);
SELECT ttextSeq(ARRAY[
ttext('A', timestamptz '2012-01-01 08:00:00'),
ttext('B', timestamptz '2012-01-01 08:10:00'),
ttext('C', timestamptz '2012-01-01 08:20:00')
]);

SELECT tboolSeq(ARRAY[tbool 'true@2001-01-01', 'false@2001-01-02', 'false@2001-01-03'], 'step', false, true);
SELECT tintSeq(ARRAY[tint '1@2001-01-01', '1@2001-01-02', '3@2001-01-03'], 'step', false, true);
SELECT tbigintSeq(ARRAY[tbigint '1@2001-01-01', '1@2001-01-02', '3@2001-01-03'], 'step', false, true);
SELECT tfloatSeq(ARRAY[tfloat '1@2001-01-01', '2@2001-01-02', '3@2001-01-03'], 'linear', false, true);
SELECT tfloatSeq(ARRAY[tfloat '1@2001-01-01', '2@2001-01-02', '3@2001-01-03'], 'step',  false, true);
SELECT ttextSeq(ARRAY[ttext 'AA@2001-01-01', 'AA@2001-01-02', 'BB@2001-01-03'], 'step', false, true);
/* Errors */
SELECT tboolSeq('{}'::tbool[]);
SELECT tintSeq('{}'::tint[]);
SELECT tbigintSeq('{}'::tbigint[]);
SELECT tfloatSeq('{}'::tfloat[]);
SELECT ttextSeq('{}'::ttext[]);
SELECT tboolSeq(ARRAY[tbool '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT tintSeq(ARRAY[tint '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT tbigintSeq(ARRAY[tbigint '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT tfloatSeq(ARRAY[tfloat '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT ttextSeq(ARRAY[ttext 'AA@2001-01-01', '[BB@2001-01-02,BB@2001-01-03]']);

-------------------------------------------------------------------------------

SELECT tboolSeqSet(ARRAY[
tboolSeq(ARRAY[
tbool(true,  timestamptz '2012-01-01 08:00:00'),
tbool(false, timestamptz '2012-01-01 08:10:00'),
tbool(true,  timestamptz '2012-01-01 08:20:00')
]),
tboolSeq(ARRAY[
tbool(true,  timestamptz '2012-01-01 09:00:00'),
tbool(false, timestamptz  '2012-01-01 09:10:00'),
tbool(true,  timestamptz '2012-01-01 09:20:00')
])]);
SELECT tintSeqSet(ARRAY[
tintSeq(ARRAY[
tint(1, timestamptz '2012-01-01 08:00:00'),
tint(2, timestamptz '2012-01-01 08:10:00'),
tint(3, timestamptz '2012-01-01 08:20:00')
]),
tintSeq(ARRAY[
tint(1, timestamptz '2012-01-01 09:00:00'),
tint(2, timestamptz '2012-01-01 09:10:00'),
tint(1, timestamptz '2012-01-01 09:20:00')
])]);
SELECT tbigintSeqSet(ARRAY[
tbigintSeq(ARRAY[
tbigint(1, timestamptz '2012-01-01 08:00:00'),
tbigint(2, timestamptz '2012-01-01 08:10:00'),
tbigint(3, timestamptz '2012-01-01 08:20:00')
]),
tbigintSeq(ARRAY[
tbigint(1, timestamptz '2012-01-01 09:00:00'),
tbigint(2, timestamptz '2012-01-01 09:10:00'),
tbigint(1, timestamptz '2012-01-01 09:20:00')
])]);
SELECT tfloatSeqSet(ARRAY[
tfloatSeq(ARRAY[
tfloat(1, timestamptz '2012-01-01 08:00:00'),
tfloat(2, timestamptz '2012-01-01 08:10:00'),
tfloat(3, timestamptz '2012-01-01 08:20:00')
]),
tfloatSeq(ARRAY[
tfloat(1, timestamptz '2012-01-01 09:00:00'),
tfloat(2, timestamptz '2012-01-01 09:10:00'),
tfloat(1, timestamptz '2012-01-01 09:20:00')
])]);
SELECT ttextSeqSet(ARRAY[
ttextSeq(ARRAY[
ttext('A', timestamptz '2012-01-01 08:00:00'),
ttext('B', timestamptz '2012-01-01 08:10:00'),
ttext('C', timestamptz '2012-01-01 08:20:00')
]),
ttextSeq(ARRAY[
ttext('A', timestamptz '2012-01-01 09:00:00'),
ttext('B', timestamptz '2012-01-01 09:10:00'),
ttext('C', timestamptz '2012-01-01 09:20:00')
])]);

SELECT tboolSeqSet(ARRAY[tbool '[true@2001-01-01, true@2001-01-02]', '[false@2001-01-03, false@2001-01-04]']);
SELECT tintSeqSet(ARRAY[tint '[1@2001-01-01, 1@2001-01-02]', '[2@2001-01-03, 2@2001-01-04]']);
SELECT tbigintSeqSet(ARRAY[tbigint '[1@2001-01-01, 1@2001-01-02]', '[2@2001-01-03, 2@2001-01-04]']);
SELECT tfloatSeqSet(ARRAY[tfloat '[1@2001-01-01, 2@2001-01-02]', '[2@2001-01-03, 1@2001-01-04]']);
SELECT tfloatSeqSet(ARRAY[tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02]', 'Interp=Step;[2@2001-01-03, 1@2001-01-04]']);
SELECT ttextSeqSet(ARRAY[ttext '[AA@2001-01-01, AA@2001-01-02]', '[AA@2001-01-03, AA@2001-01-04]']);
/* Errors */
SELECT tboolSeqSet('{}'::tbool[]);
SELECT tintSeqSet('{}'::tint[]);
SELECT tbigintSeqSet('{}'::tbigint[]);
SELECT tfloatSeqSet('{}'::tfloat[]);
SELECT ttextSeqSet('{}'::ttext[]);
SELECT tfloatSeqSet(ARRAY[tfloat '{1@2001-01-01, 2@2001-01-02}', '{3@2001-01-03, 4@2001-01-04}']);
SELECT tboolSeqSet(ARRAY[tbool '[true@2001-01-01, true@2001-01-03]', '[false@2001-01-02, false@2001-01-04]']);
SELECT tintSeqSet(ARRAY[tint '[1@2001-01-01, 1@2001-01-03]', '[2@2001-01-02, 2@2001-01-04]']);
SELECT tbigintSeqSet(ARRAY[tbigint '[1@2001-01-01, 1@2001-01-03]', '[2@2001-01-02, 2@2001-01-04]']);
SELECT tfloatSeqSet(ARRAY[tfloat '[1@2001-01-01, 2@2001-01-03]', '[2@2001-01-02, 1@2001-01-04]']);
SELECT ttextSeqSet(ARRAY[ttext '[AA@2001-01-01, AA@2001-01-03]', '[AA@2001-01-02, AA@2001-01-04]']);
SELECT tboolSeqSet(ARRAY[tbool '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT tintSeqSet(ARRAY[tint '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT tbigintSeqSet(ARRAY[tbigint '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT tfloatSeqSet(ARRAY[tfloat '1@2001-01-01', '[1@2001-01-02,1@2001-01-03]']);
SELECT tfloatSeqSet(ARRAY[tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02]', '[2@2001-01-03, 1@2001-01-04]']);
SELECT ttextSeqSet(ARRAY[ttext 'AA@2001-01-01', '[BB@2001-01-02,BB@2001-01-03]']);

-------------------------------------------------------------------------------

SELECT tintSeqSetGaps(ARRAY[tint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05']);
SELECT tintSeqSetGaps(ARRAY[tint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], NULL, 1);
SELECT tintSeqSetGaps(ARRAY[tint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', NULL);
SELECT tintSeqSetGaps(ARRAY[tint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', 1);
-- NULL
SELECT tintSeqSetGaps(NULL);

SELECT tbigintSeqSetGaps(ARRAY[tbigint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05']);
SELECT tbigintSeqSetGaps(ARRAY[tbigint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], NULL, 1);
SELECT tbigintSeqSetGaps(ARRAY[tbigint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', NULL);
SELECT tbigintSeqSetGaps(ARRAY[tbigint '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', 1);
-- NULL
SELECT tbigintSeqSetGaps(NULL);

SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05']);
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], NULL, NULL, 'linear');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], NULL, NULL, 'step');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], NULL, 1.0, 'linear');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], NULL, 1.0, 'step');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', NULL, 'linear');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', NULL, 'step');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', 1, 'linear');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02', '4@2001-01-03', '5@2001-01-05'], '1 day', 1, 'step');

-------------------------------------------------------------------------------
-- Conversion functions
-------------------------------------------------------------------------------

SELECT tint '1@2001-01-01'::intspan;
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}'::intspan;
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]'::intspan;
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'::intspan;
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'::intspan;
SELECT tbigint '1@2001-01-01'::bigintspan;
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}'::bigintspan;
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]'::bigintspan;
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'::bigintspan;
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'::bigintspan;
SELECT tfloat '1.5@2001-01-01'::floatspan;
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}'::floatspan;
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]'::floatspan;
SELECT tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]'::floatspan;
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}'::floatspan;
SELECT tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}'::floatspan;

SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}'::floatspan;
SELECT tfloat '{[1@2001-01-01, 2@2001-01-02],[2@2001-01-03, 3@2001-01-04]}'::floatspan;

SELECT tfloat(tint '1@2001-01-01');
SELECT tfloat(tint '{1@2001-01-01, 2@2001-01-02}');
SELECT tfloat(tint '[1@2001-01-01, 1@2001-01-02]');
SELECT tfloat(tint '[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]');
SELECT tfloat(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tfloat(tint '{[1@2001-01-01, 1@2001-01-02], [2@2001-01-03, 2@2001-01-04]}');

SELECT tfloat(tbigint '1@2001-01-01');
SELECT tfloat(tbigint '{1@2001-01-01, 2@2001-01-02}');
SELECT tfloat(tbigint '[1@2001-01-01, 1@2001-01-02]');
SELECT tfloat(tbigint '[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]');
SELECT tfloat(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tfloat(tbigint '{[1@2001-01-01, 1@2001-01-02], [2@2001-01-03, 2@2001-01-04]}');

SELECT tint(tfloat '1.5@2001-01-01');
SELECT tint(tfloat '{1.5@2001-01-01, 2.5@2001-01-02}');
SELECT tint(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 2.5@2001-01-03]');
SELECT tint(tfloat 'Interp=Step;{[1.5@2001-01-01, 1.5@2001-01-02], [2.5@2001-01-03, 2.5@2001-01-04]}');
-- A value truncates to an integer down to the bounds of the type
SELECT tint(tfloat '{2147483646.5@2001-01-01, -2147483648.5@2001-01-02}');
/* Errors */
SELECT tint(tfloat '[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]');
SELECT tint(tfloat '{[1@2001-01-01, 1@2001-01-02], [2@2001-01-03, 2@2001-01-04]}');
-- A value outside the range of the integer type is refused, as for the base
-- type
SELECT tint(tfloat '2147483648@2001-01-01');
SELECT tint(tfloat '{1@2001-01-01, -2147483649@2001-01-02}');
SELECT tint(tfloat 'Interp=Step;[1@2001-01-01, 3e9@2001-01-02]');
SELECT tint(tfloat 'Infinity@2001-01-01');

SELECT tbigint(tfloat '1.5@2001-01-01');
SELECT tbigint(tfloat '{1.5@2001-01-01, 2.5@2001-01-02}');
SELECT tbigint(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 2.5@2001-01-03]');
SELECT tbigint(tfloat 'Interp=Step;{[1.5@2001-01-01, 1.5@2001-01-02], [2.5@2001-01-03, 2.5@2001-01-04]}');
-- A value truncates to a big integer down to the bounds of the type
SELECT tbigint(tfloat '{9.2233720368547748e18@2001-01-01, -9223372036854775808@2001-01-02}');
/* Errors */
SELECT tbigint(tfloat '[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]');
SELECT tbigint(tfloat '{[1@2001-01-01, 1@2001-01-02], [2@2001-01-03, 2@2001-01-04]}');
-- A value outside the range of the big integer type is refused, as for the
-- base type
SELECT tbigint(tfloat '9223372036854775808@2001-01-01');
SELECT tbigint(tfloat '{1@2001-01-01, -1e19@2001-01-02}');
SELECT tbigint(tfloat '-Infinity@2001-01-01');

-------------------------------------------------------------------------------
-- Transformation functions
-------------------------------------------------------------------------------

SELECT tboolInst(tbool 't@2001-01-01');
SELECT tboolSeq(tbool 't@2001-01-01');
SELECT tboolSeq(tbool '{t@2001-01-01}');
SELECT tboolSeq(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT tboolSeq(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT tboolSeqSet(tbool 't@2001-01-01');
SELECT tboolSeqSet(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT tboolSeqSet(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT tboolSeqSet(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
/* Errors */
SELECT tboolInst(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT tboolInst(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT tboolInst(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT tboolSeq(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');

SELECT tintInst(tint '1@2001-01-01');
SELECT tintSeq(tint '1@2001-01-01');
SELECT tintSeq(tint '{1@2001-01-01}');
SELECT tintSeq(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tintSeq(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tintSeqSet(tint '1@2001-01-01');
SELECT tintSeqSet(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tintSeqSet(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tintSeqSet(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
/* Errors */
SELECT tintInst(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tintInst(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tintInst(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT tintSeq(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');

SELECT tbigintSeq(tbigint '1@2001-01-01');
SELECT tbigintSeq(tbigint '1@2001-01-01');
SELECT tbigintSeq(tbigint '{1@2001-01-01}');
SELECT tbigintSeq(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tbigintSeq(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tbigintSeq(tbigint '1@2001-01-01');
SELECT tbigintSeq(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tbigintSeq(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tbigintSeq(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
/* Errors */
SELECT tbigintSeq(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tbigintSeq(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tbigintSeq(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT tbigintSeq(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');

SELECT tfloatInst(tfloat '1.5@2001-01-01');
SELECT tfloatInst(tfloat '{1.5@2001-01-01}');
SELECT tfloatInst(tfloat '[1.5@2001-01-01]');
SELECT tfloatInst(tfloat '{[1.5@2001-01-01]}');
SELECT tfloatSeq(tfloat '1.5@2001-01-01');
SELECT tfloatSeq(tfloat '{1.5@2001-01-01}');
SELECT tfloatSeq(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT tfloatSeq(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT tfloatSeq(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}');
SELECT tfloatSeq(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}');
SELECT tfloatSeqSet(tfloat '1.5@2001-01-01');
SELECT tfloatSeqSet(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT tfloatSeqSet(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT tfloatSeqSet(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT tfloatSeqSet(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
/* Errors */
SELECT tfloatInst(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT tfloatInst(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT tfloatInst(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT tfloatSeq(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');

-- With interpolation
SELECT tfloatSeq(tfloat '{1@2001-01-01}', 'Linear');
SELECT tfloatSeq(tfloat 'Interp=Step;[1@2001-01-01, 1@2001-01-02]', 'Linear');
SELECT tfloatSeq(tfloat 'Interp=Step;{[1@2001-01-01, 1@2001-01-02]}', 'Linear');
SELECT tfloatSeq(tfloat 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]}');
SELECT tfloatSeqSet(tfloat '{1@2001-01-01, 2@2001-01-02}', 'Linear');
SELECT tfloatSeqSet(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]', 'Linear');
/* Errors */
SELECT tfloatSeq(tfloat '{1@2001-01-01, 2@2001-01-02}', 'Linear');
SELECT tfloatSeq(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]', 'Linear');
SELECT tfloatSeq(tfloat 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 2@2001-01-03]}', 'Linear');
SELECT tfloatSeq(tfloat '{[1@2001-01-01, 2@2001-01-02]}', 'Step');

SELECT ttextInst(ttext 'AAA@2001-01-01');
SELECT ttextSeq(ttext 'AAA@2001-01-01');
SELECT ttextSeq(ttext '{AAA@2001-01-01}');
SELECT ttextSeq(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT ttextSeq(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT ttextSeqSet(ttext 'AAA@2001-01-01');
SELECT ttextSeqSet(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT ttextSeqSet(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT ttextSeqSet(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
/* Errors */
SELECT ttextInst(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT ttextInst(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT ttextInst(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
SELECT ttextSeq(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

-------------------------------------------------------------------------------

SELECT setInterp(tbool 't@2001-01-01', 'discrete');
SELECT setInterp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', 'discrete');
SELECT setInterp(tint '1@2001-01-01', 'discrete');
SELECT setInterp(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 'discrete');
SELECT setInterp(tbigint '1@2001-01-01', 'discrete');
SELECT setInterp(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 'discrete');
SELECT setInterp(tfloat '1.5@2001-01-01', 'discrete');
SELECT setInterp(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 'discrete');
SELECT setInterp(tfloat '{1@2001-01-01}', 'linear');
SELECT setInterp(tfloat '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 'linear');
SELECT setInterp(tfloat '[1.5@2001-01-01]', 'discrete');
SELECT setInterp(tfloat '{[1.5@2001-01-01], [2.5@2001-01-02], [1.5@2001-01-03]}', 'discrete');
SELECT setInterp(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04]', 'step');
SELECT setInterp(tfloat '[1@2001-01-01, 1@2001-01-02]', 'step');
SELECT setInterp(tfloat '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04]', 'linear');
SELECT setInterp(tfloat 'Interp=Step;[1@2001-01-01]', 'linear');
SELECT setInterp(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04]', 'linear');
SELECT setInterp(tfloat 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04], [3@2001-01-05, 4@2001-01-06]}', 'linear');
SELECT setInterp(tfloat 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04]}', 'linear');
SELECT setInterp(ttext 'AAA@2001-01-01', 'discrete');
SELECT setInterp(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', 'discrete');

SELECT setInterp(tfloat 'Interp=Step;{[1.5@2001-01-01], [2.5@2001-01-02], [1.5@2001-01-03]}', 'step');
SELECT setInterp(tfloat '{[1.5@2001-01-01], [2.5@2001-01-02], [1.5@2001-01-03]}', 'step');
SELECT setInterp(tfloat '{[1.5@2001-01-01], [2.5@2001-01-02], [1.5@2001-01-03]}', 'linear');

/* Errors */
SELECT setInterp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', 'discrete');
SELECT setInterp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', 'discrete');
SELECT setInterp(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 'discrete');
SELECT setInterp(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 'discrete');
SELECT setInterp(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 'discrete');
SELECT setInterp(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 'discrete');
SELECT setInterp(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 'discrete');
SELECT setInterp(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 'discrete');
SELECT setInterp(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 'discrete');
SELECT setInterp(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 'discrete');
SELECT setInterp(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', 'step');
SELECT setInterp(tfloat '{[1@2001-01-01, 2@2001-01-02],[1@2001-01-03, 2@2001-01-05]}', 'step');
SELECT setInterp(tfloat '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04]', 'step');
SELECT setInterp(tfloat '[1@2001-01-01, 2@2001-01-02]', 'step');

-------------------------------------------------------------------------------

SELECT appendInstant(tbool 't@2001-01-01', tbool 't@2001-01-02');
SELECT appendInstant(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tbool 't@2001-01-04');
SELECT appendInstant(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tbool 't@2001-01-04');
SELECT appendInstant(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tbool 't@2001-01-06');
SELECT appendInstant(tint '1@2001-01-01', tint '1@2001-01-02');
SELECT appendInstant(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tint '1@2001-01-04');
SELECT appendInstant(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tint '1@2001-01-04');
SELECT appendInstant(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tint '1@2001-01-06');
SELECT appendInstant(tbigint '1@2001-01-01', tbigint '1@2001-01-02');
SELECT appendInstant(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbigint '1@2001-01-04');
SELECT appendInstant(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbigint '1@2001-01-04');
SELECT appendInstant(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tbigint '1@2001-01-06');
SELECT appendInstant(tfloat '1.5@2001-01-01', tfloat '1.5@2001-01-02');
SELECT appendInstant(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tfloat '1.5@2001-01-04');
SELECT appendInstant(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tfloat '1.5@2001-01-04');
SELECT appendInstant(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tfloat '1.5@2001-01-04');
SELECT appendInstant(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tfloat '1.5@2001-01-06');
SELECT appendInstant(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tfloat '1.5@2001-01-06');
SELECT appendInstant(ttext 'AAA@2001-01-01', ttext 'AAA@2001-01-02');
SELECT appendInstant(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', ttext 'AAA@2001-01-04');
SELECT appendInstant(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', ttext 'AAA@2001-01-04');
SELECT appendInstant(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', ttext 'AAA@2001-01-06');

-- Interpolation given
SELECT appendInstant(tbool 't@2001-01-01', tbool 't@2001-01-02', 'discrete');
SELECT appendInstant(tint '1@2001-01-01', tint '1@2001-01-02', 'discrete');
SELECT appendInstant(tbigint '1@2001-01-01', tbigint '1@2001-01-02', 'discrete');
SELECT appendInstant(tfloat '1@2001-01-01', tfloat '1@2001-01-02', 'discrete');
SELECT appendInstant(tfloat '1@2001-01-01', tfloat '1@2001-01-02', 'step');
SELECT appendInstant(ttext 'AAA@2001-01-01', ttext 'AAA@2001-01-02', 'discrete');

SELECT appendInstant(tbool 't@2001-01-01', tbool 't@2001-01-01');
SELECT appendInstant(tfloat '{1@2001-01-01, 2@2001-01-02}', tfloat '2@2001-01-02');
SELECT appendInstant(tfloat '[1@2001-01-01, 1@2001-01-02]', tfloat '1@2001-01-02');
SELECT appendInstant(tfloat '[1@2001-01-01, 1@2001-01-02)', tfloat '1@2001-01-02');
SELECT appendInstant(tfloat '[1@2001-01-01, 1@2001-01-02)', tfloat '2@2001-01-02');
SELECT appendInstant(tfloat 'Interp=Step;[1@2001-01-01, 1@2001-01-02)', tfloat '2@2001-01-02');
SELECT appendInstant(tfloat '{[1@2001-01-01, 1@2001-01-02]}', tfloat '1@2001-01-02');
SELECT appendInstant(tfloat '{[1@2001-01-01, 1@2001-01-02)}', tfloat '1@2001-01-02');
SELECT appendInstant(tfloat '{[1@2001-01-01, 1@2001-01-02)}', tfloat '2@2001-01-02');
SELECT appendInstant(tfloat 'Interp=Step;{[1@2001-01-01, 1@2001-01-02)}', tfloat '2@2001-01-02');

/* Errors */
SELECT appendInstant(tfloat '{1@2001-01-01, 2@2001-01-02}', tfloat '2@2001-01-01');
SELECT appendInstant(tfloat '[1@2001-01-01, 1@2001-01-02]', tfloat '2@2001-01-02');
SELECT appendInstant(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tint '[1@2001-01-04, 1@2001-01-05]');
SELECT appendInstant(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbigint '[1@2001-01-04, 1@2001-01-05]');
SELECT appendInstant(tfloat '{[1@2001-01-01, 1@2001-01-02]}', tfloat '2@2001-01-02');
SELECT appendInstant(tfloat '[1@2001-01-01, 2@2001-01-03]', tfloat '1@2001-01-02');
-- A sequence that excludes its start still excludes it, and an instant at an excluded end takes its place
SELECT appendInstant(tfloat '(1@2001-01-01, 2@2001-01-02]', tfloat '3@2001-01-03');
SELECT appendInstant(tint '(1@2001-01-01, 1@2001-01-02)', tint '3@2001-01-02');
SELECT appendInstant(tfloat '[1@2001-01-01, 2@2001-01-02)', tfloat '2@2001-01-02');

-------------------------------------------------------------------------------

SELECT appendSequence(tfloat '{[1@2001-01-01, 1@2001-01-02)}', tfloat '[2@2001-01-02]');
SELECT appendSequence(tfloat '{[1@2001-01-01, 2@2001-01-02]}', tfloat '[2@2001-01-02]');

/* Errors */
SELECT appendSequence(tfloat '[1@2001-01-01, 1@2001-01-03]', tfloat '[2@2001-01-02]');
SELECT appendSequence(tfloat '[1@2001-01-01, 2@2001-01-02]', tfloat '[1@2001-01-02]');

SELECT appendSequence(tfloat '{[1@2001-01-01, 1@2001-01-02)}', tfloat '2@2001-01-02');
SELECT appendSequence(tfloat '{1@2001-01-01, 2@2001-01-02}', tfloat '[2@2001-01-01]');
SELECT appendSequence(tfloat '{[1@2001-01-01, 1@2001-01-03]}', tfloat '[2@2001-01-02]');
SELECT appendSequence(tfloat '{[1@2001-01-01, 1@2001-01-02]}', tfloat '[2@2001-01-02]');

-------------------------------------------------------------------------------

SELECT merge(tbool 't@2001-01-01', tbool 't@2001-01-02');
SELECT merge(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tbool '{t@2001-01-03, f@2001-01-04, t@2001-01-05}');
SELECT merge(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tbool '{f@2001-01-04, t@2001-01-05}');
SELECT merge(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tbool '[t@2001-01-03, f@2001-01-04, t@2001-01-05]');
SELECT merge(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tbool '[f@2001-01-04, t@2001-01-05]');
SELECT merge(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tbool '{[t@2001-01-05, f@2001-01-06, t@2001-01-07],[t@2001-01-08, t@2001-01-09]}');
SELECT merge(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tbool '{[f@2001-01-06, t@2001-01-07],[t@2001-01-08, t@2001-01-09]}');

SELECT merge(tint '1@2001-01-01', tint '1@2001-01-02');
SELECT merge(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tint '{1@2001-01-03, 2@2001-01-04, 1@2001-01-05}');
SELECT merge(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tint '{2@2001-01-04, 1@2001-01-05}');
SELECT merge(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tint '[1@2001-01-03, 2@2001-01-04, 1@2001-01-05]');
SELECT merge(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tint '[2@2001-01-04, 1@2001-01-05]');
SELECT merge(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tint '{[1@2001-01-05, 2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}');
SELECT merge(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tint '{[2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}');

SELECT merge(tbigint '1@2001-01-01', tbigint '1@2001-01-02');
SELECT merge(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbigint '{1@2001-01-03, 2@2001-01-04, 1@2001-01-05}');
SELECT merge(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbigint '{2@2001-01-04, 1@2001-01-05}');
SELECT merge(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbigint '[1@2001-01-03, 2@2001-01-04, 1@2001-01-05]');
SELECT merge(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbigint '[2@2001-01-04, 1@2001-01-05]');
SELECT merge(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tbigint '{[1@2001-01-05, 2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}');
SELECT merge(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tbigint '{[2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}');

SELECT merge(tfloat '1.5@2001-01-01', tfloat '1.5@2001-01-02');
SELECT merge(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tfloat '{1.5@2001-01-03, 2.5@2001-01-04, 1.5@2001-01-05}');
SELECT merge(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tfloat '{2.5@2001-01-04, 1.5@2001-01-05}');
SELECT merge(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tfloat '[1.5@2001-01-03, 2.5@2001-01-04, 1.5@2001-01-05]');
SELECT merge(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tfloat '[2.5@2001-01-04, 1.5@2001-01-05]');
SELECT merge(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[1.5@2001-01-04, 1.5@2001-01-05]}', tfloat '{[1.5@2001-01-05, 2.5@2001-01-06, 1.5@2001-01-07],[1.5@2001-01-08, 1.5@2001-01-09]}');
SELECT merge(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[1.5@2001-01-04, 1.5@2001-01-05]}', tfloat '{[2.5@2001-01-06, 1.5@2001-01-07],[1.5@2001-01-08, 1.5@2001-01-09]}');

SELECT merge(ttext 'AAA@2001-01-01', ttext 'AAA@2001-01-02');
SELECT merge(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', ttext '{AAA@2001-01-03, BBB@2001-01-04, AAA@2001-01-05}');
SELECT merge(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', ttext '{BBB@2001-01-04, AAA@2001-01-05}');
SELECT merge(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', ttext '[AAA@2001-01-03, BBB@2001-01-04, AAA@2001-01-05]');
SELECT merge(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', ttext '[BBB@2001-01-04, AAA@2001-01-05]');
SELECT merge(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[AAA@2001-01-04, AAA@2001-01-05]}', ttext '{[AAA@2001-01-05, BBB@2001-01-06, AAA@2001-01-07],[AAA@2001-01-08, AAA@2001-01-09]}');
SELECT merge(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[AAA@2001-01-04, AAA@2001-01-05]}', ttext '{[BBB@2001-01-06, AAA@2001-01-07],[AAA@2001-01-08, AAA@2001-01-09]}');

SELECT merge(tint '1@2001-01-01', tint '{1@2001-01-03, 2@2001-01-04}');
SELECT merge(tint '{1@2001-01-03, 2@2001-01-04}', tint '1@2001-01-01');
SELECT merge(tint '1@2001-01-01', tint '1@2001-01-01');
SELECT merge(tint '1@2001-01-01', tint '1@2001-01-02');
SELECT merge(tint '1@2001-01-01', tint '2@2001-01-02');
SELECT merge(tint '2@2001-01-02', tint '1@2001-01-01');

SELECT merge(ARRAY[tint '1@2001-01-01', '[2@2001-01-02, 3@2001-01-03]']);
SELECT merge(ARRAY[tint '1@2001-01-01', '{[2@2001-01-02, 3@2001-01-03]}']);
SELECT merge(ARRAY[tint '{1@2001-01-01}', '[2@2001-01-02, 3@2001-01-03]']);
SELECT merge(ARRAY[tint '{1@2001-01-01}', '{[2@2001-01-02, 3@2001-01-03]}']);
SELECT merge(ARRAY[tint '[1@2001-01-01]', '{[2@2001-01-02, 3@2001-01-03]}']);
SELECT merge(ARRAY[tint '[1@2001-01-01]', '[1@2001-01-01, 1@2001-01-02, 2@2001-01-03]', '[2@2001-01-04]']);

SELECT merge(tint '{1@2001-01-03, 2@2001-01-04}', tint '1@2001-01-01');
SELECT merge(tint '[1@2001-01-03, 2@2001-01-04]', tint '1@2001-01-01');
SELECT merge(tint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tint '1@2001-01-01');
SELECT merge(tint '[1@2001-01-03, 2@2001-01-04]', tint '{1@2001-01-01}');
SELECT merge(tint '[1@2001-01-03, 2@2001-01-04]', tint '{1@2001-01-01, 2@2001-01-02}');
SELECT merge(tint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tint '{1@2001-01-01}');
SELECT merge(tint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tint '{1@2001-01-01, 2@2001-01-02}');
SELECT merge(tint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tint '[1@2001-01-01, 2@2001-01-02]');

/* Errors */
SELECT merge(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tint '{2@2001-01-03, 2@2001-01-04, 1@2001-01-05}');
SELECT merge(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tint '[2@2001-01-03, 2@2001-01-04, 1@2001-01-05]');
SELECT merge(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tint '{[2@2001-01-05, 2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}');
SELECT merge(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tint '{2@2001-01-02, 2@2001-01-03, 1@2001-01-04}');
SELECT merge(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tint '[2@2001-01-02, 2@2001-01-03, 1@2001-01-04]');
SELECT merge(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tint '{[2@2001-01-04, 2@2001-01-05, 1@2001-01-06],[1@2001-01-08, 1@2001-01-09]}');

SELECT merge(tbigint '1@2001-01-01', tbigint '{1@2001-01-03, 2@2001-01-04}');
SELECT merge(tbigint '{1@2001-01-03, 2@2001-01-04}', tbigint '1@2001-01-01');
SELECT merge(tbigint '1@2001-01-01', tbigint '1@2001-01-01');
SELECT merge(tbigint '1@2001-01-01', tbigint '1@2001-01-02');
SELECT merge(tbigint '1@2001-01-01', tbigint '2@2001-01-02');
SELECT merge(tbigint '2@2001-01-02', tbigint '1@2001-01-01');

SELECT merge(ARRAY[tbigint '1@2001-01-01', '[2@2001-01-02, 3@2001-01-03]']);
SELECT merge(ARRAY[tbigint '1@2001-01-01', '{[2@2001-01-02, 3@2001-01-03]}']);
SELECT merge(ARRAY[tbigint '{1@2001-01-01}', '[2@2001-01-02, 3@2001-01-03]']);
SELECT merge(ARRAY[tbigint '{1@2001-01-01}', '{[2@2001-01-02, 3@2001-01-03]}']);
SELECT merge(ARRAY[tbigint '[1@2001-01-01]', '{[2@2001-01-02, 3@2001-01-03]}']);
SELECT merge(ARRAY[tbigint '[1@2001-01-01]', '[1@2001-01-01, 1@2001-01-02, 2@2001-01-03]', '[2@2001-01-04]']);

SELECT merge(tbigint '{1@2001-01-03, 2@2001-01-04}', tbigint '1@2001-01-01');
SELECT merge(tbigint '[1@2001-01-03, 2@2001-01-04]', tbigint '1@2001-01-01');
SELECT merge(tbigint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tbigint '1@2001-01-01');
SELECT merge(tbigint '[1@2001-01-03, 2@2001-01-04]', tbigint '{1@2001-01-01}');
SELECT merge(tbigint '[1@2001-01-03, 2@2001-01-04]', tbigint '{1@2001-01-01, 2@2001-01-02}');
SELECT merge(tbigint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tbigint '{1@2001-01-01}');
SELECT merge(tbigint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tbigint '{1@2001-01-01, 2@2001-01-02}');
SELECT merge(tbigint '{[2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', tbigint '[1@2001-01-01, 2@2001-01-02]');

/* Errors */
SELECT merge(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbigint '{2@2001-01-03, 2@2001-01-04, 1@2001-01-05}');
SELECT merge(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbigint '[2@2001-01-03, 2@2001-01-04, 1@2001-01-05]');
SELECT merge(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tbigint '{[2@2001-01-05, 2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}');
SELECT merge(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbigint '{2@2001-01-02, 2@2001-01-03, 1@2001-01-04}');
SELECT merge(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbigint '[2@2001-01-02, 2@2001-01-03, 1@2001-01-04]');
SELECT merge(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', tbigint '{[2@2001-01-04, 2@2001-01-05, 1@2001-01-06],[1@2001-01-08, 1@2001-01-09]}');

-------------------------------------------------------------------------------

SELECT merge(ARRAY[tint '1@2001-01-01', '1@2001-01-02']);
SELECT merge(ARRAY[tint '{1@2001-01-01, 2@2001-01-02}', '{2@2001-01-02, 1@2001-01-03}']);
SELECT merge(ARRAY[tint '{1@2001-01-01, 2@2001-01-02}', '{3@2001-01-03, 4@2001-01-04}']);
SELECT merge(ARRAY[tint '[1@2001-01-01, 2@2001-01-02]', '[2@2001-01-02, 1@2001-01-03]']);
SELECT merge(ARRAY[tint '[1@2001-01-01, 2@2001-01-02]', '[3@2001-01-03, 4@2001-01-04]']);
SELECT merge(ARRAY[tint '[2@2001-01-01, 1@2001-01-02]', '[1@2001-01-02, 1@2001-01-03)']);
SELECT merge(ARRAY[tint '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04]}', '{[4@2001-01-04, 5@2001-01-05], [6@2001-01-06, 7@2001-01-07]}']);
SELECT merge(ARRAY[tint '{[1@2001-01-01, 2@2001-01-02]}', '{[2@2001-01-02, 1@2001-01-03]}']);
SELECT merge(ARRAY[tint '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04]}', '{[5@2001-01-05, 6@2001-01-06], [7@2001-01-07, 8@2001-01-08], [9@2001-01-09, 8@2001-01-10]}']);

SELECT merge(ARRAY[tint '1@2001-01-01', '1@2001-01-01']);
SELECT merge(ARRAY[tint '1@2001-01-01', '{1@2001-01-03, 2@2001-01-04, 1@2001-01-05}']);

/* Errors */
SELECT merge(ARRAY[]::tint[]);
SELECT merge(ARRAY[tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 'Interp=Step;[2@2001-01-02, 2@2001-01-03, 1@2001-01-04]']);
SELECT merge(ARRAY[tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '{2@2001-01-03, 2@2001-01-04, 1@2001-01-05}']);
SELECT merge(ARRAY[tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '[2@2001-01-03, 2@2001-01-04, 1@2001-01-05]']);
SELECT merge(ARRAY[tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', '{[2@2001-01-05, 2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}']);
SELECT merge(ARRAY[tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '{2@2001-01-02, 2@2001-01-03, 1@2001-01-04}']);
SELECT merge(ARRAY[tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '[2@2001-01-02, 2@2001-01-03, 1@2001-01-04]']);
SELECT merge(ARRAY[tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', '{[2@2001-01-04, 2@2001-01-05, 1@2001-01-06],[1@2001-01-08, 1@2001-01-09]}']);

SELECT merge(ARRAY[tbigint '1@2001-01-01', '1@2001-01-02']);
SELECT merge(ARRAY[tbigint '{1@2001-01-01, 2@2001-01-02}', '{2@2001-01-02, 1@2001-01-03}']);
SELECT merge(ARRAY[tbigint '{1@2001-01-01, 2@2001-01-02}', '{3@2001-01-03, 4@2001-01-04}']);
SELECT merge(ARRAY[tbigint '[1@2001-01-01, 2@2001-01-02]', '[2@2001-01-02, 1@2001-01-03]']);
SELECT merge(ARRAY[tbigint '[1@2001-01-01, 2@2001-01-02]', '[3@2001-01-03, 4@2001-01-04]']);
SELECT merge(ARRAY[tbigint '[2@2001-01-01, 1@2001-01-02]', '[1@2001-01-02, 1@2001-01-03)']);
SELECT merge(ARRAY[tbigint '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04]}', '{[4@2001-01-04, 5@2001-01-05], [6@2001-01-06, 7@2001-01-07]}']);
SELECT merge(ARRAY[tbigint '{[1@2001-01-01, 2@2001-01-02]}', '{[2@2001-01-02, 1@2001-01-03]}']);
SELECT merge(ARRAY[tbigint '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04]}', '{[5@2001-01-05, 6@2001-01-06], [7@2001-01-07, 8@2001-01-08], [9@2001-01-09, 8@2001-01-10]}']);

SELECT merge(ARRAY[tbigint '1@2001-01-01', '1@2001-01-01']);
SELECT merge(ARRAY[tbigint '1@2001-01-01', '{1@2001-01-03, 2@2001-01-04, 1@2001-01-05}']);

/* Errors */
SELECT merge(ARRAY[]::tbigint[]);
SELECT merge(ARRAY[tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 'Interp=Step;[2@2001-01-02, 2@2001-01-03, 1@2001-01-04]']);
SELECT merge(ARRAY[tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '{2@2001-01-03, 2@2001-01-04, 1@2001-01-05}']);
SELECT merge(ARRAY[tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '[2@2001-01-03, 2@2001-01-04, 1@2001-01-05]']);
SELECT merge(ARRAY[tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', '{[2@2001-01-05, 2@2001-01-06, 1@2001-01-07],[1@2001-01-08, 1@2001-01-09]}']);
SELECT merge(ARRAY[tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '{2@2001-01-02, 2@2001-01-03, 1@2001-01-04}']);
SELECT merge(ARRAY[tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '[2@2001-01-02, 2@2001-01-03, 1@2001-01-04]']);
SELECT merge(ARRAY[tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', '{[2@2001-01-04, 2@2001-01-05, 1@2001-01-06],[1@2001-01-08, 1@2001-01-09]}']);

-------------------------------------------------------------------------------

SELECT merge(tfloat '1@2001-01-01', tfloat '1@2001-01-01');

SELECT merge(tfloat '{1@2001-01-01, 2@2001-01-02}', tfloat '{1@2001-01-01, 2@2001-01-02}');
SELECT merge(tfloat '{1@2001-01-01, 3@2001-01-03}', tfloat '{2@2001-01-02, 4@2001-01-04}');
SELECT merge(tfloat '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03}', tfloat '{2@2001-01-02, 3@2001-01-03, 4@2001-01-04}');

SELECT merge(tfloat '[1@2001-01-01, 2@2001-01-02]', tfloat '[2@2001-01-02, 4@2001-01-04]');
SELECT merge(tfloat '[2@2001-01-02, 4@2001-01-04]', tfloat '[1@2001-01-01, 2@2001-01-02]');

SELECT merge(tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04]}', tfloat '{[2@2001-01-02, 3@2001-01-03], [4@2001-01-04, 5@2001-01-05]}');

-- Merging step sequences that meet at a shared timestamp keeps the
-- inclusive side's value at the seam: splitting a step sequence with
-- atTime/minusTime at an interior timestamp and merging the pieces back
-- together must return the original value
SELECT tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]' =
  merge(atTime(tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'),
    minusTime(tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT valueAtTimestamp(merge(atTime(tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'),
    minusTime(tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]')), timestamptz '2001-01-02');

-- NULL
SELECT merge(NULL::tfloat, NULL::tfloat);
SELECT merge(tfloat '1@2001-01-01', NULL);
SELECT merge(NULL, tfloat '1@2001-01-01');/* Errors */
SELECT merge(tfloat '1@2001-01-01', tfloat '2@2001-01-01');
SELECT merge(tfloat '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03}', tfloat '{3@2001-01-02, 3@2001-01-03, 4@2001-01-04}');
SELECT merge(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]', tfloat 'Interp=Step;[3@2001-01-02, 3@2001-01-03, 4@2001-01-04]');
SELECT merge(tfloat '[1@2001-01-01, 2@2001-01-02]', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02]');
SELECT merge(tfloat '(1@2001-01-01, 2@2001-01-02]', tfloat '[1@2001-01-01, 2@2001-01-02]');
SELECT merge(tfloat '[1@2001-01-01, 2@2001-01-02)', tfloat '[1@2001-01-01, 2@2001-01-02]');
SELECT merge(tfloat '[1@2001-01-01, 3@2001-01-03]', tfloat '[2@2001-01-02, 4@2001-01-04]');
SELECT merge(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02]', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02]');
SELECT merge(tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04]}', tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04]}');

-------------------------------------------------------------------------------
-- Accessor functions
-------------------------------------------------------------------------------

SELECT tempSubtype(tbool 't@2001-01-01');
SELECT tempBasetype(tbool 't@2001-01-01');
SELECT tempSubtype(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT tempSubtype(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT tempSubtype(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT tempSubtype(tint '1@2001-01-01');
SELECT tempSubtype(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tempSubtype(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tempSubtype(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT tempSubtype(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT tempSubtype(tbigint '1@2001-01-01');
SELECT tempSubtype(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT tempSubtype(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT tempSubtype(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT tempSubtype(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT tempSubtype(tfloat '1.5@2001-01-01');
SELECT tempSubtype(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT tempSubtype(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT tempSubtype(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT tempSubtype(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT tempSubtype(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT tempSubtype(ttext 'AAA@2001-01-01');
SELECT tempSubtype(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT tempSubtype(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT tempSubtype(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT interp(tbool 't@2001-01-01');
SELECT interp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT interp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT interp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT interp(tint '1@2001-01-01');
SELECT interp(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT interp(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT interp(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT interp(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT interp(tbigint '1@2001-01-01');
SELECT interp(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT interp(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT interp(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT interp(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT interp(tfloat '1.5@2001-01-01');
SELECT interp(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT interp(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT interp(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT interp(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT interp(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT interp(ttext 'AAA@2001-01-01');
SELECT interp(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT interp(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT interp(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT memSize(tbool 't@2001-01-01');
SELECT memSize(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT memSize(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT memSize(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT memSize(tint '1@2001-01-01');
SELECT memSize(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT memSize(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT memSize(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT memSize(tbigint '1@2001-01-01');
SELECT memSize(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT memSize(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT memSize(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT memSize(tfloat '1.5@2001-01-01');
SELECT memSize(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT memSize(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT memSize(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT memSize(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT memSize(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT memSize(ttext 'AAA@2001-01-01');
SELECT memSize(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT memSize(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT memSize(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

/*
SELECT tbox(tint '1@2001-01-01');
SELECT tbox(tfloat '1.5@2001-01-01');
*/

SELECT getValue(tbool 't@2001-01-01');
SELECT getValue(tint '1@2001-01-01');
SELECT getValue(tbigint '1@2001-01-01');
SELECT getValue(tfloat '1.5@2001-01-01');
SELECT getValue(ttext 'AAA@2001-01-01');
/* Errors */
SELECT getValue(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT getValue(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT getValue(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT getValue(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getValue(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getValue(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getValue(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getValue(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getValue(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getValue(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT getValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT getValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT getValue(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT getValue(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT getValue(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT getValues(tbool 't@2001-01-01');
SELECT getValues(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT getValues(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT getValues(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT getValues(tint '1@2001-01-01');
SELECT getValues(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getValues(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getValues(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getValues(tbigint '1@2001-01-01');
SELECT getValues(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getValues(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getValues(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getValues(tfloat '1.5@2001-01-01');
SELECT getValues(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT getValues(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT getValues(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT getValues(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT getValues(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT getValues(ttext 'AAA@2001-01-01');
SELECT getValues(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT getValues(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT getValues(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT valueSet(tint '1@2001-01-01');
SELECT valueSet(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT valueSet(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT valueSet(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');

SELECT valueSet(tbigint '1@2001-01-01');
SELECT valueSet(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT valueSet(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT valueSet(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');

SELECT valueSet(tfloat '1.5@2001-01-01');
SELECT valueSet(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT valueSet(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT valueSet(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT valueSet(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT valueSet(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT valueSet(tfloat '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04)');

SELECT startValue(tbool 't@2001-01-01');
SELECT startValue(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT startValue(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT startValue(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT startValue(tint '1@2001-01-01');
SELECT startValue(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startValue(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startValue(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startValue(tbigint '1@2001-01-01');
SELECT startValue(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startValue(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startValue(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startValue(tfloat '1.5@2001-01-01');
SELECT startValue(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT startValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startValue(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startValue(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startValue(ttext 'AAA@2001-01-01');
SELECT startValue(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT startValue(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT startValue(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT endValue(tbool 't@2001-01-01');
SELECT endValue(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT endValue(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT endValue(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT endValue(tint '1@2001-01-01');
SELECT endValue(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endValue(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endValue(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endValue(tbigint '1@2001-01-01');
SELECT endValue(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endValue(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endValue(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endValue(tfloat '1.5@2001-01-01');
SELECT endValue(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT endValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endValue(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endValue(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endValue(ttext 'AAA@2001-01-01');
SELECT endValue(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT endValue(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT endValue(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT minValue(tint '1@2001-01-01');
SELECT minValue(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minValue(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minValue(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minValue(tbigint '1@2001-01-01');
SELECT minValue(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minValue(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minValue(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minValue(tfloat '1.5@2001-01-01');
SELECT minValue(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT minValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minValue(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minValue(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minValue(ttext 'AAA@2001-01-01');
SELECT minValue(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT minValue(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT minValue(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT maxValue(tint '1@2001-01-01');
SELECT maxValue(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT maxValue(tbigint '1@2001-01-01');
SELECT maxValue(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT maxValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT maxValue(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT maxValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT maxValue(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT maxValue(tfloat '1.5@2001-01-01');
SELECT maxValue(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT maxValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT maxValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT maxValue(ttext 'AAA@2001-01-01');
SELECT maxValue(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT maxValue(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT maxValue(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT valueN(tbool 't@2001-01-01', 1);
SELECT valueN(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', 1);
SELECT valueN(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', 1);
SELECT valueN(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', 1);
SELECT valueN(tint '1@2001-01-01', 1);
SELECT valueN(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT valueN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT valueN(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT valueN(tbigint '1@2001-01-01', 1);
SELECT valueN(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT valueN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT valueN(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT valueN(tfloat '1.5@2001-01-01', 1);
SELECT valueN(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 1);
SELECT valueN(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT valueN(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT valueN(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT valueN(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT valueN(ttext 'AAA@2001-01-01', 1);
SELECT valueN(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', 1);
SELECT valueN(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 1);
SELECT valueN(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 1);

SELECT valueN(tfloat '{[1@2001-01-01, 2@2001-01-02),(2@2001-01-02, 3@2001-01-03]}', 3);
SELECT valueN(tfloat '{[1@2001-01-01, 2@2001-01-02),(2@2001-01-02, 3@2001-01-03]}', 4);
-- NULL
SELECT valueN(tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]', 4);
SELECT valueN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT valueN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT valueN(tfloat '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT valueN(ttext '[AA@2001-01-01, BB@2001-01-02, AA@2001-01-03]', 4);

SELECT minInstant(tint '1@2001-01-01');
SELECT minInstant(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minInstant(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minInstant(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minInstant(tbigint '1@2001-01-01');
SELECT minInstant(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minInstant(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minInstant(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minInstant(tfloat '1.5@2001-01-01');
SELECT minInstant(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT minInstant(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minInstant(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minInstant(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minInstant(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minInstant(ttext 'AAA@2001-01-01');
SELECT minInstant(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT minInstant(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT minInstant(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT maxInstant(tint '1@2001-01-01');
SELECT maxInstant(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT maxInstant(tbigint '1@2001-01-01');
SELECT maxInstant(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT maxInstant(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT maxInstant(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT maxInstant(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT maxInstant(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT maxInstant(tfloat '1.5@2001-01-01');
SELECT maxInstant(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT maxInstant(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT maxInstant(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT maxInstant(ttext 'AAA@2001-01-01');
SELECT maxInstant(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT maxInstant(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT maxInstant(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT getTimestamp(tbool 't@2001-01-01');
SELECT getTimestamp(tint '1@2001-01-01');
SELECT getTimestamp(tbigint '1@2001-01-01');
SELECT getTimestamp(tfloat '1.5@2001-01-01');
SELECT getTimestamp(ttext 'AAA@2001-01-01');
/* Errors */
SELECT getTimestamp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT getTimestamp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT getTimestamp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT getTimestamp(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getTimestamp(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getTimestamp(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getTimestamp(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getTimestamp(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getTimestamp(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getTimestamp(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT getTimestamp(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT getTimestamp(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT getTimestamp(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT getTimestamp(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT getTimestamp(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT getTime(tbool 't@2001-01-01');
SELECT getTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT getTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT getTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT getTime(tint '1@2001-01-01');
SELECT getTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getTime(tbigint '1@2001-01-01');
SELECT getTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT getTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT getTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT getTime(tfloat '1.5@2001-01-01');
SELECT getTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT getTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT getTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT getTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT getTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT getTime(ttext 'AAA@2001-01-01');
SELECT getTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT getTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT getTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
-- Sequences meeting at an instant yield a single span
SELECT getTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02), [3.5@2001-01-02, 3.5@2001-01-03]}');
SELECT getTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02), [3.5@2001-01-02, 3.5@2001-01-03), [4.5@2001-01-03, 4.5@2001-01-04]}') = tstzspanset '{[2001-01-01, 2001-01-04]}';
SELECT getTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02), [3.5@2001-01-02, 3.5@2001-01-03), [4.5@2001-01-03, 4.5@2001-01-04]}') - tstzspanset '{[2001-01-01, 2001-01-04], [2001-01-05, 2001-01-06]}';

SELECT duration(tbool 't@2001-01-01', true);
SELECT duration(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', true);
SELECT duration(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', true);
SELECT duration(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', true);
SELECT duration(tint '1@2001-01-01', true);
SELECT duration(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', true);
SELECT duration(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', true);
SELECT duration(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', true);
SELECT duration(tbigint '1@2001-01-01', true);
SELECT duration(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', true);
SELECT duration(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', true);
SELECT duration(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', true);
SELECT duration(tfloat '1.5@2001-01-01', true);
SELECT duration(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', true);
SELECT duration(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', true);
SELECT duration(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', true);
SELECT duration(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', true);
SELECT duration(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', true);
SELECT duration(ttext 'AAA@2001-01-01');
SELECT duration(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', true);
SELECT duration(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', true);
SELECT duration(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', true);

SELECT duration(tbool 't@2001-01-01');
SELECT duration(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT duration(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT duration(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT duration(tint '1@2001-01-01');
SELECT duration(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT duration(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT duration(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT duration(tbigint '1@2001-01-01');
SELECT duration(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT duration(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT duration(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT duration(tfloat '1.5@2001-01-01');
SELECT duration(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT duration(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT duration(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT duration(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT duration(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT duration(ttext 'AAA@2001-01-01');
SELECT duration(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT duration(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT duration(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT timeSpan(tbool 't@2001-01-01');
SELECT timeSpan(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT timeSpan(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT timeSpan(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT timeSpan(tint '1@2001-01-01');
SELECT timeSpan(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT timeSpan(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT timeSpan(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT timeSpan(tbigint '1@2001-01-01');
SELECT timeSpan(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT timeSpan(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT timeSpan(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT timeSpan(tfloat '1.5@2001-01-01');
SELECT timeSpan(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT timeSpan(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT timeSpan(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT timeSpan(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT timeSpan(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT timeSpan(ttext 'AAA@2001-01-01');
SELECT timeSpan(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT timeSpan(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT timeSpan(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT numSequences(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT numSequences(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT numSequences(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT numSequences(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT numSequences(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT numSequences(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT numSequences(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT numSequences(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT numSequences(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT numSequences(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT numSequences(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
SELECT numSequences(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
/* Errors */
SELECT numSequences(tbool 't@2001-01-01');
SELECT numSequences(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT numSequences(tint '1@2001-01-01');
SELECT numSequences(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT numSequences(tbigint '1@2001-01-01');
SELECT numSequences(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT numSequences(tfloat '1.5@2001-01-01');
SELECT numSequences(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT numSequences(ttext 'AAA@2001-01-01');
SELECT numSequences(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');

SELECT startSequence(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT startSequence(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT startSequence(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startSequence(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startSequence(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startSequence(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startSequence(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startSequence(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startSequence(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startSequence(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startSequence(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
SELECT startSequence(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
/* Errors */
SELECT startSequence(tbool 't@2001-01-01');
SELECT startSequence(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT startSequence(tint '1@2001-01-01');
SELECT startSequence(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startSequence(tbigint '1@2001-01-01');
SELECT startSequence(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startSequence(tfloat '1.5@2001-01-01');
SELECT startSequence(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT startSequence(ttext 'AAA@2001-01-01');
SELECT startSequence(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');

SELECT endSequence(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT endSequence(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT endSequence(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endSequence(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endSequence(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endSequence(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endSequence(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endSequence(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endSequence(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endSequence(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endSequence(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT endSequence(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
/* Errors */
SELECT endSequence(tbool 't@2001-01-01');
SELECT endSequence(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT endSequence(tint '1@2001-01-01');
SELECT endSequence(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endSequence(tbigint '1@2001-01-01');
SELECT endSequence(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endSequence(tfloat '1.5@2001-01-01');
SELECT endSequence(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT endSequence(ttext 'AAA@2001-01-01');
SELECT endSequence(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');

SELECT sequenceN(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', 1);
SELECT sequenceN(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', 1);
SELECT sequenceN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT sequenceN(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT sequenceN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT sequenceN(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT sequenceN(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT sequenceN(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT sequenceN(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT sequenceN(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT sequenceN(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 1);
SELECT sequenceN(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 1);
-- NULL
SELECT sequenceN(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', 1);
SELECT sequenceN(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', 3);
SELECT sequenceN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT sequenceN(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 3);
SELECT sequenceN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT sequenceN(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 3);
SELECT sequenceN(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT sequenceN(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 3);
SELECT sequenceN(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 1);
SELECT sequenceN(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 3);
/* Errors */
SELECT sequenceN(tbool 't@2001-01-01', 1);
SELECT sequenceN(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', 1);
SELECT sequenceN(tint '1@2001-01-01', 1);
SELECT sequenceN(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT sequenceN(tbigint '1@2001-01-01', 1);
SELECT sequenceN(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT sequenceN(tfloat '1.5@2001-01-01', 1);

SELECT sequenceN(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 1);
SELECT sequenceN(ttext 'AAA@2001-01-01', 1);
SELECT sequenceN(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', 1);

SELECT sequences(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT sequences(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT sequences(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT sequences(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT sequences(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT sequences(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT sequences(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT sequences(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT sequences(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT sequences(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT sequences(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT sequences(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
/* Errors */
SELECT sequences(tbool 't@2001-01-01');
SELECT sequences(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT sequences(tint '1@2001-01-01');
SELECT sequences(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT sequences(tbigint '1@2001-01-01');
SELECT sequences(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT sequences(tfloat '1.5@2001-01-01');
SELECT sequences(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT sequences(ttext 'AAA@2001-01-01');
SELECT sequences(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');

SELECT segments(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT segments(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT segments(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT segments(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT segments(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT segments(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT segments(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT segments(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT segments(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT segments(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT segments(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT segments(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT segments(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT segments(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT segments(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT segments(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT segments(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');
/* Errors */
SELECT segments(tbool 't@2001-01-01');
SELECT segments(tint '1@2001-01-01');
SELECT segments(tbigint '1@2001-01-01');
SELECT segments(tfloat '1.5@2001-01-01');
SELECT segments(ttext 'AAA@2001-01-01');

SELECT numInstants(tbool 't@2001-01-01');
SELECT numInstants(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT numInstants(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT numInstants(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT numInstants(tint '1@2001-01-01');
SELECT numInstants(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT numInstants(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT numInstants(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT numInstants(tbigint '1@2001-01-01');
SELECT numInstants(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT numInstants(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT numInstants(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT numInstants(tfloat '1.5@2001-01-01');
SELECT numInstants(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT numInstants(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT numInstants(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT numInstants(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT numInstants(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT numInstants(ttext 'AAA@2001-01-01');
SELECT numInstants(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT numInstants(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT numInstants(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT numInstants(tfloat '{[1@2001-01-01, 2@2001-01-02),(2@2001-01-02, 3@2001-01-03]}');

SELECT startInstant(tbool 't@2001-01-01');
SELECT startInstant(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT startInstant(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT startInstant(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT startInstant(tint '1@2001-01-01');
SELECT startInstant(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startInstant(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startInstant(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startInstant(tbigint '1@2001-01-01');
SELECT startInstant(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startInstant(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startInstant(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startInstant(tfloat '1.5@2001-01-01');
SELECT startInstant(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT startInstant(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startInstant(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startInstant(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startInstant(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startInstant(ttext 'AAA@2001-01-01');
SELECT startInstant(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT startInstant(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT startInstant(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT endInstant(tbool 't@2001-01-01');
SELECT endInstant(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT endInstant(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT endInstant(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT endInstant(tint '1@2001-01-01');
SELECT endInstant(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endInstant(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endInstant(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endInstant(tbigint '1@2001-01-01');
SELECT endInstant(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endInstant(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endInstant(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endInstant(tfloat '1.5@2001-01-01');
SELECT endInstant(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT endInstant(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endInstant(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endInstant(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endInstant(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endInstant(ttext 'AAA@2001-01-01');
SELECT endInstant(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT endInstant(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT endInstant(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT instantN(tbool 't@2001-01-01', 1);
SELECT instantN(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', 1);
SELECT instantN(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', 1);
SELECT instantN(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', 1);
SELECT instantN(tint '1@2001-01-01', 1);
SELECT instantN(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT instantN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT instantN(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT instantN(tbigint '1@2001-01-01', 1);
SELECT instantN(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT instantN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT instantN(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT instantN(tfloat '1.5@2001-01-01', 1);
SELECT instantN(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 1);
SELECT instantN(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT instantN(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT instantN(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT instantN(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT instantN(ttext 'AAA@2001-01-01', 1);
SELECT instantN(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', 1);
SELECT instantN(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 1);
SELECT instantN(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 1);

SELECT instantN(tfloat '{[1@2001-01-01, 2@2001-01-02),(2@2001-01-02, 3@2001-01-03]}', 3);
SELECT instantN(tfloat '{[1@2001-01-01, 2@2001-01-02),(2@2001-01-02, 3@2001-01-03]}', 4);
-- NULL
SELECT instantN(tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]', 4);
SELECT instantN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT instantN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT instantN(tfloat '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT instantN(ttext '[AA@2001-01-01, BB@2001-01-02, AA@2001-01-03]', 4);

SELECT instants(tbool 't@2001-01-01');
SELECT instants(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT instants(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT instants(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT instants(tint '1@2001-01-01');
SELECT instants(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT instants(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT instants(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT instants(tbigint '1@2001-01-01');
SELECT instants(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT instants(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT instants(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT instants(tfloat '1.5@2001-01-01');
SELECT instants(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT instants(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT instants(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT instants(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT instants(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT instants(ttext 'AAA@2001-01-01');
SELECT instants(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT instants(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT instants(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT numTimestamps(tbool 't@2001-01-01');
SELECT numTimestamps(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT numTimestamps(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT numTimestamps(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT numTimestamps(tint '1@2001-01-01');
SELECT numTimestamps(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT numTimestamps(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT numTimestamps(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT numTimestamps(tbigint '1@2001-01-01');
SELECT numTimestamps(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT numTimestamps(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT numTimestamps(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT numTimestamps(tfloat '1.5@2001-01-01');
SELECT numTimestamps(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT numTimestamps(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT numTimestamps(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT numTimestamps(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT numTimestamps(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT numTimestamps(ttext 'AAA@2001-01-01');
SELECT numTimestamps(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT numTimestamps(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT numTimestamps(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT numTimestamps(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03),[3.5@2001-01-03, 3.5@2001-01-05]}');

SELECT startTimestamp(tbool 't@2001-01-01');
SELECT startTimestamp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT startTimestamp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT startTimestamp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT startTimestamp(tint '1@2001-01-01');
SELECT startTimestamp(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startTimestamp(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startTimestamp(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startTimestamp(tbigint '1@2001-01-01');
SELECT startTimestamp(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT startTimestamp(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT startTimestamp(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT startTimestamp(tfloat '1.5@2001-01-01');
SELECT startTimestamp(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT startTimestamp(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startTimestamp(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT startTimestamp(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startTimestamp(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT startTimestamp(ttext 'AAA@2001-01-01');
SELECT startTimestamp(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT startTimestamp(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT startTimestamp(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT endTimestamp(tbool 't@2001-01-01');
SELECT endTimestamp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT endTimestamp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT endTimestamp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT endTimestamp(tint '1@2001-01-01');
SELECT endTimestamp(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endTimestamp(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endTimestamp(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endTimestamp(tbigint '1@2001-01-01');
SELECT endTimestamp(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT endTimestamp(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT endTimestamp(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT endTimestamp(tfloat '1.5@2001-01-01');
SELECT endTimestamp(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT endTimestamp(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endTimestamp(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT endTimestamp(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endTimestamp(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT endTimestamp(ttext 'AAA@2001-01-01');
SELECT endTimestamp(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT endTimestamp(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT endTimestamp(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT timestampN(tbool 't@2001-01-01', 1);
SELECT timestampN(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', 1);
SELECT timestampN(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', 1);
SELECT timestampN(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', 1);
SELECT timestampN(tint '1@2001-01-01', 1);
SELECT timestampN(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT timestampN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT timestampN(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT timestampN(tbigint '1@2001-01-01', 1);
SELECT timestampN(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT timestampN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT timestampN(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT timestampN(tfloat '1.5@2001-01-01', 1);
SELECT timestampN(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 1);
SELECT timestampN(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT timestampN(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1);
SELECT timestampN(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT timestampN(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1);
SELECT timestampN(ttext 'AAA@2001-01-01', 1);
SELECT timestampN(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', 1);
SELECT timestampN(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 1);
SELECT timestampN(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 1);
-- NULL
SELECT timestampN(tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]', 4);
SELECT timestampN(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT timestampN(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT timestampN(tfloat '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 4);
SELECT timestampN(ttext '[AA@2001-01-01, BB@2001-01-02, AA@2001-01-03]', 4);
SELECT timestampN(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03),[3.5@2001-01-03, 3.5@2001-01-05]}',0);
SELECT timestampN(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03),[3.5@2001-01-03, 3.5@2001-01-05]}',10);

SELECT timestamps(tbool 't@2001-01-01');
SELECT timestamps(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT timestamps(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT timestamps(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT timestamps(tint '1@2001-01-01');
SELECT timestamps(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT timestamps(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT timestamps(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT timestamps(tbigint '1@2001-01-01');
SELECT timestamps(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT timestamps(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT timestamps(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT timestamps(tfloat '1.5@2001-01-01');
SELECT timestamps(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT timestamps(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT timestamps(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT timestamps(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT timestamps(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT timestamps(ttext 'AAA@2001-01-01');
SELECT timestamps(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT timestamps(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT timestamps(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT segmentMinDuration(tfloat '[1@2001-01-01, 0@2001-01-03, -1@2001-01-04, -1@2001-01-06]', '1 day');
SELECT segmentMinDuration(tfloat '[1@2001-01-01, 0@2001-01-03, -1@2001-01-04, -1@2001-01-06]', '1 day', false);
SELECT segmentMaxDuration(tfloat '[1@2001-01-01, 0@2001-01-03, -1@2001-01-04, -1@2001-01-06]', '1 day');
SELECT segmentMaxDuration(tfloat '[1@2001-01-01, 0@2001-01-03, -1@2001-01-04, -1@2001-01-06]', '1 day', false);
SELECT segmentMinDuration(tfloat '(1@2001-01-01, 0@2001-01-03, -1@2001-01-04, -1@2001-01-06)', '1 day');
SELECT segmentMinDuration(tint '(1@2001-01-01, 2@2001-01-02]', '1 hour');
SELECT segmentMaxDuration(tfloat 'Interp=Step;(1@2001-01-01, 2@2001-01-03, 2@2001-01-04)', '36 hours');
SELECT segmentMinDuration(tfloat '{(1@2001-01-01, 2@2001-01-02, 3@2001-01-05), [4@2001-01-07, 5@2001-01-08]}', '1 day', false);

-------------------------------------------------------------------------------
-- Shift and scale functions
-------------------------------------------------------------------------------

SELECT shiftValue(tfloat '{1@2001-01-01}', 1);
SELECT scaleValue(tfloat '{1@2001-01-01}', 2);
SELECT shiftScaleValue(tfloat '{1@2001-01-01}', 1, 2);
SELECT shiftValue(tfloat '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03}', 1);
SELECT scaleValue(tfloat '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03}', 2);
SELECT scaleValue(tint '[5@2001-01-01, 5@2001-01-02]', 3);
SELECT scaleValue(tint '[1@2001-01-01, 50@2001-01-02]', 1);
SELECT scaleValue(tint '[1@2001-01-01, 2@2001-01-02, 50@2001-01-03]', 10);
SELECT scaleValue(tint '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 50@2001-01-04]}', 10);
SELECT shiftScaleValue(tfloat '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03}', 1, 2);
SELECT shiftValue(tint '2147483645@2001-01-01', 1);
SELECT shiftValue(tint '[1@2001-01-01, 2147483645@2001-01-02]', 1);
/* Errors */
-- A shift reaching the maximum of the base type has no representation
SELECT shiftValue(tint '2147483646@2001-01-01', 1);
SELECT shiftValue(tint '[1@2001-01-01, 2147483646@2001-01-02]', 1);
SELECT shiftValue(tint '{[1@2001-01-01], [2147483646@2001-01-02]}', 1);
SELECT shiftValue(tbigint '9223372036854775806@2001-01-01', 1);

SELECT shiftTime(tbool 't@2001-01-01', '5 min');
SELECT shiftTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', '5 min');
SELECT shiftTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', '5 min');
SELECT shiftTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', '5 min');
SELECT shiftTime(tint '1@2001-01-01', '5 min');
SELECT shiftTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '5 min');
SELECT shiftTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '5 min');
SELECT shiftTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '5 min');
SELECT shiftTime(tbigint '1@2001-01-01', '5 min');
SELECT shiftTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '5 min');
SELECT shiftTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '5 min');
SELECT shiftTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '5 min');
SELECT shiftTime(tfloat '1.5@2001-01-01', '5 min');
SELECT shiftTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', '5 min');
SELECT shiftTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '5 min');
SELECT shiftTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '5 min');
SELECT shiftTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '5 min');
SELECT shiftTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '5 min');
SELECT shiftTime(ttext 'AAA@2001-01-01', '5 min');
SELECT shiftTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', '5 min');
SELECT shiftTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', '5 min');
SELECT shiftTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', '5 min');

SELECT scaleTime(tbool 't@2001-01-01', '1 day');
SELECT scaleTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', '1 day');
SELECT scaleTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', '1 day');
SELECT scaleTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', '1 day');
SELECT scaleTime(tint '1@2001-01-01', '1 day');
SELECT scaleTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '1 day');
SELECT scaleTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '1 day');
SELECT scaleTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '1 day');
SELECT scaleTime(tbigint '1@2001-01-01', '1 day');
SELECT scaleTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '1 day');
SELECT scaleTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '1 day');
SELECT scaleTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '1 day');
SELECT scaleTime(tfloat '1.5@2001-01-01', '1 day');
SELECT scaleTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', '1 day');
SELECT scaleTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 day');
SELECT scaleTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 day');
SELECT scaleTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day');
SELECT scaleTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day');
SELECT scaleTime(ttext 'AAA@2001-01-01', '1 day');
SELECT scaleTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', '1 day');
SELECT scaleTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', '1 day');
SELECT scaleTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', '1 day');
-- The timestamps are rounded to the nearest microsecond
SELECT scaleTime(tint '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03, 4@2001-01-04}', '10 microseconds');
-- Two sequences that meet are joined
SELECT scaleTime(tfloat '{[1@2001-01-01, 2@2001-01-02), [2@2001-01-02 00:00:00.000001, 3@2001-01-03]}', '1 second');
/* Errors */
SELECT scaleTime(tint '{1@2001-01-01, 2@2001-01-01 00:00:00.000001, 3@2001-01-03}', '1 second');

SELECT shiftScaleTime(tbool 't@2001-01-01', '1 day', '1 day');
SELECT shiftScaleTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', '1 day', '1 day');
SELECT shiftScaleTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', '1 day', '1 day');
SELECT shiftScaleTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', '1 day', '1 day');
SELECT shiftScaleTime(tint '1@2001-01-01', '1 day', '1 day');
SELECT shiftScaleTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '1 day', '1 day');
SELECT shiftScaleTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '1 day', '1 day');
SELECT shiftScaleTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '1 day', '1 day');
SELECT shiftScaleTime(tbigint '1@2001-01-01', '1 day', '1 day');
SELECT shiftScaleTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '1 day', '1 day');
SELECT shiftScaleTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '1 day', '1 day');
SELECT shiftScaleTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '1 day', '1 day');
SELECT shiftScaleTime(tfloat '1.5@2001-01-01', '1 day', '1 day');
SELECT shiftScaleTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', '1 day', '1 day');
SELECT shiftScaleTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 day', '1 day');
SELECT shiftScaleTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 day', '1 day');
SELECT shiftScaleTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day', '1 day');
SELECT shiftScaleTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day', '1 day');
SELECT shiftScaleTime(ttext 'AAA@2001-01-01', '1 day', '1 day');
SELECT shiftScaleTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', '1 day', '1 day');
SELECT shiftScaleTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', '1 day', '1 day');
SELECT shiftScaleTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', '1 day', '1 day');
/* Every timestamp moves by as much time as the first one */
SELECT shiftTime(tint '[1@2001-01-01, 2@2001-01-30 23:00, 3@2001-01-31]', '1 month');
SELECT shiftTime(tint '{[1@2001-07-01, 2@2001-07-02], [1@2001-10-30, 2@2001-10-31]}', '2 months');
SELECT timeSpan(shiftTime(tint '{[1@2001-07-01, 2@2001-07-02], [1@2001-10-30, 2@2001-10-31]}', '2 months'));

/* Errors */
SELECT scaleTime(tfloat '1@2001-01-01', '0');
SELECT scaleTime(tfloat '1@2001-01-01', '-1 day');

-------------------------------------------------------------------------------
-- Occurrences
-------------------------------------------------------------------------------

-- The dates of a date span on given days of the week, Monday to Friday and the
-- weekend across a year
SELECT weekdays(datespan '[2026-12-24, 2027-01-06)', 31);
SELECT weekdays(datespan '[2026-12-24, 2027-01-06)', 96);
-- No date falls on the days
SELECT weekdays(datespan '[2026-07-13, 2026-07-15)', 4) IS NULL;
-- The service dates of a weekly rule on Sundays with a date added and a date
-- removed, and their origins, the first on the day of the spring change
SELECT origins(weekdays(datespan '[2026-03-23, 2026-04-06)', 64) +
  dateset '{2026-04-01}' - dateset '{2026-04-05}', 'Europe/Zurich');

-- The origins of the days around the daylight-saving changes of Europe/Zurich
SELECT origins(dateset '{2026-03-28, 2026-03-29, 2026-03-30}', 'Europe/Zurich');
SELECT origins(dateset '{2026-10-24, 2026-10-25, 2026-10-26}', 'Europe/Zurich');

-- The instants at which the clock of Europe/Zurich reads 02:30 around its
-- daylight-saving changes, a time skipped and a time read twice, a time past
-- 24:00, and an interval of months reading two days as one instant
SELECT origins(dateset '{2026-03-28, 2026-03-29, 2026-03-30}', 'Europe/Zurich', '02:30');
SELECT origins(dateset '{2026-10-24, 2026-10-25, 2026-10-26}', 'Europe/Zurich', '02:30');
SELECT origins(dateset '{2026-07-15}', 'Europe/Zurich', '25:10');
SELECT origins(dateset '{2026-01-30, 2026-01-31}', 'UTC', '1 month');

SELECT occurrence(tint '[1@2026-01-14 23:30:00+00, 2@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00', '2026-03-28 22:00:00+00');
SELECT occurrence(ttext '{AAA@2026-01-14 23:30:00+00, BBB@2026-01-15 00:30:00+00}',
  '2026-01-14 23:00:00+00', '2026-01-15 23:00:00+00');

-- A period ending at the first instant of the second occurrence, closed and open
SELECT occurrenceOrigins(tint '[1@2026-01-14 23:30:00+00, 2@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00',
  tstzset '{2026-01-14 23:00:00+00, 2026-01-15 23:00:00+00, 2026-01-16 23:00:00+00}',
  tstzspan '[2026-01-15 23:00:00+00, 2026-01-15 23:30:00+00]');
SELECT occurrenceOrigins(tint '[1@2026-01-14 23:30:00+00, 2@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00',
  tstzset '{2026-01-14 23:00:00+00, 2026-01-15 23:00:00+00, 2026-01-16 23:00:00+00}',
  tstzspan '[2026-01-15 23:00:00+00, 2026-01-15 23:30:00+00)');

SELECT * FROM occurrences(
  tint '[1@2026-01-14 23:30:00+00, 2@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00',
  tstzset '{2026-01-14 23:00:00+00, 2026-01-15 23:00:00+00, 2026-01-16 23:00:00+00}',
  tstzspan '[2026-01-15 00:00:00+00, 2026-01-16 00:00:00+00]');

-- A trip built for the service day 2026-03-27 occurs on the service day of the
-- spring change at the same distance from the origin of the day
SELECT * FROM occurrences(
  tfloat '[1@2026-03-26 23:30:00+00, 2@2026-03-27 00:30:00+00]',
  startValue(origins(dateset '{2026-03-27}', 'Europe/Zurich')),
  origins(dateset '{2026-03-27, 2026-03-29}', 'Europe/Zurich'),
  tstzspan '[2026-03-01 00:00:00+00, 2026-04-01 00:00:00+00]');

-- No occurrence meets the period
SELECT COUNT(*) FROM occurrences(
  tint '[1@2026-01-14 23:30:00+00, 2@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00', tstzset '{2026-01-14 23:00:00+00}',
  tstzspan '[2025-01-01 00:00:00+00, 2025-01-02 00:00:00+00]');

-- The number of rows the planner estimates for occurrences and the number of
-- rows it returns
CREATE FUNCTION pg_temp.occ_rows(sql text, estimated bool)
RETURNS float AS $$
DECLARE j json; n bigint;
BEGIN
  IF estimated THEN
    EXECUTE 'EXPLAIN (FORMAT JSON) ' || sql INTO j;
    RETURN (j->0->'Plan'->>'Plan Rows')::float;
  END IF;
  EXECUTE 'SELECT count(*) FROM (' || sql || ') z' INTO n;
  RETURN n;
END $$ LANGUAGE plpgsql;

-- With constant arguments the estimate is the number of occurrences, at least
-- one row as the planner counts them
SELECT p, pg_temp.occ_rows(q, true) = greatest(1, pg_temp.occ_rows(q, false))
  AS exact
FROM (VALUES ('[2026-01-15 00:00:00+00, 2026-01-16 00:00:00+00]'),
  ('[2026-01-14 00:00:00+00, 2026-01-18 00:00:00+00]'),
  ('[2025-01-01 00:00:00+00, 2025-01-02 00:00:00+00]')) v(p),
LATERAL (SELECT format('SELECT * FROM occurrences('
  'tint ''[1@2026-01-14 23:30:00+00, 2@2026-01-15 00:30:00+00]'', '
  '''2026-01-14 23:00:00+00'', tstzset ''{2026-01-14 23:00:00+00, '
  '2026-01-15 23:00:00+00, 2026-01-16 23:00:00+00}'', tstzspan %L)', p) q) s;
-- A reference origin that is not finite is refused when the function runs, so
-- a branch that never runs it plans and answers
SELECT CASE WHEN false THEN (SELECT COUNT(*) FROM occurrences(
  tint '[1@2026-01-14 23:30:00+00, 2@2026-01-15 00:30:00+00]', '-infinity',
  tstzset '{2026-01-14 23:00:00+00}',
  tstzspan '[2026-01-01 00:00:00+00, 2026-02-01 00:00:00+00]')) ELSE 0 END;

-- With the origins read from a column, the estimate follows the statistics of
-- the column: 200 templates of an hour, each with the origins of 30 to 365
-- consecutive days
CREATE TEMP TABLE tbl_occ_origins AS
SELECT k, tfloat '[1@2026-01-01 08:00:00+00, 2@2026-01-01 09:00:00+00]' AS temp,
  timestamptz '2026-01-01 00:00:00+00' AS ref,
  (SELECT set(array_agg(t ORDER BY t)) FROM generate_series(
    timestamptz '2026-01-01 00:00:00+00' + (k % 7) * interval '24 hours',
    timestamptz '2026-01-01 00:00:00+00' + (k % 7 + 29 + (k * 37) % 336) *
      interval '24 hours', interval '24 hours') t) AS origins
FROM generate_series(1, 200) k;
ANALYZE tbl_occ_origins;
SELECT p, pg_temp.occ_rows(q, true) BETWEEN 0.5 * pg_temp.occ_rows(q, false)
    AND 2 * pg_temp.occ_rows(q, false) AS within_a_factor_of_two
FROM (VALUES ('[2026-01-10 00:00:00+00, 2026-01-17 00:00:00+00]'),
  ('[2026-01-01 00:00:00+00, 2026-02-01 00:00:00+00]')) v(p),
LATERAL (SELECT format('SELECT o.* FROM tbl_occ_origins t, LATERAL '
  'occurrences(t.temp, t.ref, t.origins, tstzspan %L) o', p) q) s;
DROP TABLE tbl_occ_origins;

/* Errors */
SELECT weekdays(datespan '[2026-01-01, 2026-02-01)', 128);
SELECT origins(dateset '{2026-07-15}', 'Not/AZone');
SELECT occurrence(tint '1@2026-01-14 23:30:00+00', '-infinity', '2026-01-15 23:00:00+00');

-------------------------------------------------------------------------------
-- tsample and tprecision
-------------------------------------------------------------------------------

SELECT tsample(tbool '[True@2001-01-01, False@2001-01-02]', interval '12 hours',
timestamptz '2001-01-01');

SELECT tsample(tfloat '{1@2001-01-01 00:00:00, 2@2001-01-01 12:00:00,
3@2001-01-02 12:00:00, 4@2001-01-03 00:00:00, 5@2001-01-04 00:00:00,
6@2001-01-04 12:00:00}', '1 day', '2001-01-01');

SELECT round(tsample(tfloat 'Interp=step;[1@2001-01-01 00:00:00, 2@2001-01-01 12:00:00,
3@2001-01-02 12:00:00, 4@2001-01-03 00:00:00, 5@2001-01-04 00:00:00,
6@2001-01-04 12:00:00]', '1 day', '2001-01-01'), 4);

SELECT round(tsample(tfloat '[1@2001-01-01 00:00:00, 2@2001-01-01 12:00:00,
3@2001-01-02 12:00:00, 4@2001-01-03 00:00:00, 5@2001-01-04 00:00:00,
6@2001-01-04 12:00:00]', '1 day', '2001-01-01'), 4);

-------------------------------------------------------------------------------

SELECT tprecision(tfloat '{1@2001-01-01 00:00:00, 2@2001-01-01 12:00:00,
3@2001-01-02 12:00:00, 4@2001-01-03 00:00:00, 5@2001-01-04 00:00:00,
6@2001-01-04 12:00:00}', '1 day', '2001-01-01');

SELECT round(tprecision(tfloat 'Interp=step;[1@2001-01-01 00:00:00, 2@2001-01-01 12:00:00,
3@2001-01-02 12:00:00, 4@2001-01-03 00:00:00, 5@2001-01-04 00:00:00,
6@2001-01-04 12:00:00]', '1 day', '2001-01-01'), 4);

-- A bin starting where an exclusive upper bound ends holds no instant of the
-- sequence, so the result covers the period of its argument and no more. The
-- closed twin states the bin the exclusive one leaves out.
SELECT tprecision(tfloat '[1@2001-01-01, 5@2001-01-05, 1@2001-01-09)', '1 day', '2001-01-01');
SELECT tprecision(tfloat '[1@2001-01-01, 5@2001-01-05, 1@2001-01-09]', '1 day', '2001-01-01');
-- A bin can start before the sequence does, which is every bin holding a
-- discrete sequence whose instants sit inside it
SELECT tprecision(tint '{54@2001-02-27 16:21:00, 52@2001-02-27 16:29:00}', '15 minutes', '2001-01-01');
-- A big integer answers the bin average as its integer twin does, the two named
-- side by side because the average is a float neither integer type carries
SELECT tprecision(tint '[-4@2001-01-01, -4@2001-01-03]', interval '1 day');
SELECT tprecision(tbigint '[-4@2001-01-01, -4@2001-01-03]', interval '1 day');
SELECT tprecision(tbigint '{54@2001-02-27 16:21:00, 52@2001-02-27 16:29:00}', '15 minutes', '2001-01-01');
-- The result is a temporal float for every subtype, so the functions of a
-- temporal float read its averages, an instant included
SELECT pg_typeof(tprecision(tint '5@2001-01-01 10:00', '1 day')),
  maxValue(tprecision(tint '5@2001-01-01 10:00', '1 day'));
SELECT maxValue(tprecision(tint '{1@2001-01-01 00:00, 2@2001-01-01 00:05}', '10 minutes'));
SELECT maxValue(tprecision(tint '[1@2001-01-01 00:00, 3@2001-01-01 00:05, 3@2001-01-01 00:10]', '10 minutes'));
SELECT maxValue(tprecision(tbigint '[1@2001-01-01 00:00, 2@2001-01-01 00:05, 2@2001-01-01 00:10]', '10 minutes'));

-- Which bin ends on the bound follows from the bin width, so the containment
-- holds over a sweep of widths rather than at one of them
SELECT d, getTime(tprecision(tfloat '[1@2001-01-01, 5@2001-01-05, 1@2001-01-09)', d, '2001-01-01'))
  <@ getTime(tfloat '[1@2001-01-01, 5@2001-01-05, 1@2001-01-09)') AS covered
FROM (VALUES (interval '1 day'), (interval '2 days'), (interval '4 days'),
  (interval '8 days'), (interval '12 hours')) AS t(d) ORDER BY d;

SELECT round(tprecision(tfloat'[1@2001-01-01 00:00:00, 2@2001-01-01 12:00:00,
3@2001-01-02 12:00:00, 4@2001-01-03 00:00:00, 5@2001-01-04 00:00:00,
6@2001-01-04 12:00:00]', '1 day', '2001-01-01'), 4);

SELECT round(tprecision(tfloat '[1@2001-01-01 07:40:30, 2@2001-01-01 07:40:40,
1@2001-01-01 07:40:50, 2@2001-01-01 07:42:40, 1@2001-01-01 07:42:49,
2@2001-01-01 07:43:00]', '1 minute'), 4);

-------------------------------------------------------------------------------
-- segmentMinDuration and segmentMaxDuration functions
-------------------------------------------------------------------------------

SELECT segmentMinDuration(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 day');
SELECT segmentMinDuration(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day');
SELECT segmentMinDuration(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 day');
SELECT segmentMinDuration(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day');
/* NULL */
SELECT segmentMinDuration(tfloat '[1.5@2001-01-01]', '1 day');
SELECT segmentMinDuration(tfloat '{[1.5@2001-01-01],[3.5@2001-01-04]}', '1 day');
/* Errors */
SELECT segmentMinDuration(tfloat '1.5@2001-01-01', '1 day');
SELECT segmentMinDuration(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', '1 day');

SELECT segmentMaxDuration(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 day');
SELECT segmentMaxDuration(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day');
\set VERBOSITY terse
SELECT segmentMaxDuration(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 2);
\set VERBOSITY default
SELECT segmentMaxDuration(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 day');
/* NULL */
SELECT segmentMaxDuration(tfloat '[1.5@2001-01-01]', '1 day');
SELECT segmentMaxDuration(tfloat '{[1.5@2001-01-01],[3.5@2001-01-04]}', '1 day');
/* Errors */
SELECT segmentMaxDuration(tfloat '1.5@2001-01-01', '1 day');
SELECT segmentMaxDuration(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', '1 day');

-------------------------------------------------------------------------------
-- stops function
-------------------------------------------------------------------------------

-- A stop that begins at the first instant takes the lower bound of the
-- sequence, and one that ends at the last instant its upper bound
SELECT stops(tfloat '(1@2001-01-01, 1.8@2001-01-02, 2@2001-01-03, 10@2001-01-04]', 1.5, '2 days');
SELECT stops(tfloat '[10@2001-01-01, 1@2001-01-02, 1.8@2001-01-03, 2@2001-01-04)', 1.5, '2 days');
-- The form leaving out the distance is the full form with a distance of 0
SELECT stops(tfloat '[1@2001-01-01, 1@2001-01-03, 2@2001-01-04, 2@2001-01-06]', interval '1 day') =
  stops(tfloat '[1@2001-01-01, 1@2001-01-03, 2@2001-01-04, 2@2001-01-06]', 0.0, interval '1 day') AS same;
-- A stay beginning after the value leaves the range of an earlier instant is
-- found from its first instant
SELECT stops(tfloat '[10@2001-01-01, 1@2001-01-02, 1.5@2001-01-05, 1.8@2001-01-09]', 1.5, '5 days');

-------------------------------------------------------------------------------
-- Restriction functions
-------------------------------------------------------------------------------

SELECT atValue(tbool 't@2001-01-01', true);
SELECT atValue(tbool '{t@2001-01-01}', true);
SELECT atValue(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', true);
SELECT atValue(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', true);
SELECT atValue(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', true);
SELECT atValue(tint '1@2001-01-01', 1);
SELECT atValue(tint '{1@2001-01-01}', 1);
SELECT atValue(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT atValue(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT atValue(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT atValue(tbigint '1@2001-01-01', 1);
SELECT atValue(tbigint '{1@2001-01-01}', 1);
SELECT atValue(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT atValue(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT atValue(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT atValue(tfloat '1.5@2001-01-01', 1.5);
SELECT atValue(tfloat '{1.5@2001-01-01}', 1.5);
SELECT atValue(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 1.5);
SELECT atValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 2);
SELECT atValue(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 2);
SELECT atValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 2);
SELECT atValue(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 2);
SELECT atValue(ttext 'AAA@2001-01-01', 'AAA');
SELECT atValue(ttext '{AAA@2001-01-01}', 'AAA');
SELECT atValue(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', 'AAA');
SELECT atValue(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 'AAA');
SELECT atValue(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 'AAA');

/* Roundoff errors */
SELECT atValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1 - 1e-16);
SELECT atValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1 - 1e-17);
SELECT atValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1 + 1e-16);
SELECT atValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 2 - 1e-16);
SELECT atValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 2 + 1e-16);

SELECT minusValue(tbool 't@2001-01-01', true);
SELECT minusValue(tbool '{t@2001-01-01}', true);
SELECT minusValue(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', true);
SELECT minusValue(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', true);
SELECT minusValue(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', true);
SELECT minusValue(tint '1@2001-01-01', 1);
SELECT minusValue(tint '{1@2001-01-01}', 1);
SELECT minusValue(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT minusValue(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT minusValue(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT minusValue(tbigint '1@2001-01-01', 1);
SELECT minusValue(tbigint '{1@2001-01-01}', 1);
SELECT minusValue(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT minusValue(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT minusValue(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT minusValue(tfloat '1.5@2001-01-01', 1.5);
SELECT minusValue(tfloat '{1.5@2001-01-01}', 1.5);
SELECT minusValue(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 1.5);
SELECT minusValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 1.5);
SELECT minusValue(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 2);
SELECT minusValue(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 2);
SELECT minusValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 1.5);
SELECT minusValue(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 2);
SELECT minusValue(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 2);
SELECT minusValue(ttext 'AAA@2001-01-01', 'AAA');
SELECT minusValue(ttext '{AAA@2001-01-01}', 'AAA');
SELECT minusValue(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', 'AAA');
SELECT minusValue(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', 'AAA');
SELECT minusValue(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', 'AAA');

SELECT minusValue(tbool '{[t@2001-01-01, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', true);
SELECT minusValue(tint '{[1@2001-01-01, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', 1);
SELECT minusValue(tbigint '{[1@2001-01-01, 1@2001-01-03],[1@2001-01-04, 1@2001-01-05]}', 1);
SELECT minusValue(tfloat '[1@2001-01-01, 1@2001-01-02, 3@2001-01-03]', 2);
SELECT minusValue(tfloat '{[1.5@2001-01-01, 1.5@2001-01-03],[1.5@2001-01-04, 1.5@2001-01-05]}', 1.5);
SELECT minusValue(ttext '{[AA@2001-01-01, AA@2001-01-03],[AA@2001-01-04, AA@2001-01-05]}', text 'AA');

/* Roundoff errors */
SELECT minusValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1 - 1e-16);
SELECT minusValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1 - 1e-17);
SELECT minusValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1 + 1e-12);
SELECT minusValue(tfloat '(1@2001-01-01, 2@2001-01-02]', 1 + 1e-12);
SELECT round(minusValue(tfloat '[1@2001-01-01, 2@2001-01-02)', 2 - 1e-15), 12);
SELECT minusValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 2 + 1e-16);
WITH values(v) AS (SELECT unnest(ARRAY[1 - 1e-17, 1 + 1e-12, 2 - 1e-15, 2 + 1e-16])),
  temp(t) AS (SELECT tfloat '[1@2001-01-01, 2@2001-01-02]')
SELECT DISTINCT t = merge(atValue(t,v), minusValue(t,v)) FROM temp, values;

SELECT atValues(tint '1@2001-01-01', intset '{1}');
SELECT atValues(tint '{1@2001-01-01}', intset '{1}');
SELECT atValues(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intset '{1}');
SELECT atValues(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intset '{1}');
SELECT atValues(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intset '{1}');
SELECT atValues(tbigint '1@2001-01-01', bigintset '{1}');
SELECT atValues(tbigint '{1@2001-01-01}', bigintset '{1}');
SELECT atValues(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintset '{1}');
SELECT atValues(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintset '{1}');
SELECT atValues(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintset '{1}');
SELECT atValues(tfloat '1.5@2001-01-01', floatset '{1.5,2}');
SELECT atValues(tfloat '{1.5@2001-01-01}', floatset '{1.5,2}');
SELECT atValues(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatset '{1.5,2}');
SELECT atValues(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatset '{1.5,2}');
SELECT atValues(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatset '{1.5,2}');
SELECT atValues(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatset '{1.5,2}');
SELECT atValues(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatset '{1.5,2}');
SELECT atValues(ttext 'AAA@2001-01-01', textset '{"AAA"}');
SELECT atValues(ttext '{AAA@2001-01-01}', textset '{"AAA"}');
SELECT atValues(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', textset '{"AAA"}');
SELECT atValues(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', textset '{"AAA"}');
SELECT atValues(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', textset '{"AAA"}');

SELECT minusValues(tint '1@2001-01-01', intset '{1}');
SELECT minusValues(tint '{1@2001-01-01}', intset '{1}');
SELECT minusValues(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intset '{1}');
SELECT minusValues(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intset '{1}');
SELECT minusValues(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intset '{1}');
SELECT minusValues(tbigint '1@2001-01-01', bigintset '{1}');
SELECT minusValues(tbigint '{1@2001-01-01}', bigintset '{1}');
SELECT minusValues(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintset '{1}');
SELECT minusValues(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintset '{1}');
SELECT minusValues(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintset '{1}');
SELECT minusValues(tfloat '1.5@2001-01-01', floatset '{1.5}');
SELECT minusValues(tfloat '{1.5@2001-01-01}', floatset '{1.5}');
SELECT minusValues(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatset '{1.5,2}');
SELECT minusValues(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatset '{1.5,2}');
SELECT minusValues(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatset '{1.5,2}');
SELECT minusValues(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatset '{1.5,2}');
SELECT minusValues(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatset '{1.5,2}');
SELECT minusValues(ttext 'AAA@2001-01-01', textset '{"AAA"}');
SELECT minusValues(ttext '{AAA@2001-01-01}', textset '{"AAA"}');
SELECT minusValues(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', textset '{"AAA"}');
SELECT minusValues(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', textset '{"AAA"}');
SELECT minusValues(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', textset '{"AAA"}');

SELECT minusValues(tint '{[1@2001-01-01, 1@2001-01-03],[2@2001-01-04, 2@2001-01-05]}', intset '{1, 2}');
SELECT minusValues(tbigint '{[1@2001-01-01, 1@2001-01-03],[2@2001-01-04, 2@2001-01-05]}', bigintset '{1, 2}');
SELECT minusValues(tfloat '{[1.5@2001-01-01, 1.5@2001-01-03],[2.5@2001-01-04, 2.5@2001-01-05]}', floatset '{1.5, 2.5}');
SELECT minusValues(ttext '{[AA@2001-01-01, AA@2001-01-03],[BB@2001-01-04, BB@2001-01-05]}', textset '{"AA", "BB"}');

SELECT atSpan(tint '1@2001-01-01', intspan '[1,3]');
SELECT atSpan(tint '{1@2001-01-01}', intspan '[1,3]');
SELECT atSpan(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intspan '[1,3]');
SELECT atSpan(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intspan '[1,3]');
SELECT atSpan(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intspan '[1,3]');
SELECT atSpan(tbigint '1@2001-01-01', bigintspan '[1,3]');
SELECT atSpan(tbigint '{1@2001-01-01}', bigintspan '[1,3]');
SELECT atSpan(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintspan '[1,3]');
SELECT atSpan(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintspan '[1,3]');
SELECT atSpan(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintspan '[1,3]');
SELECT atSpan(tfloat '1.5@2001-01-01', floatspan '[1,3]');
SELECT atSpan(tfloat '{1.5@2001-01-01}', floatspan '[1,3]');
SELECT atSpan(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatspan '[1,3]');
SELECT atSpan(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatspan '[2,3]');
SELECT atSpan(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[1,3]');
SELECT atSpan(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[2,3]');
SELECT atSpan(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[1,3]');
SELECT atSpan(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[2,3]');
SELECT atSpan(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[1,3]');
SELECT atSpan(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[2,3]');
SELECT atSpan(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[1,3]');
SELECT atSpan(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[2,3]');

SELECT atSpan(tfloat '[1@2001-01-01, 2@2001-01-02]', floatspan '[2, 3]');

SELECT minusSpan(tint '1@2001-01-01', intspan '[1,3]');
SELECT minusSpan(tint '{1@2001-01-01}', intspan '[1,3]');
SELECT minusSpan(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intspan '[1,3]');
SELECT minusSpan(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intspan '[1,3]');
SELECT minusSpan(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intspan '[1,3]');
SELECT minusSpan(tbigint '1@2001-01-01', bigintspan '[1,3]');
SELECT minusSpan(tbigint '{1@2001-01-01}', bigintspan '[1,3]');
SELECT minusSpan(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintspan '[1,3]');
SELECT minusSpan(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintspan '[1,3]');
SELECT minusSpan(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintspan '[1,3]');
SELECT minusSpan(tfloat '1.5@2001-01-01', floatspan '[1,3]');
SELECT minusSpan(tfloat '{1.5@2001-01-01}', floatspan '[1,3]');
SELECT minusSpan(tfloat '[1@2001-01-01,2@2001-01-02]', floatspan '[2,3]');
SELECT minusSpan(tfloat '[1@2001-01-01,2@2001-01-02]', floatspan '[0,1]');
SELECT minusSpan(tfloat '[1@2001-01-01,2@2001-01-02]', floatspan '(1,2)');
SELECT minusSpan(tfloat '[1@2001-01-01,3@2001-01-02]', floatspan '(2,3)');
SELECT minusSpan(tfloat '[1@2001-01-01,3@2001-01-02]', floatspan '(1,2)');
SELECT minusSpan(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatspan '[1,3]');
SELECT minusSpan(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[1,3]');
SELECT minusSpan(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[2,3]');
SELECT minusSpan(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[1,3]');
SELECT minusSpan(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspan '[2,3]');
SELECT minusSpan(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[1,3]');
SELECT minusSpan(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[2,3]');
SELECT minusSpan(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[1,3]');
SELECT minusSpan(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspan '[2,3]');

SELECT atSpanset(tint '1@2001-01-01', intspanset '{[1,3]}');
SELECT atSpanset(tint '{1@2001-01-01}', intspanset '{[1,3]}');
SELECT atSpanset(tint '{1@2001-01-01}', intspanset '{[2,3]}');
SELECT atSpanset(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intspanset '{[1,3]}');
SELECT atSpanset(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intspanset '{[1,3]}');
SELECT atSpanset(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intspanset '{[1,3]}');
SELECT atSpanset(tbigint '1@2001-01-01', bigintspanset '{[1,3]}');
SELECT atSpanset(tbigint '{1@2001-01-01}', bigintspanset '{[1,3]}');
SELECT atSpanset(tbigint '{1@2001-01-01}', bigintspanset '{[2,3]}');
SELECT atSpanset(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintspanset '{[1,3]}');
SELECT atSpanset(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintspanset '{[1,3]}');
SELECT atSpanset(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintspanset '{[1,3]}');
SELECT atSpanset(tfloat '1.5@2001-01-01', floatspanset '{[1,3]}');
SELECT atSpanset(tfloat '{1.5@2001-01-01}', floatspanset '{[1,3]}');
SELECT atSpanset(tfloat '{1.5@2001-01-01}', floatspanset '{[2,3]}');
SELECT atSpanset(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatspanset '{[1,3]}');
SELECT atSpanset(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspanset '{[1,3]}');
SELECT atSpanset(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspanset '{[1,3]}');

SELECT atSpanset(tfloat '1@2001-01-01', floatspanset '{[2,3], [4,5]}');
SELECT atSpanset(tfloat '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', floatspanset '{[1,1],[2,3]}');
SELECT atSpanset(tfloat '[1@2001-01-01]', floatspanset '{(1, 3]}');
SELECT atSpanset(tfloat '{[1@2001-01-01, 2@2001-01-02), (2@2001-01-02, 3@2001-01-03)}', floatspanset '{[1,4],[5,6]}');
SELECT atSpanset(tfloat '[1@2001-01-01,10@2001-01-02]', floatspanset '{[1,3],[4,5]}');
SELECT atSpanset(tfloat '{[1@2001-01-01, 2@2001-01-02], [5@2001-01-03, 6@2001-01-04]}', floatspanset '{(2,3),(4,5)}');
SELECT atSpanset(tfloat '{[1@2001-01-01, 2@2001-01-02], [5@2001-01-03, 6@2001-01-04]}', floatspanset '{[3,4],[7,8]}');
SELECT atSpanset(tfloat '{[1@2001-01-01, 3@2001-01-03],[4@2001-01-04]}', floatspanset '{[1,2],[3,4]}');

SELECT atSpanset(tint '1@2001-01-01', intspanset '{[5,6]}');
SELECT atSpanset(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intspanset '{[5,6]}');
SELECT atSpanset(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intspanset '{[5,6]}');
SELECT atSpanset(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intspanset '{[5,6]}');
SELECT atSpanset(tbigint '1@2001-01-01', bigintspanset '{[5,6]}');
SELECT atSpanset(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintspanset '{[5,6]}');
SELECT atSpanset(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintspanset '{[5,6]}');
SELECT atSpanset(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintspanset '{[5,6]}');
SELECT atSpanset(tfloat '1.5@2001-01-01', floatspanset '{[5,6]}');
SELECT atSpanset(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatspanset '{[5,6]}');
SELECT atSpanset(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspanset '{[5,6]}');
SELECT atSpanset(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspanset '{[5,6]}');

SELECT atSpanset(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', floatspanset '{[1,2],[2.5,3]}');
SELECT atSpanset(tfloat'{[1@2001-01-01, 2@2001-01-02],[7@2001-01-03, 8@2001-01-04]}',floatspanset '{[3,4],[5,6]}');

SELECT minusSpanset(tint '1@2001-01-01', intspanset '{[1,3]}');
SELECT minusSpanset(tint '{1@2001-01-01}', intspanset '{[1,3]}');
SELECT minusSpanset(tint '{1@2001-01-01}', intspanset '{[2,3]}');
SELECT minusSpanset(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intspanset '{[1,3]}');
SELECT minusSpanset(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intspanset '{[1,3]}');
SELECT minusSpanset(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intspanset '{[1,3]}');
SELECT minusSpanset(tbigint '1@2001-01-01', bigintspanset '{[1,3]}');
SELECT minusSpanset(tbigint '{1@2001-01-01}', bigintspanset '{[1,3]}');
SELECT minusSpanset(tbigint '{1@2001-01-01}', bigintspanset '{[2,3]}');
SELECT minusSpanset(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintspanset '{[1,3]}');
SELECT minusSpanset(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintspanset '{[1,3]}');
SELECT minusSpanset(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintspanset '{[1,3]}');
SELECT minusSpanset(tfloat '1.5@2001-01-01', floatspanset '{[1,3]}');
SELECT minusSpanset(tfloat '{1.5@2001-01-01}', floatspanset '{[1,3]}');
SELECT minusSpanset(tfloat '{1.5@2001-01-01}', floatspanset '{[2,3]}');
SELECT minusSpanset(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatspanset '{[1,3]}');
SELECT minusSpanset(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspanset '{[1,3]}');
SELECT minusSpanset(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspanset '{[1,3]}');
SELECT minusSpanset(tfloat '{[1@2001-01-01, 2@2001-01-02], [5@2001-01-03, 6@2001-01-04]}', floatspanset '{(2,3),(4,5)}');

SELECT minusSpanset(tint '1@2001-01-01', intspanset '{[5,6]}');
SELECT minusSpanset(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', intspanset '{[5,6]}');
SELECT minusSpanset(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', intspanset '{[5,6]}');
SELECT minusSpanset(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', intspanset '{[5,6]}');
SELECT minusSpanset(tbigint '1@2001-01-01', bigintspanset '{[5,6]}');
SELECT minusSpanset(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', bigintspanset '{[5,6]}');
SELECT minusSpanset(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', bigintspanset '{[5,6]}');
SELECT minusSpanset(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', bigintspanset '{[5,6]}');
SELECT minusSpanset(tfloat '1.5@2001-01-01', floatspanset '{[5,6]}');
SELECT minusSpanset(tfloat '1@2001-01-01', floatspanset '{[2,3],[4,5]}');
SELECT minusSpanset(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', floatspanset '{[5,6]}');
SELECT minusSpanset(tfloat '[1@2001-01-01]', floatspanset '{(1,3]}');
SELECT minusSpanset(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', floatspanset '{[5,6]}');
SELECT minusSpanset(tfloat '{[1@2001-01-01, 4@2001-01-02],[2@2001-01-03, 3@2001-01-04]}', floatspanset '{[1,1],[4,4]}');
SELECT minusSpanset(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', floatspanset '{[5,6]}');
SELECT minusSpanset(tfloat'[1@2001-01-01, 2@2001-01-03]',floatspanset '{[1,1.1],[1.5,2]}');
SELECT minusSpanset(tfloat '[1@2001-01-01, 2@2001-01-02]', floatspanset '{[3,4], [5,6]}');
SELECT minusSpanset(tfloat '1@2001-01-01', floatspanset '{[0,1),(1,2]}');
-- A crossing is dated by the microsecond nearest to it, at which the segment
-- takes the value crossed, and one whose nearest microsecond is a bound of
-- the segment belongs to the bound
SELECT atSpan(tfloat '[0@2001-01-01, 1@2001-01-02]', floatspan '[0.0000001, 0.9999999]');
SELECT minusSpan(tfloat '[0@2001-01-01, 1@2001-01-02]', floatspan '[0.0000001, 0.9999999]');
SELECT atSpan(tfloat '[1@2001-01-01, 2@2001-01-02]', floatspan '[1.3, 1.3]');
SELECT minusSpan(tfloat '[1@2001-01-01, 2@2001-01-02]', floatspan '[1.3, 1.3]');
SELECT atSpan(tfloat '[0@2001-01-01 00:00:00, 1@2001-01-01 00:00:00.001]', floatspan '[0.0005, 0.7]');
SELECT atSpan(tfloat '[2@2001-01-01, 1@2001-01-02]', floatspan '[0, 1.0000000000000002]');
SELECT minusSpan(tfloat '[2@2001-01-01, 1@2001-01-02]', floatspan '[0, 1.0000000000000002]');
SELECT atValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1.3);
SELECT minusValue(tfloat '[1@2001-01-01, 2@2001-01-02]', 1.3);
SELECT atValue(tfloat '[2@2001-01-01, 1@2001-01-02]', 1.0000000000000002);

SELECT atMin(tint '1@2001-01-01');
SELECT atMin(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT atMin(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT atMin(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT atMin(tbigint '1@2001-01-01');
SELECT atMin(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT atMin(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT atMin(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT atMin(tfloat '1.5@2001-01-01');
SELECT atMin(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT atMin(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT atMin(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT atMin(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT atMin(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT atMin(ttext 'AAA@2001-01-01');
SELECT atMin(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT atMin(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT atMin(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT atMin(tfloat '(1@2001-01-01, 2@2001-01-02)');
SELECT atMin(tfloat '(1@2001-01-01, 2@2001-01-02, 1@2001-01-03)');
SELECT atMin(tfloat '{(1@2001-01-01, 2@2001-01-02)}');
SELECT atMin(tfloat '{(1@2001-01-01, 2@2001-01-02, 1@2001-01-03)}');
SELECT atMin(tfloat '{[2@2012-01-01, 1@2012-01-03), (1@2012-01-03, 1@2012-01-05)}');
SELECT atMin(tfloat '{[2@2012-01-01, 1@2012-01-03), (1@2012-01-03, 2@2012-01-05)}');

SELECT minusMin(tint '1@2001-01-01');
SELECT minusMin(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minusMin(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minusMin(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minusMin(tbigint '1@2001-01-01');
SELECT minusMin(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minusMin(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minusMin(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minusMin(tfloat '1.5@2001-01-01');
SELECT minusMin(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT minusMin(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minusMin(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minusMin(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minusMin(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minusMin(ttext 'AAA@2001-01-01');
SELECT minusMin(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT minusMin(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT minusMin(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT atMax(tint '1@2001-01-01');
SELECT atMax(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT atMax(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT atMax(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT atMax(tbigint '1@2001-01-01');
SELECT atMax(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT atMax(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT atMax(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT atMax(tfloat '1.5@2001-01-01');
SELECT atMax(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT atMax(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT atMax(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT atMax(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT atMax(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT atMax(ttext 'AAA@2001-01-01');
SELECT atMax(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT atMax(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT atMax(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT atMax(tfloat '(1@2001-01-01, 2@2001-01-02)');
SELECT atMax(tfloat '(2@2001-01-01, 1@2001-01-02, 2@2001-01-03)');
SELECT atMax(tfloat '{(1@2001-01-01, 2@2001-01-02)}');
SELECT atMax(tfloat '{(2@2001-01-01, 1@2001-01-02, 2@2001-01-03)}');
SELECT atMax(tfloat '{[1@2012-01-01, 3@2012-01-03), (3@2012-01-03, 1@2012-01-05)}');

SELECT minusMax(tint '1@2001-01-01');
SELECT minusMax(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minusMax(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minusMax(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minusMax(tbigint '1@2001-01-01');
SELECT minusMax(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT minusMax(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT minusMax(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT minusMax(tfloat '1.5@2001-01-01');
SELECT minusMax(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT minusMax(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minusMax(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT minusMax(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minusMax(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT minusMax(ttext 'AAA@2001-01-01');
SELECT minusMax(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT minusMax(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT minusMax(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT atTime(tbool 't@2001-01-01', timestamptz '2001-01-01');
SELECT atTime(tbool 't@2001-01-02', timestamptz '2001-01-01');
SELECT atTime(tbool 't@2001-01-01', timestamptz '2001-01-02');
SELECT atTime(tbool '{t@2001-01-01}', timestamptz '2001-01-01');
SELECT atTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', timestamptz '2001-01-01');
SELECT atTime(tbool '{t@2001-01-01, t@2001-01-03}', timestamptz '2001-01-02');
SELECT atTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', timestamptz '2001-01-01');
SELECT atTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', timestamptz '2001-01-01');
SELECT atTime(tint '1@2001-01-01', timestamptz '2001-01-01');
SELECT atTime(tint '{1@2001-01-01}', timestamptz '2001-01-01');
SELECT atTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT atTime(tint '{1@2001-01-01, 1@2001-01-03}', timestamptz '2001-01-02');
SELECT atTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT atTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT atTime(tbigint '1@2001-01-01', timestamptz '2001-01-01');
SELECT atTime(tbigint '{1@2001-01-01}', timestamptz '2001-01-01');
SELECT atTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT atTime(tbigint '{1@2001-01-01, 1@2001-01-03}', timestamptz '2001-01-02');
SELECT atTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT atTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT atTime(tfloat '1.5@2001-01-01', timestamptz '2001-01-01');
SELECT atTime(tfloat '{1.5@2001-01-01}', timestamptz '2001-01-01');
SELECT atTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', timestamptz '2001-01-01');
SELECT atTime(tfloat '{1.5@2001-01-01, 1.5@2001-01-03}', timestamptz '2001-01-02');
SELECT atTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', timestamptz '2001-01-01');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', timestamptz '2001-01-01');
SELECT atTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT atTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT atTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT atTime(ttext 'AAA@2001-01-01', timestamptz '2001-01-01');
SELECT atTime(ttext '{AAA@2001-01-01}', timestamptz '2001-01-01');
SELECT atTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', timestamptz '2001-01-01');
SELECT atTime(ttext '{AAA@2001-01-01, AAA@2001-01-03}', timestamptz '2001-01-02');
SELECT atTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', timestamptz '2001-01-01');
SELECT atTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', timestamptz '2001-01-01');

SELECT valueAtTimestamp(tbool 't@2001-01-01', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tint '1@2001-01-01', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tbigint '1@2001-01-01', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tfloat '1.5@2001-01-01', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(tfloat '[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT valueAtTimestamp(tfloat '[1e308@2001-01-01, -1e308@2001-01-03]', timestamptz '2001-01-02');
SELECT valueAtTimestamp(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT valueAtTimestamp(tfloat '{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT valueAtTimestamp(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT valueAtTimestamp(ttext 'AAA@2001-01-01', timestamptz '2001-01-01');
SELECT valueAtTimestamp(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', timestamptz '2001-01-01');
SELECT valueAtTimestamp(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', timestamptz '2001-01-01');
SELECT valueAtTimestamp(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', timestamptz '2001-01-01');

SELECT minusTime(tbool 't@2001-01-01', timestamptz '2001-01-01');
SELECT minusTime(tbool '{t@2001-01-01}', timestamptz '2001-01-01');
SELECT minusTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', timestamptz '2001-01-01');
SELECT minusTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', timestamptz '2001-01-01');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', timestamptz '2001-01-01');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', timestamptz '2001-01-01');
SELECT minusTime(tint '1@2001-01-01', timestamptz '2001-01-01');
SELECT minusTime(tint '{1@2001-01-01}', timestamptz '2001-01-01');
SELECT minusTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT minusTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', timestamptz '2001-01-01');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT minusTime(tbigint '1@2001-01-01', timestamptz '2001-01-01');
SELECT minusTime(tbigint '{1@2001-01-01}', timestamptz '2001-01-01');
SELECT minusTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT minusTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', timestamptz '2001-01-01');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT minusTime(tfloat '1.5@2001-01-01', timestamptz '2001-01-01');
SELECT minusTime(tfloat '{1.5@2001-01-01}', timestamptz '2001-01-01');
SELECT minusTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', timestamptz '2001-01-01');
SELECT minusTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', timestamptz '2001-01-01');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', timestamptz '2001-01-01');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', timestamptz '2001-01-01');
SELECT minusTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT minusTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT minusTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT minusTime(ttext 'AAA@2001-01-01', timestamptz '2001-01-01');
SELECT minusTime(ttext '{AAA@2001-01-01}', timestamptz '2001-01-01');
SELECT minusTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', timestamptz '2001-01-01');
SELECT minusTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', timestamptz '2001-01-01');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', timestamptz '2001-01-01');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', timestamptz '2001-01-01');

SELECT minusTime(tfloat '[1@2001-01-01]', timestamptz '2001-01-01');

SELECT atTime(tbool 't@2001-01-01', tstzset '{2001-01-01}');
SELECT atTime(tbool '{t@2001-01-01}', tstzset '{2001-01-01}');
SELECT atTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzset '{2001-01-01}');
SELECT atTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzset '{2001-01-01}');
SELECT atTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzset '{2001-01-01}');
SELECT atTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzset '{2001-01-01}');
SELECT atTime(tint '1@2001-01-01', tstzset '{2001-01-01}');
SELECT atTime(tint '{1@2001-01-01}', tstzset '{2001-01-01}');
SELECT atTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01}');
SELECT atTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzset '{2001-01-01}');
SELECT atTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01}');
SELECT atTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzset '{2001-01-01}');
SELECT atTime(tbigint '1@2001-01-01', tstzset '{2001-01-01}');
SELECT atTime(tbigint '{1@2001-01-01}', tstzset '{2001-01-01}');
SELECT atTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01}');
SELECT atTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzset '{2001-01-01}');
SELECT atTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01}');
SELECT atTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzset '{2001-01-01}');
SELECT atTime(tfloat '1.5@2001-01-01', tstzset '{2001-01-01}');
SELECT atTime(tfloat '{1.5@2001-01-01}', tstzset '{2001-01-01}');
SELECT atTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzset '{2001-01-01}');
SELECT atTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzset '{2001-01-01}');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzset '{2001-01-01}');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzset '{2001-01-01}');
SELECT atTime(ttext 'AAA@2001-01-01', tstzset '{2001-01-01}');
SELECT atTime(ttext '{AAA@2001-01-01}', tstzset '{2001-01-01}');
SELECT atTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzset '{2001-01-01}');
SELECT atTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzset '{2001-01-01}');
SELECT atTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzset '{2001-01-01}');
SELECT atTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzset '{2001-01-01}');

SELECT atTime(tfloat '{1@2001-01-02}', tstzset '{2001-01-01, 2001-01-03}');
SELECT atTime(tfloat '{1@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01, 2001-01-04}');
SELECT atTime(tfloat '[1@2001-01-01]', tstzset '{2001-01-01}');
SELECT atTime(tfloat '[1@2001-01-01]', tstzset '{2001-01-01, 2001-01-02}');
SELECT atTime(tfloat '[1@2001-01-02]', tstzset '{2001-01-01, 2001-01-03}');
SELECT atTime(tfloat '[1@2001-01-02, 1@2001-01-03]', tstzset '{2001-01-01, 2001-01-04}');
SELECT atTime(tfloat '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', tstzset '{2001-01-01, 2001-01-02, 2001-01-03, 2001-01-04, 2001-01-05, 2001-01-06}');
SELECT atTime(tfloat '(1@2001-01-02, 2@2001-01-04, 1@2001-01-05)', tstzset '{2001-01-01, 2001-01-02, 2001-01-03, 2001-01-04, 2001-01-05, 2001-01-06}');
SELECT atTime(tfloat '{[1@2001-01-03, 1@2001-01-04]}', tstzset '{2001-01-01, 2001-01-02}');
SELECT atTime(tfloat '{[1@2001-01-02, 1@2001-01-03],[1@2001-01-05, 1@2001-01-06]}', tstzset '{2001-01-01, 2001-01-04}');
SELECT atTime(tfloat '{[1@2001-01-01, 2@2001-01-02]}', tstzset '{2001-01-01, 2001-01-02}');
SELECT atTime(tfloat '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04, 1@2001-01-05}', tstzset '{2001-01-02, 2001-01-04}');

SELECT minusTime(tbool 't@2001-01-01', tstzset '{2001-01-01}');
SELECT minusTime(tbool '{t@2001-01-01}', tstzset '{2001-01-01}');
SELECT minusTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzset '{2001-01-01}');
SELECT minusTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzset '{2001-01-01}');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzset '{2001-01-01}');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzset '{2001-01-01}');
SELECT minusTime(tint '1@2001-01-01', tstzset '{2001-01-01}');
SELECT minusTime(tint '{1@2001-01-01}', tstzset '{2001-01-01}');
SELECT minusTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01}');
SELECT minusTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzset '{2001-01-01}');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01}');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzset '{2001-01-01}');
SELECT minusTime(tbigint '1@2001-01-01', tstzset '{2001-01-01}');
SELECT minusTime(tbigint '{1@2001-01-01}', tstzset '{2001-01-01}');
SELECT minusTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01}');
SELECT minusTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzset '{2001-01-01}');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01}');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzset '{2001-01-01}');
SELECT minusTime(tfloat '{1.5@2001-01-01}', tstzset '{2001-01-01}');
SELECT minusTime(tfloat '1.5@2001-01-01', tstzset '{2001-01-01}');
SELECT minusTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzset '{2001-01-01}');
SELECT minusTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzset '{2001-01-01}');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzset '{2001-01-01}');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzset '{2001-01-01}');
SELECT minusTime(ttext 'AAA@2001-01-01', tstzset '{2001-01-01}');
SELECT minusTime(ttext '{AAA@2001-01-01}', tstzset '{2001-01-01}');
SELECT minusTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzset '{2001-01-01}');
SELECT minusTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzset '{2001-01-01}');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzset '{2001-01-01}');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzset '{2001-01-01}');

SELECT minusTime(tfloat '{1@2001-01-02}', tstzset '{2001-01-01, 2001-01-04}');
SELECT minusTime(tfloat '{1@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01, 2001-01-04}');
SELECT minusTime(tfloat '[1@2001-01-01]', tstzset '{2001-01-01}');
SELECT minusTime(tfloat '[1@2001-01-02]', tstzset '{2001-01-01, 2001-01-03}');
SELECT minusTime(tfloat '{[1@2001-01-01], [1@2001-01-02]}', tstzset '{2001-01-01, 2001-01-02}');
SELECT minusTime(tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-02');
SELECT minusTime(tfloat '{[1@2001-01-01, 2@2001-01-02]}', tstzset '{2001-01-01, 2001-01-02}');
SELECT minusTime(tfloat '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04, 1@2001-01-05}', tstzset '{2001-01-02, 2001-01-04}');

SELECT atTime(tbool 't@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbool '{t@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tint '1@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tint '{1@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbigint '1@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbigint '{1@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat '1.5@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat '{1.5@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(ttext 'AAA@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(ttext '{AAA@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT atTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');

SELECT minusTime(tbool 't@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbool '{t@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tint '1@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tint '{1@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbigint '1@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbigint '{1@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat '1.5@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat '{1.5@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(ttext 'AAA@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(ttext '{AAA@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');

SELECT minusTime(tfloat '[1@2001-01-01]', tstzspan '[2001-01-01, 2001-01-02]');

SELECT atTime(tbool 't@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbool '{t@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tint '1@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tint '{1@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbigint '1@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbigint '{1@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tfloat '1.5@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tfloat '{1.5@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(ttext 'AAA@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(ttext '{AAA@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT atTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');

SELECT atTime(tfloat '{1@2001-01-02}', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-04,2001-01-05]}');
SELECT atTime(tfloat '{1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-04,2001-01-05]}');
SELECT atTime(tfloat '[1@2001-01-02]', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-04,2001-01-05]}');
SELECT atTime(tfloat '[1@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-04,2001-01-05]}');
SELECT atTime(tfloat '[1@2001-01-01,1@2001-01-02]', tstzspanset '{[2001-01-01,2001-01-03],[2001-01-04,2001-01-05]}');
SELECT atTime(tfloat '{[1@2001-01-01, 1@2001-01-02]}', tstzspanset '{[2001-01-03, 2001-01-04]}');
SELECT atTime(tfloat '{[1@2001-01-02, 1@2001-01-03),[1@2001-01-04, 1@2001-01-05]}', tstzspanset '{[2001-01-01, 2001-01-02),[2001-01-03, 2001-01-04)}');
SELECT atTime(tfloat '{[1@2001-01-01, 2@2001-01-02]}', tstzspanset '{[2001-01-02, 2001-01-03],[2001-01-04, 2001-01-06]}');

SELECT minusTime(tbool 't@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbool '{t@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tint '1@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tint '{1@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbigint '1@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbigint '{1@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tfloat '1.5@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tfloat '{1.5@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(ttext 'AAA@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(ttext '{AAA@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT minusTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');

SELECT minusTime(tfloat '{1@2001-01-02}', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-04,2001-01-05]}');
SELECT minusTime(tfloat '{1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-04,2001-01-05]}');
SELECT minusTime(tfloat '[1@2001-01-01]', tstzspanset '{[2001-01-01, 2001-01-02]}');
SELECT minusTime(tfloat '[1@2001-01-03]', tstzspanset '{[2001-01-01, 2001-01-02],[2001-01-04, 2001-01-05]}');
SELECT minusTime(tfloat '[1@2001-01-01,1@2001-01-03]', tstzspanset '{[2001-01-02, 2001-01-03],[2001-01-04, 2001-01-05]}');
SELECT minusTime(tfloat '{[1@2001-01-01, 1@2001-01-02]}', tstzspanset '{[2001-01-01, 2001-01-02]}');
SELECT minusTime(tfloat '{[1@2001-01-01, 1@2001-01-02],[1@2001-01-03, 1@2001-01-04]}', tstzspanset '{[2001-01-01, 2001-01-02],[2001-01-03, 2001-01-04]}');

SELECT atTBox(tint '1@2001-01-01', tbox 'TBOXINT X([1,2])');
SELECT atTBox(tint '1@2001-01-01', tbox 'TBOXINT T([2001-01-01,2001-01-02])');
SELECT atTBox(tint '1@2001-01-01', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tint '{1@2001-01-01}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tbigint '1@2001-01-01', tbox 'TBOXBIGINT X([1,2])');
SELECT atTBox(tbigint '1@2001-01-01', tbox 'TBOXBIGINT T([2001-01-01,2001-01-02])');
SELECT atTBox(tbigint '1@2001-01-01', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tbigint '{1@2001-01-01}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat '1.5@2001-01-01', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat '{1.5@2001-01-01}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT atTBox(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
-- NULL
SELECT atTbox(tfloat '[1@2001-01-01, 2@2001-01-02)', tbox 'TBOXFLOAT XT([2,2],[2001-01-02,2001-01-02])');

/* Errors */
SELECT atTbox(tfloat '[1@2001-01-01, 5@2001-01-05]', tbox 'TBOXINT X([1,2])');

SELECT minusTBox(tint '1@2001-01-01', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tint '{1@2001-01-01}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tbigint '1@2001-01-01', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tbigint '{1@2001-01-01}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tbox 'TBOXBIGINT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat '1.5@2001-01-01', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat '{1.5@2001-01-01}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
-- The boxes overlap, the value lies in the box at no instant: its complement is the whole value
SELECT minusTBox(tfloat '{3@2001-01-01, 1.5@2001-01-03}', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');
SELECT minusTBox(tfloat '[3@2001-01-01, 1.5@2001-01-03]', tbox 'TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])');

-------------------------------------------------------------------------------

SELECT beforeTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-04');
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-05');
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-06');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-07');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-08');
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-09');

SELECT beforeTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT beforeTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-09', false);

-------------------------------------------------------------------------------

SELECT beforeTimestamp(tint '1@2001-01-02', timestamptz '2001-01-01');
SELECT beforeTimestamp(tint '1@2001-01-02', timestamptz '2001-01-02');
SELECT beforeTimestamp(tint '1@2001-01-02', timestamptz '2001-01-03');
SELECT beforeTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04');
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05');
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08');
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09');

SELECT beforeTimestamp(tint '1@2001-01-02', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tint '1@2001-01-02', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tint '1@2001-01-02', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT beforeTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09', false);

SELECT beforeTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04');
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05');
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08');
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09');

SELECT beforeTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT beforeTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09', false);

SELECT beforeTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-01');
SELECT beforeTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-02');
SELECT beforeTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-03');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-01');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-03');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-04');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-05');
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-06');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-01');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-02');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-03');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-04');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-05');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-06');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-07');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-08');
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-09');

SELECT beforeTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT beforeTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-09', false);

-------------------------------------------------------------------------------

SELECT beforeTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-01');
SELECT beforeTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-02');
SELECT beforeTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-03');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-01');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-02');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-03');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-01');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-02');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-03');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-04');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-05');
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-06');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-01');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-02');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-03');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-01');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-02');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-03');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-04');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-05');
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-06');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-01');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-02');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-03');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-04');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-05');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-06');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-07');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-08');
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-09');

SELECT beforeTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT beforeTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-09', false);

-------------------------------------------------------------------------------

SELECT afterTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-01');
SELECT afterTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-02');
SELECT afterTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-03');
SELECT afterTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-01');
SELECT afterTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-02');
SELECT afterTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-03');
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-01');
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-02');
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-03');
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-04');
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-05');
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-06');
SELECT afterTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-01');
SELECT afterTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-02');
SELECT afterTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-03');
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-01');
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-02');
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-03');
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-04');
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-05');
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-06');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-01');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-02');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-03');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-04');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-05');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-06');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-07');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-08');
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-09');

SELECT afterTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbool 't@2001-01-02', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbool '{t@2001-01-02}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tbool '{t@2001-01-02, f@2001-01-04, t@2001-01-05}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbool '[t@2001-01-02]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tbool '[t@2001-01-02, f@2001-01-04, t@2001-01-05]', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT afterTimestamp(tbool '{[t@2001-01-02, f@2001-01-04, t@2001-01-05],[t@2001-01-07, t@2001-01-08]}', timestamptz '2001-01-09', false);

-------------------------------------------------------------------------------

SELECT afterTimestamp(tint '1@2001-01-02', timestamptz '2001-01-01');
SELECT afterTimestamp(tint '1@2001-01-02', timestamptz '2001-01-02');
SELECT afterTimestamp(tint '1@2001-01-02', timestamptz '2001-01-03');
SELECT afterTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-01');
SELECT afterTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-02');
SELECT afterTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-03');
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01');
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02');
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03');
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04');
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05');
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06');
SELECT afterTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-01');
SELECT afterTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-02');
SELECT afterTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-03');
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01');
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02');
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03');
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04');
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05');
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08');
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09');

SELECT afterTimestamp(tint '1@2001-01-02', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tint '1@2001-01-02', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tint '1@2001-01-02', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tint '{1@2001-01-02}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tint '[1@2001-01-02]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT afterTimestamp(tint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09', false);

SELECT afterTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-01');
SELECT afterTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-02');
SELECT afterTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-03');
SELECT afterTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-01');
SELECT afterTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-02');
SELECT afterTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-03');
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01');
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02');
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03');
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04');
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05');
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06');
SELECT afterTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-01');
SELECT afterTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-02');
SELECT afterTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-03');
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01');
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02');
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03');
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04');
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05');
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08');
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09');

SELECT afterTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbigint '1@2001-01-02', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tbigint '{1@2001-01-02, 2@2001-01-04, 1@2001-01-05}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tbigint '[1@2001-01-02, 2@2001-01-04, 1@2001-01-05]', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT afterTimestamp(tbigint '{[1@2001-01-02, 2@2001-01-04, 1@2001-01-05],[1@2001-01-07, 1@2001-01-08]}', timestamptz '2001-01-09', false);

SELECT afterTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-01');
SELECT afterTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-02');
SELECT afterTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-03');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-01');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-02');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-03');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-01');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-02');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-03');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-04');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-05');
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-06');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-01');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-02');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-03');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-01');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-03');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-04');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-05');
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-06');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-01');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-02');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-03');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-04');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-05');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-06');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-07');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-08');
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-09');

SELECT afterTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tfloat '1.5@2001-01-02', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tfloat '{1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tfloat '[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05]', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT afterTimestamp(tfloat '{[1.5@2001-01-02, 2.5@2001-01-04, 1.5@2001-01-05],[1.5@2001-01-07, 1.5@2001-01-08]}', timestamptz '2001-01-09', false);

-------------------------------------------------------------------------------

SELECT afterTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-01');
SELECT afterTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-02');
SELECT afterTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-03');
SELECT afterTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-01');
SELECT afterTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-02');
SELECT afterTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-03');
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-01');
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-02');
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-03');
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-04');
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-05');
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-06');
SELECT afterTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-01');
SELECT afterTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-02');
SELECT afterTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-03');
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-01');
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-02');
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-03');
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-04');
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-05');
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-06');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-01');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-02');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-03');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-04');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-05');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-06');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-07');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-08');
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-09');

SELECT afterTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-01', false);
SELECT afterTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-02', false);
SELECT afterTimestamp(ttext 'AAA@2001-01-02', timestamptz '2001-01-03', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(ttext '{AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-01', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-02', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-03', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-04', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-05', false);
SELECT afterTimestamp(ttext '[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05]', timestamptz '2001-01-06', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-01', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-02', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-03', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-04', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-05', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-06', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-07', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-08', false);
SELECT afterTimestamp(ttext '{[AAA@2001-01-02, BBB@2001-01-04, AAA@2001-01-05],[CCC@2001-01-07, CCC@2001-01-08]}', timestamptz '2001-01-09', false);

-------------------------------------------------------------------------------
-- Modification functions
-------------------------------------------------------------------------------

SELECT insert(
  tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04], [5@2001-01-05, 6@2001-01-06]}',
  tfloat '{[2@2001-01-02, 3@2001-01-03], [4@2001-01-04, 5@2001-01-05]}');
SELECT insert(
  tfloat '{[1@2001-01-01, 2@2001-01-02], [4@2001-01-04, 5@2001-01-05]}',
  tfloat '{[2@2001-01-02, 3@2001-01-03]}', false);
/* Errors */
SELECT insert(
  tfloat '[1@2001-01-01, 2@2001-01-02]',
  tfloat '[3@2001-01-02, 3@2001-01-03]');
SELECT insert(
  tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04], [5@2001-01-05, 6@2001-01-06]}',
  tfloat '{[3@2001-01-02, 3@2001-01-03], [4@2001-01-04, 5@2001-01-05]}', false);
SELECT insert(
  tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 4@2001-01-04], [5@2001-01-05, 6@2001-01-06]}',
  tfloat '{[2@2001-01-02, 4@2001-01-03], [4@2001-01-04, 5@2001-01-05]}', false);
/* The time span of one sequence contains the one of the other */
SELECT insert(
  tfloat '[1@2001-01-01, 2@2001-01-04]',
  tfloat '[3@2001-01-02, 3@2001-01-03]');
SELECT insert(
  tfloat '[3@2001-01-02, 3@2001-01-03]',
  tfloat '[1@2001-01-01, 2@2001-01-04]');
SELECT insert(tfloat '[1@2001-01-01, 2@2001-01-04]', tfloat '[3@2001-01-02]');
SELECT insert(tint '[1@2001-01-01, 2@2001-01-04]', tint '[3@2001-01-02]');
SELECT insert(ttext '[AAA@2001-01-01, BBB@2001-01-04]', ttext '[CCC@2001-01-02]');
/* The two sequences partially overlap */
SELECT insert(
  tfloat '[1@2001-01-01, 2@2001-01-04]',
  tfloat '[3@2001-01-03, 3@2001-01-06]');

SELECT deleteTime(tbool 't@2001-01-01', timestamptz '2001-01-01');
SELECT deleteTime(tbool 't@2001-01-02', timestamptz '2001-01-01');
SELECT deleteTime(tbool 't@2001-01-01', timestamptz '2001-01-02');
SELECT deleteTime(tbool '{t@2001-01-01}', timestamptz '2001-01-01');
SELECT deleteTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', timestamptz '2001-01-01');
SELECT deleteTime(tbool '{t@2001-01-01, t@2001-01-03}', timestamptz '2001-01-02');
SELECT deleteTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', timestamptz '2001-01-01');
SELECT deleteTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', timestamptz '2001-01-01');
SELECT deleteTime(tint '1@2001-01-01', timestamptz '2001-01-01');
SELECT deleteTime(tint '{1@2001-01-01}', timestamptz '2001-01-01');
SELECT deleteTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT deleteTime(tint '{1@2001-01-01, 1@2001-01-03}', timestamptz '2001-01-02');
SELECT deleteTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT deleteTime(tbigint '1@2001-01-01', timestamptz '2001-01-01');
SELECT deleteTime(tbigint '{1@2001-01-01}', timestamptz '2001-01-01');
SELECT deleteTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', timestamptz '2001-01-01');
SELECT deleteTime(tbigint '{1@2001-01-01, 1@2001-01-03}', timestamptz '2001-01-02');
SELECT deleteTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', timestamptz '2001-01-01');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', timestamptz '2001-01-01');
SELECT deleteTime(tfloat '1.5@2001-01-01', timestamptz '2001-01-01');
SELECT deleteTime(tfloat '{1.5@2001-01-01}', timestamptz '2001-01-01');
SELECT deleteTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', timestamptz '2001-01-01');
SELECT deleteTime(tfloat '{1.5@2001-01-01, 1.5@2001-01-03}', timestamptz '2001-01-02');
SELECT deleteTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', timestamptz '2001-01-01');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', timestamptz '2001-01-01');
SELECT deleteTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT deleteTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05]', timestamptz '2001-01-02');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT deleteTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-03, 1.5@2001-01-05],[3.5@2001-01-06, 3.5@2001-01-07]}', timestamptz '2001-01-02');
SELECT deleteTime(ttext 'AAA@2001-01-01', timestamptz '2001-01-01');
SELECT deleteTime(ttext '{AAA@2001-01-01}', timestamptz '2001-01-01');
SELECT deleteTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', timestamptz '2001-01-01');
SELECT deleteTime(ttext '{AAA@2001-01-01, AAA@2001-01-03}', timestamptz '2001-01-02');
SELECT deleteTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', timestamptz '2001-01-01');
SELECT deleteTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', timestamptz '2001-01-01');

SELECT deleteTime(tbool 't@2001-01-01', tstzset '{2001-01-01}');
SELECT deleteTime(tbool '{t@2001-01-01}', tstzset '{2001-01-01}');
SELECT deleteTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzset '{2001-01-01}');
SELECT deleteTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzset '{2001-01-01}');
SELECT deleteTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzset '{2001-01-01}');
SELECT deleteTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzset '{2001-01-01}');
SELECT deleteTime(tint '1@2001-01-01', tstzset '{2001-01-01}');
SELECT deleteTime(tint '{1@2001-01-01}', tstzset '{2001-01-01}');
SELECT deleteTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01}');
SELECT deleteTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzset '{2001-01-01}');
SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01}');
SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzset '{2001-01-01}');
SELECT deleteTime(tbigint '1@2001-01-01', tstzset '{2001-01-01}');
SELECT deleteTime(tbigint '{1@2001-01-01}', tstzset '{2001-01-01}');
SELECT deleteTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzset '{2001-01-01}');
SELECT deleteTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzset '{2001-01-01}');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01}');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzset '{2001-01-01}');
SELECT deleteTime(tfloat '1.5@2001-01-01', tstzset '{2001-01-01}');
SELECT deleteTime(tfloat '{1.5@2001-01-01}', tstzset '{2001-01-01}');
SELECT deleteTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzset '{2001-01-01}');
SELECT deleteTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzset '{2001-01-01}');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzset '{2001-01-01}');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzset '{2001-01-01}');
SELECT deleteTime(ttext 'AAA@2001-01-01', tstzset '{2001-01-01}');
SELECT deleteTime(ttext '{AAA@2001-01-01}', tstzset '{2001-01-01}');
SELECT deleteTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzset '{2001-01-01}');
SELECT deleteTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzset '{2001-01-01}');
SELECT deleteTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzset '{2001-01-01}');
SELECT deleteTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzset '{2001-01-01}');

SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01, 2001-01-03}');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzset '{2001-01-01, 2001-01-03}');
SELECT deleteTime(tfloat '{[1@2001-01-01],[2@2001-01-02]}', tstzset '{2001-01-01, 2001-01-02}');

SELECT deleteTime(tbool 't@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbool '{t@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tint '1@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tint '{1@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbigint '1@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbigint '{1@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat '1.5@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat '{1.5@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(ttext 'AAA@2001-01-01', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(ttext '{AAA@2001-01-01}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzspan '[2001-01-01,2001-01-02]');
SELECT deleteTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]');

SELECT deleteTime(tbool 't@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbool '{t@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tint '1@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tint '{1@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbigint '1@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbigint '{1@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tfloat '1.5@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tfloat '{1.5@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(ttext 'AAA@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(ttext '{AAA@2001-01-01}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]}', tstzspanset '{[2001-01-01,2001-01-02]}');
SELECT deleteTime(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}');

SELECT deleteTime(tfloat '{[1@2001-01-01]}', timestamptz '2001-01-01');
SELECT deleteTime(tfloat '{[1@2001-01-01]}', tstzset '{2001-01-01, 2001-01-02}');
SELECT deleteTime(tfloat '[1@2001-01-01, 2@2001-01-02]', tstzset '{2001-01-02}');
SELECT deleteTime(tfloat '[1@2001-01-01, 2@2001-01-02]', tstzset '{2001-01-01,2001-01-02}');
SELECT deleteTime(tfloat '[1@2001-01-01, 3@2001-01-03]', tstzset '{2001-01-01,2001-01-02}');
SELECT deleteTime(tfloat '[1@2001-01-01]', tstzset '{2001-01-01,2001-01-02}');
SELECT deleteTime(tfloat '[2@2001-01-02]', tstzset '{2001-01-01,2001-01-03}');
SELECT deleteTime(tfloat '[1@2001-01-01]', tstzspanset '{[2001-01-01,2001-01-02], [2001-01-03,2001-01-04]}');
SELECT deleteTime(tfloat '[3@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02], [2001-01-04,2001-01-05]}');
SELECT deleteTime(tfloat '[3@2001-01-03, 4@2001-01-04]', tstzspanset '{[2001-01-01,2001-01-02], [2001-01-05,2001-01-06]}');
SELECT deleteTime(tfloat '[1@2001-01-01, 2@2001-01-02]', tstzspanset '{[2001-01-01,2001-01-02], [2001-01-05,2001-01-06]}');
SELECT deleteTime(tfloat '[1@2001-01-01, 4@2001-01-04]', tstzspanset '{[2001-01-01,2001-01-02], [2001-01-05,2001-01-06]}');
-- A gap that the deletion covers whole is connected, any other gap remains
SELECT deleteTime(tfloat '{[1@2001-01-01, 1@2001-01-02], [3@2001-01-04, 9@2001-01-10]}', tstzspan '[2001-01-05, 2001-01-06]');
SELECT deleteTime(tfloat '{[1@2001-01-01, 1@2001-01-02], [3@2001-01-04, 9@2001-01-10]}', tstzspan '[2001-01-02, 2001-01-04]');
SELECT deleteTime(tfloat '{[1@2001-01-01, 1@2001-01-05], [9@2001-01-07, 9@2001-01-08]}', tstzspan '[2001-01-04, 2001-01-06]');
SELECT deleteTime(tfloat '{[1@2001-01-01, 1@2001-01-05], [9@2001-01-07, 9@2001-01-08], [4@2001-01-10, 4@2001-01-11]}', tstzspanset '{[2001-01-02, 2001-01-03], [2001-01-20, 2001-01-21]}');
SELECT deleteTime(tfloat '{[1@2001-01-01, 1@2001-01-03), [3@2001-01-03, 3@2001-01-05]}', tstzspanset '{[2001-01-02, 2001-01-02], [2001-01-20, 2001-01-20]}');
SELECT deleteTime(tfloat '{[1@2001-01-01, 1@2001-01-03), [3@2001-01-03, 3@2001-01-05]}', tstzspan '[2001-01-03, 2001-01-03]');
SELECT deleteTime(tint '{[1@2001-01-01, 1@2001-01-04], [2@2001-01-06, 2@2001-01-09]}', tstzspanset '{[2001-01-02, 2001-01-03], [2001-01-07, 2001-01-08]}');
SELECT deleteTime(tfloat 'Interp=Step;{[1@2001-01-01, 3@2001-01-03, 3@2001-01-05], [7@2001-01-20]}', timestamptz '2001-01-03'), deleteTime(tfloat 'Interp=Step;{[1@2001-01-01, 3@2001-01-03, 3@2001-01-05], [7@2001-01-20]}', tstzspan '[2001-01-03, 2001-01-03]');
-- The instants of a sequence are deleted in the same way alone and in a set, whatever the type of the time value
SELECT deleteTime(tfloat '[1@2001-01-01, 100@2001-01-02, 3@2001-01-03]', tstzspan '[2001-01-02, 2001-01-02]');
SELECT deleteTime(tfloat '{[1@2001-01-01, 100@2001-01-02, 3@2001-01-03], [7@2001-01-20]}', timestamptz '2001-01-02');
SELECT deleteTime(tfloat '{[1@2001-01-01, 100@2001-01-02, 3@2001-01-03], [7@2001-01-20]}', tstzset '{2001-01-02}');
SELECT deleteTime(tfloat '{[1@2001-01-01, 100@2001-01-02, 3@2001-01-03], [7@2001-01-20]}', tstzspan '[2001-01-02, 2001-01-02]');
SELECT deleteTime(tfloat '{[1@2001-01-01, 100@2001-01-02, 3@2001-01-03], [7@2001-01-20]}', tstzspanset '{[2001-01-02, 2001-01-02]}');
-- A deleted timestamp that is a gap is connected, and so are the sequences around a deleted one
SELECT deleteTime(tint '{[1@2001-01-01, 1@2001-01-02), (1@2001-01-02, 1@2001-01-03]}', timestamptz '2001-01-02');
SELECT deleteTime(tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-04], [5@2001-01-06, 6@2001-01-07]}', tstzspan '(2001-01-02, 2001-01-06)');
-- An excluded end takes the value before it, a span beside the sequence does not reach it, and a bound alone is no instant
SELECT deleteTime(tint '[1@2001-01-01, 2@2001-01-02, 2@2001-01-03)', timestamptz '2001-01-02');
SELECT deleteTime(tfloat '[1@2001-01-02, 5@2001-01-04)', tstzspanset '{[2001-01-01, 2001-01-01], [2001-01-04, 2001-01-05]}');
SELECT deleteTime(tfloat '[1@2001-01-01, 5@2001-01-03)', timestamptz '2001-01-01');

-------------------------------------------------------------------------------
--  Value Aggregate Functions
-------------------------------------------------------------------------------

SELECT integral(tint '1@2001-01-01');
SELECT integral(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT integral(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT integral(tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT integral(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT integral(tint 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');

SELECT integral(tbigint '1@2001-01-01');
SELECT integral(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT integral(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT integral(tbigint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT integral(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT integral(tbigint 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');

SELECT integral(tfloat '1.5@2001-01-01');
SELECT integral(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT integral(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT integral(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT integral(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT integral(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT integral(tfloat '{[1e308@2001-01-01, 1e308@2001-01-02],[-1e308@2001-01-03, -1e308@2001-01-04]}');
/* Errors */
SELECT integral(tfloat '[1e308@2001-01-01, 1e308@2001-01-02]');

SELECT round(twAvg(tint '1@2001-01-01'), 6);
SELECT round(twAvg(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}'), 6);
SELECT round(twAvg(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]'), 6);
SELECT round(twAvg(tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]'), 6);
SELECT round(twAvg(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'), 6);
SELECT round(twAvg(tint 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'), 6);

SELECT round(twAvg(tbigint '1@2001-01-01'), 6);
SELECT round(twAvg(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}'), 6);
SELECT round(twAvg(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]'), 6);
SELECT round(twAvg(tbigint 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]'), 6);
SELECT round(twAvg(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'), 6);
SELECT round(twAvg(tbigint 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}'), 6);

SELECT round(twAvg(tint '{[1@2001-01-01], [2@2001-01-02], [1@2001-01-03]}'), 6);
SELECT round(twAvg(tbigint '{[1@2001-01-01], [2@2001-01-02], [1@2001-01-03]}'), 6);

SELECT round(twAvg(tfloat '1.5@2001-01-01'), 6);
SELECT round(twAvg(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}'), 6);
SELECT round(twAvg(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]'), 6);
SELECT round(twAvg(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]'), 6);
SELECT round(twAvg(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}'), 6);
SELECT round(twAvg(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}'), 6);
SELECT round(twAvg(tfloat '{1e308@2001-01-01, 1e308@2001-01-02}') / 1e308, 6);
SELECT round(twAvg(tfloat '[1e308@2001-01-01, 1e308@2001-01-02]') / 1e308, 6);
SELECT round(twAvg(tfloat '{[1e308@2001-01-01, 1e308@2001-01-02],[-1e308@2001-01-03, -1e308@2001-01-04]}'), 6);

-------------------------------------------------------------------------------
-- Comparison functions and B-tree indexing
-------------------------------------------------------------------------------

SELECT cmp(tbool 't@2001-01-01', tbool 't@2001-01-01');
SELECT cmp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tbool 't@2001-01-01');
SELECT cmp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tbool 't@2001-01-01');
SELECT cmp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tbool 't@2001-01-01');

SELECT cmp(tbool 't@2001-01-01', tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT cmp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT cmp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT cmp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');

SELECT cmp(tbool 't@2001-01-01', tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT cmp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT cmp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT cmp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');

SELECT cmp(tbool 't@2001-01-01', tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT cmp(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT cmp(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT cmp(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');

SELECT cmp(tint '1@2001-01-01', '{1@2001-01-01}');
SELECT cmp(tint '[1@2001-01-01, 2@2001-01-02]', '(1@2001-01-01, 2@2001-01-02]');

-- A discrete sequence holds one instant where a sequence set holds one
-- sequence, so a set of another size holds another function of time. The
-- comparison answers from the two sizes; reading a sequence per instant walks
-- past a set that holds fewer
SELECT tfloat '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03}' = tfloat '{[1@2001-01-01],[2@2001-01-02]}';
SELECT tfloat '{1@2001-01-01, 2@2001-01-02}' = tfloat '{[1@2001-01-01],[2@2001-01-02],[3@2001-01-03]}';
SELECT tfloat '{1@2001-01-01, 2@2001-01-02}' = tfloat '{[1@2001-01-01],[2@2001-01-02]}';
SELECT cmp(tfloat '{1@2001-01-01, 2@2001-01-02, 3@2001-01-03}', tfloat '{[1@2001-01-01],[2@2001-01-02]}');
SELECT cmp(tint '(1@2001-01-01, 2@2001-01-02]', '[1@2001-01-01, 2@2001-01-02]');
SELECT cmp(tint 'Interp=Step;[1@2001-01-01, 2@2001-01-02]', '[1@2001-01-01, 2@2001-01-02]');
SELECT cmp(tint '[1@2001-01-01, 2@2001-01-02]', 'Interp=Step;[1@2001-01-01, 2@2001-01-02]');
SELECT cmp(tint '[1@2001-01-01, 2@2001-01-02, 4@2001-01-05]', '[1@2001-01-01, 3@2001-01-03, 4@2001-01-05]');
SELECT cmp(tint '[1@2001-01-01, 3@2001-01-03, 4@2001-01-05]', '[1@2001-01-01, 2@2001-01-02, 4@2001-01-05]');

SELECT cmp(tint '{[1@2001-01-01, 2@2001-01-02]}', '{(1@2001-01-01, 2@2001-01-02]}');
SELECT cmp(tint '{(1@2001-01-01, 2@2001-01-02]}', '{[1@2001-01-01, 2@2001-01-02]}');
SELECT cmp(tint 'Interp=Step;{[1@2001-01-01, 2@2001-01-02]}', '{[1@2001-01-01, 2@2001-01-02]}');
SELECT cmp(tint '{[1@2001-01-01, 2@2001-01-02]}', 'Interp=Step;{[1@2001-01-01, 2@2001-01-02]}');

SELECT cmp(tbigint '1@2001-01-01', '{1@2001-01-01}');
SELECT cmp(tbigint '[1@2001-01-01, 2@2001-01-02]', '(1@2001-01-01, 2@2001-01-02]');
SELECT cmp(tbigint '(1@2001-01-01, 2@2001-01-02]', '[1@2001-01-01, 2@2001-01-02]');
SELECT cmp(tbigint 'Interp=Step;[1@2001-01-01, 2@2001-01-02]', '[1@2001-01-01, 2@2001-01-02]');
SELECT cmp(tbigint '[1@2001-01-01, 2@2001-01-02]', 'Interp=Step;[1@2001-01-01, 2@2001-01-02]');
SELECT cmp(tbigint '[1@2001-01-01, 2@2001-01-02, 4@2001-01-05]', '[1@2001-01-01, 3@2001-01-03, 4@2001-01-05]');
SELECT cmp(tbigint '[1@2001-01-01, 3@2001-01-03, 4@2001-01-05]', '[1@2001-01-01, 2@2001-01-02, 4@2001-01-05]');

SELECT cmp(tbigint '{[1@2001-01-01, 2@2001-01-02]}', '{(1@2001-01-01, 2@2001-01-02]}');
SELECT cmp(tbigint '{(1@2001-01-01, 2@2001-01-02]}', '{[1@2001-01-01, 2@2001-01-02]}');
SELECT cmp(tbigint 'Interp=Step;{[1@2001-01-01, 2@2001-01-02]}', '{[1@2001-01-01, 2@2001-01-02]}');
SELECT cmp(tbigint '{[1@2001-01-01, 2@2001-01-02]}', 'Interp=Step;{[1@2001-01-01, 2@2001-01-02]}');

-------------------------------------------------------------------------------

SELECT tbool 't@2001-01-01' = tbool 't@2001-01-01';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' = tbool 't@2001-01-01';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' = tbool 't@2001-01-01';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' = tbool 't@2001-01-01';

SELECT tbool 't@2001-01-01' = tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' = tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' = tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' = tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';

SELECT tbool 't@2001-01-01' = tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' = tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' = tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' = tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';

SELECT tbool 't@2001-01-01' = tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' = tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' = tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' = tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';

SELECT tbool 't@2001-01-01' <> tbool 't@2001-01-01';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <> tbool 't@2001-01-01';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <> tbool 't@2001-01-01';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <> tbool 't@2001-01-01';

SELECT tbool 't@2001-01-01' <> tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <> tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <> tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <> tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';

SELECT tbool 't@2001-01-01' <> tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <> tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <> tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <> tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';

SELECT tbool 't@2001-01-01' <> tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <> tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <> tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <> tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';

SELECT tbool 't@2001-01-01' < tbool 't@2001-01-01';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' < tbool 't@2001-01-01';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' < tbool 't@2001-01-01';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' < tbool 't@2001-01-01';
SELECT tbool 't@2001-01-01' < tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' < tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' < tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' < tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool 't@2001-01-01' < tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' < tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' < tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' < tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool 't@2001-01-01' < tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' < tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' < tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' < tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';

SELECT tbool 't@2001-01-01' <= tbool 't@2001-01-01';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <= tbool 't@2001-01-01';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <= tbool 't@2001-01-01';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <= tbool 't@2001-01-01';
SELECT tbool 't@2001-01-01' <= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool 't@2001-01-01' <= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool 't@2001-01-01' <= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' <= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' <= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' <= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';

SELECT tbool 't@2001-01-01' > tbool 't@2001-01-01';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' > tbool 't@2001-01-01';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' > tbool 't@2001-01-01';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' > tbool 't@2001-01-01';
SELECT tbool 't@2001-01-01' > tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' > tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' > tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' > tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool 't@2001-01-01' > tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' > tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' > tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' > tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool 't@2001-01-01' > tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' > tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' > tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' > tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';

SELECT tbool 't@2001-01-01' >= tbool 't@2001-01-01';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' >= tbool 't@2001-01-01';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' >= tbool 't@2001-01-01';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' >= tbool 't@2001-01-01';
SELECT tbool 't@2001-01-01' >= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' >= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' >= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' >= tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}';
SELECT tbool 't@2001-01-01' >= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' >= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' >= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' >= tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]';
SELECT tbool 't@2001-01-01' >= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}' >= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]' >= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';
SELECT tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}' >= tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}';

SELECT tint '1@2001-01-01' = tint '1@2001-01-01';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tint '1@2001-01-01';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tint '1@2001-01-01';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tint '1@2001-01-01';
SELECT tint '1@2001-01-01' = tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '1@2001-01-01' = tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '1@2001-01-01' = tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tint '1@2001-01-01' <> tint '1@2001-01-01';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tint '1@2001-01-01';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tint '1@2001-01-01';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tint '1@2001-01-01';
SELECT tint '1@2001-01-01' <> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '1@2001-01-01' <> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '1@2001-01-01' <> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tint '1@2001-01-01' < tint '1@2001-01-01';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tint '1@2001-01-01';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tint '1@2001-01-01';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tint '1@2001-01-01';
SELECT tint '1@2001-01-01' < tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02}' < tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tint '{1@2001-01-01, 2@2001-01-02}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '1@2001-01-01' < tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02]' < tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tint '[1@2001-01-01, 2@2001-01-02]';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '1@2001-01-01' < tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02]}' < tint '{[1@2001-01-01, 2@2001-01-02],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02],[3@2001-01-04, 3@2001-01-05]}' < tint '{[1@2001-01-01, 2@2001-01-02]}';

SELECT tint '1@2001-01-01' <= tint '1@2001-01-01';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tint '1@2001-01-01';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tint '1@2001-01-01';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tint '1@2001-01-01';
SELECT tint '1@2001-01-01' <= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '1@2001-01-01' <= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '1@2001-01-01' <= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tint '1@2001-01-01' > tint '1@2001-01-01';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tint '1@2001-01-01';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tint '1@2001-01-01';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tint '1@2001-01-01';
SELECT tint '1@2001-01-01' > tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '1@2001-01-01' > tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '1@2001-01-01' > tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tint '1@2001-01-01' >= tint '1@2001-01-01';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tint '1@2001-01-01';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tint '1@2001-01-01';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tint '1@2001-01-01';
SELECT tint '1@2001-01-01' >= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tint '1@2001-01-01' >= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tint '1@2001-01-01' >= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tbigint '1@2001-01-01' = tbigint '1@2001-01-01';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tbigint '1@2001-01-01';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tbigint '1@2001-01-01';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tbigint '1@2001-01-01';
SELECT tbigint '1@2001-01-01' = tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '1@2001-01-01' = tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '1@2001-01-01' = tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' = tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' = tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' = tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tbigint '1@2001-01-01' <> tbigint '1@2001-01-01';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tbigint '1@2001-01-01';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tbigint '1@2001-01-01';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tbigint '1@2001-01-01';
SELECT tbigint '1@2001-01-01' <> tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '1@2001-01-01' <> tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '1@2001-01-01' <> tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <> tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <> tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <> tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tbigint '1@2001-01-01' < tbigint '1@2001-01-01';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tbigint '1@2001-01-01';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tbigint '1@2001-01-01';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tbigint '1@2001-01-01';
SELECT tbigint '1@2001-01-01' < tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02}' < tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tbigint '{1@2001-01-01, 2@2001-01-02}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '1@2001-01-01' < tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02]' < tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tbigint '[1@2001-01-01, 2@2001-01-02]';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '1@2001-01-01' < tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' < tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' < tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' < tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02]}' < tbigint '{[1@2001-01-01, 2@2001-01-02],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02],[3@2001-01-04, 3@2001-01-05]}' < tbigint '{[1@2001-01-01, 2@2001-01-02]}';

SELECT tbigint '1@2001-01-01' <= tbigint '1@2001-01-01';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tbigint '1@2001-01-01';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tbigint '1@2001-01-01';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tbigint '1@2001-01-01';
SELECT tbigint '1@2001-01-01' <= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '1@2001-01-01' <= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '1@2001-01-01' <= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' <= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' <= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' <= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tbigint '1@2001-01-01' > tbigint '1@2001-01-01';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tbigint '1@2001-01-01';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tbigint '1@2001-01-01';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tbigint '1@2001-01-01';
SELECT tbigint '1@2001-01-01' > tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '1@2001-01-01' > tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '1@2001-01-01' > tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' > tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' > tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' > tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tbigint '1@2001-01-01' >= tbigint '1@2001-01-01';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tbigint '1@2001-01-01';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tbigint '1@2001-01-01';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tbigint '1@2001-01-01';
SELECT tbigint '1@2001-01-01' >= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT tbigint '1@2001-01-01' >= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT tbigint '1@2001-01-01' >= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}' >= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]' >= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}' >= tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT tfloat '1.5@2001-01-01' = tfloat '1.5@2001-01-01';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' = tfloat '1.5@2001-01-01';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' = tfloat '1.5@2001-01-01';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' = tfloat '1.5@2001-01-01';
SELECT tfloat '1.5@2001-01-01' = tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' = tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' = tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' = tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '1.5@2001-01-01' = tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' = tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' = tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' = tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '1.5@2001-01-01' = tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' = tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' = tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' = tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT tfloat '1.5@2001-01-01' <> tfloat '1.5@2001-01-01';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <> tfloat '1.5@2001-01-01';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <> tfloat '1.5@2001-01-01';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <> tfloat '1.5@2001-01-01';
SELECT tfloat '1.5@2001-01-01' <> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '1.5@2001-01-01' <> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '1.5@2001-01-01' <> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT tfloat '1.5@2001-01-01' < tfloat '1.5@2001-01-01';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' < tfloat '1.5@2001-01-01';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' < tfloat '1.5@2001-01-01';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' < tfloat '1.5@2001-01-01';
SELECT tfloat '1.5@2001-01-01' < tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' < tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' < tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' < tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '1.5@2001-01-01' < tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' < tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' < tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' < tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '1.5@2001-01-01' < tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' < tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' < tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' < tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT tfloat '[1@2001-01-01, 2@2001-01-03]' < tfloat '{[1@2001-01-01, 3@2001-01-03 ]}';

SELECT tfloat '1.5@2001-01-01' <= tfloat '1.5@2001-01-01';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <= tfloat '1.5@2001-01-01';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <= tfloat '1.5@2001-01-01';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <= tfloat '1.5@2001-01-01';
SELECT tfloat '1.5@2001-01-01' <= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '1.5@2001-01-01' <= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '1.5@2001-01-01' <= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' <= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' <= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' <= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT tfloat '1.5@2001-01-01' > tfloat '1.5@2001-01-01';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' > tfloat '1.5@2001-01-01';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' > tfloat '1.5@2001-01-01';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' > tfloat '1.5@2001-01-01';
SELECT tfloat '1.5@2001-01-01' > tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' > tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' > tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' > tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '1.5@2001-01-01' > tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' > tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' > tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' > tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '1.5@2001-01-01' > tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' > tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' > tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' > tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT tfloat '1.5@2001-01-01' >= tfloat '1.5@2001-01-01';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' >= tfloat '1.5@2001-01-01';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' >= tfloat '1.5@2001-01-01';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' >= tfloat '1.5@2001-01-01';
SELECT tfloat '1.5@2001-01-01' >= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' >= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' >= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' >= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT tfloat '1.5@2001-01-01' >= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' >= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' >= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' >= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT tfloat '1.5@2001-01-01' >= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}' >= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]' >= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}' >= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT ttext 'AAA@2001-01-01' = ttext 'AAA@2001-01-01';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' = ttext 'AAA@2001-01-01';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' = ttext 'AAA@2001-01-01';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' = ttext 'AAA@2001-01-01';

SELECT ttext 'AAA@2001-01-01' = ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' = ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' = ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' = ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';

SELECT ttext 'AAA@2001-01-01' = ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' = ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' = ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' = ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';

SELECT ttext 'AAA@2001-01-01' = ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' = ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' = ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' = ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

SELECT ttext 'AAA@2001-01-01' <> ttext 'AAA@2001-01-01';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' <> ttext 'AAA@2001-01-01';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' <> ttext 'AAA@2001-01-01';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' <> ttext 'AAA@2001-01-01';

SELECT ttext 'AAA@2001-01-01' <> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' <> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' <> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' <> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';

SELECT ttext 'AAA@2001-01-01' <> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' <> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' <> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' <> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';

SELECT ttext 'AAA@2001-01-01' <> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' <> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]' <> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}' <> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

SELECT tfloat '{1@2001-01-01, 1@2001-01-02}' = tfloat '{[1@2001-01-01], [1@2001-01-02]}';

-------------------------------------------------------------------------------

SELECT hash(tbool 't@2001-01-01');
SELECT hash(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}');
SELECT hash(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]');
SELECT hash(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}');
SELECT hash(tint '1@2001-01-01');
SELECT hash(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT hash(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT hash(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT hash(tbigint '1@2001-01-01');
SELECT hash(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}');
SELECT hash(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]');
SELECT hash(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}');
SELECT hash(tfloat '1.5@2001-01-01');
SELECT hash(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}');
SELECT hash(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]');
SELECT hash(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}');
SELECT hash(ttext 'AAA@2001-01-01');
SELECT hash(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}');
SELECT hash(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]');
SELECT hash(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}');

SELECT hashExtended(tint '1@2001-01-01', 1);
SELECT hashExtended(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 1);
SELECT hashExtended(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 1);
SELECT hashExtended(tint '{[1@2001-01-01, 2@2001-01-02],[3@2001-01-04, 3@2001-01-05]}', 1);
SELECT hashExtended(ttext '[AAA@2001-01-01, BBB@2001-01-02]', 1);
-- Equal values hash equal; the seed changes the hash
SELECT hashExtended(tint '1@2001-01-01', 1) = hashExtended(tint '1@2001-01-01', 1);
SELECT hashExtended(tint '1@2001-01-01', 1) <> hashExtended(tint '1@2001-01-01', 2);

------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- unnest: one row per DISTINCT value, in base type order
-------------------------------------------------------------------------------

-- unnest names the distinct values of a temporal value and the time it holds
-- each. The values are fed in unordered and with repeats, so a row set that
-- comes back ordered, one row per value, states the order and the
-- distinctness rather than inheriting them from the input. Only a case that
-- reads the values can see this: a COUNT over a table cannot.

-- Discrete sequence, values fed 5, 2, 9, 2
SELECT (rec).value FROM (SELECT unnest(tint '{5@2001-01-01, 2@2001-01-02,
  9@2001-01-03, 2@2001-01-04}') AS rec) AS t;

-- The repeated value is named once, and carries BOTH of its times
SELECT (rec).value, (rec).time FROM (SELECT unnest(tint '{5@2001-01-01,
  2@2001-01-02, 9@2001-01-03, 2@2001-01-04}') AS rec) AS t;

-- Step sequence, values fed 7, 3, 7, 1 across two composing sequences
SELECT (rec).value FROM (SELECT unnest(tint 'Interp=Step;{[7@2001-01-01,
  3@2001-01-02], [7@2001-01-03, 1@2001-01-04]}') AS rec) AS t;

-- A temporal instant names its single value
SELECT (rec).value FROM (SELECT unnest(tint '5@2001-01-01') AS rec) AS t;

-- Float ordering is the base type's, not the textual one
SELECT (rec).value FROM (SELECT unnest(tfloat '{10@2001-01-01, 9.5@2001-01-02,
  10@2001-01-03, 2@2001-01-04}') AS rec) AS t;

-- Text ordering likewise
SELECT (rec).value FROM (SELECT unnest(ttext '{BBB@2001-01-01, AAA@2001-01-02,
  BBB@2001-01-03, CCC@2001-01-04}') AS rec) AS t;

-- Boolean ordering puts false before true, and the repeated true carries both
-- of its times
SELECT (rec).value, (rec).time FROM (SELECT unnest(tbool '{true@2001-01-01,
  false@2001-01-02, true@2001-01-03}') AS rec) AS t;

-------------------------------------------------------------------------------
-- Normalization removes an instant exactly where it lies on the line through
-- its neighbours, so a normalized sequence is its own normal form and a value
-- read back from its binary form is the value written

SELECT tfloat '[1@2001-01-01, 2@2001-01-03, 3@2001-01-05]';
SELECT tfloat '[0.25@2001-01-01, 0.5@2001-01-02, 1@2001-01-04]';
SELECT tfloat '[0.2@2001-01-02, 0.300001@2001-01-03, 0.5@2001-01-05, 1.8@2001-01-18]';
WITH s(temp) AS (
  SELECT tfloat '[0.2@2001-01-02, 0.300001@2001-01-03, 0.5@2001-01-05, 1.8@2001-01-18]' )
SELECT numInstants(temp), numInstants(tfloatFromBinary(asBinary(temp))),
  asBinary(tfloatFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;

-------------------------------------------------------------------------------
-- A restriction to a time returns its result in normal form, so the value
-- read back from its binary form is the value the restriction returns. The
-- value interpolated at 18:00 rounds to 1, which makes the instant at
-- 2001-01-02 redundant

WITH s(temp) AS (
  SELECT atTime(tfloat '[1.0000000000000002@2001-01-01, 1@2001-01-02, 1@2001-01-03]',
    tstzspan '[2001-01-01 18:00, 2001-01-03]') )
SELECT temp, asBinary(tfloatFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;
WITH s(temp) AS (
  SELECT minusTime(tfloat '[1.0000000000000002@2001-01-01, 1@2001-01-02, 1@2001-01-03]',
    timestamptz '2001-01-01 18:00') )
SELECT temp, asBinary(tfloatFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;
WITH s(temp) AS (
  SELECT minusTime(tfloat '[1.0000000000000002@2001-01-01, 1@2001-01-02, 1@2001-01-03]',
    tstzset '{2001-01-01 06:00, 2001-01-01 18:00}') )
SELECT temp, asBinary(tfloatFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;

-------------------------------------------------------------------------------
-- Values stored compressed out of line, of which only the header is read

-- A long sequence, and a sequence set made of two of them
CREATE TEMP TABLE tbl_tfloat_toast(k int, temp tfloat);
INSERT INTO tbl_tfloat_toast
SELECT 1, tfloatSeq(array_agg(tfloat((i * i) % 97,
  timestamptz '2001-01-01' + i * interval '1 minute') ORDER BY i), 'linear', false, true)
FROM generate_series(1, 5000) i;
INSERT INTO tbl_tfloat_toast
SELECT 2, merge(temp, shiftTime(temp, interval '10 days'))
FROM tbl_tfloat_toast WHERE k = 1;
SELECT k, pg_column_compression(temp) IS NOT NULL FROM tbl_tfloat_toast ORDER BY k;

-- Call each function that uses temporal_slice, so that the tests fail if one
-- of them reads past the header
SELECT k, tempSubtype(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, interp(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, lowerInc(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, upperInc(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, numSequences(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, startTimestamp(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, endTimestamp(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, timeSpan(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, valueSpan(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT k, tbox(temp) FROM tbl_tfloat_toast ORDER BY k;
SELECT extent(temp) FROM tbl_tfloat_toast;
DROP TABLE tbl_tfloat_toast;

-- The extent of the types without a value span is a time span
CREATE TEMP TABLE tbl_tbool_toast(temp tbool);
INSERT INTO tbl_tbool_toast
SELECT tboolSeq(array_agg(tbool(i % 2 = 0,
  timestamptz '2001-01-01' + i * interval '1 minute') ORDER BY i))
FROM generate_series(1, 5000) i;
SELECT pg_column_compression(temp) IS NOT NULL FROM tbl_tbool_toast;

SELECT extent(temp) FROM tbl_tbool_toast;
DROP TABLE tbl_tbool_toast;

-- A zero is stored as 0, never as -0, whether it is read from a text or is the
-- answer of a function of PostgreSQL or of MobilityDB, so that two equal values
-- are one value to what reads their bytes
SELECT tfloat '-0@2001-01-01', floatspan '[-0, 1]', floatset '{-0, 1}',
  tbox 'TBOXFLOAT X([-0, 1])';
SELECT tfloat(float '-0', timestamptz '2001-01-01'), span(float '-0', 1.0),
  set(ARRAY[float '-0', 1.0]);
SELECT tfloat '[-1@2001-01-01, 1@2001-01-02]' * float '0',
  round(tfloat '-0.3@2001-01-01', 0);
SELECT COUNT(DISTINCT t) FROM (VALUES (tfloat '-0@2001-01-01'),
  (tfloat '0@2001-01-01')) v(t);
SELECT t, COUNT(*) FROM (VALUES (tfloat '-0@2001-01-01'),
  (tfloat '0@2001-01-01')) v(t) GROUP BY t;
SELECT bool_and(temporal_send(t) = temporal_send(tfloat '0@2001-01-01'))
FROM (VALUES (tfloat '-0@2001-01-01'),
  (tfloat(float '-0', timestamptz '2001-01-01')),
  (tfloat '-1@2001-01-01' * float '0')) v(t);
CREATE TEMP TABLE tbl_tfloat_zero(t tfloat PRIMARY KEY);
INSERT INTO tbl_tfloat_zero VALUES (tfloat '0@2001-01-01');
INSERT INTO tbl_tfloat_zero VALUES (tfloat '-0@2001-01-01')
  ON CONFLICT DO NOTHING;
SELECT COUNT(*) FROM tbl_tfloat_zero;
DROP TABLE tbl_tfloat_zero;

-------------------------------------------------------------------------------
