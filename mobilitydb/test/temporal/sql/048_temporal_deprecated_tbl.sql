

-- The names of MobilityDB 1.3 kept during 1.4 answer as their replacements


SELECT COUNT(*) FROM tbl_tbool t1, tbl_bool t2
  WHERE atValues(t1.temp, t2.b) IS DISTINCT FROM atValue(t1.temp, t2.b);

SELECT COUNT(*) FROM tbl_tint t1, tbl_int t2
  WHERE atValues(t1.temp, t2.i) IS DISTINCT FROM atValue(t1.temp, t2.i);

SELECT COUNT(*) FROM tbl_tfloat t1, tbl_float t2
  WHERE atValues(t1.temp, t2.f) IS DISTINCT FROM atValue(t1.temp, t2.f);

SELECT COUNT(*) FROM tbl_ttext t1, tbl_text t2
  WHERE atValues(t1.temp, t2.t) IS DISTINCT FROM atValue(t1.temp, t2.t);

SELECT COUNT(*) FROM tbl_tbool t1, tbl_bool t2
  WHERE minusValues(t1.temp, t2.b) IS DISTINCT FROM minusValue(t1.temp, t2.b);

SELECT COUNT(*) FROM tbl_tint t1, tbl_int t2
  WHERE minusValues(t1.temp, t2.i) IS DISTINCT FROM minusValue(t1.temp, t2.i);

SELECT COUNT(*) FROM tbl_tfloat t1, tbl_float t2
  WHERE minusValues(t1.temp, t2.f) IS DISTINCT FROM minusValue(t1.temp, t2.f);

SELECT COUNT(*) FROM tbl_ttext t1, tbl_text t2
  WHERE minusValues(t1.temp, t2.t) IS DISTINCT FROM minusValue(t1.temp, t2.t);

SELECT COUNT(*) FROM tbl_tint t1, tbl_intspan t2
  WHERE atValues(t1.temp, t2.i) IS DISTINCT FROM atSpan(t1.temp, t2.i);

SELECT COUNT(*) FROM tbl_tfloat t1, tbl_floatspan t2
  WHERE atValues(t1.temp, t2.f) IS DISTINCT FROM atSpan(t1.temp, t2.f);

SELECT COUNT(*) FROM tbl_tint t1, tbl_intspan t2
  WHERE minusValues(t1.temp, t2.i) IS DISTINCT FROM minusSpan(t1.temp, t2.i);

SELECT COUNT(*) FROM tbl_tfloat t1, tbl_floatspan t2
  WHERE minusValues(t1.temp, t2.f) IS DISTINCT FROM minusSpan(t1.temp, t2.f);

SELECT COUNT(*) FROM tbl_tint t1, tbl_intspanset t2
  WHERE atValues(t1.temp, t2.i) IS DISTINCT FROM atSpanset(t1.temp, t2.i);

SELECT COUNT(*) FROM tbl_tfloat t1, tbl_floatspanset t2
  WHERE atValues(t1.temp, t2.f) IS DISTINCT FROM atSpanset(t1.temp, t2.f);

SELECT COUNT(*) FROM tbl_tint t1, tbl_intspanset t2
  WHERE minusValues(t1.temp, t2.i) IS DISTINCT FROM minusSpanset(t1.temp, t2.i);

SELECT COUNT(*) FROM tbl_tfloat t1, tbl_floatspanset t2
  WHERE minusValues(t1.temp, t2.f) IS DISTINCT FROM minusSpanset(t1.temp, t2.f);

SELECT mobilitydb_version() = mobilitydbVersion();

SELECT mobilitydb_full_version() = mobilitydbFullVersion();

SELECT _mobdb_span_sel('tbl_intspan'::regclass, 'i', '&&(intspan,intspan)'::regoperator, intspan '[50, 55]') =
  spanSel('tbl_intspan'::regclass, 'i', '&&(intspan,intspan)'::regoperator, intspan '[50, 55]');

SELECT _mobdb_span_sel('tbl_bigintspan'::regclass, 'b', '&&(bigintspan,bigintspan)'::regoperator, bigintspan '[50, 55]') =
  spanSel('tbl_bigintspan'::regclass, 'b', '&&(bigintspan,bigintspan)'::regoperator, bigintspan '[50, 55]');

SELECT _mobdb_span_sel('tbl_floatspan'::regclass, 'f', '&&(floatspan,floatspan)'::regoperator, floatspan '[50, 55]') =
  spanSel('tbl_floatspan'::regclass, 'f', '&&(floatspan,floatspan)'::regoperator, floatspan '[50, 55]');

SELECT _mobdb_span_sel('tbl_datespan'::regclass, 'd', '&&(datespan,datespan)'::regoperator, datespan '[2001-06-01, 2001-07-01]') =
  spanSel('tbl_datespan'::regclass, 'd', '&&(datespan,datespan)'::regoperator, datespan '[2001-06-01, 2001-07-01]');

SELECT _mobdb_span_sel('tbl_tstzspan'::regclass, 't', '&&(tstzspan,tstzspan)'::regoperator, tstzspan '[2001-06-01, 2001-07-01]') =
  spanSel('tbl_tstzspan'::regclass, 't', '&&(tstzspan,tstzspan)'::regoperator, tstzspan '[2001-06-01, 2001-07-01]');

SELECT _mobdb_span_joinsel('tbl_tstzspan'::regclass, 't', 'tbl_tstzspan'::regclass, 't', '&&(tstzspan,tstzspan)'::regoperator) =
  spanJoinSel('tbl_tstzspan'::regclass, 't', 'tbl_tstzspan'::regclass, 't', '&&(tstzspan,tstzspan)'::regoperator);

SELECT to_regprocedure('taggstate_serialize(internal)')::text;

SELECT to_regprocedure('taggstate_deserialize(bytea, internal)')::text;

SELECT COUNT(*) FROM (
  SELECT k % 10, spanUnion(i) AS a, spansetUnion(i) AS b
  FROM tbl_intspanset GROUP BY 1) AS t
  WHERE a IS DISTINCT FROM b;

SELECT COUNT(*) FROM (
  SELECT k % 10, spanUnion(b) AS a, spansetUnion(b) AS b
  FROM tbl_bigintspanset GROUP BY 1) AS t
  WHERE a IS DISTINCT FROM b;

SELECT COUNT(*) FROM (
  SELECT k % 10, spanUnion(f) AS a, spansetUnion(f) AS b
  FROM tbl_floatspanset GROUP BY 1) AS t
  WHERE a IS DISTINCT FROM b;

SELECT COUNT(*) FROM (
  SELECT k % 10, spanUnion(d) AS a, spansetUnion(d) AS b
  FROM tbl_datespanset GROUP BY 1) AS t
  WHERE a IS DISTINCT FROM b;

SELECT COUNT(*) FROM (
  SELECT k % 10, spanUnion(t) AS a, spansetUnion(t) AS b
  FROM tbl_tstzspanset GROUP BY 1) AS t
  WHERE a IS DISTINCT FROM b;


-- The deprecated names of the temporal types and their comments


SELECT p.oid::regprocedure, obj_description(p.oid, 'pg_proc')
  FROM pg_proc p
  WHERE obj_description(p.oid, 'pg_proc') LIKE 'Deprecated, removed in MobilityDB 1.5%'
    AND pg_get_function_identity_arguments(p.oid) ~ '^(tbool|tint|tfloat|ttext|intspanset|bigintspanset|floatspanset|datespanset|tstzspanset|regclass|internal|bytea)?(,|$)'
  ORDER BY p.oid::regprocedure::text;
