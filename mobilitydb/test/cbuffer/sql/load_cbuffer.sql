\getenv srcdir MOBILITYDB_SOURCE_DIR

CREATE TABLE tbl_cbuffer (
    k integer PRIMARY KEY,
    cb cbuffer
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_cbuffer.data'
COPY tbl_cbuffer (k, cb) FROM :'filename';
ANALYZE tbl_cbuffer;

CREATE TABLE tbl_cbufferset (
    k integer PRIMARY KEY,
    s cbufferset
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_cbufferset.data'
COPY tbl_cbufferset (k, s) FROM :'filename';
ANALYZE tbl_cbufferset;

CREATE TABLE tbl_tcbuffer (
    k integer PRIMARY KEY,
    temp tcbuffer
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_tcbuffer.data'
COPY tbl_tcbuffer (k, temp) FROM :'filename';
ANALYZE tbl_tcbuffer;

CREATE TABLE tbl_tcbuffer_big (
    k integer PRIMARY KEY,
    temp tcbuffer
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_tcbuffer_big.data'
COPY tbl_tcbuffer_big (k, temp) FROM :'filename';
ANALYZE tbl_tcbuffer_big;

CREATE TABLE tbl_tcbuffer_discseq (
    k integer PRIMARY KEY,
    temp tcbuffer(Sequence)
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_tcbuffer_discseq.data'
COPY tbl_tcbuffer_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tcbuffer_discseq;

CREATE TABLE tbl_tcbuffer_inst (
    k integer PRIMARY KEY,
    temp tcbuffer(Instant)
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_tcbuffer_inst.data'
COPY tbl_tcbuffer_inst (k, temp) FROM :'filename';
ANALYZE tbl_tcbuffer_inst;

CREATE TABLE tbl_tcbuffer_seqset (
    k integer PRIMARY KEY,
    temp tcbuffer(SequenceSet)
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_tcbuffer_seqset.data'
COPY tbl_tcbuffer_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tcbuffer_seqset;

CREATE TABLE tbl_tcbuffer_contseq (
    k integer PRIMARY KEY,
    temp tcbuffer(Sequence)
);
\set filename :srcdir '/mobilitydb/test/cbuffer/data/tbl_tcbuffer_contseq.data'
COPY tbl_tcbuffer_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tcbuffer_contseq;
