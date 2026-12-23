-- Value-level tests for tpcpoint — constructors, accessors, casts,
-- comparisons. Uses sample values built inline from PC_MakePoint
-- because pgPointCloud's pcpoint_in only accepts hex-WKB (the text
-- form is "not yet implemented" upstream), making constructor-based
-- expressions the readable way to write literal-value tests.

\set inst1 'tpcpoint(PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]), ''2024-01-01''::timestamptz)'
\set inst2 'tpcpoint(PC_MakePoint(1, ARRAY[2.0, 2.0, 2.0]::float[]), ''2024-01-02''::timestamptz)'
\set inst3 'tpcpoint(PC_MakePoint(1, ARRAY[3.0, 3.0, 3.0]::float[]), ''2024-01-03''::timestamptz)'
-- Same value as inst1 at a later timestamp.
\set inst1rep 'tpcpoint(PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]), ''2024-01-03''::timestamptz)'

-------------------------------------------------------------------------------
-- Ergonomic pcpoint constructors — same value as the verbose form.
-------------------------------------------------------------------------------

-- 3D form (pcid 1 is registered as a 3D schema in the test fixture).
SELECT pcpoint(1, 1.0, 1.0, 1.0)::text =
  PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[])::text;
-- inline use inside tpcpoint
SELECT tpcpoint(pcpoint(1, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz)::text =
  (:inst1)::text;
-- A value and a span (set) build a step sequence (set)
SELECT tempSubtype(tpcpoint(pcpoint(1, 1.0, 1.0, 1.0),
  tstzspan '[2024-01-01, 2024-01-02]')),
  interp(tpcpoint(pcpoint(1, 1.0, 1.0, 1.0),
  tstzspan '[2024-01-01, 2024-01-02]'));
SELECT tempSubtype(tpcpoint(pcpoint(1, 1.0, 1.0, 1.0),
  tstzspanset '{[2024-01-01, 2024-01-02], [2024-01-03, 2024-01-04]}')),
  interp(tpcpoint(pcpoint(1, 1.0, 1.0, 1.0),
  tstzspanset '{[2024-01-01, 2024-01-02], [2024-01-03, 2024-01-04]}'));

-------------------------------------------------------------------------------
-- SRID
-------------------------------------------------------------------------------

-- pcid 1 is registered with SRID 0 in the test fixture.
SELECT SRID(pcpoint(1, 1.0, 1.0, 1.0));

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
-- WKB / HexWKB output
-------------------------------------------------------------------------------

-- Round trip through the generic WKB path.
SELECT asText(tpcpointFromBinary(asBinary(:inst1))) = asText(:inst1);
SELECT asText(tpcpointFromHexWKB(asHexWKB(:inst1))) = asText(:inst1);

-- Two independently-constructed byte-equal pcpoints produce identical WKB.
-- pcpoint() and PC_MakePoint() are different function calls (so the
-- planner cannot constant-fold one into the other) that build the same
-- point, which is what exposes pgpointcloud's uninitialized struct-tail
-- padding (see the note in pointcloud/pcpoint.c): the generic WKB path
-- (pcpoint_to_wkb_buf in temporal/type_out.c) used to copy that padding
-- verbatim, so the two calls below could disagree past the meaningful
-- prefix even though the points they wrap are equal.
SELECT asHexWKB(tpcpoint(pcpoint(1, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz)) =
  asHexWKB(tpcpoint(PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]), '2024-01-01'::timestamptz));
SELECT asBinary(tpcpoint(pcpoint(1, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz)) =
  asBinary(tpcpoint(PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]), '2024-01-01'::timestamptz));

-------------------------------------------------------------------------------
-- pcid + subtype size
-------------------------------------------------------------------------------

SELECT pcid(:inst1);
SELECT tempBasetype(:inst1);
SELECT getValue(:inst1);
SELECT getTimestamp(:inst1);
SELECT numInstants(:inst1);
SELECT numInstants(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT numInstants(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'discrete'));

-------------------------------------------------------------------------------
-- Per-dimension projection (X / Y / Z)
-------------------------------------------------------------------------------

SELECT startValue(getX(:inst1));
SELECT startValue(getY(:inst1));
SELECT startValue(getZ(:inst1));

-- A named dimension, in any case, projects a sequence as its getter does, and
-- a name the schema does not state is an error, as PC_Get raises it
SELECT getDim(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 'z') =
  getZ(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step')),
  getDim(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 'X') =
  getX(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
/* Errors */
SELECT getDim(:inst1, 'Intensity');
SELECT getDim(PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]), 'Intensity');

-------------------------------------------------------------------------------
-- Time accessors on a sequence
-------------------------------------------------------------------------------

SELECT startTimestamp(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT endTimestamp(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT pcid(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT lowerInc(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT upperInc(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT timestamps(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT numSequences(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT startSequence(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT endSequence(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT sequenceN(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 1);
SELECT sequences(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT segments(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));

-------------------------------------------------------------------------------
-- Cast to tgeompoint preserves XYZ + timestamps
-------------------------------------------------------------------------------

SELECT numInstants((:inst1)::tgeompoint);
SELECT numInstants((tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'))::tgeompoint);

-------------------------------------------------------------------------------
-- Cast to tstzspan matches timeSpan
-------------------------------------------------------------------------------

SELECT (tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'))::tstzspan =
  timeSpan(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));

-------------------------------------------------------------------------------
-- Cast to tpcbox: the bounding box of the value
-------------------------------------------------------------------------------

SELECT (:inst1)::tpcbox;
SELECT tpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step')) =
  extent(x) FROM unnest(ARRAY[:inst1, :inst2, :inst3]) x;

-------------------------------------------------------------------------------
-- Comparisons
-------------------------------------------------------------------------------

SELECT (:inst1) = (:inst1);
SELECT (:inst1) = (:inst2);
SELECT (:inst1) <> (:inst2);
SELECT (:inst1) < (:inst2);

-------------------------------------------------------------------------------
-- Transformations
-------------------------------------------------------------------------------

SELECT tpcpointInst(:inst1) IS NOT NULL;
SELECT tpcpointSeq(:inst1) IS NOT NULL;
SELECT tpcpointSeqSet(:inst1) IS NOT NULL;
SELECT setInterp(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 'step') IS NOT NULL;
SELECT shiftTime(:inst1, interval '1 day') IS NOT NULL;
SELECT scaleTime(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), interval '2 days')
  IS NOT NULL;
SELECT shiftScaleTime(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  interval '1 day', interval '2 days') IS NOT NULL;
SELECT tsample(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), interval '1 day')
  IS NOT NULL;

-------------------------------------------------------------------------------
-- Restrictions
-------------------------------------------------------------------------------

-- Value restrictions: present value → at non-null / minus non-null;
-- value set → at / minus non-null; absent value → at NULL.
SELECT atValue(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[])) IS NOT NULL;
SELECT minusValue(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[])) IS NOT NULL;
SELECT atValues(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  set(ARRAY[PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]),
    PC_MakePoint(1, ARRAY[2.0, 2.0, 2.0]::float[])])) IS NOT NULL;
SELECT minusValues(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  set(ARRAY[PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[])])) IS NOT NULL;
SELECT atValue(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  PC_MakePoint(1, ARRAY[9.0, 9.0, 9.0]::float[])) IS NULL;

SELECT atTime(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tstzspan '[2024-01-02, 2024-01-03]') IS NOT NULL;
SELECT atTpcbox(:inst2, tpcboxZT(0, 0, 0, 10, 10, 10,
  tstzspan '[2024-01-01, 2024-01-31]', 1)) IS NOT NULL;
SELECT minusTpcbox(:inst2, tpcboxZT(0, 0, 0, 10, 10, 10,
  tstzspan '[2024-01-01, 2024-01-31]', 1)) IS NULL;

-- A box of another schema raises, as the overlaps of their boxes raises. The
-- box is written rather than constructed because the constructor reads the
-- reference system off the schema its pcid names, and 999 names none.
SELECT atTpcbox(:inst1, tpcbox
  'TPCBOX(ZT(((0,0,0),(10,10,10)),[2024-01-01, 2024-01-31]), 999)');
SELECT minusTpcbox(:inst1, tpcbox
  'TPCBOX(ZT(((0,0,0),(10,10,10)),[2024-01-01, 2024-01-31]), 999)');
SELECT :inst1 && tpcbox
  'TPCBOX(ZT(((0,0,0),(10,10,10)),[2024-01-01, 2024-01-31]), 999)';

-- Boxes without every dimension: a spatial-only box restricts spatially, a
-- temporal-only box temporally. Minus of a box covering the whole value is
-- empty.
SELECT numInstants(atTpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tpcboxZ(0, 0, 0, 2, 2, 2, 1)));
SELECT minusTpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tpcboxZ(0, 0, 0, 10, 10, 10, 1)) IS NULL;
SELECT numInstants(atTpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tpcboxT(tstzspan '[2024-01-01, 2024-01-02]', 1)));

-- Restriction to the instants before / after a timestamp. The strict flag
-- is true by default and excludes the instant at the timestamp itself, which
-- on a sequence shows up as the inclusivity of the resulting time span.
SELECT timeSpan(beforeTimestamp(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  timestamptz '2024-01-02'));
SELECT timeSpan(beforeTimestamp(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  timestamptz '2024-01-02', false));
SELECT timeSpan(afterTimestamp(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  timestamptz '2024-01-02'));
SELECT timeSpan(afterTimestamp(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  timestamptz '2024-01-02', false));
-- An instant is dropped by the strict form at its own timestamp and kept by
-- the non-strict one.
SELECT beforeTimestamp(:inst2, timestamptz '2024-01-02') IS NULL;
SELECT afterTimestamp(:inst2, timestamptz '2024-01-02') IS NULL;
SELECT numInstants(beforeTimestamp(:inst2, timestamptz '2024-01-02', false));
SELECT numInstants(afterTimestamp(:inst2, timestamptz '2024-01-02', false));

-------------------------------------------------------------------------------
-- Modifications
-- insert/update take temporal values that share the same value at their
-- common timestamp; append adds an instant/sequence after the end.
-------------------------------------------------------------------------------

SELECT insert(tpcpointSeq(ARRAY[:inst1, :inst2], 'step'),
  tpcpointSeq(ARRAY[:inst2, :inst3], 'step')) IS NOT NULL;
SELECT insert(tpcpointSeq(ARRAY[:inst1, :inst2], 'step'),
  tpcpointSeq(ARRAY[:inst2, :inst3], 'step'), false) IS NOT NULL;
SELECT update(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tpcpointSeq(ARRAY[:inst2], 'step')) IS NOT NULL;
SELECT update(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tpcpointSeq(ARRAY[:inst2, :inst3], 'step')) IS NOT NULL;

SELECT deleteTime(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  timestamptz '2024-01-02') IS NOT NULL;
SELECT deleteTime(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tstzset '{2024-01-02}') IS NOT NULL;
SELECT deleteTime(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tstzspan '[2024-01-02, 2024-01-02]') IS NOT NULL;
SELECT deleteTime(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  tstzspanset '{[2024-01-02, 2024-01-02]}') IS NOT NULL;

SELECT appendInstant(tpcpointSeq(ARRAY[:inst1, :inst2], 'step'), :inst3) IS NOT NULL;
SELECT appendSequence(tpcpointSeq(ARRAY[:inst1], 'step'),
  tpcpointSeq(ARRAY[:inst2, :inst3], 'step')) IS NOT NULL;

SELECT merge(tpcpointSeq(ARRAY[:inst1, :inst2], 'step'), tpcpointSeq(ARRAY[:inst2, :inst3], 'step')) =
  tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step');
SELECT merge(:inst1, NULL::tpcpoint) = :inst1;
SELECT numInstants(merge(ARRAY[:inst1, :inst3])), interp(merge(ARRAY[:inst1, :inst3]));
SELECT merge(ARRAY[tpcpointSeq(ARRAY[:inst1, :inst2], 'step'), tpcpointSeq(ARRAY[:inst2, :inst3], 'step')]) =
  tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step');
/* Errors */
SELECT merge(:inst2, tpcpoint(PC_MakePoint(1, ARRAY[3.0, 3.0, 3.0]::float[]), '2024-01-02'::timestamptz));

-------------------------------------------------------------------------------
-- SRID
-- Reading the SRID of a tpcpoint goes through the generic spatiotemporal
-- dispatcher. The instant form reads the schema of the value; the sequence
-- form reads the bounding box, whose leading layout is that of an STBox.
-- Both agree with the schema registered in pointcloud_formats.
-------------------------------------------------------------------------------

SELECT SRID(:inst1);
SELECT SRID(tpcpointSeq(ARRAY[:inst1, :inst2], 'step'));
SELECT SRID(tpcpointSeqSet(ARRAY[tpcpointSeq(ARRAY[:inst1, :inst2], 'step')]));
SELECT SRID(:inst1) = (SELECT srid FROM pointcloud_formats WHERE pcid = 1);
SELECT SRID(tpcpointSeq(ARRAY[:inst1, :inst2], 'step')) = SRID(:inst1);

-- The schema of pcid 1 declares SRID 0, so every equality above holds with
-- both sides zero and none of them can see an SRID that fails to arrive. A
-- schema declaring one is what makes them answer about the value.
INSERT INTO pointcloud_formats (pcid, srid, schema)
SELECT 4, 4326, schema FROM pointcloud_formats WHERE pcid = 1;

SELECT SRID(pcpoint(4, 1.0, 1.0, 1.0));
SELECT SRID(tpcpoint(pcpoint(4, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz));
SELECT SRID(tpcpointSeq(ARRAY[
  tpcpoint(pcpoint(4, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz),
  tpcpoint(pcpoint(4, 2.0, 2.0, 2.0), '2024-01-02'::timestamptz)], 'step'));
SELECT SRID(pcpoint(4, 1.0, 1.0, 1.0)) =
  (SELECT srid FROM pointcloud_formats WHERE pcid = 4);
-- a patch reads the SRID of its schema exactly as a point does
SELECT SRID(tpcpatch(PC_Patch(ARRAY[pcpoint(4, 1.0, 1.0, 1.0)]),
  '2024-01-01'::timestamptz));
-- Values of two schemas do not share a set. The schemas decide it before the
-- SRIDs do: uniformity of pcid is the stricter requirement, since two schemas
-- may declare one SRID and still lay their dimensions out differently.
SELECT set(ARRAY[pcpoint(1, 1.0, 1.0, 1.0), pcpoint(4, 2.0, 2.0, 2.0)]);


-- The plain binary form omits the SRID and round-trips under a schema that
-- declares one; the extended forms state the SRID of the schema and
-- round-trip as well.
WITH t AS (SELECT tpcpointSeq(ARRAY[
  tpcpoint(pcpoint(4, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz),
  tpcpoint(pcpoint(4, 2.0, 2.0, 2.0), '2024-01-02'::timestamptz)], 'step') AS temp)
SELECT tpcpointFromBinary(asBinary(temp)) = temp AS wkb_roundtrips,
  tpcpointFromEWKB(asEWKB(temp)) = temp AS ewkb_roundtrips,
  tpcpointFromHexEWKB(asHexEWKB(temp)) = temp AS hexewkb_roundtrips,
  tpcpointFromText(asText(temp)) = temp AS text_roundtrips,
  tpcpointFromEWKT(asEWKT(temp)) = temp AS ewkt_roundtrips,
  asEWKT(temp)::tpcpoint = temp AS ewkt_cast_roundtrips,
  octet_length(asEWKB(temp)) - octet_length(asBinary(temp)) AS extra_bytes,
  split_part(asEWKT(temp), ';', 1) AS ewkt_srid,
  SRID(temp) AS srid
FROM t;
-- A stated SRID other than the one of the schema is refused, in text and in
-- binary
SELECT tpcpointFromEWKT('SRID=3857;' ||
  asText(tpcpoint(pcpoint(4, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz)));
SELECT tpcpointFromHexEWKB(replace(asHexEWKB(
  tpcpoint(pcpoint(4, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz), 'XDR'),
  '000010E6', '00000F11'));
-- The array form states the SRID of each element, as the element-wise form does
WITH a AS (SELECT ARRAY[
  tpcpoint(pcpoint(4, 1.0, 1.0, 1.0), '2024-01-01'::timestamptz),
  tpcpoint(pcpoint(4, 2.0, 2.0, 2.0), '2024-01-02'::timestamptz)] AS arr)
SELECT asEWKT(arr) = ARRAY[asEWKT(arr[1]), asEWKT(arr[2])] AS elementwise,
  split_part((asEWKT(arr))[1], ';', 1) AS ewkt_srid
FROM a;
-- A schema declaring no SRID refuses a stated one
SELECT tpcpointFromEWKT('SRID=4326;' || asText(:inst1));

DELETE FROM pointcloud_formats WHERE pcid = 4;

-------------------------------------------------------------------------------
-- Unnest
-- One row per distinct value, with the span set on which the temporal value
-- takes it. A value occurring twice yields one row whose span set has two
-- spans, so the row count is the number of DISTINCT values.
-------------------------------------------------------------------------------

SELECT count(*) FROM unnest(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT count(*) FROM unnest(tpcpointSeq(ARRAY[:inst1, :inst2, :inst1rep], 'step'));
SELECT numSpans((u).time) FROM
  unnest(tpcpointSeq(ARRAY[:inst1, :inst2, :inst1rep], 'step')) u
  WHERE (u).value::text = (pcpoint(1, 1.0, 1.0, 1.0))::text;
-- Every span set is contained in the time span of the temporal value.
SELECT bool_and((u).time <@ timeSpan(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step')))
  FROM unnest(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step')) u;

-------------------------------------------------------------------------------
-- Multidimensional tiling
-- timeSplit cuts a temporal value into the fragments falling in each time bin.
-------------------------------------------------------------------------------

SELECT count(*) FROM
  timeSplit(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), interval '1 day');
SELECT count(*) FROM
  timeSplit(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), interval '1 week');
-- The bins start at the origin, so shifting it shifts the fragments.
SELECT count(*) FROM timeSplit(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'),
  interval '2 days', timestamptz '2024-01-01');
-- Each fragment starts at or after the bin it is labelled with, and stays
-- inside the time span of the value it was cut from.
SELECT bool_and(time <= startTimestamp(temp))
  FROM timeSplit(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), interval '1 day');
SELECT bool_and(timeSpan(temp) <@
    timeSpan(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step')))
  FROM timeSplit(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), interval '1 day');

SELECT spans(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT splitNSpans(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT splitEachNSpans(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT mergeNSpans(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT mergeEachNSpans(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT mergeQuerySpans(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), tstzspan '[2001-01-01, 2001-01-01 06:00]');
SELECT mergeQuerySpans(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), tstzspan '[2001-01-01, 2001-01-08]');

SELECT tpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
SELECT tpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'discrete'));
SELECT splitNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT splitEachNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT mergeNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT mergeEachNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), 2);
SELECT mergeQueryTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'), tpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step')));
-- Every box lies within the box of its value, also when the bounds of the
-- value exclude its first instant.
SELECT bool_and(b <@ tpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(splitNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 2)) b;
SELECT bool_and(b <@ tpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(splitEachNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 1)) b;
SELECT bool_and(b <@ tpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(mergeNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 2)) b;
SELECT bool_and(b <@ tpcbox(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true)))
  FROM unnest(mergeEachNTpcboxes(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step', false, true), 1)) b;

-------------------------------------------------------------------------------
-- The text of a pcpoint
-- A pcpoint is read and written as the hex of its pgPointCloud Well-Known
-- Binary (WKB), the text the type input and output functions of pgPointCloud
-- read and write: the endian flag, the pcid and the data of the point. A
-- point in either byte order is read, and written in the order of the
-- machine.
-------------------------------------------------------------------------------

SELECT tpcpoint '010100000064000000C80000002C010000@2024-01-01';
SELECT tpcpoint '000000000100000064000000C80000012C@2024-01-01' =
  tpcpoint '010100000064000000C80000002C010000@2024-01-01';
SELECT asText(set(ARRAY[PC_MakePoint(1, ARRAY[1.0, 2.0, 3.0]::float[])])) =
  '{"' || PC_MakePoint(1, ARRAY[1.0, 2.0, 3.0]::float[])::text || '"}';
/* Errors */
SELECT tpcpoint '020100000064000000C80000002C010000@2024-01-01';
SELECT tpcpoint '010100000064000000C8000000@2024-01-01';

-- pcpointFromHexWKB and asHexWKB read and write the text of the type input
-- and output functions of pgPointCloud
SELECT asHexWKB(pcpoint(1, 1.0, 2.0, 3.0));
SELECT getZ(pcpointFromHexWKB('010100000064000000C80000002C010000'));
SELECT pcpointFromHexWKB('010100000064000000C80000002C010000') =
  '010100000064000000C80000002C010000'::pcpoint;
SELECT pcpointFromHexWKB('000000000100000064000000C80000012C') =
  pcpointFromHexWKB('010100000064000000C80000002C010000');
SELECT asHexWKB(PC_MakePoint(1, ARRAY[1.0, 2.0, 3.0]::float[])) =
  PC_MakePoint(1, ARRAY[1.0, 2.0, 3.0]::float[])::text;
SELECT pcpointFromHexWKB(asHexWKB(pcpoint(1, 1.0, 2.0, 3.0))) =
  pcpoint(1, 1.0, 2.0, 3.0);
/* Errors */
SELECT pcpointFromHexWKB('020100000064000000C80000002C010000');
SELECT pcpointFromHexWKB('010100000064000000C8000000');
-- An invalid WKB is an invalid binary representation to the constructors from
-- WKB and HexWKB, and its hex an invalid text representation to the input of
-- the temporal type
DO $$
BEGIN
  BEGIN
    PERFORM pcpointFromHexWKB('010100000064000000C8000000');
  EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'pcpointFromHexWKB: %', SQLSTATE;
  END;
  BEGIN
    PERFORM pcpointFromBinary('\x010100000064000000c8000000'::bytea);
  EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'pcpointFromBinary: %', SQLSTATE;
  END;
  BEGIN
    PERFORM '010100000064000000C8000000@2024-01-01'::tpcpoint;
  EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'tpcpoint input: %', SQLSTATE;
  END;
END $$;

-- asBinary and asHexWKB write the WKB of pgPointCloud in the byte order the
-- endian argument states, the big-endian one being the one pgPointCloud
-- writes on a big-endian machine, and pcpointFromBinary reads either one
SELECT asHexWKB(pcpoint(1, 1.0, 2.0, 3.0), 'XDR');
SELECT asHexWKB(pcpoint(1, 1.0, 2.0, 3.0), 'NDR');
SELECT asHexWKB(pcpoint(1, 1.0, 2.0, 3.0), 'XDR') =
  '000000000100000064000000C80000012C';
SELECT asBinary(pcpoint(1, 1.0, 2.0, 3.0));
SELECT asBinary(pcpoint(1, 1.0, 2.0, 3.0), 'XDR');
SELECT pcpointFromBinary(asBinary(pcpoint(1, 1.0, 2.0, 3.0))) =
  pcpoint(1, 1.0, 2.0, 3.0);
SELECT pcpointFromBinary(asBinary(pcpoint(1, 1.0, 2.0, 3.0), 'XDR')) =
  pcpoint(1, 1.0, 2.0, 3.0);
SELECT pcpointFromHexWKB(asHexWKB(pcpoint(1, 1.0, 2.0, 3.0), 'XDR')) =
  pcpoint(1, 1.0, 2.0, 3.0);
SELECT getZ(pcpointFromBinary('\x000000000100000064000000c80000012c'));
-- A set and a temporal value carry, after its size, the WKB of each point in
-- their own byte order
SELECT asHexWKB(set(ARRAY[pcpoint(1, 1.0, 2.0, 3.0)]), 'XDR');
SELECT position('000000000100000064000000C80000012C' IN
  asHexWKB(set(ARRAY[pcpoint(1, 1.0, 2.0, 3.0)]), 'XDR')) > 0;
SELECT pcpointsetFromBinary(asBinary(set(ARRAY[pcpoint(1, 1.0, 2.0, 3.0),
  pcpoint(1, 4.0, 5.0, 6.0)]), 'XDR')) =
  set(ARRAY[pcpoint(1, 1.0, 2.0, 3.0), pcpoint(1, 4.0, 5.0, 6.0)]);
SELECT position('000000000100000064000000C80000012C' IN
  asHexWKB(tpcpoint(pcpoint(1, 1.0, 2.0, 3.0), timestamptz '2024-01-01'),
  'XDR')) > 0;
SELECT tpcpointFromBinary(asBinary(tpcpoint(pcpoint(1, 1.0, 2.0, 3.0),
  timestamptz '2024-01-01'), 'XDR')) =
  tpcpoint(pcpoint(1, 1.0, 2.0, 3.0), timestamptz '2024-01-01');
/* Errors */
SELECT pcpointFromBinary('\x0101000000'::bytea);
SELECT pcpointFromBinary('\x020100000064000000c80000002c010000'::bytea);

-------------------------------------------------------------------------------
-- A value whose pcid names no schema
-- The data of a pcpoint is laid out by the schema its pcid resolves to, so a
-- value naming a pcid no pointcloud_formats row declares is reported when it
-- is read, as the type input function of pgPointCloud reports it.
-------------------------------------------------------------------------------

SELECT tpcpoint '0163000000000000000000F03F00000000000000400000000000000840@2024-01-01';

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The conversions between geometry and geography
-------------------------------------------------------------------------------

SELECT asEWKT((:inst1)::tgeompoint, 6);
SELECT asEWKT((:inst1)::tgeogpoint, 6);

-------------------------------------------------------------------------------
-- Linear interpolation
-- A sequence is linear unless it states otherwise, as a temporal geometry
-- point is, and every dimension of the schema moves linearly between two
-- instants: halfway, each takes the mean of its two ends
-------------------------------------------------------------------------------

SELECT interp(tpcpointSeq(ARRAY[:inst1, :inst3]));
SELECT interp(tpcpoint(PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]),
  tstzspan '[2024-01-01, 2024-01-03]'));
SELECT interp(tpcpoint(PC_MakePoint(1, ARRAY[1.0, 1.0, 1.0]::float[]),
  tstzspan '[2024-01-01, 2024-01-03]', 'step'));
SELECT valueAtTimestamp(tpcpointSeq(ARRAY[:inst1, :inst3]), '2024-01-02') =
  getValue(:inst2);
SELECT valueAtTimestamp(tpcpointSeq(ARRAY[:inst1, :inst3], 'step'),
  '2024-01-02') = getValue(:inst1);
-- The middle of three collinear instants is the value the linear motion
-- takes there, so the sequence keeps its two ends
SELECT numInstants(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3]));
SELECT numInstants(tpcpointSeq(ARRAY[:inst1, :inst2, :inst3], 'step'));
-- The point meets a value where every dimension meets it
SELECT startTimestamp(atValue(tpcpointSeq(ARRAY[:inst1, :inst3]),
  getValue(:inst2))),
  numInstants(atValue(tpcpointSeq(ARRAY[:inst1, :inst3]), getValue(:inst2)));
SELECT asText(tEqual(tpcpointSeq(ARRAY[:inst1, :inst3]), getValue(:inst2)));
-- Its position moves as its temporal geometry point does
SELECT interp((tpcpointSeq(ARRAY[:inst1, :inst3]))::tgeompoint);
SELECT asText(valueAtTimestamp((tpcpointSeq(ARRAY[:inst1, :inst3]))::tgeompoint,
  '2024-01-02'));
-- A step sequence becomes linear, and a linear sequence with two values is
-- not a step one
SELECT interp(setInterp(tpcpointSeq(ARRAY[:inst1, :inst3], 'step'), 'linear'));
SELECT setInterp(tpcpointSeq(ARRAY[:inst1, :inst3]), 'step');
-- A linear value takes infinitely many values, so it has none to unnest
SELECT count(*) FROM unnest(tpcpointSeq(ARRAY[:inst1, :inst3]));

-- Every dimension of a schema moves, an attribute as a coordinate does, each
-- stored at the precision its interpretation states
INSERT INTO pointcloud_schemas (pcid, srid, compression) VALUES (93, 0, 'none');
INSERT INTO pointcloud_dimensions (pcid, dim_no, dim_name, interpretation) VALUES
  (93, 1, 'X', 'double'), (93, 2, 'Y', 'double'), (93, 3, 'Z', 'double'),
  (93, 4, 'Intensity', 'double'), (93, 5, 'Classification', 'uint8_t');
WITH s(v) AS (SELECT tpcpointSeq(ARRAY[
  tpcpoint(pcpoint(93, ARRAY[0, 0, 0, 10, 2]::float[]), timestamptz '2024-01-01'),
  tpcpoint(pcpoint(93, ARRAY[4, 8, 2, 30, 6]::float[]), timestamptz '2024-01-03')]))
SELECT getX(p), getY(p), getZ(p), getDim(p, 'Intensity'),
  getDim(p, 'Classification')
FROM (SELECT valueAtTimestamp(v, '2024-01-02') AS p FROM s) t;
-- Two ends whose difference no double holds still meet halfway
WITH s(v) AS (SELECT tpcpointSeq(ARRAY[
  tpcpoint(pcpoint(93, ARRAY[-1e308, 0, 0, 0, 0]::float[]), timestamptz '2024-01-01'),
  tpcpoint(pcpoint(93, ARRAY[1e308, 0, 0, 0, 0]::float[]), timestamptz '2024-01-03')]))
SELECT getX(valueAtTimestamp(v, '2024-01-02')) FROM s;
DELETE FROM pointcloud_dimensions WHERE pcid = 93;
DELETE FROM pointcloud_schemas WHERE pcid = 93;

-------------------------------------------------------------------------------
