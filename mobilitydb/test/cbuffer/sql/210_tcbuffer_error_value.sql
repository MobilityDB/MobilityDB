-------------------------------------------------------------------------------
-- The largest double is an answer and a missing answer is NULL
-------------------------------------------------------------------------------

-- A radius, a volume and a distance reaching the largest double answer it
SELECT radius(cbuffer(ST_Point(0, 0), 1.7976931348623157e+308));
SELECT round((spaceTimeVolume(tcbuffer '[Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(1 1),1)@2001-01-02]') / (24 * 3600 * 1e6 * pi()))::numeric, 6);
SELECT distance(cbuffer 'Cbuffer(Point(0 0),0)', cbuffer(ST_Point(1.7976931348623157e+308, 0), 0));
SELECT nearestApproachDistance(cbuffer 'Cbuffer(Point(0 0),0)', stbox 'STBOX X((1.7976931348623157e+308,0),(1.7976931348623157e+308,0))');
SELECT nearestApproachDistance(stbox 'STBOX X((1.7976931348623157e+308,0),(1.7976931348623157e+308,0))', cbuffer 'Cbuffer(Point(0 0),0)');
SELECT nearestApproachDistance(cbuffer(ST_Point(1.7976931348623157e+308, 0), 0), tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01');
SELECT nearestApproachDistance(tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01', cbuffer(ST_Point(1.7976931348623157e+308, 0), 0));

-- An empty geometry has no point to measure a distance from
SELECT distance(cbuffer 'Cbuffer(Point(0 0),1)', geometry 'Point empty');
SELECT distance(geometry 'Point empty', cbuffer 'Cbuffer(Point(0 0),1)');
SELECT nearestApproachDistance(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT nearestApproachDistance(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Point empty');

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])');
SELECT nearestApproachDistance(stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT nearestApproachDistance(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-02-01, Cbuffer(Point(2 2),0.5)@2001-02-02]');

-- Arrays with no value have no distance
SELECT minDistance(ARRAY[]::tcbuffer[], ARRAY[tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01']);

-------------------------------------------------------------------------------
