-------------------------------------------------------------------------------
-- File span_ops.c
-- Tests of operators that do not involve indexes for span types.
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_int t1, tbl_intspanset t2 WHERE t1.i + t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspan t1, tbl_intspanset t2 WHERE t1.i + t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_int t2 WHERE t1.i + t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_intspan t2 WHERE t1.i + t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_intspanset t2 WHERE t1.i + t2.i IS NOT NULL;

SELECT COUNT(*) FROM tbl_bigint t1, tbl_bigintspanset t2 WHERE t1.b + t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspan t1, tbl_bigintspanset t2 WHERE t1.b + t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigint t2 WHERE t1.b + t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigintspan t2 WHERE t1.b + t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigintspanset t2 WHERE t1.b + t2.b IS NOT NULL;

SELECT COUNT(*) FROM tbl_float t1, tbl_floatspanset t2 WHERE t1.f + t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspan t1, tbl_floatspanset t2 WHERE t1.f + t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_float t2 WHERE t1.f + t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_floatspan t2 WHERE t1.f + t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_floatspanset t2 WHERE t1.f + t2.f IS NOT NULL;

SELECT COUNT(*) FROM tbl_date t1, tbl_datespanset t2 WHERE t1.d + t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespan t1, tbl_datespanset t2 WHERE t1.d + t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_date t2 WHERE t1.d + t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_datespan t2 WHERE t1.d + t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_datespanset t2 WHERE t1.d + t2.d IS NOT NULL;

SELECT COUNT(*) FROM tbl_timestamptz t1, tbl_tstzspanset t2 WHERE t1.t + t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspan t1, tbl_tstzspanset t2 WHERE t1.t + t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_timestamptz t2 WHERE t1.t + t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_tstzspan t2 WHERE t1.t + t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_tstzspanset t2 WHERE t1.t + t2.t IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_int t1, tbl_intspanset t2 WHERE t1.i - t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspan t1, tbl_intspanset t2 WHERE t1.i - t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_int t2 WHERE t1.i - t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_intspan t2 WHERE t1.i - t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_intspanset t2 WHERE t1.i - t2.i IS NOT NULL;

SELECT COUNT(*) FROM tbl_bigint t1, tbl_bigintspanset t2 WHERE t1.b - t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspan t1, tbl_bigintspanset t2 WHERE t1.b - t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigint t2 WHERE t1.b - t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigintspan t2 WHERE t1.b - t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigintspanset t2 WHERE t1.b - t2.b IS NOT NULL;

SELECT COUNT(*) FROM tbl_float t1, tbl_floatspanset t2 WHERE t1.f - t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspan t1, tbl_floatspanset t2 WHERE t1.f - t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_float t2 WHERE t1.f - t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_floatspan t2 WHERE t1.f - t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_floatspanset t2 WHERE t1.f - t2.f IS NOT NULL;

SELECT COUNT(*) FROM tbl_date t1, tbl_datespanset t2 WHERE t1.d - t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespan t1, tbl_datespanset t2 WHERE t1.d - t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_date t2 WHERE t1.d - t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_datespan t2 WHERE t1.d - t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_datespanset t2 WHERE t1.d - t2.d IS NOT NULL;

SELECT COUNT(*) FROM tbl_timestamptz t1, tbl_tstzspanset t2 WHERE t1.t - t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspan t1, tbl_tstzspanset t2 WHERE t1.t - t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_timestamptz t2 WHERE t1.t - t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_tstzspan t2 WHERE t1.t - t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_tstzspanset t2 WHERE t1.t - t2.t IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_int t1, tbl_intspanset t2 WHERE t1.i * t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspan t1, tbl_intspanset t2 WHERE t1.i * t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_int t2 WHERE t1.i * t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_intspan t2 WHERE t1.i * t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_intspanset t1, tbl_intspanset t2 WHERE t1.i * t2.i IS NOT NULL;

SELECT COUNT(*) FROM tbl_bigint t1, tbl_bigintspanset t2 WHERE t1.b * t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspan t1, tbl_bigintspanset t2 WHERE t1.b * t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigint t2 WHERE t1.b * t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigintspan t2 WHERE t1.b * t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_bigintspanset t1, tbl_bigintspanset t2 WHERE t1.b * t2.b IS NOT NULL;

SELECT COUNT(*) FROM tbl_float t1, tbl_floatspanset t2 WHERE t1.f * t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspan t1, tbl_floatspanset t2 WHERE t1.f * t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_float t2 WHERE t1.f * t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_floatspan t2 WHERE t1.f * t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_floatspanset t1, tbl_floatspanset t2 WHERE t1.f * t2.f IS NOT NULL;

SELECT COUNT(*) FROM tbl_date t1, tbl_datespanset t2 WHERE t1.d * t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespan t1, tbl_datespanset t2 WHERE t1.d * t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_date t2 WHERE t1.d * t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_datespan t2 WHERE t1.d * t2.d IS NOT NULL;
SELECT COUNT(*) FROM tbl_datespanset t1, tbl_datespanset t2 WHERE t1.d * t2.d IS NOT NULL;

SELECT COUNT(*) FROM tbl_timestamptz t1, tbl_tstzspanset t2 WHERE t1.t * t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspan t1, tbl_tstzspanset t2 WHERE t1.t * t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_timestamptz t2 WHERE t1.t * t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_tstzspan t2 WHERE t1.t * t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_tstzspanset t1, tbl_tstzspanset t2 WHERE t1.t * t2.t IS NOT NULL;

-------------------------------------------------------------------------------

SELECT MIN(t1.i <-> t2.i) FROM tbl_int t1, tbl_intspanset t2;
SELECT MIN(t1.i <-> t2.i) FROM tbl_intspan t1, tbl_intspanset t2;
SELECT MIN(t1.i <-> t2.i) FROM tbl_intspanset t1, tbl_int t2;
SELECT MIN(t1.i <-> t2.i) FROM tbl_intspanset t1, tbl_intspan t2;
SELECT MIN(t1.i <-> t2.i) FROM tbl_intspanset t1, tbl_intspanset t2;

SELECT MIN(t1.b <-> t2.b) FROM tbl_bigint t1, tbl_bigintspanset t2;
SELECT MIN(t1.b <-> t2.b) FROM tbl_bigintspan t1, tbl_bigintspanset t2;
SELECT MIN(t1.b <-> t2.b) FROM tbl_bigintspanset t1, tbl_bigint t2;
SELECT MIN(t1.b <-> t2.b) FROM tbl_bigintspanset t1, tbl_bigintspan t2;
SELECT MIN(t1.b <-> t2.b) FROM tbl_bigintspanset t1, tbl_bigintspanset t2;

SELECT MIN(t1.f <-> t2.f) FROM tbl_float t1, tbl_floatspanset t2;
SELECT MIN(t1.f <-> t2.f) FROM tbl_floatspan t1, tbl_floatspanset t2;
SELECT MIN(t1.f <-> t2.f) FROM tbl_floatspanset t1, tbl_float t2;
SELECT MIN(t1.f <-> t2.f) FROM tbl_floatspanset t1, tbl_floatspan t2;
SELECT MIN(t1.f <-> t2.f) FROM tbl_floatspanset t1, tbl_floatspanset t2;

SELECT MIN(t1.d <-> t2.d) FROM tbl_date t1, tbl_datespanset t2;
SELECT MIN(t1.d <-> t2.d) FROM tbl_datespan t1, tbl_datespanset t2;
SELECT MIN(t1.d <-> t2.d) FROM tbl_datespanset t1, tbl_date t2;
SELECT MIN(t1.d <-> t2.d) FROM tbl_datespanset t1, tbl_datespan t2;
SELECT MIN(t1.d <-> t2.d) FROM tbl_datespanset t1, tbl_datespanset t2;

SELECT MIN(t1.t <-> t2.t) FROM tbl_timestamptz t1, tbl_tstzspanset t2;
SELECT MIN(t1.t <-> t2.t) FROM tbl_tstzspan t1, tbl_tstzspanset t2;
SELECT MIN(t1.t <-> t2.t) FROM tbl_tstzspanset t1, tbl_timestamptz t2;
SELECT MIN(t1.t <-> t2.t) FROM tbl_tstzspanset t1, tbl_tstzspan t2;
SELECT MIN(t1.t <-> t2.t) FROM tbl_tstzspanset t1, tbl_tstzspanset t2;

-- The named portable form of the <-> operator tested above
SELECT spansetDistance(1, intspanset '{[3, 7]}');
SELECT spanDistance(intspan '[1, 2]', intspanset '{[5, 7]}');
SELECT spansetDistance(intspanset '{[3, 7]}', 1);
SELECT spansetDistance(intspanset '{[3, 7]}', intspan '[10, 20]');
SELECT spansetDistance(intspanset '{[3, 7]}', intspanset '{[10, 20]}');
SELECT round(spansetDistance(1.0, floatspanset '{[3.5, 7.5]}')::numeric, 6);
SELECT spansetDistance(date '2001-01-01', datespanset '{[2001-01-05, 2001-01-10]}');

-------------------------------------------------------------------------------

-- A set against a span or a span set answers as its span set does: the
-- first count is the answers that are not NULL, the second those that differ
-- from the same operator on the set cast to a span set

SELECT COUNT(*) FILTER (WHERE t1.i + t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i + t2.i IS DISTINCT FROM t1.i::intspanset + t2.i) FROM tbl_intset t1, tbl_intspan t2;
SELECT COUNT(*) FILTER (WHERE t1.i + t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i + t2.i IS DISTINCT FROM t1.i::intspanset + t2.i) FROM tbl_intset t1, tbl_intspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.i + t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i + t2.i IS DISTINCT FROM t1.i + t2.i::intspanset) FROM tbl_intspan t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.i + t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i + t2.i IS DISTINCT FROM t1.i + t2.i::intspanset) FROM tbl_intspanset t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.b + t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b + t2.b IS DISTINCT FROM t1.b::bigintspanset + t2.b) FROM tbl_bigintset t1, tbl_bigintspan t2;
SELECT COUNT(*) FILTER (WHERE t1.b + t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b + t2.b IS DISTINCT FROM t1.b::bigintspanset + t2.b) FROM tbl_bigintset t1, tbl_bigintspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.b + t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b + t2.b IS DISTINCT FROM t1.b + t2.b::bigintspanset) FROM tbl_bigintspan t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.b + t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b + t2.b IS DISTINCT FROM t1.b + t2.b::bigintspanset) FROM tbl_bigintspanset t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.f + t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f + t2.f IS DISTINCT FROM t1.f::floatspanset + t2.f) FROM tbl_floatset t1, tbl_floatspan t2;
SELECT COUNT(*) FILTER (WHERE t1.f + t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f + t2.f IS DISTINCT FROM t1.f::floatspanset + t2.f) FROM tbl_floatset t1, tbl_floatspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.f + t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f + t2.f IS DISTINCT FROM t1.f + t2.f::floatspanset) FROM tbl_floatspan t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.f + t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f + t2.f IS DISTINCT FROM t1.f + t2.f::floatspanset) FROM tbl_floatspanset t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.d + t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d + t2.d IS DISTINCT FROM t1.d::datespanset + t2.d) FROM tbl_dateset t1, tbl_datespan t2;
SELECT COUNT(*) FILTER (WHERE t1.d + t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d + t2.d IS DISTINCT FROM t1.d::datespanset + t2.d) FROM tbl_dateset t1, tbl_datespanset t2;
SELECT COUNT(*) FILTER (WHERE t1.d + t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d + t2.d IS DISTINCT FROM t1.d + t2.d::datespanset) FROM tbl_datespan t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.d + t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d + t2.d IS DISTINCT FROM t1.d + t2.d::datespanset) FROM tbl_datespanset t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.t + t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t + t2.t IS DISTINCT FROM t1.t::tstzspanset + t2.t) FROM tbl_tstzset t1, tbl_tstzspan t2;
SELECT COUNT(*) FILTER (WHERE t1.t + t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t + t2.t IS DISTINCT FROM t1.t::tstzspanset + t2.t) FROM tbl_tstzset t1, tbl_tstzspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.t + t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t + t2.t IS DISTINCT FROM t1.t + t2.t::tstzspanset) FROM tbl_tstzspan t1, tbl_tstzset t2;
SELECT COUNT(*) FILTER (WHERE t1.t + t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t + t2.t IS DISTINCT FROM t1.t + t2.t::tstzspanset) FROM tbl_tstzspanset t1, tbl_tstzset t2;

SELECT COUNT(*) FILTER (WHERE t1.i * t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i * t2.i IS DISTINCT FROM t1.i::intspanset * t2.i) FROM tbl_intset t1, tbl_intspan t2;
SELECT COUNT(*) FILTER (WHERE t1.i * t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i * t2.i IS DISTINCT FROM t1.i::intspanset * t2.i) FROM tbl_intset t1, tbl_intspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.i * t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i * t2.i IS DISTINCT FROM t1.i * t2.i::intspanset) FROM tbl_intspan t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.i * t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i * t2.i IS DISTINCT FROM t1.i * t2.i::intspanset) FROM tbl_intspanset t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.b * t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b * t2.b IS DISTINCT FROM t1.b::bigintspanset * t2.b) FROM tbl_bigintset t1, tbl_bigintspan t2;
SELECT COUNT(*) FILTER (WHERE t1.b * t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b * t2.b IS DISTINCT FROM t1.b::bigintspanset * t2.b) FROM tbl_bigintset t1, tbl_bigintspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.b * t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b * t2.b IS DISTINCT FROM t1.b * t2.b::bigintspanset) FROM tbl_bigintspan t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.b * t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b * t2.b IS DISTINCT FROM t1.b * t2.b::bigintspanset) FROM tbl_bigintspanset t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.f * t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f * t2.f IS DISTINCT FROM t1.f::floatspanset * t2.f) FROM tbl_floatset t1, tbl_floatspan t2;
SELECT COUNT(*) FILTER (WHERE t1.f * t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f * t2.f IS DISTINCT FROM t1.f::floatspanset * t2.f) FROM tbl_floatset t1, tbl_floatspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.f * t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f * t2.f IS DISTINCT FROM t1.f * t2.f::floatspanset) FROM tbl_floatspan t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.f * t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f * t2.f IS DISTINCT FROM t1.f * t2.f::floatspanset) FROM tbl_floatspanset t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.d * t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d * t2.d IS DISTINCT FROM t1.d::datespanset * t2.d) FROM tbl_dateset t1, tbl_datespan t2;
SELECT COUNT(*) FILTER (WHERE t1.d * t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d * t2.d IS DISTINCT FROM t1.d::datespanset * t2.d) FROM tbl_dateset t1, tbl_datespanset t2;
SELECT COUNT(*) FILTER (WHERE t1.d * t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d * t2.d IS DISTINCT FROM t1.d * t2.d::datespanset) FROM tbl_datespan t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.d * t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d * t2.d IS DISTINCT FROM t1.d * t2.d::datespanset) FROM tbl_datespanset t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.t * t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t * t2.t IS DISTINCT FROM t1.t::tstzspanset * t2.t) FROM tbl_tstzset t1, tbl_tstzspan t2;
SELECT COUNT(*) FILTER (WHERE t1.t * t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t * t2.t IS DISTINCT FROM t1.t::tstzspanset * t2.t) FROM tbl_tstzset t1, tbl_tstzspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.t * t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t * t2.t IS DISTINCT FROM t1.t * t2.t::tstzspanset) FROM tbl_tstzspan t1, tbl_tstzset t2;
SELECT COUNT(*) FILTER (WHERE t1.t * t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t * t2.t IS DISTINCT FROM t1.t * t2.t::tstzspanset) FROM tbl_tstzspanset t1, tbl_tstzset t2;

SELECT COUNT(*) FILTER (WHERE t1.i - t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i - t2.i IS DISTINCT FROM t1.i::intspanset - t2.i) FROM tbl_intset t1, tbl_intspan t2;
SELECT COUNT(*) FILTER (WHERE t1.i - t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i - t2.i IS DISTINCT FROM t1.i::intspanset - t2.i) FROM tbl_intset t1, tbl_intspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.i - t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i - t2.i IS DISTINCT FROM t1.i - t2.i::intspanset) FROM tbl_intspan t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.i - t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i - t2.i IS DISTINCT FROM t1.i - t2.i::intspanset) FROM tbl_intspanset t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.b - t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b - t2.b IS DISTINCT FROM t1.b::bigintspanset - t2.b) FROM tbl_bigintset t1, tbl_bigintspan t2;
SELECT COUNT(*) FILTER (WHERE t1.b - t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b - t2.b IS DISTINCT FROM t1.b::bigintspanset - t2.b) FROM tbl_bigintset t1, tbl_bigintspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.b - t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b - t2.b IS DISTINCT FROM t1.b - t2.b::bigintspanset) FROM tbl_bigintspan t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.b - t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b - t2.b IS DISTINCT FROM t1.b - t2.b::bigintspanset) FROM tbl_bigintspanset t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.f - t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f - t2.f IS DISTINCT FROM t1.f::floatspanset - t2.f) FROM tbl_floatset t1, tbl_floatspan t2;
SELECT COUNT(*) FILTER (WHERE t1.f - t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f - t2.f IS DISTINCT FROM t1.f::floatspanset - t2.f) FROM tbl_floatset t1, tbl_floatspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.f - t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f - t2.f IS DISTINCT FROM t1.f - t2.f::floatspanset) FROM tbl_floatspan t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.f - t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f - t2.f IS DISTINCT FROM t1.f - t2.f::floatspanset) FROM tbl_floatspanset t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.d - t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d - t2.d IS DISTINCT FROM t1.d::datespanset - t2.d) FROM tbl_dateset t1, tbl_datespan t2;
SELECT COUNT(*) FILTER (WHERE t1.d - t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d - t2.d IS DISTINCT FROM t1.d::datespanset - t2.d) FROM tbl_dateset t1, tbl_datespanset t2;
SELECT COUNT(*) FILTER (WHERE t1.d - t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d - t2.d IS DISTINCT FROM t1.d - t2.d::datespanset) FROM tbl_datespan t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.d - t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d - t2.d IS DISTINCT FROM t1.d - t2.d::datespanset) FROM tbl_datespanset t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.t - t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t - t2.t IS DISTINCT FROM t1.t::tstzspanset - t2.t) FROM tbl_tstzset t1, tbl_tstzspan t2;
SELECT COUNT(*) FILTER (WHERE t1.t - t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t - t2.t IS DISTINCT FROM t1.t::tstzspanset - t2.t) FROM tbl_tstzset t1, tbl_tstzspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.t - t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t - t2.t IS DISTINCT FROM t1.t - t2.t::tstzspanset) FROM tbl_tstzspan t1, tbl_tstzset t2;
SELECT COUNT(*) FILTER (WHERE t1.t - t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t - t2.t IS DISTINCT FROM t1.t - t2.t::tstzspanset) FROM tbl_tstzspanset t1, tbl_tstzset t2;

SELECT tstzset '{2001-01-01, 2001-01-03, 2001-01-05}' * tstzspan '[2001-01-02, 2001-01-04]';
SELECT tstzspanset '{[2001-01-02, 2001-01-04], [2001-01-05, 2001-01-06]}' * tstzset '{2001-01-01, 2001-01-03, 2001-01-05}';
SELECT tstzset '{2001-01-01, 2001-01-03, 2001-01-05}' + tstzspan '[2001-01-02, 2001-01-04]';
SELECT tstzspan '[2001-01-02, 2001-01-04]' - tstzset '{2001-01-01, 2001-01-03, 2001-01-05}';
SELECT intset '{1, 3, 5}' - intspan '[2, 4]';
SELECT intspanset '{[1, 2], [4, 9]}' + intset '{3, 11}';

-- A set is as far from a span or a span set as its span set is: the first
-- count is the answers, the second those that differ from the distance of
-- the set cast to a span set

SELECT COUNT(*) FILTER (WHERE t1.i <-> t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i <-> t2.i IS DISTINCT FROM t1.i::intspanset <-> t2.i) FROM tbl_intset t1, tbl_intspan t2;
SELECT COUNT(*) FILTER (WHERE t1.i <-> t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i <-> t2.i IS DISTINCT FROM t1.i::intspanset <-> t2.i) FROM tbl_intset t1, tbl_intspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.i <-> t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i <-> t2.i IS DISTINCT FROM t1.i <-> t2.i::intspanset) FROM tbl_intspan t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.i <-> t2.i IS NOT NULL), COUNT(*) FILTER (WHERE t1.i <-> t2.i IS DISTINCT FROM t1.i <-> t2.i::intspanset) FROM tbl_intspanset t1, tbl_intset t2;
SELECT COUNT(*) FILTER (WHERE t1.b <-> t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b <-> t2.b IS DISTINCT FROM t1.b::bigintspanset <-> t2.b) FROM tbl_bigintset t1, tbl_bigintspan t2;
SELECT COUNT(*) FILTER (WHERE t1.b <-> t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b <-> t2.b IS DISTINCT FROM t1.b::bigintspanset <-> t2.b) FROM tbl_bigintset t1, tbl_bigintspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.b <-> t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b <-> t2.b IS DISTINCT FROM t1.b <-> t2.b::bigintspanset) FROM tbl_bigintspan t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.b <-> t2.b IS NOT NULL), COUNT(*) FILTER (WHERE t1.b <-> t2.b IS DISTINCT FROM t1.b <-> t2.b::bigintspanset) FROM tbl_bigintspanset t1, tbl_bigintset t2;
SELECT COUNT(*) FILTER (WHERE t1.f <-> t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f <-> t2.f IS DISTINCT FROM t1.f::floatspanset <-> t2.f) FROM tbl_floatset t1, tbl_floatspan t2;
SELECT COUNT(*) FILTER (WHERE t1.f <-> t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f <-> t2.f IS DISTINCT FROM t1.f::floatspanset <-> t2.f) FROM tbl_floatset t1, tbl_floatspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.f <-> t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f <-> t2.f IS DISTINCT FROM t1.f <-> t2.f::floatspanset) FROM tbl_floatspan t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.f <-> t2.f IS NOT NULL), COUNT(*) FILTER (WHERE t1.f <-> t2.f IS DISTINCT FROM t1.f <-> t2.f::floatspanset) FROM tbl_floatspanset t1, tbl_floatset t2;
SELECT COUNT(*) FILTER (WHERE t1.d <-> t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d <-> t2.d IS DISTINCT FROM t1.d::datespanset <-> t2.d) FROM tbl_dateset t1, tbl_datespan t2;
SELECT COUNT(*) FILTER (WHERE t1.d <-> t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d <-> t2.d IS DISTINCT FROM t1.d::datespanset <-> t2.d) FROM tbl_dateset t1, tbl_datespanset t2;
SELECT COUNT(*) FILTER (WHERE t1.d <-> t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d <-> t2.d IS DISTINCT FROM t1.d <-> t2.d::datespanset) FROM tbl_datespan t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.d <-> t2.d IS NOT NULL), COUNT(*) FILTER (WHERE t1.d <-> t2.d IS DISTINCT FROM t1.d <-> t2.d::datespanset) FROM tbl_datespanset t1, tbl_dateset t2;
SELECT COUNT(*) FILTER (WHERE t1.t <-> t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t <-> t2.t IS DISTINCT FROM t1.t::tstzspanset <-> t2.t) FROM tbl_tstzset t1, tbl_tstzspan t2;
SELECT COUNT(*) FILTER (WHERE t1.t <-> t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t <-> t2.t IS DISTINCT FROM t1.t::tstzspanset <-> t2.t) FROM tbl_tstzset t1, tbl_tstzspanset t2;
SELECT COUNT(*) FILTER (WHERE t1.t <-> t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t <-> t2.t IS DISTINCT FROM t1.t <-> t2.t::tstzspanset) FROM tbl_tstzspan t1, tbl_tstzset t2;
SELECT COUNT(*) FILTER (WHERE t1.t <-> t2.t IS NOT NULL), COUNT(*) FILTER (WHERE t1.t <-> t2.t IS DISTINCT FROM t1.t <-> t2.t::tstzspanset) FROM tbl_tstzspanset t1, tbl_tstzset t2;

SELECT intset '{1, 3}' <-> intspan '[6, 9]';
SELECT intspanset '{[10, 12], [20, 30]}' <-> intset '{1, 3}';
SELECT tstzset '{2001-01-01, 2001-01-03}' <-> tstzspan '[2001-01-05, 2001-01-09]';
SELECT datespan '[2001-01-05, 2001-01-09]' <-> dateset '{2001-01-01, 2001-01-03}';
SELECT round((floatset '{1.5, 2.5}' <-> floatspanset '{[4.5, 5.5]}')::numeric, 6);

-------------------------------------------------------------------------------
