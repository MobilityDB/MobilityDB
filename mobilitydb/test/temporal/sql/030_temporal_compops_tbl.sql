-------------------------------------------------------------------------------
-- Ever/always comparison functions
-------------------------------------------------------------------------------

-- This test creates its indexes on copies of the tables of the setup scripts,
-- which hide those tables in its session: every test reads them, and an
-- index on them would change the plans of the other tests.
CREATE TEMP TABLE tbl_tbool_big AS TABLE tbl_tbool_big;
CREATE TEMP TABLE tbl_tint_big AS TABLE tbl_tint_big;
CREATE TEMP TABLE tbl_tfloat_big AS TABLE tbl_tfloat_big;
CREATE TEMP TABLE tbl_ttext_big AS TABLE tbl_ttext_big;
ANALYZE tbl_tbool_big, tbl_tint_big, tbl_tfloat_big, tbl_ttext_big;

SELECT COUNT(*) FROM tbl_tbool WHERE temp ?= startValue(temp);
SELECT COUNT(*) FROM tbl_tint WHERE temp ?= startValue(temp);
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ?= startValue(temp);
SELECT COUNT(*) FROM tbl_ttext WHERE temp ?= startValue(temp);

SELECT COUNT(*) FROM tbl_tbool WHERE startValue(temp) ?= temp;
SELECT COUNT(*) FROM tbl_tint WHERE startValue(temp) ?= temp;
SELECT COUNT(*) FROM tbl_tfloat WHERE startValue(temp) ?= temp;
SELECT COUNT(*) FROM tbl_ttext WHERE startValue(temp) ?= temp;

SELECT COUNT(*) FROM tbl_tbool WHERE temp %= true;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp %= i;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp %= f;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp %= t;

SELECT COUNT(*) FROM tbl_tbool WHERE true %= temp;
SELECT COUNT(*) FROM tbl_int, tbl_tint WHERE i %= temp;
SELECT COUNT(*) FROM tbl_float, tbl_tfloat WHERE f %= temp;
SELECT COUNT(*) FROM tbl_text, tbl_ttext WHERE t %= temp;

SELECT COUNT(*) FROM tbl_tbool WHERE temp ?<> startValue(temp);
SELECT COUNT(*) FROM tbl_tint WHERE temp ?<> startValue(temp);
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ?<> startValue(temp);
SELECT COUNT(*) FROM tbl_ttext WHERE temp ?<> startValue(temp);

SELECT COUNT(*) FROM tbl_tbool WHERE startValue(temp) ?<> temp;
SELECT COUNT(*) FROM tbl_tint WHERE startValue(temp) ?<> temp;
SELECT COUNT(*) FROM tbl_tfloat WHERE startValue(temp) ?<> temp;
SELECT COUNT(*) FROM tbl_ttext WHERE startValue(temp) ?<> temp;

SELECT COUNT(*) FROM tbl_tbool WHERE temp %<> true;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp %<> i;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp %<> f;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp %<> t;

SELECT COUNT(*) FROM tbl_tbool WHERE true %<> temp;
SELECT COUNT(*) FROM tbl_int, tbl_tint WHERE i %<> temp;
SELECT COUNT(*) FROM tbl_float, tbl_tfloat WHERE f %<> temp;
SELECT COUNT(*) FROM tbl_text, tbl_ttext WHERE t %<> temp;

SELECT COUNT(*) FROM tbl_tint WHERE temp ?< startValue(temp);
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ?< startValue(temp);
SELECT COUNT(*) FROM tbl_ttext WHERE temp ?< startValue(temp);

SELECT COUNT(*) FROM tbl_tint WHERE startValue(temp) ?< temp;
SELECT COUNT(*) FROM tbl_tfloat WHERE startValue(temp) ?< temp;
SELECT COUNT(*) FROM tbl_ttext WHERE startValue(temp) ?< temp;

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp %< i;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp %< f;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp %< t;

SELECT COUNT(*) FROM tbl_int, tbl_tint WHERE i %< temp;
SELECT COUNT(*) FROM tbl_float, tbl_tfloat WHERE f %< temp;
SELECT COUNT(*) FROM tbl_text, tbl_ttext WHERE t %< temp;

SELECT COUNT(*) FROM tbl_tint WHERE temp ?<= startValue(temp);
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ?<= startValue(temp);
SELECT COUNT(*) FROM tbl_ttext WHERE temp ?<= startValue(temp);

SELECT COUNT(*) FROM tbl_tint WHERE startValue(temp) ?<= temp;
SELECT COUNT(*) FROM tbl_tfloat WHERE startValue(temp) ?<= temp;
SELECT COUNT(*) FROM tbl_ttext WHERE startValue(temp) ?<= temp;

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp %<= i;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp %<= f;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp %<= t;

SELECT COUNT(*) FROM tbl_int, tbl_tint WHERE i %<= temp;
SELECT COUNT(*) FROM tbl_float, tbl_tfloat WHERE f %<= temp;
SELECT COUNT(*) FROM tbl_text, tbl_ttext WHERE t %<= temp;

SELECT COUNT(*) FROM tbl_tint WHERE temp ?> startValue(temp);
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ?> startValue(temp);
SELECT COUNT(*) FROM tbl_ttext WHERE temp ?> startValue(temp);

SELECT COUNT(*) FROM tbl_tint WHERE startValue(temp) ?> temp;
SELECT COUNT(*) FROM tbl_tfloat WHERE startValue(temp) ?> temp;
SELECT COUNT(*) FROM tbl_ttext WHERE startValue(temp) ?> temp;

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp %> i;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp %> f;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp %> t;

SELECT COUNT(*) FROM tbl_int, tbl_tint WHERE i %> temp;
SELECT COUNT(*) FROM tbl_float, tbl_tfloat WHERE f %> temp;
SELECT COUNT(*) FROM tbl_text, tbl_ttext WHERE t %> temp;

SELECT COUNT(*) FROM tbl_tint WHERE temp ?>= startValue(temp);
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ?>= startValue(temp);
SELECT COUNT(*) FROM tbl_ttext WHERE temp ?>= startValue(temp);

SELECT COUNT(*) FROM tbl_tint WHERE startValue(temp) ?>= temp;
SELECT COUNT(*) FROM tbl_tfloat WHERE startValue(temp) ?>= temp;
SELECT COUNT(*) FROM tbl_ttext WHERE startValue(temp) ?>= temp;

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp %>= i;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp %>= f;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp %>= t;

SELECT COUNT(*) FROM tbl_int, tbl_tint WHERE i %>= temp;
SELECT COUNT(*) FROM tbl_float, tbl_tfloat WHERE temp %>= temp;
SELECT COUNT(*) FROM tbl_text, tbl_ttext WHERE temp %>= temp;

-------------------------------------------------------------------------------

-- RESTRICTION SELECTIVITY
-- Test index support function

-- Whether the plan of a query probes an index, the ever and always equality of
-- a temporal number and a number being rewritten into the overlaps of the box
-- of the value with the box of the number
CREATE FUNCTION pg_temp.test_probes_index(query text)
RETURNS boolean LANGUAGE plpgsql AS $$
DECLARE
  line text;
BEGIN
  SET LOCAL enable_seqscan = off;
  FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) ' || query LOOP
    IF line LIKE '%Index Cond%' THEN
      RETURN true;
    END IF;
  END LOOP;
  RETURN false;
END;
$$;

CREATE INDEX tbl_tbool_big_rtree_idx ON tbl_tbool_big USING gist(temp);
CREATE INDEX tbl_tint_big_rtree_idx ON tbl_tint_big USING gist(temp);
CREATE INDEX tbl_tfloat_big_rtree_idx ON tbl_tfloat_big USING gist(temp);
CREATE INDEX tbl_ttext_rtree_idx ON tbl_ttext_big USING gist(temp);

-- EXPLAIN ANALYZE
SELECT COUNT(*) FROM tbl_tint_big WHERE temp ?= 1;
SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp ?= 1.5;
SELECT COUNT(*) FROM tbl_ttext_big WHERE temp ?= text 'AAA';

SELECT COUNT(*) FROM tbl_tint_big WHERE temp %= 1;
SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp %= 1.5;
SELECT COUNT(*) FROM tbl_ttext_big WHERE temp %= text 'AAA';

SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tint_big WHERE temp ?= 1');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp ?= 1.5');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tint_big WHERE temp %= 1');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp %= 1.5');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tfloat_big WHERE eEqual(temp, 1.5)');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tfloat_big WHERE aEqual(temp, 1.5)');

DROP INDEX tbl_tbool_big_rtree_idx;
DROP INDEX tbl_tint_big_rtree_idx;
DROP INDEX tbl_tfloat_big_rtree_idx;
DROP INDEX tbl_ttext_rtree_idx;

-------------------------------------------------------------------------------

-- RESTRICTION SELECTIVITY
-- Test index support function

CREATE INDEX tbl_tbool_big_quadtree_idx ON tbl_tbool_big USING spgist(temp);
CREATE INDEX tbl_tint_big_quadtree_idx ON tbl_tint_big USING spgist(temp);
CREATE INDEX tbl_tfloat_big_quadtree_idx ON tbl_tfloat_big USING spgist(temp);
CREATE INDEX tbl_ttext_quadtree_idx ON tbl_ttext_big USING spgist(temp);

-- EXPLAIN ANALYZE
SELECT COUNT(*) FROM tbl_tint_big WHERE temp ?= 1;
SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp ?= 1.5;
SELECT COUNT(*) FROM tbl_tint_big WHERE temp %= 1;
SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp %= 1.5;

SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tint_big WHERE temp ?= 1');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp ?= 1.5');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tint_big WHERE temp %= 1');
SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_tfloat_big WHERE temp %= 1.5');

DROP INDEX tbl_tbool_big_quadtree_idx;
DROP INDEX tbl_tint_big_quadtree_idx;
DROP INDEX tbl_tfloat_big_quadtree_idx;
DROP INDEX tbl_ttext_quadtree_idx;

DROP FUNCTION pg_temp.test_probes_index(text);

-------------------------------------------------------------------------------
-- Ever comparisons
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_bool t1, tbl_tbool t2 WHERE t1.b ?= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_bool t2 WHERE t1.temp ?= t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tbool t2 WHERE t1.temp ?= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_bool t1, tbl_tbool t2 WHERE t1.b ?<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_bool t2 WHERE t1.temp ?<> t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tbool t2 WHERE t1.temp ?<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_int t1, tbl_tint t2 WHERE t1.i ?= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_int t2 WHERE t1.temp ?= t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp ?= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_int t1, tbl_tint t2 WHERE t1.i ?<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_int t2 WHERE t1.temp ?<> t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp ?<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_float t1, tbl_tfloat t2 WHERE t1.f ?= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_float t2 WHERE t1.temp ?= t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp ?= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_float t1, tbl_tfloat t2 WHERE t1.f ?<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_float t2 WHERE t1.temp ?<> t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp ?<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_text t1, tbl_ttext t2 WHERE t1.t ?= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_text t2 WHERE t1.temp ?= t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp ?= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_text t1, tbl_ttext t2 WHERE t1.t ?<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_text t2 WHERE t1.temp ?<> t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp ?<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------
-- Always comparisons
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_bool t1, tbl_tbool t2 WHERE t1.b %= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_bool t2 WHERE t1.temp %= t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tbool t2 WHERE t1.temp %= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_bool t1, tbl_tbool t2 WHERE t1.b %<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_bool t2 WHERE t1.temp %<> t2.b IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tbool t2 WHERE t1.temp %<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_int t1, tbl_tint t2 WHERE t1.i %= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_int t2 WHERE t1.temp %= t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp %= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_int t1, tbl_tint t2 WHERE t1.i %<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_int t2 WHERE t1.temp %<> t2.i IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp %<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_float t1, tbl_tfloat t2 WHERE t1.f %= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_float t2 WHERE t1.temp %= t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp %= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_float t1, tbl_tfloat t2 WHERE t1.f %<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_float t2 WHERE t1.temp %<> t2.f IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp %<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_text t1, tbl_ttext t2 WHERE t1.t %= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_text t2 WHERE t1.temp %= t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp %= t2.temp IS NOT NULL;

SELECT COUNT(*) FROM tbl_text t1, tbl_ttext t2 WHERE t1.t %<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_text t2 WHERE t1.temp %<> t2.t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp %<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------
-- Temporal eq
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE true #= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool WHERE temp #= true IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tbool t2 WHERE t1.temp #= t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE i #= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp #= i IS NOT NULL;

SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE f #= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp #= f IS NOT NULL;


SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp #= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp #= t2.temp IS NOT NULL;

/* Roundoff errors */
SELECT DISTINCT (temp #= temp) = (temp #= temp + 1e-16) FROM tbl_tfloat WHERE temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE t #= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp #= t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp #= t2.temp IS NOT NULL;

-------------------------------------------------------------------------------
-- Temporal ne
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE true #<> temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool WHERE temp #<> true IS NOT NULL;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tbool t2 WHERE t1.temp #<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE i #<> temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp #<> i IS NOT NULL;

SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE f #<> temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp #<> f IS NOT NULL;

SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp #<> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp #<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE t #<> temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp #<> t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp #<> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------
-- Temporal lt
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE i #< temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp #< i IS NOT NULL;

SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE f #< temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp #< f IS NOT NULL;

SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp #< t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp #< t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE t #< temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp #< t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp #< t2.temp IS NOT NULL;

-------------------------------------------------------------------------------
-- Temporal gt
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE i #> temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp #> i IS NOT NULL;

SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE f #> temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp #> f IS NOT NULL;

SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp #> t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp #> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE t #> temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp #> t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp #> t2.temp IS NOT NULL;

-------------------------------------------------------------------------------
-- Temporal le
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE i #<= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp #<= i IS NOT NULL;

SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE f #<= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp #<= f IS NOT NULL;

SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp #<= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp #<= t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE t #<= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp #<= t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp #<= t2.temp IS NOT NULL;

-------------------------------------------------------------------------------
-- Temporal ge
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE i #>= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tint, tbl_int WHERE temp #>= i IS NOT NULL;

SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE f #>= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat, tbl_float WHERE temp #>= f IS NOT NULL;

SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2 WHERE t1.temp #>= t2.temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp #>= t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE t #>= temp IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext, tbl_text WHERE temp #>= t IS NOT NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp #>= t2.temp IS NOT NULL;

-------------------------------------------------------------------------------

-- Ever and always overlaps: a temporal number lies in a box when its
-- restriction to the box is not empty, and always lies in it when its
-- restriction to the complement of the box is empty; a temporal value is
-- defined in a span when its restriction to the span is not empty, and always
-- when its restriction to the complement of the span is empty

SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2
WHERE t1.temp ?&& tbox(t2.temp) <> (atTbox(t1.temp, tbox(t2.temp)) IS NOT NULL);
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2
WHERE t1.temp %&& tbox(t2.temp) <> (minusTbox(t1.temp, tbox(t2.temp)) IS NULL);
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2
WHERE tbox(t2.temp) ?&& t1.temp <> t1.temp ?&& tbox(t2.temp);
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_floatspan t2
WHERE t1.temp ?&& tbox(t2.f) <> (atTbox(t1.temp, tbox(t2.f)) IS NOT NULL);
SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2
WHERE t1.temp ?&& tbox(t2.temp) <> (atTbox(t1.temp, tbox(t2.temp)) IS NOT NULL);
SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2
WHERE t1.temp %&& tbox(t2.temp) <> (minusTbox(t1.temp, tbox(t2.temp)) IS NULL);
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp ?&& tbox(t2.temp);
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2 WHERE t1.temp %&& tbox(t2.temp);

SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspan t2
WHERE t1.temp ?&& t2.t <> (atTime(t1.temp, t2.t) IS NOT NULL);
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspan t2
WHERE t1.temp %&& t2.t <> (minusTime(t1.temp, t2.t) IS NULL);
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tbool t2
WHERE t1.temp ?&& timeSpan(t2.temp) <> (atTime(t1.temp, timeSpan(t2.temp)) IS NOT NULL);
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tstzspan t2
WHERE t2.t ?&& t1.temp <> t1.temp ?&& t2.t;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspan t2 WHERE t1.temp ?&& t2.t;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspan t2 WHERE t1.temp %&& t2.t;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspan t2 WHERE t1.temp && t2.t;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspan t2
WHERE t1.temp && t2.t AND atTime(t1.temp, t2.t) IS NULL;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2
WHERE t1.temp ?&& timeSpan(t2.temp) <> (atTime(t1.temp, timeSpan(t2.temp)) IS NOT NULL);
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2
WHERE t1.temp %&& timeSpan(t2.temp) <> (minusTime(t1.temp, timeSpan(t2.temp)) IS NULL);
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp ?&& timeSpan(t2.temp);
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2 WHERE t1.temp %&& timeSpan(t2.temp);

-- A temporal value is ever (always) defined in a timestamptz span set exactly
-- when its restriction to the span set is not empty (its restriction to the
-- complement is empty): the span set is read exactly, never through the span
-- bounding it, which the last count of each type tells apart
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tstzspanset t2
WHERE t1.temp ?&& t2.t <> (atTime(t1.temp, t2.t) IS NOT NULL);
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tstzspanset t2
WHERE t1.temp %&& t2.t <> (minusTime(t1.temp, t2.t) IS NULL);
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tstzspanset t2
WHERE t2.t ?&& t1.temp <> t1.temp ?&& t2.t OR t2.t %&& t1.temp <> t1.temp %&& t2.t;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tstzspanset t2 WHERE t1.temp ?&& t2.t;
SELECT COUNT(*) FROM tbl_tbool t1, tbl_tstzspanset t2
WHERE t1.temp && t2.t AND NOT t1.temp ?&& t2.t;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspanset t2
WHERE t1.temp ?&& t2.t <> (atTime(t1.temp, t2.t) IS NOT NULL);
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspanset t2
WHERE t1.temp %&& t2.t <> (minusTime(t1.temp, t2.t) IS NULL);
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspanset t2 WHERE t1.temp ?&& t2.t;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_tstzspanset t2
WHERE t1.temp && t2.t AND NOT t1.temp ?&& t2.t;
-- The span sets above seldom meet a value, so each value is also read
-- against its own time, which it ever and always overlaps, and against the
-- holes of its time, which its bounding span overlaps and it never does
WITH t(temp, own, holes) AS (
  SELECT temp, getTime(temp), timeSpan(temp) - getTime(temp) FROM tbl_tbool )
SELECT COUNT(*), COUNT(*) FILTER (WHERE temp ?&& own AND own ?&& temp),
  COUNT(*) FILTER (WHERE temp %&& own AND own %&& temp),
  COUNT(*) FILTER (WHERE holes && temp),
  COUNT(*) FILTER (WHERE temp ?&& holes OR holes ?&& temp OR temp %&& holes)
FROM t;
WITH t(temp, own, holes) AS (
  SELECT temp, getTime(temp), timeSpan(temp) - getTime(temp) FROM tbl_ttext )
SELECT COUNT(*), COUNT(*) FILTER (WHERE temp ?&& own AND own ?&& temp),
  COUNT(*) FILTER (WHERE temp %&& own AND own %&& temp),
  COUNT(*) FILTER (WHERE holes && temp),
  COUNT(*) FILTER (WHERE temp ?&& holes OR holes ?&& temp OR temp %&& holes)
FROM t;

-- Two temporal numbers overlap at an instant where they are equal, two other
-- temporal values at every instant they share
SELECT COUNT(*) FROM tbl_tfloat t1, tbl_tfloat t2
WHERE t1.temp ?&& t2.temp <> t1.temp ?= t2.temp;
SELECT COUNT(*) FROM tbl_tint t1, tbl_tint t2
WHERE t1.temp %&& t2.temp <> t1.temp %= t2.temp;
SELECT COUNT(*) FROM tbl_ttext t1, tbl_ttext t2
WHERE t1.temp ?&& t2.temp <> (atTime(t1.temp, getTime(t2.temp)) IS NOT NULL);

-------------------------------------------------------------------------------
