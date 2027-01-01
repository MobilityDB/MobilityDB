-- The binary representation of a value states its type, and the function
-- reading it returns a value of its own type

SELECT intspanFromBinary(asBinary(intspan '[1, 3)'));
SELECT tstzspanFromHexWKB(asHexWKB(tstzspan '[2001-01-01, 2001-01-02]'));
SELECT floatsetFromBinary(asBinary(floatset '{1.5, 2.5}'));
SELECT intspansetFromHexWKB(asHexWKB(intspanset '{[1, 3), [5, 7)}'));
SELECT tfloatFromBinary(asBinary(tfloat '1.5@2001-01-01'));

-- The send and receive functions
CREATE TABLE tbl_wkb_type(s intset, p intspan, ps intspanset, t tint);
INSERT INTO tbl_wkb_type VALUES
  ('{1, 2}', '[1, 3)', '{[1, 3), [5, 7)}', '1@2001-01-01');
CREATE TABLE tbl_wkb_type_tmp(LIKE tbl_wkb_type);
\copy tbl_wkb_type TO 'tbl_wkb_type' (FORMAT BINARY);
\copy tbl_wkb_type_tmp FROM 'tbl_wkb_type' (FORMAT BINARY);
SELECT * FROM tbl_wkb_type_tmp;

-- The elements of an array
CREATE TABLE tbl_wkb_arr AS SELECT ARRAY[intspan '[1, 3)', '[5, 7)'] AS arr;
CREATE TABLE tbl_wkb_arr_tmp(LIKE tbl_wkb_arr);
\copy tbl_wkb_arr TO 'tbl_wkb_arr' (FORMAT BINARY);
\copy tbl_wkb_arr_tmp FROM 'tbl_wkb_arr' (FORMAT BINARY);
SELECT * FROM tbl_wkb_arr_tmp;

/* Errors */
SELECT tstzspanFromBinary(asBinary(intspan '[1, 3)'));
SELECT intspanFromHexWKB(asHexWKB(tstzspan '[2001-01-01, 2001-01-02]'));
SELECT intsetFromBinary(asBinary(floatset '{1.5, 2.5}'));
SELECT datesetFromHexWKB(asHexWKB(intset '{1, 2}'));
SELECT floatspansetFromBinary(asBinary(intspanset '{[1, 3), [5, 7)}'));
SELECT intspansetFromHexWKB(asHexWKB(floatspanset '{[1, 3), [5, 7)}'));
SELECT tfloatFromBinary(asBinary(tint '1@2001-01-01'));
SELECT tintFromHexWKB(asHexWKB(tfloat '1.5@2001-01-01'));
SELECT tgeometryFromBinary(asBinary(tgeompoint 'Point(1 1)@2001-01-01'));
CREATE TABLE tbl_wkb_type_set(s tstzset, p intspan, ps intspanset, t tint);
\copy tbl_wkb_type_set FROM 'tbl_wkb_type' (FORMAT BINARY);
CREATE TABLE tbl_wkb_type_span(s intset, p tstzspan, ps intspanset, t tint);
\copy tbl_wkb_type_span FROM 'tbl_wkb_type' (FORMAT BINARY);
CREATE TABLE tbl_wkb_type_spanset(s intset, p intspan, ps tstzspanset, t tint);
\copy tbl_wkb_type_spanset FROM 'tbl_wkb_type' (FORMAT BINARY);
CREATE TABLE tbl_wkb_type_temp(s intset, p intspan, ps intspanset, t tfloat);
\copy tbl_wkb_type_temp FROM 'tbl_wkb_type' (FORMAT BINARY);
DROP TABLE tbl_wkb_type, tbl_wkb_type_tmp, tbl_wkb_arr, tbl_wkb_arr_tmp,
  tbl_wkb_type_set, tbl_wkb_type_span, tbl_wkb_type_spanset,
  tbl_wkb_type_temp;

-------------------------------------------------------------------------------
