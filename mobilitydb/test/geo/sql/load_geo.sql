\getenv srcdir MOBILITYDB_SOURCE_DIR

CREATE TABLE tbl_geography (
    k integer,
    g geography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geography.data'
COPY tbl_geography (k, g) FROM :'filename';
ANALYZE tbl_geography;

CREATE TABLE tbl_geography3d (
    k integer,
    g geography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geography3d.data'
COPY tbl_geography3d (k, g) FROM :'filename';
ANALYZE tbl_geography3d;

CREATE TABLE tbl_geographyset (
    k integer,
    g geogset
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geographyset.data'
COPY tbl_geographyset (k, g) FROM :'filename';
ANALYZE tbl_geographyset;

CREATE TABLE tbl_geography3dset (
    k integer,
    g geogset
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geography3dset.data'
COPY tbl_geography3dset (k, g) FROM :'filename';
ANALYZE tbl_geography3dset;

CREATE TABLE tbl_geometry (
    k integer,
    g geometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geometry.data'
COPY tbl_geometry (k, g) FROM :'filename';
ANALYZE tbl_geometry;

CREATE TABLE tbl_geometry3d (
    k integer,
    g geometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geometry3d.data'
COPY tbl_geometry3d (k, g) FROM :'filename';
ANALYZE tbl_geometry3d;

CREATE TABLE tbl_geometryset (
    k integer,
    g geomset
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geometryset.data'
COPY tbl_geometryset (k, g) FROM :'filename';
ANALYZE tbl_geometryset;

CREATE TABLE tbl_geometry3dset (
    k integer,
    g geomset
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geometry3dset.data'
COPY tbl_geometry3dset (k, g) FROM :'filename';
ANALYZE tbl_geometry3dset;

CREATE TABLE tbl_tgeography (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography.data'
COPY tbl_tgeography (k, temp) FROM :'filename';
ANALYZE tbl_tgeography;

CREATE TABLE tbl_tgeography3d (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography3d.data'
COPY tbl_tgeography3d (k, temp) FROM :'filename';
ANALYZE tbl_tgeography3d;

CREATE TABLE tbl_tgeography_big (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography_big.data'
COPY tbl_tgeography_big (k, temp) FROM :'filename';
ANALYZE tbl_tgeography_big;

CREATE TABLE tbl_tgeography3d_big (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography3d_big.data'
COPY tbl_tgeography3d_big (k, temp) FROM :'filename';
ANALYZE tbl_tgeography3d_big;

CREATE TABLE tbl_tgeography_discseq (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography_discseq.data'
COPY tbl_tgeography_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeography_discseq;

CREATE TABLE tbl_tgeography3d_discseq (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography3d_discseq.data'
COPY tbl_tgeography3d_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeography3d_discseq;

CREATE TABLE tbl_tgeography_inst (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography_inst.data'
COPY tbl_tgeography_inst (k, temp) FROM :'filename';
ANALYZE tbl_tgeography_inst;

CREATE TABLE tbl_tgeography3d_inst (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography3d_inst.data'
COPY tbl_tgeography3d_inst (k, temp) FROM :'filename';
ANALYZE tbl_tgeography3d_inst;

CREATE TABLE tbl_tgeography_contseq (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography_contseq.data'
COPY tbl_tgeography_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeography_contseq;

CREATE TABLE tbl_tgeography3d_contseq (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography3d_contseq.data'
COPY tbl_tgeography3d_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeography3d_contseq;

CREATE TABLE tbl_tgeography_seqset (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography_seqset.data'
COPY tbl_tgeography_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tgeography_seqset;

CREATE TABLE tbl_tgeography3d_seqset (
    k integer,
    temp tgeography
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeography3d_seqset.data'
COPY tbl_tgeography3d_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tgeography3d_seqset;

CREATE TABLE tbl_tgeometry (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry.data'
COPY tbl_tgeometry (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry;

CREATE TABLE tbl_tgeometry3d (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry3d.data'
COPY tbl_tgeometry3d (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry3d;

CREATE TABLE tbl_tgeometry_big (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry_big.data'
COPY tbl_tgeometry_big (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry_big;

CREATE TABLE tbl_tgeometry3d_big (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry3d_big.data'
COPY tbl_tgeometry3d_big (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry3d_big;

CREATE TABLE tbl_tgeometry_discseq (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry_discseq.data'
COPY tbl_tgeometry_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry_discseq;

CREATE TABLE tbl_tgeometry3d_discseq (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry3d_discseq.data'
COPY tbl_tgeometry3d_discseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry3d_discseq;

CREATE TABLE tbl_tgeometry_inst (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry_inst.data'
COPY tbl_tgeometry_inst (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry_inst;

CREATE TABLE tbl_tgeometry3d_inst (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry3d_inst.data'
COPY tbl_tgeometry3d_inst (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry3d_inst;

CREATE TABLE tbl_tgeometry_contseq (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry_contseq.data'
COPY tbl_tgeometry_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry_contseq;

CREATE TABLE tbl_tgeometry3d_contseq (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry3d_contseq.data'
COPY tbl_tgeometry3d_contseq (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry3d_contseq;

CREATE TABLE tbl_tgeometry_seqset (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry_seqset.data'
COPY tbl_tgeometry_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry_seqset;

CREATE TABLE tbl_tgeometry3d_seqset (
    k integer,
    temp tgeometry
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_tgeometry3d_seqset.data'
COPY tbl_tgeometry3d_seqset (k, temp) FROM :'filename';
ANALYZE tbl_tgeometry3d_seqset;
