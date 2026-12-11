-------------------------------------------------------------------------------
-- A missing answer is NULL
-------------------------------------------------------------------------------

-- A length and a distance answer where the operands have one
SELECT round(length(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]'), 6);
SELECT round(nearestApproachDistance(npoint 'Npoint(1, 0.5)', tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]'), 6);
SELECT round(nearestApproachDistance(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]', npoint 'Npoint(1, 0.5)'), 6);

-- An empty geometry has no point to measure a distance from
SELECT nearestApproachDistance(geometry 'SRID=5676;Point empty', tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]');
SELECT nearestApproachDistance(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]', geometry 'SRID=5676;Point empty');

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(stbox 'SRID=5676;STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])', tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]');
SELECT nearestApproachDistance(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]', stbox 'SRID=5676;STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])');
SELECT nearestApproachDistance(tnpoint '[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02]', tnpoint '[Npoint(1, 0.2)@2001-02-01, Npoint(1, 0.4)@2001-02-02]');

-------------------------------------------------------------------------------
