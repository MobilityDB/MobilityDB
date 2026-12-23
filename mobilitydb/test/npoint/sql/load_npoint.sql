\getenv srcdir MOBILITYDB_SOURCE_DIR

-- The network first, since the input of a network point reads the route
-- of the point in it
CREATE TABLE ways (
    gid bigint NOT NULL,
    the_geom geometry,
    length double precision
);
\set filename :srcdir '/mobilitydb/test/npoint/data/ways.data'
COPY ways (gid, the_geom, length) FROM :'filename';
ANALYZE ways;

ALTER TABLE ONLY ways
    ADD CONSTRAINT ways_pkey PRIMARY KEY (gid);

CREATE TABLE tbl_npoint (
    k integer PRIMARY KEY,
    np npoint
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_npoint.data'
COPY tbl_npoint (k, np) FROM :'filename';
ANALYZE tbl_npoint;

CREATE TABLE tbl_nsegment (
    k integer PRIMARY KEY,
    ns nsegment
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_nsegment.data'
COPY tbl_nsegment (k, ns) FROM :'filename';
ANALYZE tbl_nsegment;

CREATE TABLE tbl_npointset (
    k integer PRIMARY KEY,
    n npointset
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_npointset.data'
COPY tbl_npointset (k, n) FROM :'filename';
ANALYZE tbl_npointset;

CREATE TABLE tbl_tnpoint (
    k integer PRIMARY KEY,
    temp tnpoint
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_tnpoint.data'
COPY tbl_tnpoint (k, temp) FROM :'filename';
ANALYZE tbl_tnpoint;

CREATE TABLE tbl_tnpoint_big (
    k integer PRIMARY KEY,
    temp tnpoint
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_tnpoint_big.data'
COPY tbl_tnpoint_big (k, temp) FROM :'filename';
ANALYZE tbl_tnpoint_big;

CREATE TABLE tbl_tnpoint_discseq (
    k integer PRIMARY KEY,
    temp tnpoint(Sequence)
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_tnpoint_discseq.data'
COPY tbl_tnpoint_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tnpoint_discseq;

CREATE TABLE tbl_tnpoint_inst (
    k integer PRIMARY KEY,
    temp tnpoint(Instant)
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_tnpoint_inst.data'
COPY tbl_tnpoint_inst (k, temp) FROM :'filename';
ANALYZE tbl_tnpoint_inst;

CREATE TABLE tbl_tnpoint_seqset (
    k integer PRIMARY KEY,
    temp tnpoint(SequenceSet)
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_tnpoint_seqset.data'
COPY tbl_tnpoint_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tnpoint_seqset;

CREATE TABLE tbl_tnpoint_contseq (
    k integer PRIMARY KEY,
    temp tnpoint(Sequence)
);
\set filename :srcdir '/mobilitydb/test/npoint/data/tbl_tnpoint_contseq.data'
COPY tbl_tnpoint_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tnpoint_contseq;
