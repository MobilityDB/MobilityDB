-------------------------------------------------------------------------------
-- A missing answer is NULL
-------------------------------------------------------------------------------

-- An empty geometry has no point to measure a distance from
SELECT nearestApproachDistance(tpcpoint(PC_MakePoint(1, ARRAY[0.0, 0.0, 0.0]::float[]), '2024-01-01'::timestamptz), geometry 'Point empty');
SELECT nearestApproachDistance(geometry 'Point empty', tpcpoint(PC_MakePoint(1, ARRAY[0.0, 0.0, 0.0]::float[]), '2024-01-01'::timestamptz));

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(tpcboxZT(0, 0, 0, 0, 0, 0, tstzspan '[2024-01-01, 2024-01-02]', 1), tpcboxZT(3, 4, 0, 3, 4, 0, tstzspan '[2024-02-01, 2024-02-02]', 1));
SELECT nearestApproachDistance(tpcpoint(PC_MakePoint(1, ARRAY[0.0, 0.0, 0.0]::float[]), '2024-01-01'::timestamptz), tpcboxZT(3, 4, 0, 3, 4, 0, tstzspan '[2024-02-01, 2024-02-02]', 1));
SELECT nearestApproachDistance(tpcboxZT(3, 4, 0, 3, 4, 0, tstzspan '[2024-02-01, 2024-02-02]', 1), tpcpoint(PC_MakePoint(1, ARRAY[0.0, 0.0, 0.0]::float[]), '2024-01-01'::timestamptz));
SELECT nearestApproachDistance(tpcpoint(PC_MakePoint(1, ARRAY[0.0, 0.0, 0.0]::float[]), '2024-01-01'::timestamptz), tpcpoint(PC_MakePoint(1, ARRAY[3.0, 4.0, 0.0]::float[]), '2024-02-01'::timestamptz));

-- Values sharing their time have one
SELECT nearestApproachDistance(tpcboxZT(0, 0, 0, 0, 0, 0, tstzspan '[2024-01-01, 2024-01-02]', 1), tpcboxZT(3, 4, 0, 3, 4, 0, tstzspan '[2024-01-01, 2024-01-02]', 1));

-------------------------------------------------------------------------------
