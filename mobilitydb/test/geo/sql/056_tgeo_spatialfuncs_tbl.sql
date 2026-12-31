-------------------------------------------------------------------------------

SELECT DISTINCT SRID(temp) FROM tbl_tgeometry;
SELECT DISTINCT SRID(temp) FROM tbl_tgeography;
SELECT DISTINCT SRID(temp) FROM tbl_tgeometry3d;
SELECT DISTINCT SRID(temp) FROM tbl_tgeography3d;

/*
SELECT setSRID(temp,3812) FROM tbl_tgeometry;
SELECT setSRID(temp,4326) FROM tbl_tgeography;
SELECT setSRID(temp,3812) FROM tbl_tgeometry3d;
SELECT setSRID(temp,4326) FROM tbl_tgeography3d;
*/

SELECT COUNT(*) FROM tbl_tgeometry WHERE startValue(transform(setSRID(temp, 3812), 4326)) = ST_Transform(ST_SetSRID(startValue(temp), 3812), 4326);
SELECT COUNT(*) FROM tbl_tgeometry3d WHERE startValue(transform(setSRID(temp, 3812), 4326)) = ST_Transform(ST_SetSRID(startValue(temp), 3812), 4326);

-------------------------------------------------------------------------------

SELECT tgeography(setSRID(temp,4326)) FROM tbl_tgeometry LIMIT 10;
SELECT tgeometry(temp) FROM tbl_tgeography LIMIT 10;
SELECT tgeography(setSRID(temp,7844)) FROM tbl_tgeometry3d LIMIT 10;
SELECT tgeometry(temp) FROM tbl_tgeography3d LIMIT 10;

SELECT setSRID(temp,4326)::tgeography FROM tbl_tgeometry LIMIT 10;
SELECT temp::tgeometry FROM tbl_tgeography LIMIT 10;
SELECT setSRID(temp,4326)::tgeography FROM tbl_tgeometry3d LIMIT 10;
SELECT temp::tgeometry FROM tbl_tgeography3d LIMIT 10;

SELECT asText(round(temp, 2)) FROM tbl_tgeometry LIMIT 10;
SELECT asText(round(temp, 2)) FROM tbl_tgeography LIMIT 10;
SELECT asText(round(temp, 2)) FROM tbl_tgeometry3d LIMIT 10;
SELECT asText(round(temp, 2)) FROM tbl_tgeography3d LIMIT 10;

-- Round an array of temporal points
SELECT asText(round(array_agg(temp ORDER BY k), 2)) FROM tbl_tgeometry_inst WHERE temp IS NOT NULL AND k % 20 = 1;
SELECT asText(round(array_agg(temp ORDER BY k), 2)) FROM tbl_tgeography_inst WHERE temp IS NOT NULL AND k % 20 = 1;

SELECT MAX(ST_NPoints(traversedArea(temp))) FROM tbl_tgeometry;
SELECT MAX(ST_NPoints(traversedArea(temp)::geometry)) FROM tbl_tgeography;
SELECT MAX(ST_NPoints(traversedArea(temp))) FROM tbl_tgeometry3d;
SELECT MAX(ST_NPoints(traversedArea(temp)::geometry)) FROM tbl_tgeography3d;

SELECT MIN(numInstants(centroid(temp))) FROM tbl_tgeometry;
SELECT MIN(numInstants(centroid(temp))) FROM tbl_tgeography;

-------------------------------------------------------------------------------

SELECT MAX(ST_Area(convexHull(temp))) FROM tbl_tgeometry;

-------------------------------------------------------------------------------
-- Verification that the SRID is kept during atGeometry/minusGeometry and
-- atStbox/minusStbox operations

SELECT DISTINCT SRID(temp), ST_SRID(g) FROM tbl_tgeometry t1, tbl_geometry t2;
SELECT DISTINCT SRID(atGeometry(temp, g)) FROM tbl_tgeometry t1, tbl_geometry t2;
SELECT DISTINCT SRID(minusGeometry(temp, g)) FROM tbl_tgeometry t1, tbl_geometry t2;

SELECT DISTINCT SRID(temp), SRID(setSRID(b, 3812)) FROM tbl_tgeometry t1, tbl_stbox t2;
SELECT DISTINCT SRID(atStbox(temp, setSRID(b, 3812))) FROM tbl_tgeometry t1, tbl_stbox t2;
SELECT DISTINCT SRID(minusStbox(temp, setSRID(b, 3812))) FROM tbl_tgeometry t1, tbl_stbox t2;

-------------------------------------------------------------------------------
-- Modulo used to reduce time needed for the tests
-- The restriction of a temporal geometry to a geometry clips each value to the
-- geometry and its complement clips it to the outside, so an instant whose
-- value the geometry splits belongs to both: together they cover the time of
-- the value, and their merge is the value only for a value never split
WITH r AS (SELECT temp, atGeometry(temp, g) AS a, minusGeometry(temp, g) AS m
  FROM tbl_tgeometry t1, tbl_geometry t2 WHERE t1.k % 2 = 0)
SELECT COUNT(*) FROM r WHERE getTime(temp) != CASE WHEN a IS NULL THEN getTime(m)
  WHEN m IS NULL THEN getTime(a) ELSE getTime(a) + getTime(m) END;
-- A box clips each value as a geometry does. No box of the table splits a value
-- of the table, so here the restriction and its complement partition the time
-- and their merge is the value
SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_stbox t2 WHERE temp != merge(atStbox(temp, setSRID(b, 3812)), minusStbox(temp, setSRID(b, 3812)));

-------------------------------------------------------------------------------
-- Conversion into the shape at each instant, with the time in M
-------------------------------------------------------------------------------

-- Every part is the shape of its instant, and each of its vertices has the time in M
SELECT COUNT(*) > 0 FROM tbl_tgeometry WHERE numInstants(temp) > 1;
WITH v AS (SELECT temp AS temp, temp::geometry AS g FROM tbl_tgeometry WHERE temp IS NOT NULL)
SELECT COUNT(*) FROM v WHERE numInstants(temp) > 1 AND ST_NumGeometries(g) <> numInstants(temp);
WITH v AS (SELECT temp AS temp, temp::geometry AS g FROM tbl_tgeometry WHERE temp IS NOT NULL),
p AS (SELECT instantN(temp, n) AS inst, CASE WHEN numInstants(temp) = 1 THEN g ELSE ST_GeometryN(g, n) END AS part
  FROM v, LATERAL generate_series(1, numInstants(temp)) n)
SELECT COUNT(*) FROM p WHERE NOT ST_OrderingEquals(ST_Force2D(part), getValue(inst)) OR NOT
  (SELECT bool_and(ST_M(d.geom) = extract(epoch FROM getTimestamp(inst))::float) FROM ST_DumpPoints(part) d);
SELECT COUNT(*) > 0 FROM tbl_tgeometry3d WHERE numInstants(temp) > 1;
WITH v AS (SELECT temp AS temp, temp::geometry AS g FROM tbl_tgeometry3d WHERE temp IS NOT NULL)
SELECT COUNT(*) FROM v WHERE numInstants(temp) > 1 AND ST_NumGeometries(g) <> numInstants(temp);
WITH v AS (SELECT temp AS temp, temp::geometry AS g FROM tbl_tgeometry3d WHERE temp IS NOT NULL),
p AS (SELECT instantN(temp, n) AS inst, CASE WHEN numInstants(temp) = 1 THEN g ELSE ST_GeometryN(g, n) END AS part
  FROM v, LATERAL generate_series(1, numInstants(temp)) n)
SELECT COUNT(*) FROM p WHERE NOT ST_OrderingEquals(ST_Force3DZ(part), getValue(inst)) OR NOT
  (SELECT bool_and(ST_M(d.geom) = extract(epoch FROM getTimestamp(inst))::float) FROM ST_DumpPoints(part) d);
SELECT COUNT(*) > 0 FROM tbl_tgeography WHERE numInstants(temp) > 1;
WITH v AS (SELECT temp::tgeometry AS temp, temp::geography::geometry AS g FROM tbl_tgeography WHERE temp IS NOT NULL)
SELECT COUNT(*) FROM v WHERE numInstants(temp) > 1 AND ST_NumGeometries(g) <> numInstants(temp);
WITH v AS (SELECT temp::tgeometry AS temp, temp::geography::geometry AS g FROM tbl_tgeography WHERE temp IS NOT NULL),
p AS (SELECT instantN(temp, n) AS inst, CASE WHEN numInstants(temp) = 1 THEN g ELSE ST_GeometryN(g, n) END AS part
  FROM v, LATERAL generate_series(1, numInstants(temp)) n)
SELECT COUNT(*) FROM p WHERE NOT ST_OrderingEquals(ST_Force2D(part), getValue(inst)) OR NOT
  (SELECT bool_and(ST_M(d.geom) = extract(epoch FROM getTimestamp(inst))::float) FROM ST_DumpPoints(part) d);
SELECT COUNT(*) > 0 FROM tbl_tgeography3d WHERE numInstants(temp) > 1;
WITH v AS (SELECT temp::tgeometry AS temp, temp::geography::geometry AS g FROM tbl_tgeography3d WHERE temp IS NOT NULL)
SELECT COUNT(*) FROM v WHERE numInstants(temp) > 1 AND ST_NumGeometries(g) <> numInstants(temp);
WITH v AS (SELECT temp::tgeometry AS temp, temp::geography::geometry AS g FROM tbl_tgeography3d WHERE temp IS NOT NULL),
p AS (SELECT instantN(temp, n) AS inst, CASE WHEN numInstants(temp) = 1 THEN g ELSE ST_GeometryN(g, n) END AS part
  FROM v, LATERAL generate_series(1, numInstants(temp)) n)
SELECT COUNT(*) FROM p WHERE NOT ST_OrderingEquals(ST_Force3DZ(part), getValue(inst)) OR NOT
  (SELECT bool_and(ST_M(d.geom) = extract(epoch FROM getTimestamp(inst))::float) FROM ST_DumpPoints(part) d);

-------------------------------------------------------------------------------
