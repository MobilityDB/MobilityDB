-- Load fixture for the pgpointcloud temporal-types tests.
--
-- The tables were generated once, as those of the other modules, by
-- create_test_tables_tpcpoint(100) of mobilitydb/datagen/pointcloud after
-- setseed(0.5), in the time zone America/Los_Angeles of the tests: the
-- generator reads its dates in the time zone of the session.

-- The schema of every value of the tables, the one ensure_random_pcid() of
-- the generator registers
INSERT INTO pointcloud_formats (pcid, srid, schema) VALUES (1, 0,
'<?xml version="1.0" encoding="UTF-8"?>
<pc:PointCloudSchema xmlns:pc="http://pointcloud.org/schemas/PC/1.1"
    xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">
  <pc:dimension>
    <pc:position>1</pc:position>
    <pc:size>4</pc:size>
    <pc:description>X coordinate</pc:description>
    <pc:name>X</pc:name>
    <pc:interpretation>int32_t</pc:interpretation>
    <pc:scale>0.01</pc:scale>
  </pc:dimension>
  <pc:dimension>
    <pc:position>2</pc:position>
    <pc:size>4</pc:size>
    <pc:description>Y coordinate</pc:description>
    <pc:name>Y</pc:name>
    <pc:interpretation>int32_t</pc:interpretation>
    <pc:scale>0.01</pc:scale>
  </pc:dimension>
  <pc:dimension>
    <pc:position>3</pc:position>
    <pc:size>4</pc:size>
    <pc:description>Z coordinate</pc:description>
    <pc:name>Z</pc:name>
    <pc:interpretation>int32_t</pc:interpretation>
    <pc:scale>0.01</pc:scale>
  </pc:dimension>
  <pc:metadata>
    <Metadata name="srid">0</Metadata>
  </pc:metadata>
</pc:PointCloudSchema>');

\getenv srcdir MOBILITYDB_SOURCE_DIR

CREATE TABLE tbl_pcpoint (
    k integer,
    pt pcpoint
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_pcpoint.data'
COPY tbl_pcpoint (k, pt) FROM :'filename';
ANALYZE tbl_pcpoint;

CREATE TABLE tbl_pcpatch (
    k integer,
    pa pcpatch
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_pcpatch.data'
COPY tbl_pcpatch (k, pa) FROM :'filename';
ANALYZE tbl_pcpatch;

CREATE TABLE tbl_pcpointset (
    k integer,
    s pcpointset
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_pcpointset.data'
COPY tbl_pcpointset (k, s) FROM :'filename';
ANALYZE tbl_pcpointset;

CREATE TABLE tbl_pcpatchset (
    k integer,
    s pcpatchset
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_pcpatchset.data'
COPY tbl_pcpatchset (k, s) FROM :'filename';
ANALYZE tbl_pcpatchset;

CREATE TABLE tbl_tpcbox (
    k integer,
    b tpcbox
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcbox.data'
COPY tbl_tpcbox (k, b) FROM :'filename';
ANALYZE tbl_tpcbox;

CREATE TABLE tbl_tpcpoint_inst (
    k integer,
    temp tpcpoint
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpoint_inst.data'
COPY tbl_tpcpoint_inst (k, temp) FROM :'filename';
ANALYZE tbl_tpcpoint_inst;

CREATE TABLE tbl_tpcpoint_discseq (
    k integer,
    temp tpcpoint
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpoint_discseq.data'
COPY tbl_tpcpoint_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tpcpoint_discseq;

CREATE TABLE tbl_tpcpoint_contseq (
    k integer,
    temp tpcpoint
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpoint_contseq.data'
COPY tbl_tpcpoint_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tpcpoint_contseq;

CREATE TABLE tbl_tpcpoint_seqset (
    k integer,
    temp tpcpoint
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpoint_seqset.data'
COPY tbl_tpcpoint_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tpcpoint_seqset;

CREATE TABLE tbl_tpcpoint (
    k integer,
    temp tpcpoint
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpoint.data'
COPY tbl_tpcpoint (k, temp) FROM :'filename';
ANALYZE tbl_tpcpoint;

CREATE TABLE tbl_tpcpatch_inst (
    k integer,
    temp tpcpatch
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpatch_inst.data'
COPY tbl_tpcpatch_inst (k, temp) FROM :'filename';
ANALYZE tbl_tpcpatch_inst;

CREATE TABLE tbl_tpcpatch_discseq (
    k integer,
    temp tpcpatch
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpatch_discseq.data'
COPY tbl_tpcpatch_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tpcpatch_discseq;

CREATE TABLE tbl_tpcpatch_contseq (
    k integer,
    temp tpcpatch
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpatch_contseq.data'
COPY tbl_tpcpatch_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tpcpatch_contseq;

CREATE TABLE tbl_tpcpatch_seqset (
    k integer,
    temp tpcpatch
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpatch_seqset.data'
COPY tbl_tpcpatch_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tpcpatch_seqset;

CREATE TABLE tbl_tpcpatch (
    k integer,
    temp tpcpatch
);
\set filename :srcdir '/mobilitydb/test/pointcloud/data/tbl_tpcpatch.data'
COPY tbl_tpcpatch (k, temp) FROM :'filename';
ANALYZE tbl_tpcpatch;
