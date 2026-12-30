\getenv srcdir MOBILITYDB_SOURCE_DIR

CREATE TABLE tbl_jsonb (
    k integer,
    jb jsonb
);
\set filename :srcdir '/mobilitydb/test/json/data/tbl_jsonb.data'
COPY tbl_jsonb (k, jb) FROM :'filename';
ANALYZE tbl_jsonb;

CREATE TABLE tbl_jsonbset (
    k integer,
    s jsonbset
);
\set filename :srcdir '/mobilitydb/test/json/data/tbl_jsonbset.data'
COPY tbl_jsonbset (k, s) FROM :'filename';
ANALYZE tbl_jsonbset;

CREATE TABLE tbl_tjsonb (
    k integer,
    temp tjsonb
);
\set filename :srcdir '/mobilitydb/test/json/data/tbl_tjsonb.data'
COPY tbl_tjsonb (k, temp) FROM :'filename';
ANALYZE tbl_tjsonb;

CREATE TABLE tbl_tjsonb_discseq (
    k integer,
    temp tjsonb
);
\set filename :srcdir '/mobilitydb/test/json/data/tbl_tjsonb_discseq.data'
COPY tbl_tjsonb_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tjsonb_discseq;

CREATE TABLE tbl_tjsonb_inst (
    k integer,
    temp tjsonb
);
\set filename :srcdir '/mobilitydb/test/json/data/tbl_tjsonb_inst.data'
COPY tbl_tjsonb_inst (k, temp) FROM :'filename';
ANALYZE tbl_tjsonb_inst;

CREATE TABLE tbl_tjsonb_contseq (
    k integer,
    temp tjsonb
);
\set filename :srcdir '/mobilitydb/test/json/data/tbl_tjsonb_contseq.data'
COPY tbl_tjsonb_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tjsonb_contseq;

CREATE TABLE tbl_tjsonb_seqset (
    k integer,
    temp tjsonb
);
\set filename :srcdir '/mobilitydb/test/json/data/tbl_tjsonb_seqset.data'
COPY tbl_tjsonb_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tjsonb_seqset;
