-- Value-level tests for tpcpatch — same constructor-function pattern
-- as 420_tpcpoint.sql.

\set patch1 'PC_Patch(ARRAY[PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]), PC_MakePoint(1, ARRAY[2.0, 2.0, 2.0]::float[])])'
\set patch2 'PC_Patch(ARRAY[PC_MakePoint(1, ARRAY[5.0, 5.0, 5.0]::float[]), PC_MakePoint(1, ARRAY[6.0, 6.0, 6.0]::float[])])'

\set inst1 'tpcpatch(:patch1, ''2024-01-01''::timestamptz)'
\set inst2 'tpcpatch(:patch2, ''2024-01-02''::timestamptz)'
\set inst3 'tpcpatch(:patch1, ''2024-01-03''::timestamptz)'
\set inst4 'tpcpatch(:patch2, ''2024-01-04''::timestamptz)'

-------------------------------------------------------------------------------
-- Ergonomic pcpatch constructor — same value as the verbose form.
-------------------------------------------------------------------------------

SELECT pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0))::text =
  (:patch1)::text;
-- inline use inside tpcpatch + numPoints round-trip
SELECT numPoints(tpcpatch(
  pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)),
  '2024-01-01'::timestamptz)) = 2;
-- A value and a span (set) build a step sequence (set)
SELECT tempSubtype(tpcpatch(pcpatch(pcpoint(1, 1, 1, 1),
  pcpoint(1, 2, 2, 2)), tstzspan '[2001-01-01, 2001-01-02]')),
  interp(tpcpatch(pcpatch(pcpoint(1, 1, 1, 1),
  pcpoint(1, 2, 2, 2)), tstzspan '[2001-01-01, 2001-01-02]'));
SELECT tempSubtype(tpcpatch(pcpatch(pcpoint(1, 1, 1, 1),
  pcpoint(1, 2, 2, 2)), tstzspanset '{[2001-01-01, 2001-01-02], [2001-01-03, 2001-01-04]}')),
  interp(tpcpatch(pcpatch(pcpoint(1, 1, 1, 1),
  pcpoint(1, 2, 2, 2)), tstzspanset '{[2001-01-01, 2001-01-02], [2001-01-03, 2001-01-04]}'));
-- the static accessors of a pcpatch
SELECT numPoints(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)));
SELECT pointN(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)), 2)
  = pcpoint(1, 2.0, 2.0, 2.0);
SELECT pointN(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)), -2)
  = pcpoint(1, 1.0, 1.0, 1.0);
SELECT pointN(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)), 3)
  IS NULL;

-------------------------------------------------------------------------------
-- SRID
-------------------------------------------------------------------------------

-- pcid 1 is registered with SRID 0 in the test fixture.
SELECT SRID(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)));
-- A patch and a point sharing the same pcid resolve the same SRID: both
-- go through the same schema lookup.
SELECT SRID(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0))) =
  SRID(pcpoint(1, 1.0, 1.0, 1.0));

-------------------------------------------------------------------------------
-- Text output
-------------------------------------------------------------------------------

-- asText produces the same string as the type's own output function, and the
-- cast to text goes through it.
SELECT asText(:inst1) = format('%s', :inst1);
SELECT (:inst1)::text = asText(:inst1);
-- The array form maps over the elements.
SELECT array_length(asText(ARRAY[:inst1, :inst2]), 1);
-- The array form and the element-wise form agree: the representation must
-- not depend on pgpointcloud's uninitialized struct-tail padding.
SELECT asText(ARRAY[:inst1, :inst2]) = ARRAY[asText(:inst1), asText(:inst2)];

-------------------------------------------------------------------------------
-- Binary and extended forms
-- The plain forms omit the SRID and the extended forms state the one of the
-- schema, so both are read under a schema declaring one.
-------------------------------------------------------------------------------

INSERT INTO pointcloud_formats (pcid, srid, schema)
SELECT 6, 4326, schema FROM pointcloud_formats WHERE pcid = 1;

WITH t AS (SELECT tpcpatchSeq(ARRAY[
  tpcpatch(pcpatch(pcpoint(6, 1.0, 1.0, 1.0), pcpoint(6, 2.0, 2.0, 2.0)),
    '2024-01-01'::timestamptz),
  tpcpatch(pcpatch(pcpoint(6, 5.0, 5.0, 5.0)),
    '2024-01-02'::timestamptz)]) AS temp)
SELECT tpcpatchFromBinary(asBinary(temp)) = temp AS wkb_roundtrips,
  tpcpatchFromHexWKB(asHexWKB(temp)) = temp AS hexwkb_roundtrips,
  tpcpatchFromEWKB(asEWKB(temp)) = temp AS ewkb_roundtrips,
  tpcpatchFromHexEWKB(asHexEWKB(temp)) = temp AS hexewkb_roundtrips,
  tpcpatchFromText(asText(temp)) = temp AS text_roundtrips,
  tpcpatchFromEWKT(asEWKT(temp)) = temp AS ewkt_roundtrips,
  asEWKT(temp)::tpcpatch = temp AS ewkt_cast_roundtrips,
  octet_length(asEWKB(temp)) - octet_length(asBinary(temp)) AS extra_bytes,
  split_part(asEWKT(temp), ';', 1) AS ewkt_srid,
  SRID(temp) AS srid
FROM t;
-- A stated SRID other than the one of the schema is refused, in text and in
-- binary
SELECT tpcpatchFromEWKT('SRID=3857;' || asText(tpcpatch(
  pcpatch(pcpoint(6, 1.0, 1.0, 1.0)), '2024-01-01'::timestamptz)));
SELECT tpcpatchFromHexEWKB(replace(asHexEWKB(tpcpatch(
  pcpatch(pcpoint(6, 1.0, 1.0, 1.0)), '2024-01-01'::timestamptz), 'XDR'),
  '000010E6', '00000F11'));
-- The array form states the SRID of each element, as the element-wise form does
WITH a AS (SELECT ARRAY[
  tpcpatch(pcpatch(pcpoint(6, 1.0, 1.0, 1.0)), '2024-01-01'::timestamptz),
  tpcpatch(pcpatch(pcpoint(6, 5.0, 5.0, 5.0)), '2024-01-02'::timestamptz)] AS arr)
SELECT asEWKT(arr) = ARRAY[asEWKT(arr[1]), asEWKT(arr[2])] AS elementwise,
  split_part((asEWKT(arr))[1], ';', 1) AS ewkt_srid
FROM a;
-- A schema declaring no SRID refuses a stated one
SELECT tpcpatchFromEWKT('SRID=4326;' || asText(:inst1));

-- A patch is read against a geometry of the SRID of its schema, and a geometry
-- of another SRID is refused
SELECT tpcpatch(pcpatch(pcpoint(6, 1.0, 1.0, 1.0), pcpoint(6, 2.0, 2.0, 2.0)),
  '2024-01-01'::timestamptz) AS inst6 \gset
SELECT
  numPoints(atGeometry(:'inst6'::tpcpatch, g)) AS at,
  numPoints(minusGeometry(:'inst6'::tpcpatch, g)) AS minus,
  eIntersects(:'inst6'::tpcpatch, g) AS intersects
FROM (SELECT geometry 'SRID=4326;Polygon((0 0,1.5 0,1.5 1.5,0 1.5,0 0))') t(g);
SELECT atGeometry(:'inst6'::tpcpatch,
  geometry 'Polygon((0 0,1.5 0,1.5 1.5,0 1.5,0 0))');
SELECT minusGeometry(:'inst6'::tpcpatch,
  geometry 'SRID=3857;Polygon((0 0,1.5 0,1.5 1.5,0 1.5,0 0))');
SELECT eIntersects(:'inst6'::tpcpatch,
  geometry 'Polygon((0 0,1.5 0,1.5 1.5,0 1.5,0 0))');

DELETE FROM pointcloud_formats WHERE pcid = 6;

-------------------------------------------------------------------------------
-- pcid + per-instant point counts
-------------------------------------------------------------------------------

SELECT pcid(:inst1);
SELECT startNumPoints(:inst1);
SELECT endNumPoints(:inst1);
SELECT numInstants(:inst1);
SELECT numInstants(tpcpatchSeq(ARRAY[:inst1, :inst2]));

-------------------------------------------------------------------------------
-- Inherited Temporal<T> accessors
-------------------------------------------------------------------------------

SELECT tempBasetype(:inst1);
SELECT getTimestamp(:inst1);
SELECT numPoints(tpcpatch(getValue(:inst1), '2024-01-05'::timestamptz));
SELECT lowerInc(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT upperInc(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT timestamps(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT numSequences(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT numInstants(startSequence(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])));
SELECT numInstants(endSequence(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])));
SELECT numInstants(sequenceN(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 1));
SELECT array_length(sequences(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])), 1);
SELECT array_length(segments(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])), 1);

-------------------------------------------------------------------------------
-- numPoints(tpcpatch) — total points across every instant
-------------------------------------------------------------------------------

SELECT numPoints(:inst1);                                  -- 2 (one instant, two points)
SELECT numPoints(tpcpatchSeq(ARRAY[:inst1, :inst2]));      -- 4 (two instants, two points each)
SELECT numPoints(tpcpatchSeqSet(ARRAY[                     -- 8 (a 2-instant seq + two singletons, non-overlapping)
  tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tpcpatchSeq(ARRAY[:inst3]),
  tpcpatchSeq(ARRAY[:inst4])]));

-------------------------------------------------------------------------------
-- points(tpcpatch) — SRF: (timestamp, pcpoint) per point in each instant
-------------------------------------------------------------------------------

-- Row count = total number of points (matches numPoints).
SELECT COUNT(*) FROM points(:inst1);                       -- 2
SELECT COUNT(*) FROM points(tpcpatchSeq(ARRAY[:inst1, :inst2])); -- 4

-- All emitted timestamps belong to the input's timestamps.
SELECT bool_and(t IN ('2024-01-01'::timestamptz, '2024-01-02'::timestamptz))
FROM points(tpcpatchSeq(ARRAY[:inst1, :inst2]));

-- Per-instant grouping count matches per-instant numPoints.
SELECT bool_and(c = 2)
FROM (SELECT t, COUNT(*) c FROM points(tpcpatchSeq(ARRAY[:inst1, :inst2]))
      GROUP BY t) x;

-------------------------------------------------------------------------------
-- Time accessors
-------------------------------------------------------------------------------

SELECT startTimestamp(tpcpatchSeq(ARRAY[:inst1, :inst2]));
SELECT endTimestamp(tpcpatchSeq(ARRAY[:inst1, :inst2]));
SELECT pcid(tpcpatchSeq(ARRAY[:inst1, :inst2]));

-- Cast to tstzspan matches timeSpan.
SELECT (tpcpatchSeq(ARRAY[:inst1, :inst2]))::tstzspan =
  timeSpan(tpcpatchSeq(ARRAY[:inst1, :inst2]));

-- Cast to tpcbox: the bounding box of the value.
SELECT (:inst1)::tpcbox;
SELECT tpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2])) =
  extent(x) FROM unnest(ARRAY[:inst1, :inst2]) x;

-------------------------------------------------------------------------------
-- Comparisons
-------------------------------------------------------------------------------

SELECT (:inst1) = (:inst1);
SELECT (:inst1) = (:inst2);
SELECT (:inst1) <> (:inst2);
SELECT (:inst1) < (:inst2);

-- Two patches built by separate calls from the same points deduplicate into
-- one set value, and compare equal once lifted: the comparison must not reach
-- the bytes the serialized layout reserves past the statistics and the packed
-- points.
SELECT numValues(set(ARRAY[:patch1,
  PC_Patch(ARRAY[PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]),
    PC_MakePoint(1, ARRAY[2.0, 2.0, 2.0]::float[])])]));
SELECT (:inst1) = tpcpatch(PC_Patch(ARRAY[
  PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]),
  PC_MakePoint(1, ARRAY[2.0, 2.0, 2.0]::float[])]), '2024-01-01'::timestamptz);

-------------------------------------------------------------------------------
-- Transformations
-------------------------------------------------------------------------------

SELECT tpcpatchInst(:inst1) IS NOT NULL;
SELECT tpcpatchSeq(:inst1) IS NOT NULL;
SELECT tpcpatchSeqSet(:inst1) IS NOT NULL;
SELECT setInterp(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]), 'step')
  IS NOT NULL;
SELECT shiftTime(:inst1, interval '1 day') IS NOT NULL;
SELECT scaleTime(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]),
  interval '2 days') IS NOT NULL;
SELECT shiftScaleTime(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]),
  interval '1 day', interval '2 days') IS NOT NULL;
SELECT tsample(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]),
  interval '1 day') IS NOT NULL;

-------------------------------------------------------------------------------
-- Restrictions — at/minusValue(s), at/minusTime, at/minusTpcbox.
-------------------------------------------------------------------------------

-- Value restrictions: present value → at / minus non-null; value set →
-- at / minus non-null; absent value → at NULL.
SELECT atValue(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]), :patch1)
  IS NOT NULL;
SELECT minusValue(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]), :patch1)
  IS NOT NULL;
SELECT atValues(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]),
  set(ARRAY[:patch1, :patch2])) IS NOT NULL;
SELECT minusValues(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]),
  set(ARRAY[:patch1])) IS NOT NULL;
SELECT atValue(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3, :inst4]),
  PC_Patch(ARRAY[PC_MakePoint(1, ARRAY[9.0, 9.0, 9.0]::float[])])) IS NULL;

SELECT atTime(tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tstzspan '[2024-01-02, 2024-01-03]') IS NOT NULL;
SELECT atTpcbox(:inst1, tpcboxZT(0, 0, 0, 10, 10, 10,
  tstzspan '[2024-01-01, 2024-01-31]', 1)) IS NOT NULL;
SELECT minusTpcbox(:inst1, tpcboxZT(0, 0, 0, 10, 10, 10,
  tstzspan '[2024-01-01, 2024-01-31]', 1)) IS NULL;
-- A box of another schema raises, as the overlaps of their boxes raises. The
-- box is written rather than constructed because the constructor reads the
-- reference system off the schema its pcid names, and 999 names none.
SELECT atTpcbox(:inst1, tpcbox
  'TPCBOX(ZT(((0,0,0),(10,10,10)),[2024-01-01, 2024-01-31]), 999)');
SELECT minusTpcbox(:inst1, tpcbox
  'TPCBOX(ZT(((0,0,0),(10,10,10)),[2024-01-01, 2024-01-31]), 999)');

-- Boxes without every dimension: a spatial-only box applies the PCBOUNDS
-- test alone, a temporal-only box the period test alone.
SELECT numInstants(atTpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tpcboxX(0, 0, 3, 3, 1)));
SELECT numInstants(minusTpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tpcboxX(0, 0, 3, 3, 1)));
SELECT numInstants(atTpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tpcboxT(tstzspan '[2024-01-01, 2024-01-01]', 1)));

-- A box with Z tests the Z extent of the points of a patch: the points of
-- the patch lie inside the box in X and Y and above it in Z, so the patch is
-- dropped by at and kept by minus; a patch whose Z extent touches the top of
-- the box is kept by the inclusive test and dropped by the strict one.
SELECT atTpcbox(tpcpatch(pcpatch(pcpoint(1, 1, 1, 50), pcpoint(1, 2, 2, 60)),
  timestamptz '2024-01-01'), tpcboxZT(0, 0, 0, 10, 10, 10,
  tstzspan '[2024-01-01, 2024-01-31]', 1)) IS NULL;
SELECT numInstants(minusTpcbox(tpcpatch(pcpatch(pcpoint(1, 1, 1, 50),
  pcpoint(1, 2, 2, 60)), timestamptz '2024-01-01'), tpcboxZT(0, 0, 0, 10, 10,
  10, tstzspan '[2024-01-01, 2024-01-31]', 1)));
SELECT numInstants(atTpcbox(tpcpatchSeq(ARRAY[:inst1,
  tpcpatch(pcpatch(pcpoint(1, 1, 1, 50), pcpoint(1, 2, 2, 60)),
  timestamptz '2024-01-02')]), tpcboxZT(0, 0, 0, 10, 10, 10,
  tstzspan '[2024-01-01, 2024-01-31]', 1)));
SELECT numInstants(atTpcbox(tpcpatch(pcpatch(pcpoint(1, 1, 1, 10),
  pcpoint(1, 2, 2, 12)), timestamptz '2024-01-01'), tpcboxZT(0, 0, 0, 10, 10,
  10, tstzspan '[2024-01-01, 2024-01-31]', 1)));
SELECT atTpcbox(tpcpatch(pcpatch(pcpoint(1, 1, 1, 10), pcpoint(1, 2, 2, 12)),
  timestamptz '2024-01-01'), tpcboxZT(0, 0, 0, 10, 10, 10,
  tstzspan '[2024-01-01, 2024-01-31]', 1), false) IS NULL;

-- Restriction to the instants before / after a timestamp. The strict flag
-- is true by default and excludes the instant at the timestamp itself, which
-- on a sequence shows up as the inclusivity of the resulting time span.
SELECT timeSpan(beforeTimestamp(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  timestamptz '2024-01-02'));
SELECT timeSpan(beforeTimestamp(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  timestamptz '2024-01-02', false));
SELECT timeSpan(afterTimestamp(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  timestamptz '2024-01-02'));
SELECT timeSpan(afterTimestamp(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  timestamptz '2024-01-02', false));
-- An instant is dropped by the strict form at its own timestamp and kept by
-- the non-strict one.
SELECT beforeTimestamp(:inst2, timestamptz '2024-01-02') IS NULL;
SELECT afterTimestamp(:inst2, timestamptz '2024-01-02') IS NULL;
SELECT numInstants(beforeTimestamp(:inst2, timestamptz '2024-01-02', false));
SELECT numInstants(afterTimestamp(:inst2, timestamptz '2024-01-02', false));

-------------------------------------------------------------------------------
-- Per-point restrictions — atTpcboxFine / minusTpcboxFine.
-- inst1 has points at (1,1,1) and (2,2,2). A box covering [0,3]^3
-- keeps both; [0,1]^3 keeps only the first; [10,20]^3 keeps neither
-- and the at-restriction returns NULL.
-------------------------------------------------------------------------------

SELECT numInstants(atTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 3, 3, 3,
  tstzspan '[2024-01-01, 2024-01-31]', 1)));
SELECT startNumPoints(atTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 3, 3, 3,
  tstzspan '[2024-01-01, 2024-01-31]', 1)));
SELECT startNumPoints(atTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 1, 1, 1,
  tstzspan '[2024-01-01, 2024-01-31]', 1)));
SELECT atTpcboxFine(:inst1, tpcboxZT(10, 10, 10, 20, 20, 20,
  tstzspan '[2024-01-01, 2024-01-31]', 1)) IS NULL;

-- minus is the complement.
SELECT minusTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 3, 3, 3,
  tstzspan '[2024-01-01, 2024-01-31]', 1)) IS NULL;
SELECT startNumPoints(minusTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 1, 1, 1,
  tstzspan '[2024-01-01, 2024-01-31]', 1)));

-- The patch a restriction that drops a point answers is read back point by
-- point, which is what states that its data area holds the survivors alone.
SELECT PC_AsText(getValue(atTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 1, 1, 1,
  tstzspan '[2024-01-01, 2024-01-31]', 1))));
SELECT PC_AsText(getValue(minusTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 1, 1, 1,
  tstzspan '[2024-01-01, 2024-01-31]', 1))));

-- A box restricts by each of its dimensions: an instant outside its period
-- keeps no point in the box, and a box without X keeps every point of an
-- instant in its period.
SELECT atTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 3, 3, 3,
  tstzspan '[2025-01-01, 2025-01-31]', 1)) IS NULL;
SELECT startNumPoints(minusTpcboxFine(:inst1, tpcboxZT(0, 0, 0, 3, 3, 3,
  tstzspan '[2025-01-01, 2025-01-31]', 1)));
SELECT startNumPoints(atTpcboxFine(:inst1,
  tpcbox 'TPCBOX(T([2024-01-01, 2024-01-31]), 1)'));
SELECT minusTpcboxFine(:inst1,
  tpcbox 'TPCBOX(T([2024-01-01, 2024-01-31]), 1)') IS NULL;
SELECT atTpcboxFine(:inst1,
  tpcbox 'TPCBOX(T([2025-01-01, 2025-01-31]), 1)') IS NULL;
/* Errors */
SELECT atTpcboxFine(:inst1, tpcbox 'TPCBOX(X((0,0),(3,3)), 999)');
SELECT minusTpcboxFine(:inst1, tpcbox 'TPCBOX(X((0,0),(3,3)), 999)');

-------------------------------------------------------------------------------
-- Per-point restrictions by geometry — atGeometry / minusGeometry.
-------------------------------------------------------------------------------

SELECT startNumPoints(atGeometry(:inst1,
  geometry 'Polygon((0 0, 0 3, 3 3, 3 0, 0 0))'));
SELECT atGeometry(:inst1,
  geometry 'Polygon((10 10, 10 20, 20 20, 20 10, 10 10))') IS NULL;
SELECT startNumPoints(minusGeometry(:inst1,
  geometry 'Polygon((0 0, 0 1.5, 1.5 1.5, 1.5 0, 0 0))'));
SELECT PC_AsText(getValue(atGeometry(:inst1,
  geometry 'Polygon((0 0, 0 1.5, 1.5 1.5, 1.5 0, 0 0))')));
SELECT PC_AsText(getValue(minusGeometry(:inst1,
  geometry 'Polygon((0 0, 0 1.5, 1.5 1.5, 1.5 0, 0 0))')));

-------------------------------------------------------------------------------
-- Spatial relationships — eIntersects(tpcpatch, geometry).
-------------------------------------------------------------------------------

SELECT eIntersects(:inst1,
  geometry 'Polygon((0 0, 0 3, 3 3, 3 0, 0 0))');
SELECT eIntersects(:inst1,
  geometry 'Polygon((10 10, 10 20, 20 20, 20 10, 10 10))');

-------------------------------------------------------------------------------
-- points(tpcpatch) SRF — emits one row per (timestamp, pcpoint) pair.
-------------------------------------------------------------------------------

SELECT count(*) FROM points(:inst1);
SELECT count(*) FROM points(tpcpatchSeq(ARRAY[:inst1, :inst2]));
SELECT count(DISTINCT t)
  FROM points(tpcpatchSeq(ARRAY[:inst1, :inst2]));

-------------------------------------------------------------------------------
-- Modifications
-- insert/update take temporal values that share the same value at their
-- common timestamp; append adds an instant/sequence after the end.
-------------------------------------------------------------------------------

SELECT insert(tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tpcpatchSeq(ARRAY[:inst2, :inst3])) IS NOT NULL;
SELECT insert(tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tpcpatchSeq(ARRAY[:inst2, :inst3]), false) IS NOT NULL;
SELECT update(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  tpcpatchSeq(ARRAY[:inst2])) IS NOT NULL;
SELECT update(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  tpcpatchSeq(ARRAY[:inst2, :inst3])) IS NOT NULL;

SELECT deleteTime(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  timestamptz '2024-01-02') IS NOT NULL;
SELECT deleteTime(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  tstzset '{2024-01-02}') IS NOT NULL;
SELECT deleteTime(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  tstzspan '[2024-01-02, 2024-01-02]') IS NOT NULL;
SELECT deleteTime(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  tstzspanset '{[2024-01-02, 2024-01-02]}') IS NOT NULL;

SELECT appendInstant(tpcpatchSeq(ARRAY[:inst1, :inst2]), :inst3) IS NOT NULL;
SELECT appendSequence(tpcpatchSeq(ARRAY[:inst1, :inst2]),
  tpcpatchSeq(ARRAY[:inst3])) IS NOT NULL;

SELECT merge(tpcpatchSeq(ARRAY[:inst1, :inst2]), tpcpatchSeq(ARRAY[:inst2, :inst3])) =
  tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]);
SELECT merge(:inst1, NULL::tpcpatch) = :inst1;
SELECT numInstants(merge(ARRAY[:inst1, :inst3])), interp(merge(ARRAY[:inst1, :inst3]));
SELECT merge(ARRAY[tpcpatchSeq(ARRAY[:inst1, :inst2]), tpcpatchSeq(ARRAY[:inst2, :inst3])]) =
  tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]);
/* Errors */
SELECT merge(:inst2, tpcpatch(:patch1, '2024-01-02'::timestamptz));

-------------------------------------------------------------------------------
-- Unnest
-- One row per distinct value, with the span set on which the temporal value
-- takes it. inst1 and inst3 carry the same patch, so the sequence of the
-- three has two rows and the patch1 row has two spans.
-------------------------------------------------------------------------------

SELECT count(*) FROM unnest(tpcpatchSeq(ARRAY[:inst1, :inst2]));
SELECT count(*) FROM unnest(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT numSpans((u).time) FROM
  unnest(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])) u
  WHERE (u).value::text = (:patch1)::text;
-- Every span set is contained in the time span of the temporal value.
SELECT bool_and((u).time <@ timeSpan(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])))
  FROM unnest(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])) u;

-------------------------------------------------------------------------------
-- Multidimensional tiling
-- timeSplit cuts a temporal value into the fragments falling in each time bin.
-------------------------------------------------------------------------------

SELECT count(*) FROM
  timeSplit(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), interval '1 day');
SELECT count(*) FROM
  timeSplit(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), interval '1 week');
-- The bins start at the origin, so shifting it shifts the fragments.
SELECT count(*) FROM timeSplit(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]),
  interval '2 days', timestamptz '2024-01-01');
-- Each fragment starts at or after the bin it is labelled with, and stays
-- inside the time span of the value it was cut from.
SELECT bool_and(time <= startTimestamp(temp))
  FROM timeSplit(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), interval '1 day');
SELECT bool_and(timeSpan(temp) <@
    timeSpan(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])))
  FROM timeSplit(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), interval '1 day');

SELECT spans(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT splitNSpans(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT splitEachNSpans(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT mergeNSpans(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT mergeEachNSpans(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT mergeQuerySpans(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), tstzspan '[2001-01-01, 2001-01-01 06:00]');
SELECT mergeQuerySpans(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), tstzspan '[2001-01-01, 2001-01-08]');

SELECT tpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT tpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'discrete'));
SELECT splitNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT splitEachNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT mergeNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT mergeEachNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), 2);
SELECT mergeQueryTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3]), tpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3])));
-- Every box lies within the box of its value, also when the bounds of the
-- value exclude its first instant.
SELECT bool_and(b <@ tpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(splitNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 2)) b;
SELECT bool_and(b <@ tpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(splitEachNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 1)) b;
SELECT bool_and(b <@ tpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(mergeNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 2)) b;
SELECT bool_and(b <@ tpcbox(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(mergeEachNTpcboxes(tpcpatchSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 1)) b;

-------------------------------------------------------------------------------
-- The text of a pcpatch
-- A pcpatch is read and written as the hex of its pgPointCloud Well-Known
-- Binary (WKB), the text the type input and output functions of pgPointCloud
-- read and write: the endian flag, the pcid, the compression, the number of
-- points and the data of the points.
-------------------------------------------------------------------------------

SELECT tpcpatch '01010000000000000002000000640000006400000064000000C8000000C8000000C8000000@2024-01-01';
SELECT numPoints(startValue(tpcpatch '01010000000000000002000000640000006400000064000000C8000000C8000000C8000000@2024-01-01'));
/* Errors */
SELECT tpcpatch '01010000000000000003000000640000006400000064000000C8000000C8000000C8000000@2024-01-01';
SELECT tpcpatch '01010000000200000002000000640000006400000064000000C8000000C8000000C8000000@2024-01-01';

-- pcpatchFromHexWKB and asHexWKB read and write the text of the type input
-- and output functions of pgPointCloud
SELECT asHexWKB(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)));
SELECT numPoints(pcpatchFromHexWKB('01010000000000000002000000640000006400000064000000C8000000C8000000C8000000'));
SELECT pcpatchFromHexWKB('01010000000000000002000000640000006400000064000000C8000000C8000000C8000000') =
  '01010000000000000002000000640000006400000064000000C8000000C8000000C8000000'::pcpatch;
SELECT asHexWKB(:patch1) = (:patch1)::text;
SELECT pcpatchFromHexWKB(asHexWKB(:patch1)) = :patch1;
/* Errors */
SELECT pcpatchFromHexWKB('01010000000000000003000000640000006400000064000000C8000000C8000000C8000000');

-- asBinary and asHexWKB write the WKB of pgPointCloud in the byte order the
-- endian argument states, and pcpatchFromBinary reads either one
SELECT asHexWKB(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)), 'XDR');
SELECT asHexWKB(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)), 'XDR') =
  '00000000010000000000000002000000640000006400000064000000C8000000C8000000C8';
SELECT asBinary(pcpatch(pcpoint(1, 1.0, 1.0, 1.0), pcpoint(1, 2.0, 2.0, 2.0)), 'XDR');
SELECT pcpatchFromBinary(asBinary(:patch1)) = :patch1;
SELECT pcpatchFromBinary(asBinary(:patch1, 'XDR')) = :patch1;
SELECT pcpatchFromHexWKB(asHexWKB(:patch1, 'XDR')) = :patch1;
SELECT numPoints(pcpatchFromBinary(
  '\x00000000010000000000000002000000640000006400000064000000c8000000c8000000c8'));
SELECT pcpatchsetFromBinary(asBinary(set(ARRAY[:patch1]), 'XDR')) =
  set(ARRAY[:patch1]);
SELECT tpcpatchFromBinary(asBinary(tpcpatch(:patch1, timestamptz '2024-01-01'), 'XDR')) =
  tpcpatch(:patch1, timestamptz '2024-01-01');
/* Errors */
SELECT pcpatchFromBinary('\x01010000000000'::bytea);

-- A dimensionally compressed patch keeps in the other byte order the
-- compression of each of its dimensions: run-length for the constant
-- intensity, significant bits for the near Y values and zlib for the others.
-- The values each dimension carries are flipped, and read back, the patch is
-- the one written, byte for byte.
INSERT INTO pointcloud_schemas (pcid, srid, compression) VALUES
  (95, 4326, 'dimensional');
INSERT INTO pointcloud_dimensions
    (pcid, dim_no, dim_name, interpretation, dim_scale, dim_offset)
  VALUES (95, 1, 'X', 'int32_t', 0.01, 0), (95, 2, 'Y', 'int32_t', 0.01, 0),
    (95, 3, 'Z', 'double', 1, 0), (95, 4, 'Intensity', 'uint16_t', 1, 0);
WITH RECURSIVE p AS (
  SELECT pcpatch(95, ARRAY(SELECT v FROM generate_series(1, 32) AS i,
    LATERAL (VALUES (1, 1000 + i * 37.13), (2, 1 + i * 0.01),
      (3, i * i * 1.234567), (4, 7)) AS d(k, v) ORDER BY i, k)::float[]) AS pa),
w AS (SELECT pa, asBinary(pa, 'NDR') AS ndr, asBinary(pa, 'XDR') AS xdr
  FROM p),
-- The compression byte of each dimension, which follows the header of 13
-- bytes and the bytes of the dimensions before it
d(n, off, comp) AS (
  SELECT 1, 13, get_byte(ndr, 13) FROM w
  UNION ALL
  SELECT n + 1, off + 5 + get_byte(ndr, off + 1) + get_byte(ndr, off + 2) * 256,
    get_byte(ndr, off + 5 + get_byte(ndr, off + 1) + get_byte(ndr, off + 2) * 256)
  FROM d, w WHERE n < 4)
SELECT (SELECT array_agg(comp ORDER BY n) FROM d) AS compressions,
  get_byte(xdr, 0) AS xdr_endian, ndr <> xdr AS differ,
  pcpatchFromBinary(xdr) = pa AS xdr_roundtrips,
  pcpatchFromBinary(ndr) = pa AS ndr_roundtrips,
  asBinary(pcpatchFromBinary(xdr), 'NDR') = ndr AS same_bytes,
  pcpatchsetFromBinary(asBinary(set(ARRAY[pa]), 'XDR')) = set(ARRAY[pa])
    AS set_roundtrips,
  tpcpatchFromHexWKB(asHexWKB(tpcpatch(pa, timestamptz '2024-01-01'), 'XDR')) =
    tpcpatch(pa, timestamptz '2024-01-01') AS temporal_roundtrips
FROM w;
DELETE FROM pointcloud_schemas WHERE pcid = 95;

-- Each point of a significant-bits dimension is read in place at its offset
-- in bits, which outgrows the word of the dimension: the X of the 100 points
-- of a patch, 4 unique bits in a uint8 each, are read back as written
INSERT INTO pointcloud_schemas (pcid, srid, compression) VALUES
  (98, 4326, 'dimensional');
INSERT INTO pointcloud_dimensions
    (pcid, dim_no, dim_name, interpretation, dim_scale, dim_offset)
  VALUES (98, 1, 'X', 'uint8_t', 1, 0), (98, 2, 'Y', 'uint8_t', 1, 0);
WITH p AS (
  SELECT pcpatch(98, ARRAY(SELECT v FROM generate_series(0, 99) AS i,
    LATERAL (VALUES (1, i % 13), (2, 3)) AS d(k, v) ORDER BY i, k)::float[])
    AS pa)
SELECT get_byte(asBinary(pa, 'NDR'), 13) AS x_compression,
  count(*) FILTER (WHERE getX(pointN(pa, i + 1)) <> i % 13) AS wrong
FROM p, generate_series(0, 99) AS i
GROUP BY pa;
DELETE FROM pointcloud_schemas WHERE pcid = 98;

-- Each dimension of a dimensionally compressed patch holds the bytes its
-- compression reads for the points of the patch: a run-length one runs that
-- cover them, a significant-bits one its two words and the unique bits of
-- each point, and a zlib one a stream inflating to a value per point. A
-- patch of three points whose dimensions hold fewer, or more, is refused,
-- as is one stating 4294967295 points over the streams of three.
INSERT INTO pointcloud_schemas (pcid, srid, compression) VALUES
  (97, 4326, 'dimensional');
INSERT INTO pointcloud_dimensions
    (pcid, dim_no, dim_name, interpretation, dim_scale, dim_offset)
  VALUES (97, 1, 'X', 'int32_t', 1, 0), (97, 2, 'Y', 'int32_t', 1, 0);
SELECT numPoints(pcpatchFromHexWKB('016100000001000000030000000105000000036400000001050000000364000000'));
SELECT numPoints(pcpatchFromHexWKB('016100000001000000030000000214000000200000000000000064000000C80000002C0100000214000000200000000000000064000000C80000002C010000'));
SELECT numPoints(pcpatchFromHexWKB('016100000001000000030000000312000000789C4B6160603801C43A8C0C0C000BAF015A0312000000789C4B6160603801C43A8C0C0C000BAF015A'));
-- A significant-bits dimension holding no unique bit states one value, its
-- common one, for every point, whatever its word of values holds
SELECT n, getX(pointN(pa, n)) AS x, getY(pointN(pa, n)) AS y
FROM (SELECT pcpatchFromHexWKB('01610000000100000003000000020C000000000000006400000001000000020C00000000000000C8000000FFFFFFFF') AS pa) AS p,
  generate_series(1, 3) AS n;
/* Errors */
SELECT pcpatchFromHexWKB('016100000001000000030000000105000000016400000001050000000164000000');
SELECT pcpatchFromHexWKB('0161000000010000000300000001030000000364000103000000036400');
SELECT pcpatchFromHexWKB('016100000001000000030000000208000000200000000000000002080000002000000000000000');
SELECT pcpatchFromHexWKB('016100000001000000030000000214000000210000000000000001000000020000000300000002140000002100000000000000010000000200000003000000');
SELECT pcpatchFromHexWKB('000000006100000001000000030200000014000000210000000000000001000000020000000302000000140000002100000000000000010000000200000003');
SELECT pcpatchFromHexWKB('01610000000100000003000000030C000000789C4B616060000001940065030C000000789C4B616060000001940065');
SELECT pcpatchFromHexWKB('016100000001000000030000000315000000789C4B6160603801C43A8C0C0C13801800135A01EB0315000000789C4B6160603801C43A8C0C0C13801800135A01EB');
SELECT pcpatchFromHexWKB('016100000001000000FFFFFFFF0312000000789C4B6160603801C43A8C0C0C000BAF015A0312000000789C4B6160603801C43A8C0C0C000BAF015A');
-- An invalid WKB is an invalid binary representation to the constructors from
-- WKB and HexWKB, and its hex an invalid text representation to the input of
-- the temporal type
DO $$
BEGIN
  BEGIN
    PERFORM pcpatchFromHexWKB('016100000001000000030000000105000000016400000001050000000164000000');
  EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'pcpatchFromHexWKB: %', SQLSTATE;
  END;
  BEGIN
    PERFORM pcpatchFromBinary('\x016100000001000000030000000105000000016400000001050000000164000000'::bytea);
  EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'pcpatchFromBinary: %', SQLSTATE;
  END;
  BEGIN
    PERFORM '016100000001000000030000000105000000016400000001050000000164000000@2024-01-01'::tpcpatch;
  EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'tpcpatch input: %', SQLSTATE;
  END;
END $$;
DELETE FROM pointcloud_schemas WHERE pcid = 97;

-------------------------------------------------------------------------------
-- A value whose pcid names no schema
-- The data of a pcpatch is laid out by the schema its pcid resolves to, so a
-- patch naming a pcid no pointcloud_formats row declares is reported when it
-- is read, as the type input function of pgPointCloud reports it.
-------------------------------------------------------------------------------

SELECT tpcpatch '01630000000000000002000000000000000000F03F000000000000F03F000000000000F03F000000000000004000000000000000400000000000000040@2024-01-01';

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The conversions between geometry and geography
-------------------------------------------------------------------------------

SELECT numInstants((:inst1)::tgeometry);
SELECT numInstants((:inst1)::tgeography);
