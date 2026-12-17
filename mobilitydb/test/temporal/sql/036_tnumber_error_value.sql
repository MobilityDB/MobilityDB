-------------------------------------------------------------------------------
-- The largest double is an answer and a missing answer is NULL
-------------------------------------------------------------------------------

-- A distance reaching the largest value of its type answers it
SELECT nearestApproachDistance(1.7976931348623157e+308, tfloat '0@2001-01-01');
SELECT nearestApproachDistance(tfloat '0@2001-01-01', 1.7976931348623157e+308);
SELECT nearestApproachDistance(tint '-1@2001-01-01', 2147483646);
SELECT nearestApproachDistance(tbox 'TBOXFLOAT XT([1.7976931348623157e+308, 1.7976931348623157e+308],[2001-01-01, 2001-01-02])', tfloat '0@2001-01-01');
SELECT nearestApproachDistance(tfloat '0@2001-01-01', tbox 'TBOXFLOAT XT([1.7976931348623157e+308, 1.7976931348623157e+308],[2001-01-01, 2001-01-02])');
SELECT nearestApproachDistance(tfloat '0@2001-01-01', tfloat '1.7976931348623157e+308@2001-01-01');
SELECT nearestApproachDistance(intspan '[-1, -1]', tbox 'TBOXINT X([2147483646, 2147483646])');
SELECT nearestApproachDistance(tbox 'TBOXFLOAT X([0, 0])', tbox 'TBOXFLOAT X([1.7976931348623157e+308, 1.7976931348623157e+308])');

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(tbox 'TBOXFLOAT XT([1, 2],[2001-02-01, 2001-02-02])', tfloat '0@2001-01-01');
SELECT nearestApproachDistance(tfloat '0@2001-01-01', tbox 'TBOXFLOAT XT([1, 2],[2001-02-01, 2001-02-02])');
SELECT nearestApproachDistance(tfloat '0@2001-01-01', tfloat '1@2001-02-01');
SELECT nearestApproachDistance(tbox 'TBOXFLOAT XT([0, 0],[2001-01-01, 2001-01-02])', tbox 'TBOXFLOAT XT([1, 1],[2001-02-01, 2001-02-02])');

-- The time-weighted average and the integral answer every double
SELECT twAvg(tfloat '1.7976931348623157e+308@2001-01-01');
SELECT integral(tfloat '[1.7976931348623157e+308@2001-01-01, 1.7976931348623157e+308@2001-01-01 00:00:00.000001]');

-- No two instants match within a negative distance
SELECT lcssDistance(tfloat '[1@2001-01-01, 2@2001-01-02]', tfloat '[1@2001-01-01, 2@2001-01-02]', -1.0);
SELECT hausdorffDistance(tfloat '[0@2001-01-01, 0@2001-01-02]', tfloat '[1.7976931348623157e+308@2001-01-01, 1.7976931348623157e+308@2001-01-02]');

-------------------------------------------------------------------------------
