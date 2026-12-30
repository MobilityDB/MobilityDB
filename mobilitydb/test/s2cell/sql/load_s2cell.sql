\getenv srcdir MOBILITYDB_SOURCE_DIR

CREATE TABLE tbl_geodstbox_s2cell (
    k integer,
    b stbox
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_geodstbox_s2cell.data'
COPY tbl_geodstbox_s2cell (k, b) FROM :'filename';
ANALYZE tbl_geodstbox_s2cell;

CREATE TABLE tbl_s2cell (
    k integer,
    cell s2cell
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_s2cell.data'
COPY tbl_s2cell (k, cell) FROM :'filename';
ANALYZE tbl_s2cell;

CREATE TABLE tbl_s2cellset (
    k integer,
    s s2cellset
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_s2cellset.data'
COPY tbl_s2cellset (k, s) FROM :'filename';
ANALYZE tbl_s2cellset;

CREATE TABLE tbl_ts2cell (
    k integer,
    temp ts2cell
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_ts2cell.data'
COPY tbl_ts2cell (k, temp) FROM :'filename';
ANALYZE tbl_ts2cell;

CREATE TABLE tbl_ts2cell_big (
    k integer,
    temp ts2cell
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_ts2cell_big.data'
COPY tbl_ts2cell_big (k, temp) FROM :'filename';
ANALYZE tbl_ts2cell_big;

CREATE TABLE tbl_ts2cell_discseq (
    k integer,
    temp ts2cell
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_ts2cell_discseq.data'
COPY tbl_ts2cell_discseq (k, temp) FROM :'filename';
ANALYZE tbl_ts2cell_discseq;

CREATE TABLE tbl_ts2cell_inst (
    k integer,
    temp ts2cell
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_ts2cell_inst.data'
COPY tbl_ts2cell_inst (k, temp) FROM :'filename';
ANALYZE tbl_ts2cell_inst;

CREATE TABLE tbl_ts2cell_contseq (
    k integer,
    temp ts2cell
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_ts2cell_contseq.data'
COPY tbl_ts2cell_contseq (k, temp) FROM :'filename';
ANALYZE tbl_ts2cell_contseq;

CREATE TABLE tbl_ts2cell_seqset (
    k integer,
    temp ts2cell
);
\set filename :srcdir '/mobilitydb/test/s2cell/data/tbl_ts2cell_seqset.data'
COPY tbl_ts2cell_seqset (k, temp) FROM :'filename';
ANALYZE tbl_ts2cell_seqset;
