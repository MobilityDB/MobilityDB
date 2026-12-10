-- Maximum decimal digits
SELECT asText(tfloat '0.123456789@2001-01-01', 6);
SELECT asText(tfloat '{0.123456789@2001-01-01, 1.523456789@2001-01-02, 0.123456789@2001-01-03}', 6);
SELECT asText(tfloat '[0.123456789@2001-01-01, 1.523456789@2001-01-02, 0.123456789@2001-01-03]', 6);
SELECT asText(tfloat '{[0.123456789@2001-01-01, 1.523456789@2001-01-02, 0.123456789@2001-01-03],[3.723456789@2001-01-04, 3.723456789@2001-01-05]}', 6);
SELECT asText(tfloat 'Interp=Step;[0.123456789@2001-01-01, 1.523456789@2001-01-02, 0.123456789@2001-01-03]', 6);
SELECT asText(tfloat 'Interp=Step;{[0.123456789@2001-01-01, 1.523456789@2001-01-02, 0.123456789@2001-01-03],[3.723456789@2001-01-04, 3.723456789@2001-01-05]}', 6);

-- Array of temporal values
SELECT asText('{}'::tfloat[]);
SELECT asText(ARRAY[tbool 'true@2001-01-01']);
SELECT asText(ARRAY[tint '1@2001-01-01']);
SELECT asText(ARRAY[tfloat '1@2001-01-01']);
SELECT asText(ARRAY[ttext 'ABC@2001-01-01']);

-------------------------------------------------------------------------------
-- Additional pretty-print attribute
-- Notice that the Linux and Mac versions of json_c produce slightly different versions of the pretty-print JSON
SELECT tintFromMFJSON(asMFJSON(tint '1@2001-01-01', 1, 3));
SELECT tintFromMFJSON(asMFJSON(tint '{1@2001-01-01, 2@2001-01-02}', 1, 3));
SELECT tintFromMFJSON(asMFJSON(tint '[1@2001-01-01, 2@2001-01-02]', 1, 3));
SELECT tintFromMFJSON(asMFJSON(tint '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 3@2001-01-04]}', 1, 3));

-- The bounding box is read RAW rather than round-tripped: a FromMFJSON round
-- trip does not read the bbox back, so it cannot see a bbox printed from the
-- wrong base type. Option 1 asks for the bbox, and a big integer box prints
-- integer bounds
SELECT asMFJSON(tint '[1@2001-01-01, 2@2001-01-02]', 1);
SELECT asMFJSON(tbigint '[1@2001-01-01, 2@2001-01-02]', 1);
SELECT asMFJSON(tfloat '[1@2001-01-01, 2@2001-01-02]', 1);

SELECT tfloatFromMFJSON(asMFJSON(tfloat '1@2001-01-01', 1, 3, 15));
SELECT tfloatFromMFJSON(asMFJSON(tfloat '{1@2001-01-01, 2@2001-01-02}', 1, 3, 15));
SELECT tfloatFromMFJSON(asMFJSON(tfloat '[1@2001-01-01, 2@2001-01-02]', 1, 3, 15));
SELECT tfloatFromMFJSON(asMFJSON(tfloat '{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 3@2001-01-04]}', 1, 3, 15));

SELECT ttextFromMFJSON(asMFJSON(ttext 'AAA@2001-01-01', 1, 5));
SELECT ttextFromMFJSON(asMFJSON(ttext '{AAA@2001-01-01, BBB@2001-01-02}', 1, 5));
SELECT ttextFromMFJSON(asMFJSON(ttext '[AAA@2001-01-01, BBB@2001-01-02]', 1, 5));
SELECT ttextFromMFJSON(asMFJSON(ttext '{[AAA@2001-01-01, BBB@2001-01-02], [CCC@2001-01-03, CCC@2001-01-04]}', 1, 5));

-------------------------------------------------------------------------------
-- Combination of input/output functions
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp IS NOT NULL AND tboolFromMFJSON(asMFJSON(temp)) <> temp;
SELECT COUNT(*) FROM tbl_tint WHERE temp IS NOT NULL AND tintFromMFJSON(asMFJSON(temp)) <> temp;
-- The values are compared, not their text: a text form writes fewer digits
-- than a double needs, so it can equal the text of a value that did not read back
SELECT COUNT(*) from tbl_tfloat WHERE temp IS NOT NULL AND tfloatFromMFJSON(asMFJSON(temp)) <> temp;
SELECT COUNT(*) FROM tbl_ttext WHERE temp IS NOT NULL AND ttextFromMFJSON(asMFJSON(temp)) <> temp;

-- Little endian
SELECT COUNT(*) FROM tbl_tbool WHERE temp IS NOT NULL AND tboolFromBinary(asBinary(temp, 'NDR')) <> temp;
SELECT COUNT(*) FROM tbl_tint WHERE temp IS NOT NULL AND tintFromBinary(asBinary(temp, 'NDR')) <> temp;
SELECT COUNT(*) from tbl_tfloat WHERE temp IS NOT NULL AND tfloatFromBinary(asBinary(temp, 'NDR')) <> temp;
SELECT COUNT(*) FROM tbl_ttext WHERE temp IS NOT NULL AND ttextFromBinary(asBinary(temp, 'NDR')) <> temp;

SELECT COUNT(*) FROM tbl_tbool WHERE temp IS NOT NULL AND tboolFromHexWKB(asHexWKB(temp, 'NDR')) <> temp;
SELECT COUNT(*) FROM tbl_tint WHERE temp IS NOT NULL AND tintFromHexWKB(asHexWKB(temp, 'NDR')) <> temp;
SELECT COUNT(*) from tbl_tfloat WHERE temp IS NOT NULL AND tfloatFromHexWKB(asHexWKB(temp, 'NDR')) <> temp;
SELECT COUNT(*) FROM tbl_ttext WHERE temp IS NOT NULL AND ttextFromHexWKB(asHexWKB(temp, 'NDR')) <> temp;

-- Big endian
SELECT COUNT(*) FROM tbl_tbool WHERE temp IS NOT NULL AND tboolFromBinary(asBinary(temp, 'XDR')) <> temp;
SELECT COUNT(*) FROM tbl_tint WHERE temp IS NOT NULL AND tintFromBinary(asBinary(temp, 'XDR')) <> temp;
SELECT COUNT(*) from tbl_tfloat WHERE temp IS NOT NULL AND tfloatFromBinary(asBinary(temp, 'XDR')) <> temp;
SELECT COUNT(*) FROM tbl_ttext WHERE temp IS NOT NULL AND ttextFromBinary(asBinary(temp, 'XDR')) <> temp;

SELECT COUNT(*) FROM tbl_tbool WHERE temp IS NOT NULL AND tboolFromHexWKB(asHexWKB(temp, 'XDR')) <> temp;
SELECT COUNT(*) FROM tbl_tint WHERE temp IS NOT NULL AND tintFromHexWKB(asHexWKB(temp, 'XDR')) <> temp;
SELECT COUNT(*) from tbl_tfloat WHERE temp IS NOT NULL AND tfloatFromHexWKB(asHexWKB(temp, 'XDR')) <> temp;
SELECT COUNT(*) FROM tbl_ttext WHERE temp IS NOT NULL AND ttextFromHexWKB(asHexWKB(temp, 'XDR')) <> temp;

-- A value read back from its binary form is the value written, byte for byte:
-- the normalization the reader applies is its own fixed point
SELECT COUNT(*) FROM tbl_tfloat WHERE temp IS NOT NULL AND
  asBinary(tfloatFromBinary(asBinary(temp))) <> asBinary(temp);


SELECT COUNT(*) FROM tbl_tbool WHERE temp IS NOT NULL AND tboolFromText(asText(temp)) <> asText(temp)::tbool;
SELECT COUNT(*) FROM tbl_tint WHERE temp IS NOT NULL AND tintFromText(asText(temp)) <> asText(temp)::tint;
SELECT tbigintFromText(asText(tbigint '[1@2001-01-01, 2@2001-01-02]')) = tbigint '[1@2001-01-01, 2@2001-01-02]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp IS NOT NULL AND tfloatFromText(asText(temp)) <> asText(temp)::tfloat;
SELECT COUNT(*) FROM tbl_ttext WHERE temp IS NOT NULL AND ttextFromText(asText(temp)) <> asText(temp)::ttext;

-- A text length that is negative, beyond the buffer, or a buffer cut short
SELECT ttextFromHexWKB(asHexWKB(ttext '""@2001-01-01', 'NDR')) = ttext '""@2001-01-01';
/* Errors */
SELECT ttextFromHexWKB(overlay(asHexWKB(ttext 'AAA@2001-01-01', 'NDR') placing 'FFFFFFFFFFFFFFFF' from 9 for 16));
SELECT ttextFromHexWKB(overlay(asHexWKB(ttext 'AAA@2001-01-01', 'NDR') placing 'FFFFFFFFFFFFFF7F' from 9 for 16));
SELECT ttextFromHexWKB(left(asHexWKB(ttext 'AAA@2001-01-01', 'NDR'), 28));
SELECT ttextFromHexWKB(overlay(asHexWKB(ttext '{AAA@2001-01-01}', 'NDR') placing 'FFFFFFFF' from 9 for 8));
SELECT tintFromText('[1.5@2001-01-01]');

------------------------------------------------------------------------------
