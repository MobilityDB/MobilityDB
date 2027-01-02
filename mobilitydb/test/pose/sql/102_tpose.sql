-------------------------------------------------------------------------------
-- Input
-------------------------------------------------------------------------------

SELECT asText(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT asText(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT asText(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT asText(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');
SELECT asText(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT asText(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }');

SELECT asText(tpose '  Pose (  Point(1 1)  ,   0.5  )  @  2001-01-01  ');
SELECT asText(tpose '  {  Pose( Point(1 1) , 0.3 ) @ 2001-01-01  , Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5) @  2001-01-03   }   ');
SELECT asText(tpose '  [  Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT asText(tpose '  {  [  Pose(Point(1 1), 0.2)@2001-01-01 ,  Pose  (  Point(1 1) , 0.4 ) @2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

-- Normalization
SELECT asText(tpose '[Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT asText(tpose '{[Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05, Pose(Point(2 2), 0.6)@2001-01-06]}');

-------------------------------------------------------------------------------
-- Input/output in WKT, WKB and HexWKB representation
-------------------------------------------------------------------------------

SELECT asText(tpose 'Pose(Point(1 1), 0.123456789)@2001-01-01', 6);
SELECT asText(tpose '{Pose(Point(1 1), 0.123456789)@2001-01-01, Pose(Point(1 1), 0.523456789)@2001-01-02, Pose(Point(1 1), 0.123456789)@2001-01-03}', 6);
SELECT asText(tpose '[Pose(Point(1 1), 0.123456789)@2001-01-01, Pose(Point(1 1), 0.523456789)@2001-01-02, Pose(Point(1 1), 0.123456789)@2001-01-03]', 6);
SELECT asText(tpose '{[Pose(Point(1 1), 0.123456789)@2001-01-01, Pose(Point(1 1), 0.523456789)@2001-01-02, Pose(Point(1 1), 0.123456789)@2001-01-03],[Pose(Point(2 2), 0.723456789)@2001-01-04, Pose(Point(2 2), 0.723456789)@2001-01-05]}', 6);
SELECT asText(tpose 'Interp=Step;[Pose(Point(1 1), 0.123456789)@2001-01-01, Pose(Point(1 1), 0.523456789)@2001-01-02, Pose(Point(1 1), 0.123456789)@2001-01-03]', 6);
SELECT asText(tpose 'Interp=Step;{[Pose(Point(1 1), 0.123456789)@2001-01-01, Pose(Point(1 1), 0.523456789)@2001-01-02, Pose(Point(1 1), 0.123456789)@2001-01-03],[Pose(Point(2 2), 0.723456789)@2001-01-04, Pose(Point(2 2), 0.723456789)@2001-01-05]}', 6);

-------------------------------------------------------------------------------
-- Maximum decimal digits

SELECT asText(tposeFromBinary(asBinary(tpose 'Pose(Point(1 1), 0.5)@2001-01-01')));
SELECT asText(tposeFromBinary(asBinary(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}')));
SELECT asText(tposeFromBinary(asBinary(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]')));
SELECT asText(tposeFromBinary(asBinary(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}')));
SELECT asText(tposeFromBinary(asBinary(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]')));
SELECT asText(tposeFromBinary(asBinary(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }')));

SELECT asText(tposeFromBinary(asBinary(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 'NDR')));
SELECT asText(tposeFromBinary(asBinary(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 'NDR')));
SELECT asText(tposeFromBinary(asBinary(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'NDR')));
SELECT asText(tposeFromBinary(asBinary(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 'NDR')));
SELECT asText(tposeFromBinary(asBinary(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'NDR')));
SELECT asText(tposeFromBinary(asBinary(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }', 'NDR')));

SELECT asText(tposeFromBinary(asBinary(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 'XDR')));
SELECT asText(tposeFromBinary(asBinary(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 'XDR')));
SELECT asText(tposeFromBinary(asBinary(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'XDR')));
SELECT asText(tposeFromBinary(asBinary(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 'XDR')));
SELECT asText(tposeFromBinary(asBinary(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'XDR')));
SELECT asText(tposeFromBinary(asBinary(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }', 'XDR')));

-------------------------------------------------------------------------------

SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Pose(Point(1 1), 0.5)@2001-01-01')));
SELECT asText(tposeFromHexWKB(asHexWKB(tpose 'Pose(Point(1 1), 0.5)@2001-01-01')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]')));
-- The container states the SRID once, for its components too
SELECT asEWKB(tpose 'SRID=7844;Pose(Point(1 2),1)@2001-01-01');
SELECT asHexEWKB(tpose 'SRID=3812;Pose(Point(1 2),1)@2001-01-01');
-- A component that states the SRID of its container again reads back
SELECT asEWKT(tposeFromHexEWKB('01380041E40E000041E40E0000000000000000F03F0000000000000040000000000000F03F009C57D3C11C0000'));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }')));

SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 'NDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 'NDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'NDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 'NDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'NDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }', 'NDR')));

SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 'XDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 'XDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'XDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 'XDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'XDR')));
SELECT asText(tposeFromHexEWKB(asHexEWKB(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }', 'XDR')));

SELECT asText(tposeFromHexEWKB(asHexWKB(tpose 'Pose(Point(1 1), 0.5)@2001-01-01')));
SELECT asText(tposeFromHexEWKB(asHexWKB(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}')));
SELECT asText(tposeFromHexEWKB(asHexWKB(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]')));
SELECT asText(tposeFromHexEWKB(asHexWKB(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}')));
SELECT asText(tposeFromHexEWKB(asHexWKB(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]')));
SELECT asText(tposeFromHexEWKB(asHexWKB(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }')));

SELECT asText(tposeFromHexEWKB(asHexWKB(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 'NDR')));
SELECT asText(tposeFromHexEWKB(asHexWKB(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 'XDR')));

-------------------------------------------------------------------------------
-- Constructors
-------------------------------------------------------------------------------

SELECT asText(tpose('Pose(Point(1 1),0)'::pose, '2012-01-01'::timestamp));

SELECT asText(tposeSeq(ARRAY['Pose(Point(1 1),0)@2012-01-01'::tpose, 'Pose(Point(2 2),1)@2012-02-01'::tpose], 'discrete'));

SELECT asText(tposeSeq(ARRAY['Pose(Point(1 1),0)@2012-01-01'::tpose, 'Pose(Point(1 1),1)@2012-02-01'::tpose], 'linear', true, false));

SELECT asText(tposeSeqSet(ARRAY[tpose '[Pose(Point(1 1),0)@2012-01-01, Pose(Point(1 1),1)@2012-02-01]', '[Pose(Point(2 2),0)@2012-03-01, Pose(Point(2 2),1)@2012-04-01]']));

-- From a temporal point and a temporal float: the result carries the point the
-- trajectory holds at each instant and the float as the rotation theta, over the
-- intersection of the two time frames.
SELECT asText(tpose(tgeompoint '[POINT(1 1)@2001-01-01, POINT(2 2)@2001-01-02)',
  tfloat '[1@2001-01-01, 2@2001-01-02)'));
SELECT asText(tpose(tgeompoint 'POINT(1 1)@2001-01-01', tfloat '1@2001-01-01'));

-- Time frames that do not intersect answer NULL
SELECT asText(tpose(tgeompoint '[POINT(1 1)@2001-01-01, POINT(2 2)@2001-01-02)',
  tfloat '[2@2001-01-03, 3@2001-01-04)')) IS NULL;

-- A partial overlap is restricted to the shared frame
SELECT asText(tpose(tgeompoint '[POINT(1 1)@2001-01-01, POINT(3 3)@2001-01-03]',
  tfloat '[1@2001-01-02, 3@2001-01-04]'));

-- A step float keeps its value while the point moves: the result starts a new
-- sequence where the float changes, and none where it repeats its value
SELECT asText(tpose(tgeompoint '[POINT(0 0)@2001-01-01, POINT(4 4)@2001-01-05]',
  tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 3@2001-01-05]'));
SELECT asText(tpose(tgeompoint '[POINT(0 0)@2001-01-01, POINT(4 4)@2001-01-05]',
  tfloat 'Interp=Step;[1@2001-01-01, 1@2001-01-03, 1@2001-01-05]'));
SELECT asText(tpose(tgeompoint '{[POINT(0 0)@2001-01-01, POINT(2 2)@2001-01-03], [POINT(4 4)@2001-01-04, POINT(6 6)@2001-01-05]}',
  tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 2@2001-01-05]'));
SELECT asText(tpose(tgeompoint 'Interp=Step;[POINT(0 0)@2001-01-01, POINT(4 4)@2001-01-05]',
  tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 3@2001-01-05]'));
SELECT asText(atTime(tpose(tgeompoint '[POINT(0 0)@2001-01-01, POINT(4 4)@2001-01-05]',
  tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 3@2001-01-05]'), timestamptz '2001-01-02'));

-- The point must be 2D: a Z point resolves against the one declared overload
-- and meets the kernel's own guard. A tgeogpoint argument is refused one layer
-- lower, by PostgreSQL's overload resolution, whose message the suite does not
-- state anywhere because it moves between server versions.
SELECT asText(tpose(tgeompoint 'POINT Z(1 1 1)@2001-01-01', tfloat '1@2001-01-01'));

-------------------------------------------------------------------------------
-- Transformation functions
-------------------------------------------------------------------------------

SELECT asText(tposeInst(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(setInterp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 'discrete'));
SELECT asText(tposeSeq(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(tposeSeqSet(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));

SELECT asText(tposeInst(tpose '{Pose(Point(1 1), 0.3)@2001-01-01}'));
SELECT asText(setInterp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 'discrete'));
SELECT asText(tposeSeq(tpose '{Pose(Point(1 1), 0.3)@2001-01-01}'));
SELECT asText(tposeSeqSet(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'));

SELECT asText(tposeInst(tpose '[Pose(Point(1 1), 0.3)@2001-01-01]'));
SELECT asText(setInterp(tpose '[Pose(Point(1 1), 0.3)@2001-01-01]', 'discrete'));
SELECT asText(tposeSeq(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));
SELECT asText(tposeSeqSet(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));

SELECT asText(tposeInst(tpose '{[Pose(Point(1 1), 0.3)@2001-01-01]}'));
SELECT asText(setInterp(tpose '{[Pose(Point(1 1), 0.3)@2001-01-01], [Pose(Point(2 2), 0.6)@2001-01-04]}', 'discrete'));
SELECT asText(tposeSeq(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]}'));
SELECT asText(tposeSeqSet(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT asText(setInterp(tpose 'Interp=Step;[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 'linear'));
SELECT asText(setInterp(tpose 'Interp=Step;{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 'linear'));

SELECT asText(round(tpose '{[Pose(Point(1 1), 0.123456789)@2012-01-01, Pose(Point(1 1), 0.5)@2012-01-02)}', 6));

-------------------------------------------------------------------------------
-- Append functions
-------------------------------------------------------------------------------

SELECT asText(appendInstant(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tpose 'Pose(Point(1 1), 0.7)@2001-01-02'));
SELECT asText(appendInstant(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tpose 'Pose(Point(1 1), 0.7)@2001-01-04'));
SELECT asText(appendInstant(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tpose 'Pose(Point(1 1), 0.7)@2001-01-04'));
SELECT asText(appendInstant(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }', tpose 'Pose(Point(2 2), 0.7)@2001-01-06'));
-- The aggregate starts a sequence where consecutive poses lie farther apart
-- than the maximum distance; a rotation in place moves no position
SELECT asText(appendInstant(inst, 'linear', 10.0, interval '2 days')) FROM (VALUES
  (tpose 'Pose(Point(0 0), 0)@2001-01-01'), (tpose 'Pose(Point(3 4), 0)@2001-01-02'),
  (tpose 'Pose(Point(30 40), 0)@2001-01-03')) t(inst);
SELECT asText(appendInstant(inst, 'linear', 10.0, interval '2 days')) FROM (VALUES
  (tpose 'Pose(Point(0 0), 0)@2001-01-01'), (tpose 'Pose(Point(0 0), 3)@2001-01-02')) t(inst);

-------------------------------------------------------------------------------

SELECT asText(appendSequence(tpose '{Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(2 2), 0.4)@2001-01-02}', tpose '{Pose(Point(3 3), 0.6)@2001-01-03}'));
SELECT asText(appendSequence(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02]', tpose '[Pose(Point(1 1), 0.6)@2001-01-03]'));

-------------------------------------------------------------------------------
-- Cast functions
-------------------------------------------------------------------------------

SELECT asText(round(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'::tgeompoint, 6));
SELECT asText(round(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'::tgeompoint, 6));
SELECT asText(round(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'::tgeompoint, 6));
SELECT asText(round(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }'::tgeompoint, 6));

-- The temporal point a temporal pose is cast to has at every instant the
-- position of the pose, between its instants included, in 2D and 3D
SELECT ST_AsText(point(valueAtTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', '2001-01-01'))) =
  ST_AsText(valueAtTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'::tgeompoint, '2001-01-01'));
SELECT ST_AsText(point(valueAtTimestamp(tpose '[Pose(Point(0 0), 0)@2001-01-01, Pose(Point(2 2), 0.5)@2001-01-03]', '2001-01-02'))) =
  ST_AsText(valueAtTimestamp(tpose '[Pose(Point(0 0), 0)@2001-01-01, Pose(Point(2 2), 0.5)@2001-01-03]'::tgeompoint, '2001-01-02'));
SELECT ST_AsText(point(valueAtTimestamp(tpose '[Pose(Point(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point(2 2 2), 0.7071067811865476, 0, 0, 0.7071067811865475)@2001-01-03]', '2001-01-02'))) =
  ST_AsText(valueAtTimestamp(tpose '[Pose(Point(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point(2 2 2), 0.7071067811865476, 0, 0, 0.7071067811865475)@2001-01-03]'::tgeompoint, '2001-01-02'));

-- A 3D pose turns about one axis at one rate at every angle: a quarter of
-- the way through a turn of 0.02 radians about Z it has turned by 0.005, the
-- quaternion (cos 0.0025, 0, 0, sin 0.0025), within 1e-12 radians, as through
-- a turn of 1 radian
SELECT abs(2 * atan2((q).Z, (q).W) - 0.005) < 1e-12 FROM (SELECT quaternion(valueAtTimestamp(tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(0 0 0), 0.9999500004166653, 0, 0, 0.009999833334166664)@2001-01-05]', '2001-01-02')) AS q) t;
SELECT abs(2 * atan2((q).Z, (q).W) - 0.25) < 1e-12 FROM (SELECT quaternion(valueAtTimestamp(tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(0 0 0), 0.8775825618903728, 0, 0, 0.479425538604203)@2001-01-05]', '2001-01-02')) AS q) t;
-- A half turn about X: the pose turned by a quarter turn lies on the segment
-- halfway, at rest and moving, and nowhere else; the segment turns by pi
SELECT tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(0 0 0), 0, 1, 0, 0)@2001-01-03]' ?= pose 'Pose(Point Z(0 0 0), 0.7071067811865476, 0.7071067811865476, 0, 0)';
SELECT tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(2 0 0), 0, 1, 0, 0)@2001-01-03]' ?= pose 'Pose(Point Z(1 0 0), 0.7071067811865476, 0.7071067811865476, 0, 0)';
SELECT tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(2 0 0), 0, 1, 0, 0)@2001-01-03]' ?= pose 'Pose(Point Z(0.5 0 0), 0.7071067811865476, 0.7071067811865476, 0, 0)';
SELECT startValue(angularSpeed(tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(0 0 0), 0, 1, 0, 0)@2001-01-01 00:00:01]')) = pi();
-- A quarter turn in two days turns at pi / 2 / 172800 radians per second
SELECT asText(angularSpeed(tpose '[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,
  Pose(Point(0 0 0),0.7071067811865476,0,0,0.7071067811865476)@2001-01-03]'), 8);

SELECT round(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'::tfloat, 6);
SELECT round(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'::tfloat, 6);
SELECT round(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'::tfloat, 6);
SELECT round(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }'::tfloat, 6);

-- SELECT asText(round((tpose 'Pose(Point(1 1), 0.5)@2001-01-01'::tgeompoint)::tpose, 6));
-- SELECT asText(round((tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'::tgeompoint)::tpose, 6));
-- SELECT asText(round((tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'::tgeompoint)::tpose, 6));
-- SELECT asText(round((tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05] }'::tgeompoint)::tpose, 6));
-- NULL
-- SELECT asText(tgeompoint 'SRID=5676;Point(-1 -1)@2001-01-01'::tpose;
-- SELECT asText(tgeompoint 'SRID=5676;{POINT(48.7186629128278 77.7640705101509)@2001-01-01, POINT(48.71 77.76)@2001-01-02}'::tpose;
-- SELECT asText(tgeompoint 'SRID=5676;[POINT(48.7186629128278 77.7640705101509)@2001-01-01, POINT(48.71 77.76)@2001-01-02]'::tpose;
-- SELECT asText(tgeompoint 'SRID=5676;{[POINT(62.7866330839742 80.1435561997142)@2001-01-01, POINT(62.7866330839742 80.1435561997142)@2001-01-02],[POINT(48.7186629128278 77.7640705101509)@2001-01-03, POINT(48.71 77.76)@2001-01-04]}'::tpose;

-------------------------------------------------------------------------------
-- Accessor Functions
-------------------------------------------------------------------------------

SELECT tempSubtype(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT tempBasetype(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT tempSubtype(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT tempSubtype(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT tempSubtype(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT memSize(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT memSize(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT memSize(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT memSize(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

-- The orientation channel of a temporal pose. A 2D pose interpolates its
-- stored angle linearly and that angle is its yaw, so a linear 2D temporal
-- pose projects to a linear temporal float. A 3D pose interpolates by SLERP,
-- whose Tait-Bryan decomposition is not linear in time, so it projects to a
-- step function.
SELECT asText(yaw(tpose '[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02]'));
SELECT asText(pitch(tpose '[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02]'));
SELECT asText(roll(tpose '[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02]'));
SELECT asText(round(yaw(tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(1 1 1), 0.5, 0.5, 0.5, 0.5)@2001-01-02]'), 6));

SELECT asText(getValue(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));

SELECT asText(getValues(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(getValues(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'));
SELECT asText(getValues(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));
SELECT asText(getValues(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT getTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT getTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT getTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT getTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT timeSpan(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT timeSpan(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT timeSpan(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT timeSpan(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT duration(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', true);
SELECT duration(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', true);
SELECT duration(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', true);
SELECT duration(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', true);

SELECT duration(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT duration(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT duration(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT duration(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT getTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');

-- A place visited again stands once
SELECT asText(points(tpose '{Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 5),0)@2001-01-02, Pose(Point(0 0),0)@2001-01-03, Pose(Point(3 3),0)@2001-01-04}'));
SELECT asText(points(tpose '{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 5),0)@2001-01-02], [Pose(Point(0 0),0)@2001-01-03, Pose(Point(3 3),0)@2001-01-04]}'));

-------------------------------------------------------------------------------
-- Shift and scale functions
-------------------------------------------------------------------------------

SELECT asText(shiftTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', '5 min'));
SELECT asText(shiftTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', '5 min'));
SELECT asText(shiftTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', '5 min'));
SELECT asText(shiftTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', '5 min'));

SELECT asText(scaleTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', '1 day'));
SELECT asText(scaleTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', '1 day'));
SELECT asText(scaleTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', '1 day'));
SELECT asText(scaleTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', '1 day'));

-------------------------------------------------------------------------------
-- Ever/always comparison functions
-------------------------------------------------------------------------------

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' ?= pose 'Pose(Point(1 1), 0.5)';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' ?= pose 'Pose(Point(1 1), 0.5)';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' ?= pose 'Pose(Point(1 1), 0.5)';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' ?= pose 'Pose(Point(1 1), 0.5)';

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' %= pose 'Pose(Point(1 1), 0.5)';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' %= pose 'Pose(Point(1 1), 0.5)';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' %= pose 'Pose(Point(1 1), 0.5)';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' %= pose 'Pose(Point(1 1), 0.5)';

SELECT asText(shiftTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', '1 year'::interval));
SELECT asText(shiftTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', '1 year'::interval));
SELECT asText(shiftTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', '1 year'::interval));
SELECT asText(shiftTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', '1 year'::interval));

SELECT asText(startValue(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(startValue(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'));
SELECT asText(startValue(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));
SELECT asText(startValue(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT asText(endValue(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(endValue(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'));
SELECT asText(endValue(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));
SELECT asText(endValue(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT asText(valueN(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 1));
SELECT asText(valueN(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 1));
SELECT asText(valueN(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 1));
SELECT asText(valueN(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 1));

SELECT numInstants(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT numInstants(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT numInstants(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT numInstants(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');
-- A pose sequence drops a middle instant where its angle turns uniformly
-- onto it, across the cut of the angles too
SELECT numInstants(tpose '[Pose(Point(0 0), 0.25)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(2 2), 0.75)@2001-01-03]');
SELECT numInstants(tpose '[Pose(Point(0 0), 3)@2001-01-01, Pose(Point(1 1), -3.1415926535897931)@2001-01-02, Pose(Point(2 2), -3)@2001-01-03]');
-- A uniform rotation of more than half a turn is stated by its minimal equal
-- split, whatever instants record it
SELECT asText(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), -0.125)@2001-01-01 00:00:02.875, Pose(Point(0 0), 3)@2001-01-01 00:00:06]', 6);
SELECT asText(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), -2)@2001-01-01 00:00:01, Pose(Point(0 0), 1)@2001-01-01 00:00:04, Pose(Point(0 0), 3)@2001-01-01 00:00:06]', 6);
SELECT tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), -0.125)@2001-01-01 00:00:02.875, Pose(Point(0 0), 3)@2001-01-01 00:00:06]' =
  tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), 0)@2001-01-01 00:00:03, Pose(Point(0 0), 3)@2001-01-01 00:00:06]';
-- Across the cut of the angles, -2.2831853071795862 being 4 - 2 pi in doubles
SELECT asText(tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(0 0), 1)@2001-01-01 00:00:01, Pose(Point(0 0), -2.2831853071795862)@2001-01-01 00:00:04]', 6);
WITH t(a, b) AS (SELECT
  tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(0 0), 2)@2001-01-01 00:00:02, Pose(Point(0 0), -2.2831853071795862)@2001-01-01 00:00:04]',
  tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(0 0), 1)@2001-01-01 00:00:01, Pose(Point(0 0), -2.2831853071795862)@2001-01-01 00:00:04]')
SELECT a = b, hash(a) = hash(b), cmp(a, b) FROM t;
-- -2.2832 is not 4 - 2 pi, so the two recordings turn at different rates and
-- state different functions of time
WITH t(a, b) AS (SELECT
  tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(0 0), 2)@2001-01-01 00:00:02, Pose(Point(0 0), -2.2832)@2001-01-01 00:00:04]',
  tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(0 0), 1)@2001-01-01 00:00:01, Pose(Point(0 0), -2.2832)@2001-01-01 00:00:04]')
SELECT a = b, numInstants(a), numInstants(b) FROM t;
-- The position moves with the angle, and a rotation of more than a turn is
-- split in three, each instant dated to the nearest microsecond
SELECT asText(tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(2 4), 2)@2001-01-01 00:00:02, Pose(Point(4 8), -2.2831853071795862)@2001-01-01 00:00:04, Pose(Point(6 12), -0.28318530717958623)@2001-01-01 00:00:06, Pose(Point(8 16), 1.7168146928204138)@2001-01-01 00:00:08]', 6);
-- A middle instant half a microsecond from two is dated to the even one
SELECT asText(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), -1)@2001-01-01 00:00:00.000001, Pose(Point(0 0), 1)@2001-01-01 00:00:00.000002, Pose(Point(0 0), 3)@2001-01-01 00:00:00.000003]', 6);
-- A segment that turns by more than half a turn turns the other way round,
-- so it does not continue the rotation before it
SELECT numInstants(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), -1)@2001-01-01 00:00:01, Pose(Point(0 0), 3)@2001-01-01 00:00:03]');
-- The split is its own normal form
WITH t(a) AS (SELECT tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(2 4), 2)@2001-01-01 00:00:02, Pose(Point(4 8), -2.2831853071795862)@2001-01-01 00:00:04, Pose(Point(6 12), -0.28318530717958623)@2001-01-01 00:00:06, Pose(Point(8 16), 1.7168146928204138)@2001-01-01 00:00:08]')
SELECT tposeFromHexEWKB(asHexEWKB(a)) = a, asHexEWKB(tposeFromHexEWKB(asHexEWKB(a))) = asHexEWKB(a) FROM t;
-- A rotation that turns at two rates keeps the instant between them
SELECT numInstants(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), 0)@2001-01-01 00:00:02, Pose(Point(0 0), 3)@2001-01-01 00:00:06]');
-- A restriction, a merge and an append state the split of what they return
SELECT asText(atTime(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), 0)@2001-01-01 00:00:03, Pose(Point(0 0), 3)@2001-01-01 00:00:06]', tstzspan '[2001-01-01 00:00:01, 2001-01-01 00:00:06]'), 6);
SELECT asText(merge(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), -1)@2001-01-01 00:00:02]', tpose '[Pose(Point(0 0), -1)@2001-01-01 00:00:02, Pose(Point(0 0), 1)@2001-01-01 00:00:04, Pose(Point(0 0), 3)@2001-01-01 00:00:06]'), 6);
SELECT asText(appendInstant(tpose '[Pose(Point(0 0), -3)@2001-01-01 00:00:00, Pose(Point(0 0), -1)@2001-01-01 00:00:02, Pose(Point(0 0), 1)@2001-01-01 00:00:04]', tpose 'Pose(Point(0 0), 3)@2001-01-01 00:00:06'), 6);
-- A rotation of exactly a whole turn in steps of half a turn is split in three
SELECT asText(tpose '[Pose(Point(0 0), 0)@2001-01-01 00:00:00, Pose(Point(0 0), 3.141592653589793)@2001-01-01 00:00:01, Pose(Point(0 0), 0)@2001-01-01 00:00:02]', 6);
-- In 3D, three quarter turns about Z in steps of a quarter turn are split
-- in two, the middle pose turned by 135 degrees, as the recording of that
-- split states it
SELECT asText(tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(1 0 0), 0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:01, Pose(Point Z(2 0 0), 0, 0, 0, 1)@2001-01-01 00:00:02, Pose(Point Z(3 0 0), -0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:03]', 6);
SELECT tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(1 0 0), 0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:01, Pose(Point Z(2 0 0), 0, 0, 0, 1)@2001-01-01 00:00:02, Pose(Point Z(3 0 0), -0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:03]' =
  tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(1.5 0 0), 0.3826834323650898, 0, 0, 0.9238795325112867)@2001-01-01 00:00:01.5, Pose(Point Z(3 0 0), -0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:03]';
-- A whole turn about Z in steps of a quarter turn is split in three, each
-- instant dated to the nearest microsecond
SELECT asText(tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(0 0 0), 0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:01, Pose(Point Z(0 0 0), 0, 0, 0, 1)@2001-01-01 00:00:02, Pose(Point Z(0 0 0), -0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:03, Pose(Point Z(0 0 0), -1, 0, 0, 0)@2001-01-01 00:00:04]', 6);
-- A rotation that changes its axis keeps its instants
SELECT numInstants(tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(0 0 0), 0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:01, Pose(Point Z(0 0 0), 0.5, 0.5, -0.5, 0.5)@2001-01-01 00:00:02]');
-- The same three quarter turns with a middle instant recorded at another
-- moment are stored alike
SELECT tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(1 0 0), 0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:01, Pose(Point Z(2 0 0), 0, 0, 0, 1)@2001-01-01 00:00:02, Pose(Point Z(3 0 0), -0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:03]' =
  tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(2 0 0), 0, 0, 0, 1)@2001-01-01 00:00:02, Pose(Point Z(3 0 0), -0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:03]';
-- One and a half turns about Z in steps of a quarter turn are split in four,
-- a component of the middle pose exactly 0
SELECT asText(tpose '[Pose(Point Z(0 0 0), 0.5, 0.5, 0.5, 0.5)@2001-01-01 00:00:00, Pose(Point Z(0 0 0), 0, 0, 0.7071067811865476, 0.7071067811865476)@2001-01-01 00:00:01, Pose(Point Z(0 0 0), -0.5000000000000001, -0.5000000000000001, 0.5000000000000001, 0.5000000000000001)@2001-01-01 00:00:02, Pose(Point Z(0 0 0), -0.7071067811865477, -0.7071067811865477, 0, 0)@2001-01-01 00:00:03, Pose(Point Z(0 0 0), -0.5000000000000001, -0.5000000000000001, -0.5000000000000001, -0.5000000000000001)@2001-01-01 00:00:04, Pose(Point Z(0 0 0), 0, 0, -0.7071067811865477, -0.7071067811865477)@2001-01-01 00:00:05, Pose(Point Z(0 0 0), 0.5000000000000001, 0.5000000000000001, -0.5000000000000001, -0.5000000000000001)@2001-01-01 00:00:06]', 6);
-- Two thirds of a turn about Y whose middle pose is recorded a rounding away
-- from the double nearest it are stored alike, two components of the middle
-- pose exactly 0 at an angle that is no rational number of degrees
SELECT tpose '[Pose(Point Z(0 0 0), 0.35355339059327384, 0.35355339059327384, -0.6123724356957946, 0.6123724356957946)@2001-01-01 00:00:00, Pose(Point Z(0 0 0), 0.7071067811865477, 0.7071067811865477, 0, 0)@2001-01-01 00:00:01, Pose(Point Z(0 0 0), 0.35355339059327384, 0.35355339059327384, 0.6123724356957946, -0.6123724356957946)@2001-01-01 00:00:02]' =
  tpose '[Pose(Point Z(0 0 0), 0.35355339059327384, 0.35355339059327384, -0.6123724356957946, 0.6123724356957946)@2001-01-01 00:00:00, Pose(Point Z(0 0 0), 0.7071067811865476, 0.7071067811865476, 0, 0)@2001-01-01 00:00:01, Pose(Point Z(0 0 0), 0.35355339059327384, 0.35355339059327384, 0.6123724356957946, -0.6123724356957946)@2001-01-01 00:00:02]';
-- The 3D split is its own normal form
WITH t(a) AS (SELECT tpose '[Pose(Point Z(0 0 0), 1, 0, 0, 0)@2001-01-01 00:00:00, Pose(Point Z(0 0 0), 0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:01, Pose(Point Z(0 0 0), 0, 0, 0, 1)@2001-01-01 00:00:02, Pose(Point Z(0 0 0), -0.7071067811865476, 0, 0, 0.7071067811865476)@2001-01-01 00:00:03, Pose(Point Z(0 0 0), -1, 0, 0, 0)@2001-01-01 00:00:04]')
SELECT tposeFromHexEWKB(asHexEWKB(a)) = a, asHexEWKB(tposeFromHexEWKB(asHexEWKB(a))) = asHexEWKB(a), numInstants(a) FROM t;

SELECT asText(startInstant(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(startInstant(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'));
SELECT asText(startInstant(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));
SELECT asText(startInstant(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT asText(endInstant(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(endInstant(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'));
SELECT asText(endInstant(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));
SELECT asText(endInstant(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT asText(instantN(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 1));
SELECT asText(instantN(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 1));
SELECT asText(instantN(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 1));
SELECT asText(instantN(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 1));

SELECT asText(instants(tpose 'Pose(Point(1 1), 0.5)@2001-01-01'));
SELECT asText(instants(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}'));
SELECT asText(instants(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]'));
SELECT asText(instants(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT numTimestamps(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT numTimestamps(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT numTimestamps(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT numTimestamps(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT startTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT startTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT startTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT startTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT endTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT endTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT endTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT endTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT timestampN(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 1);
SELECT timestampN(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 1);
SELECT timestampN(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 1);
SELECT timestampN(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 1);

SELECT timestamps(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT timestamps(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT timestamps(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT timestamps(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT numSequences(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');
SELECT asText(startSequence(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));
SELECT asText(endSequence(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));
SELECT asText(sequenceN(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 1));
SELECT asText(sequences(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}'));

SELECT startTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT startTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT startTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT startTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT endTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT endTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT endTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT endTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

SELECT timestampN(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 1);
SELECT timestampN(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', 1);
SELECT timestampN(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 1);
SELECT timestampN(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', 1);

SELECT timestamps(tpose 'Pose(Point(1 1), 0.5)@2001-01-01');
SELECT timestamps(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}');
SELECT timestamps(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT timestamps(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}');

-------------------------------------------------------------------------------
-- Restriction Functions
-------------------------------------------------------------------------------

SELECT asText(atValue(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', pose 'Pose(Point(1 1), 0.5)'));
SELECT asText(atValue(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', pose 'Pose(Point(1 1), 0.5)'));
SELECT asText(atValue(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', pose 'Pose(Point(1 1), 0.5)'));
SELECT asText(atValue(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', pose 'Pose(Point(1 1), 0.5)'));

SELECT asText(minusValue(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', pose 'Pose(Point(1 1), 0.5)'));
SELECT asText(minusValue(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', pose 'Pose(Point(1 1), 0.5)'));
SELECT asText(minusValue(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', pose 'Pose(Point(1 1), 0.5)'));
SELECT asText(minusValue(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', pose 'Pose(Point(1 1), 0.5)'));

SELECT asText(atValues(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', poseset '{"Pose(Point(1 1), 0.5)"}'));
SELECT asText(atValues(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', poseset '{"Pose(Point(1 1), 0.5)"}'));
SELECT asText(atValues(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', poseset '{"Pose(Point(1 1), 0.5)"}'));
SELECT asText(atValues(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', poseset '{"Pose(Point(1 1), 0.5)"}'));

-- A segment whose angles differ by pi in doubles and by more than pi exactly
-- turns clockwise, the shorter way: its value at its middle instant lies past
-- the cut of the angles, and the restriction to that value finds that instant,
-- and to the opposite angle finds none
WITH t(tp) AS (SELECT tpose '[Pose(Point(0 0), -2.193779340387185)@2001-01-01 00:00:00, Pose(Point(0 0), 0.9478133132026084)@2001-01-01 00:00:02]')
SELECT asText(valueAtTimestamp(tp, '2001-01-01 00:00:01'), 6),
  asText(atValue(tp, valueAtTimestamp(tp, '2001-01-01 00:00:01'))) IS NOT NULL,
  atValue(tp, pose 'Pose(Point(0 0), -0.62298301359228825)') IS NULL
FROM t;

-- The instant a segment takes a pose is the microsecond nearest to the exact
-- one: the value a segment reads at 00:01 is taken at 00:01, though the
-- segment reaches it a fraction of a microsecond earlier, in 2D and in 3D
-- turning about Y at rest
WITH t(tp) AS (SELECT tpose '[Pose(Point(0 0), -1.536001909346121)@2001-01-01 00:00:00, Pose(Point(0 0), -2.299054179077613)@2001-01-01 00:00:02]')
SELECT asText(atValues(tp, set(valueAtTimestamp(tp, '2001-01-01 00:00:01'))), 6) FROM t;
WITH t(tp) AS (SELECT tpose '[Pose(Point(1 1 1), 0.9976541772363557, 0, 0.06845540623537405, 0)@2001-01-01 00:00:00, Pose(Point(1 1 1), 0.8374520127363257, 0, -0.546510865732674, 0)@2001-01-01 00:00:03]')
SELECT asText(atValues(tp, set(valueAtTimestamp(tp, '2001-01-01 00:00:01'))), 6) FROM t;
SELECT asText(minusValues(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', poseset '{"Pose(Point(1 1), 0.5)"}'));
SELECT asText(minusValues(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', poseset '{"Pose(Point(1 1), 0.5)"}'));
SELECT asText(minusValues(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', poseset '{"Pose(Point(1 1), 0.5)"}'));
SELECT asText(minusValues(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', poseset '{"Pose(Point(1 1), 0.5)"}'));

SELECT asText(atTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(atTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(atTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(atTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(valueAtTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', '2001-01-01'));
SELECT asText(valueAtTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', '2001-01-01'));
SELECT asText(valueAtTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', '2001-01-01'));
SELECT asText(valueAtTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', '2001-01-01'));

-- Between two instants the rotation is interpolated along the shorter arc:
-- in 2D from 3 to -3 radians through pi, in 3D by the spherical linear
-- interpolation of the quaternions, which keeps two equal rotations unchanged
-- and turns the quaternions (0.5, 0.866, 0, 0) and (0.5, -0.866, 0, 0), which
-- are 120 degrees apart, through the rotation of 180 degrees about the X axis
SELECT asText(valueAtTimestamp(tpose '[Pose(Point(0 0), 3)@2001-01-01, Pose(Point(2 2), -3)@2001-01-03]', '2001-01-02'), 6);
SELECT asText(valueAtTimestamp(tpose '[Pose(Point(0 0 0), 0.5, 0.5, 0.5, 0.5)@2001-01-01, Pose(Point(2 2 2), 0.5, 0.5, 0.5, 0.5)@2001-01-03]', '2001-01-02'), 6);
SELECT round(degrees(2 * acos(abs((q).W)))::numeric, 6) AS angle,
  round(abs((q).X)::numeric, 6) AS x
FROM (SELECT quaternion(valueAtTimestamp(tpose '[Pose(Point(0 0 0), 0.5, 0.8660254037844386, 0, 0)@2001-01-01, Pose(Point(0 0 0), 0.5, -0.8660254037844386, 0, 0)@2001-01-03]', '2001-01-02')) AS q) t;

SELECT asText(minusTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(minusTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(minusTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(minusTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(atTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(atTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(atTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(atTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzset '{2001-01-01}'));

SELECT asText(minusTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzset '{2001-01-01}'));

SELECT asText(atTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(atTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(atTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(atTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzspan '[2001-01-01, 2001-01-02]'));

SELECT asText(minusTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(minusTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(minusTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(minusTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzspan '[2001-01-01, 2001-01-02]'));

SELECT asText(atTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(atTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(atTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(atTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzspanset '{[2001-01-01, 2001-01-02]}'));

SELECT asText(minusTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(minusTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(minusTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(minusTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzspanset '{[2001-01-01, 2001-01-02]}'));

-------------------------------------------------------------------------------

SELECT asText(beforeTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(beforeTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', timestamptz '2001-01-01', false));

SELECT asText(afterTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(afterTimestamp(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', timestamptz '2001-01-01', false));

-------------------------------------------------------------------------------
-- Modification functions
-------------------------------------------------------------------------------

SELECT asText(insert(
  tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02], [Pose(Point(1 1), 0.5)@2001-01-03, Pose(Point(1 1), 0.6)@2001-01-04]}',
  tpose '{[Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]}'));
/* Error: insert vs update distinguishing case (disagreeing value at common timestamp) */
SELECT asText(insert(
  tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02]',
  tpose '[Pose(Point(1 1), 0.9)@2001-01-02, Pose(Point(1 1), 0.9)@2001-01-03]'));

SELECT asText(deleteTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(deleteTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzset '{2001-01-01}'));

SELECT asText(deleteTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(deleteTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(deleteTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(deleteTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzspan '[2001-01-01, 2001-01-02]'));

SELECT asText(deleteTime(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(deleteTime(tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(deleteTime(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(deleteTime(tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}', tstzspanset '{[2001-01-01, 2001-01-02]}'));

-------------------------------------------------------------------------------
-- Comparison functions and B-tree indexing
-------------------------------------------------------------------------------

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' = tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' = tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' = tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' = tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' = tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' = tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' = tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' = tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' = tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' = tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' = tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' = tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' = tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' = tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' = tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' = tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' != tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' != tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' != tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' != tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' != tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' != tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' != tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' != tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' != tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' != tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' != tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' != tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' != tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' != tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' != tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' != tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' < tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' < tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' < tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' < tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' < tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' < tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' < tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' < tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' < tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' < tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' < tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' < tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' < tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' < tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' < tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' < tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' <= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' <= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' <= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' <= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' <= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' <= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' <= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' <= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' <= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' <= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' <= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' <= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' <= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' <= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' <= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' <= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' > tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' > tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' > tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' > tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' > tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' > tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' > tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' > tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' > tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' > tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' > tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' > tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' > tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' > tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' > tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' > tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' >= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' >= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' >= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose 'Pose(Point(1 1), 0.5)@2001-01-01' >= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' >= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' >= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' >= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' >= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' >= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' >= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' >= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' >= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' >= tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' >= tpose '{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' >= tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' >= tpose '{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

-------------------------------------------------------------------------------/

SELECT numSequences(tposeSeqSetGaps(ARRAY[
  tpose 'Pose(Point(1 1), 0.0)@2001-01-01',
  tpose 'Pose(Point(2 2), 0.5)@2001-01-02',
  tpose 'Pose(Point(3 3), 1.0)@2001-01-03'
]::tpose[], '5 minutes'::interval));

-------------------------------------------------------------------------------
-- Geodetic temporal poses
-------------------------------------------------------------------------------

SELECT asText(tpose '[GeodPose(Point(1 1),0.1)@2001-01-01, GeodPose(Point(2 2),0.2)@2001-01-02]');
SELECT tpose '[GeodPose(Point(1 1),0.1)@2001-01-01, GeodPose(Point(2 2),0.2)@2001-01-02]';

-------------------------------------------------------------------------------/

-- tprecision
SELECT asText(tprecision(tpose '[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-01 00:00:04]', interval '2 secs'));

-------------------------------------------------------------------------------
-- Conversion to a temporal point: geometric for planar, geographic for geodetic
-------------------------------------------------------------------------------

SELECT asText(tgeompoint(tpose '[Pose(Point(1 1),0.1)@2001-01-01, Pose(Point(2 2),0.2)@2001-01-02]'));
SELECT asText(tgeogpoint(tpose '[GeodPose(Point(1 1),0.1)@2001-01-01, GeodPose(Point(2 2),0.2)@2001-01-02]'));
SELECT pg_typeof(tgeompoint(tpose '[Pose(Point(1 1),0.1)@2001-01-01]'));
SELECT pg_typeof(tgeogpoint(tpose '[GeodPose(Point(1 1),0.1)@2001-01-01]'));
-- The frame of the pose must agree with the type asked for
SELECT asText(tgeogpoint(tpose '[Pose(Point(1 1),0.1)@2001-01-01]'));
SELECT asText(tgeompoint(tpose '[GeodPose(Point(1 1),0.1)@2001-01-01]'));

-------------------------------------------------------------------------------/

-------------------------------------------------------------------------------
-- MF-JSON output of the temporal poses built from real AIS data, that is, the
-- recorded vessel positions with the course computed from them. The AIS table
-- keeps the full precision of the source data, which is what exposes the
-- output corruption reported at
-- https://github.com/MobilityDB/MobilityDB/issues/850
-- Every query below reports the rows whose output is not valid JSON, and must
-- thus report zero
-------------------------------------------------------------------------------

-- The MF-JSON angle of a 2D pose is its yaw; a 3D pose carries a quaternion.
SELECT asMFJSON(tpose 'SRID=4326;Pose(Point(1 2), 0.5)@2001-01-01');
SELECT asMFJSON(tpose 'SRID=4326;Pose(Point Z(1 2 3), 1, 0, 0, 0)@2001-01-01');
-- Both names of the 2D angle are read, so a document written by MobilityDB
-- 1.3 under the name 'rotation' still parses.
SELECT asText(tposeFromMFJSON('{"type":"MovingPose","crs":{"type":"Name","properties":{"name":"EPSG:4326"}},"values":[{"position":{"lat":2,"lon":1},"yaw":0.5}],"datetimes":["2001-01-01T00:00:00+00"],"interpolation":"None"}'));
SELECT asText(tposeFromMFJSON('{"type":"MovingPose","crs":{"type":"Name","properties":{"name":"EPSG:4326"}},"values":[{"position":{"lat":2,"lon":1},"rotation":0.5}],"datetimes":["2001-01-01T00:00:00+00"],"interpolation":"None"}'));

WITH ais(mmsi, temp) AS (
  SELECT mmsi, tposeSeq(array_agg(tpose(pose(geom, heading), t) ORDER BY t))
  FROM tbl_ais_instant GROUP BY mmsi )
SELECT count(*) FROM ais WHERE asMFJSON(temp)::jsonb IS NULL;

WITH ais(mmsi, temp) AS (
  SELECT mmsi, tposeSeq(array_agg(tpose(pose(geom, heading), t) ORDER BY t))
  FROM tbl_ais_instant GROUP BY mmsi )
SELECT count(*) FROM ais, generate_series(0, 15) AS d
  WHERE asMFJSON(temp, 1, 0, d)::jsonb IS NULL;

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Multidimensional tiling
-------------------------------------------------------------------------------

SELECT spans(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]');
SELECT splitNSpans(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 2);
SELECT splitEachNSpans(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 2);
SELECT mergeNSpans(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 2);
SELECT mergeEachNSpans(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', 2);
SELECT mergeQuerySpans(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspan '[2001-01-01, 2001-01-01 06:00]');
SELECT mergeQuerySpans(tpose '[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]', tstzspan '[2001-01-01, 2001-01-08]');

-- A NULL operand of merge returns the other one
SELECT merge(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', NULL::tpose) = tpose 'Pose(Point(1 1), 0.5)@2001-01-01';
SELECT merge(NULL::tpose, tpose 'Pose(Point(1 1), 0.5)@2001-01-01') = tpose 'Pose(Point(1 1), 0.5)@2001-01-01';

-------------------------------------------------------------------------------
-- Input forms: the temporal text form, whose values may be quoted, and
-- GeoPose through tposeFromGeoPose
-------------------------------------------------------------------------------

SELECT asText(tpose '"Pose(Point(1 1),0.5)"@2001-01-01');
SELECT asText(tpose '["Pose(Point(1 1),0.5)"@2001-01-01, "Pose(Point(2 2),0.5)"@2001-01-02]');
SELECT asText(tpose '{"Pose(Point(1 1),0.5)"@2001-01-01, "Pose(Point(2 2),0.5)"@2001-01-02}');
SELECT tpose '{"Pose(Point(1 1),0.5)"@2001-01-01, "Pose(Point(2 2),0.5)"@2001-01-02}' =
  tpose '{Pose(Point(1 1),0.5)@2001-01-01, Pose(Point(2 2),0.5)@2001-01-02}';
SELECT asText(tposeFromText('{"Pose(Point(1 1),0.5)"@2001-01-01, "Pose(Point(2 2),0.5)"@2001-01-02}'));
/* A GeoPose document is read by tposeFromGeoPose, not by the type input */
SELECT asText(tposeFromGeoPose(asGeoPose(tpose 'Geodpose(Point(8 47), 0)@2026-01-01', 0, 6)));
SELECT asGeoPose(tpose 'Geodpose(Point(8 47), 0)@2026-01-01', 0, 6)::tpose;

-------------------------------------------------------------------------------
-- The conversions between geometry and geography
-------------------------------------------------------------------------------

SELECT asEWKT(tpose 'Pose(Point(1 2),0.5)@2001-01-01'::tgeompoint);
SELECT asEWKT(tpose 'Pose(Point(1 2),0.5)@2001-01-01'::tgeogpoint);
SELECT tpose 'SRID=3857;Pose(Point(1 2),0.5)@2001-01-01'::tgeogpoint;
SELECT asEWKT(tpose 'GeodPose(Point(1 2),0.5)@2001-01-01'::tgeompoint);
SELECT asEWKT(tpose 'GeodPose(Point(1 2),0.5)@2001-01-01'::tgeogpoint);
-- A relationship converts a pose of the other kind, as the casts convert it
SELECT eContains(geometry 'SRID=4326;Polygon((0 0,5 0,5 5,0 5,0 0))', tpose 'GeodPose(Point(1 2),0.5)@2001-01-01');
SELECT eTouches(tpose 'GeodPose(Point(1 2),0.5)@2001-01-01', geometry 'SRID=4326;Point(1 2)');
SELECT tContains(geometry 'SRID=4326;Polygon((0 0,5 0,5 5,0 5,0 0))', tpose 'GeodPose(Point(1 2),0.5)@2001-01-01');
SELECT eDisjoint(tpose 'GeodPose(Point(1 2),0.5)@2001-01-01', geometry 'SRID=4326;Point(1 2)');
SELECT eDisjoint(tpose 'SRID=4326;Pose(Point(1 2),0.5)@2001-01-01', geography 'SRID=4326;Point(1 2)');
SELECT convexHull(tpose 'GeodPose(Point(1 2),0.5)@2001-01-01');

-------------------------------------------------------------------------------
-- stops: the size of the area is the greatest distance between two positions
-------------------------------------------------------------------------------

SELECT asText(stops(tpose '[Pose(Point(1 1),0)@2001-01-01, Pose(Point(1 1),0)@2001-01-02, Pose(Point(2 2),0)@2001-01-03, Pose(Point(2 2),0)@2001-01-04]'));
-- A pose that turns in place stays at its position
SELECT asText(stops(tpose '[Pose(Point(1 1),0)@2001-01-01, Pose(Point(1 1),0.5)@2001-01-02, Pose(Point(5 5),0.5)@2001-01-03]'));
SELECT asText(stops(tpose '{[Pose(Point(1 1),0)@2001-01-01, Pose(Point(1.5 1),0)@2001-01-02, Pose(Point(5 5),0)@2001-01-03], [Pose(Point(9 9),0)@2001-01-05, Pose(Point(9 9),0)@2001-01-07]}', 1.0, '36 hours'));
SELECT asText(stops(tpose '[Pose(Point(1 1 1),1,0,0,0)@2001-01-01, Pose(Point(1 1 9),1,0,0,0)@2001-01-02, Pose(Point(5 5 9),1,0,0,0)@2001-01-03]'));
SELECT asText(stops(tpose '[GeodPose(Point(4.35 50.85),0)@2001-01-01, GeodPose(Point(4.3501 50.85),0)@2001-01-02, GeodPose(Point(4.40 50.85),0)@2001-01-03]', 10.0));
/* Errors */
SELECT stops(tpose 'Pose(Point(1 1),0)@2001-01-01');

-------------------------------------------------------------------------------
-- A discrete instant at the bound a sequence excludes and the next one includes
SELECT asText(tpose(tgeompoint '{Point(1 1)@2001-01-01, Point(3 3)@2001-01-03, Point(5 5)@2001-01-05}', tfloat '{[1@2001-01-01, 1@2001-01-03), [2@2001-01-03, 2@2001-01-05), [3@2001-01-05]}'));

-------------------------------------------------------------------------------
-- The box of a geodetic pose is geodetic, whatever the subtype of the value
SELECT stbox(pose 'GeodPose(Point(8 47),0.5)');
SELECT stbox(poseset '{"GeodPose(Point(8 47),0.5)", "GeodPose(Point(9 48),0.5)"}');
SELECT stbox(tpose 'GeodPose(Point(8 47),0.5)@2001-01-01');
SELECT stbox(tpose '[GeodPose(Point(8 47),0.5)@2001-01-01, GeodPose(Point(9 48),0.5)@2001-01-02]');
SELECT tpose 'GeodPose(Point(8 47),0.5)@2001-01-01' &&
  tpose '[GeodPose(Point(8 47),0.5)@2001-01-01, GeodPose(Point(9 48),0.5)@2001-01-02]';
/* Errors */
SELECT tpose 'GeodPose(Point(8 47),0.5)@2001-01-01' && tpose 'SRID=4326;Pose(Point(8 47),0.5)@2001-01-01';
