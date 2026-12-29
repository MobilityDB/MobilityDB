SELECT round(geometry 'SRID=5676;Point(1 1)' <-> tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(geometry 'SRID=5676;Point(1 1)' <-> tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(geometry 'SRID=5676;Point(1 1)' <-> tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(geometry 'SRID=5676;Point(1 1)' <-> tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);

SELECT round(geometry 'SRID=5676;Point empty' <-> tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(geometry 'SRID=5676;Point empty' <-> tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(geometry 'SRID=5676;Point empty' <-> tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(geometry 'SRID=5676;Point empty' <-> tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);

SELECT round(npoint 'NPoint(1, 0.2)' <-> tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(npoint 'NPoint(1, 0.2)' <-> tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(npoint 'NPoint(1, 0.2)' <-> tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(npoint 'NPoint(1, 0.2)' <-> tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);

SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' <-> npoint 'NPoint(1, 0.2)', 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' <-> npoint 'NPoint(1, 0.2)', 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' <-> npoint 'NPoint(1, 0.2)', 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' <-> npoint 'NPoint(1, 0.2)', 6);

SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' <-> geometry 'SRID=5676;Point(1 1)', 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' <-> geometry 'SRID=5676;Point(1 1)', 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' <-> geometry 'SRID=5676;Point(1 1)', 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' <-> geometry 'SRID=5676;Point(1 1)', 6);

SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' <-> geometry 'SRID=5676;Point empty', 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' <-> geometry 'SRID=5676;Point empty', 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' <-> geometry 'SRID=5676;Point empty', 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' <-> geometry 'SRID=5676;Point empty', 6);

SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' <-> tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' <-> tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' <-> tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' <-> tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' <-> tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' <-> tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' <-> tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' <-> tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' <-> tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' <-> tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' <-> tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' <-> tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' <-> tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' <-> tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' <-> tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' <-> tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);

-------------------------------------------------------------------------------

SELECT round(geometry 'SRID=5676;Point(1 1)' |=| tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(geometry 'SRID=5676;Point(1 1)' |=| tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(geometry 'SRID=5676;Point(1 1)' |=| tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(geometry 'SRID=5676;Point(1 1)' |=| tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);

SELECT round(geometry 'SRID=5676;Point empty' |=| tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(geometry 'SRID=5676;Point empty' |=| tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(geometry 'SRID=5676;Point empty' |=| tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(geometry 'SRID=5676;Point empty' |=| tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);

SELECT round(stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' |=| tnpoint 'Npoint(1, 0.5)@2001-01-01', 6);
SELECT round(stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' |=| tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}', 6);
SELECT round(stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' |=| tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]', 6);
SELECT round(stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' |=| tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}', 6);
/* Error */
SELECT stbox 'STBOX T([2001-01-01, 2001-01-01])' |=| tnpoint 'Npoint(1, 0.5)@2001-01-01';

SELECT round(tnpoint 'Npoint(1, 0.5)@2001-01-01' |=| stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' , 6);
SELECT round(tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}' |=| stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' , 6);
SELECT round(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]' |=| stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' , 6);
SELECT round(tnpoint '{[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03], [Npoint(2, 0.6)@2001-01-04, Npoint(2, 0.6)@2001-01-05]}' |=| stbox 'SRID=5676;STBOX XT(((50,50),(75,75)),[2001-01-01, 2001-01-01])' , 6);

-------------------------------------------------------------------------------
-- The nearest approach at a timestamp where two sequences meet: the value is the
-- one of the nearest sequence, also when that one excludes the timestamp
SELECT nearestApproachInstant(tnpoint '{[Npoint(2, 0.5)@2001-01-01, Npoint(2, 0.5)@2001-01-03], (Npoint(1, 0.5)@2001-01-03, Npoint(1, 0.2)@2001-01-05]}', npoint 'Npoint(1, 0.5)');
SELECT nearestApproachInstant(tnpoint '{[Npoint(2, 0.5)@2001-01-01, Npoint(2, 0.5)@2001-01-03], (Npoint(1, 0.5)@2001-01-03, Npoint(1, 0.2)@2001-01-05]}', tnpoint '[Npoint(1, 0.5)@2001-01-01, Npoint(1, 0.5)@2001-01-05]');
SELECT ST_Length(shortestLine(tnpoint '{[Npoint(2, 0.5)@2001-01-01, Npoint(2, 0.5)@2001-01-03], (Npoint(1, 0.5)@2001-01-03, Npoint(1, 0.2)@2001-01-05]}', tnpoint '[Npoint(1, 0.5)@2001-01-01, Npoint(1, 0.5)@2001-01-05]'));
-- Two values that share the upper bound of a sequence that excludes it
SELECT round(tnpoint '[Npoint(1, 0.5)@2001-01-02]' <-> tnpoint '{[Npoint(1, 0.1)@2001-01-01, Npoint(1, 0.2)@2001-01-02), [Npoint(1, 0.7)@2001-01-02, Npoint(1, 0.9)@2001-01-03]}', 6);
SELECT round(tnpoint '{[Npoint(1, 0.1)@2001-01-01, Npoint(1, 0.2)@2001-01-02), [Npoint(1, 0.7)@2001-01-02, Npoint(1, 0.9)@2001-01-03]}' <-> tnpoint '[Npoint(1, 0.5)@2001-01-02]', 6);
SELECT round(tnpoint '[Npoint(1, 0.5)@2001-01-02]' <-> tnpoint '{[Npoint(1, 0.1)@2001-01-01, Npoint(1, 0.2)@2001-01-02)}', 6);
SELECT round(tnpoint '[Npoint(1, 0.5)@2001-01-02]' |=| tnpoint '{[Npoint(1, 0.1)@2001-01-01, Npoint(1, 0.2)@2001-01-02), [Npoint(1, 0.7)@2001-01-02, Npoint(1, 0.9)@2001-01-03]}', 6);

-------------------------------------------------------------------------------
