-- Table-level tests for the static pcpoint / pcpatch types and the
-- pcpointset / pcpatchset set types.  Every query collapses to a single
-- scalar (COUNT, MIN, MAX, bool_and, etc.) so the diff is human-readable.

-- Note: pgpointcloud's static pcpoint / pcpatch do not expose binary
-- send/receive functions or B-tree comparison operators, so the
-- COPY BINARY round-trip and `=`/`<>`/`<` patterns used by the
-- temporal types are not exercised here.

-------------------------------------------------------------------------------
-- pcid uniformity — every row in the datagen tables must use pcid = 1.
-------------------------------------------------------------------------------

SELECT bool_and(pcid(pt) = 1) FROM tbl_pcpoint;
SELECT bool_and(pcid(pa) = 1) FROM tbl_pcpatch;

-------------------------------------------------------------------------------
-- Coordinate accessors range-check.
-------------------------------------------------------------------------------

SELECT bool_and(getX(pt) BETWEEN -100 AND 100) FROM tbl_pcpoint;
SELECT bool_and(getY(pt) BETWEEN -100 AND 100) FROM tbl_pcpoint;
SELECT bool_and(getZ(pt) BETWEEN    0 AND 100) FROM tbl_pcpoint;

-------------------------------------------------------------------------------
-- Set types — basic invariants.
-------------------------------------------------------------------------------

SELECT bool_and(numValues(s) BETWEEN 1 AND 10)
FROM tbl_pcpointset WHERE s IS NOT NULL;
SELECT COUNT(*) FROM tbl_pcpointset WHERE s IS NULL;

SELECT bool_and(numValues(s) BETWEEN 1 AND 10)
FROM tbl_pcpatchset WHERE s IS NOT NULL;
SELECT COUNT(*) FROM tbl_pcpatchset WHERE s IS NULL;

-------------------------------------------------------------------------------
-- Set types — input/output from/to WKT, EWKT, WKB, EWKB, HexWKB, and HexEWKB.
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromText(asText(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromEWKT(asEWKT(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromEWKB(asEWKB(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromHexEWKB(asHexEWKB(s)) <> s;

SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromText(asText(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromEWKT(asEWKT(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromEWKB(asEWKB(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromHexEWKB(asHexEWKB(s)) <> s;

SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromBinary(asBinary(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromBinary(asEWKB(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromHexWKB(asHexWKB(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND pcpointsetFromHexWKB(asHexEWKB(s)) <> s;

SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromBinary(asBinary(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromBinary(asEWKB(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromHexWKB(asHexWKB(s)) <> s;
SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND pcpatchsetFromHexWKB(asHexEWKB(s)) <> s;

-- The extended form carries the SRID the plain one omits, and a round trip
-- holds either way, so only a comparison of the two forms sees it. The fixture
-- registers its only schema with SRID 0, where the two forms agree by
-- definition, so a schema carrying an SRID is what makes the question
-- answerable.
SELECT COUNT(*) FROM tbl_pcpointset
WHERE s IS NOT NULL AND asEWKB(s) = asBinary(s);
SELECT COUNT(*) FROM tbl_pcpatchset
WHERE s IS NOT NULL AND asEWKB(s) = asBinary(s);

INSERT INTO pointcloud_formats (pcid, srid, schema)
SELECT 3, 4326, schema FROM pointcloud_formats WHERE pcid = 1;

-- Of a schema carrying an SRID: the extended form is the four bytes of the
-- SRID longer, differs from the plain one, and both still round-trip.
WITH t AS (SELECT set(ARRAY[pcpoint(3, 1.0, 1.0, 1.0),
  pcpoint(3, 2.0, 2.0, 2.0)]) AS s)
SELECT asEWKB(s) <> asBinary(s) AS differ,
  octet_length(asEWKB(s)) - octet_length(asBinary(s)) AS extra_bytes,
  pcpointsetFromBinary(asEWKB(s)) = s AS ewkb_roundtrips,
  pcpointsetFromBinary(asBinary(s)) = s AS wkb_roundtrips
FROM t;

-- The extended text states the SRID of the schema, reads back, and a stated
-- SRID other than that one is refused in the text and in the binary form
WITH t AS (SELECT set(ARRAY[pcpoint(3, 1.0, 1.0, 1.0),
  pcpoint(3, 2.0, 2.0, 2.0)]) AS s)
SELECT left(asEWKT(s), 10) AS prefix, pcpointsetFromEWKT(asEWKT(s)) = s AS ewkt_roundtrips
FROM t;
WITH t AS (SELECT set(ARRAY[pcpoint(3, 1.0, 1.0, 1.0)]) AS s)
SELECT pcpointsetFromEWKT(replace(asEWKT(s), 'SRID=4326', 'SRID=3857')) FROM t;
WITH t AS (SELECT set(ARRAY[pcpoint(3, 1.0, 1.0, 1.0)]) AS s)
SELECT pcpointsetFromHexEWKB(replace(asHexEWKB(s, 'XDR'), '000010E6', '00000F11')) FROM t;

DELETE FROM pointcloud_formats WHERE pcid = 3;

-------------------------------------------------------------------------------
-- Conversion of a set into the geometry and the geography collecting its values
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_pcpointset WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geometry,
  (SELECT ST_Collect(ST_SetSRID(ST_MakePoint(getX(v), getY(v), getZ(v)), ST_SRID(s::geometry)) ORDER BY i)
   FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));
SELECT bool_and(ST_NumGeometries(s::geometry) = numValues(s)) FROM tbl_pcpointset;
SELECT COUNT(*) FROM tbl_pcpatchset WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geometry,
  (SELECT ST_Collect(v::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));
SELECT bool_and(ST_NumGeometries(s::geometry) = numValues(s)) FROM tbl_pcpatchset;

-------------------------------------------------------------------------------
