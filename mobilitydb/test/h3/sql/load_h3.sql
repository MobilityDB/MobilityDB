\getenv srcdir MOBILITYDB_SOURCE_DIR

CREATE TABLE tbl_geodstbox (
    k integer,
    b stbox
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_geodstbox.data'
COPY tbl_geodstbox (k, b) FROM :'filename';
ANALYZE tbl_geodstbox;

CREATE TABLE tbl_h3index (
    k integer,
    h3 h3index
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_h3index.data'
COPY tbl_h3index (k, h3) FROM :'filename';
ANALYZE tbl_h3index;

CREATE TABLE tbl_h3indexset (
    k integer,
    s h3indexset
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_h3indexset.data'
COPY tbl_h3indexset (k, s) FROM :'filename';
ANALYZE tbl_h3indexset;

CREATE TABLE tbl_th3index (
    k integer,
    temp th3index
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_th3index.data'
COPY tbl_th3index (k, temp) FROM :'filename';
ANALYZE tbl_th3index;

CREATE TABLE tbl_th3index_big (
    k integer,
    temp th3index
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_th3index_big.data'
COPY tbl_th3index_big (k, temp) FROM :'filename';
ANALYZE tbl_th3index_big;

CREATE TABLE tbl_th3index_discseq (
    k integer,
    temp th3index
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_th3index_discseq.data'
COPY tbl_th3index_discseq (k, temp) FROM :'filename';
ANALYZE tbl_th3index_discseq;

CREATE TABLE tbl_th3index_inst (
    k integer,
    temp th3index
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_th3index_inst.data'
COPY tbl_th3index_inst (k, temp) FROM :'filename';
ANALYZE tbl_th3index_inst;

CREATE TABLE tbl_th3index_contseq (
    k integer,
    temp th3index
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_th3index_contseq.data'
COPY tbl_th3index_contseq (k, temp) FROM :'filename';
ANALYZE tbl_th3index_contseq;

CREATE TABLE tbl_th3index_seqset (
    k integer,
    temp th3index
);
\set filename :srcdir '/mobilitydb/test/h3/data/tbl_th3index_seqset.data'
COPY tbl_th3index_seqset (k, temp) FROM :'filename';
ANALYZE tbl_th3index_seqset;
