-------------------------------------------------------------------------------
-- The temporal relationships answer every pair of values that share time, and
-- are true at some instant exactly where the ever relationships are true.
--
-- They are costly for the geometries with arcs, so a query computes each once
-- per pair and reads both properties from it, on half of the geometries, ten of
-- most types. The symmetric relationships are compared in both orders of the
-- arguments on an eighth of them, taken from the other half.
-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- tContains
-------------------------------------------------------------------------------

WITH rel AS MATERIALIZED (
  SELECT tContains(g, temp) AS t, eContains(g, temp) AS e
  FROM tbl_geometry t1, tbl_tcbuffer t2 WHERE t1.k % 2 = 0 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;
SELECT COUNT(*) FROM tbl_tcbuffer, tbl_geometry WHERE tContains(temp, g) IS NOT NULL;

WITH rel AS MATERIALIZED (
  SELECT tContains(cb, temp) AS t, eContains(cb, temp) AS e
  FROM tbl_cbuffer, tbl_tcbuffer )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;
SELECT COUNT(*) FROM tbl_tcbuffer, tbl_cbuffer WHERE tContains(temp, cb) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tcbuffer t1, tbl_tcbuffer t2 WHERE tContains(t1.temp, t2.temp) IS NOT NULL;

-------------------------------------------------------------------------------
-- tCovers
-------------------------------------------------------------------------------

WITH rel AS MATERIALIZED (
  SELECT tCovers(g, temp) AS t, eCovers(g, temp) AS e
  FROM tbl_geometry t1, tbl_tcbuffer t2 WHERE t1.k % 2 = 0 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;
SELECT COUNT(*) FROM tbl_tcbuffer, tbl_geometry WHERE tCovers(temp, g) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tcbuffer t1, tbl_tcbuffer t2 WHERE tCovers(t1.temp, t2.temp) IS NOT NULL;

-------------------------------------------------------------------------------
-- tDisjoint
-------------------------------------------------------------------------------

WITH rel AS MATERIALIZED (
  SELECT tDisjoint(g, temp) AS t, eDisjoint(g, temp) AS e
  FROM tbl_geometry t1, tbl_tcbuffer t2 WHERE t1.k % 2 = 0 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;
SELECT COUNT(*) FROM tbl_geometry t1, tbl_tcbuffer t2
  WHERE t1.k % 8 = 1 AND (tDisjoint(temp, g) IS DISTINCT FROM tDisjoint(g, temp) OR
    eDisjoint(temp, g) IS DISTINCT FROM eDisjoint(g, temp));

WITH rel AS MATERIALIZED (
  SELECT tDisjoint(t1.temp, t2.temp) AS t, eDisjoint(t1.temp, t2.temp) AS e
  FROM tbl_tcbuffer t1, tbl_tcbuffer t2 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;

-------------------------------------------------------------------------------
-- tIntersects
-------------------------------------------------------------------------------

WITH rel AS MATERIALIZED (
  SELECT tIntersects(g, temp) AS t, eIntersects(g, temp) AS e
  FROM tbl_geometry t1, tbl_tcbuffer t2 WHERE t1.k % 2 = 0 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;
SELECT COUNT(*) FROM tbl_geometry t1, tbl_tcbuffer t2
  WHERE t1.k % 8 = 1 AND (tIntersects(temp, g) IS DISTINCT FROM tIntersects(g, temp) OR
    eIntersects(temp, g) IS DISTINCT FROM eIntersects(g, temp));

SELECT COUNT(*) FROM tbl_tcbuffer t1, tbl_tcbuffer t2
  WHERE tIntersects(t1.temp, t2.temp) ?= true <> eIntersects(t1.temp, t2.temp);

-------------------------------------------------------------------------------
-- tTouches
-------------------------------------------------------------------------------

WITH rel AS MATERIALIZED (
  SELECT tTouches(g, temp) AS t, eTouches(g, temp) AS e
  FROM tbl_geometry t1, tbl_tcbuffer t2 WHERE t1.k % 2 = 0 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;
SELECT COUNT(*) FROM tbl_geometry t1, tbl_tcbuffer t2
  WHERE t1.k % 8 = 1 AND (tTouches(temp, g) IS DISTINCT FROM tTouches(g, temp) OR
    eTouches(temp, g) IS DISTINCT FROM eTouches(g, temp));
SELECT COUNT(*) FROM tbl_tcbuffer t1, tbl_tcbuffer t2 WHERE tTouches(t1.temp, t2.temp) IS NOT NULL;

-------------------------------------------------------------------------------
-- tDwithin
-------------------------------------------------------------------------------

WITH rel AS MATERIALIZED (
  SELECT tDwithin(g, temp, 10) AS t, eDwithin(g, temp, 10) AS e
  FROM tbl_geometry t1, tbl_tcbuffer t2 WHERE t1.k % 2 = 0 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;
SELECT COUNT(*) FROM tbl_geometry t1, tbl_tcbuffer t2
  WHERE t1.k % 8 = 1 AND (tDwithin(temp, g, 10) IS DISTINCT FROM tDwithin(g, temp, 10) OR
    eDwithin(temp, g, 10) IS DISTINCT FROM eDwithin(g, temp, 10));

WITH rel AS MATERIALIZED (
  SELECT tDwithin(t1.temp, t2.temp, 10) AS t, eDwithin(t1.temp, t2.temp, 10) AS e
  FROM tbl_tcbuffer t1, tbl_tcbuffer t2 )
SELECT COUNT(t) AS answers, COUNT(*) FILTER (WHERE t ?= true <> e) AS differ FROM rel;

-------------------------------------------------------------------------------
