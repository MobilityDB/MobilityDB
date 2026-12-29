-------------------------------------------------------------------------------
-- Test all operators without having collected statistics
-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Comparison operators
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------
-- Topological operators
-------------------------------------------------------------------------------

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp && intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp && floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp @> intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp <@ intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp ~= intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp -|- intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------
-- Position operators
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp << intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp << floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp &< intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp >> intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp &> intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';

-- Test the commutator
SELECT COUNT(*) FROM tbl_ttext WHERE ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' <<# temp;
SELECT COUNT(*) FROM tbl_ttext WHERE ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' &<# temp;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

-- Test the commutator
SELECT COUNT(*) FROM tbl_tbool WHERE tstzspan '[2001-01-01, 2001-06-01]' <<# temp;
SELECT COUNT(*) FROM tbl_ttext WHERE tstzspan '[2001-01-01, 2001-06-01]' <<# temp;

-------------------------------------------------------------------------------
-- Collect statistics
-------------------------------------------------------------------------------
-------------------------------------------------------------------------------
-- Test all operators after having collected statistics
-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Comparison operators
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp = tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp < tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <= tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp > tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp >= tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp = tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp < tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp > tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp >= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp = tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp < tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp > tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp = ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp < ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <= ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp > ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp >= ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------
-- Topological operators
-------------------------------------------------------------------------------

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp && intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp && tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp && floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp && tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp && tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp && ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp @> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp @> intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp @> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp @> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp @> tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp @> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <@ tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp <@ intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <@ tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <@ tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <@ ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp ~= tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp ~= intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp ~= tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp ~= tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp ~= ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp -|- tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp -|- intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp -|- tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp -|- tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp -|- ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';

-------------------------------------------------------------------------------
-- Position operators
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp << intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp << tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp << floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp << tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp &< intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &< tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &< tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp >> intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp >> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp >> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tint WHERE temp &> intspan '[1,3]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> floatspan '[1,3]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp <<# tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';

SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp <<# tstzspan '[2001-06-01, 2001-07-01]';

-- Test the commutator
SELECT COUNT(*) FROM tbl_ttext WHERE ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' <<# temp;
SELECT COUNT(*) FROM tbl_ttext WHERE ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}' &<# temp;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp &<# tstzspan '[2001-06-01, 2001-07-01]';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #>> tstzspan '[2001-06-01, 2001-07-01]';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool 'true@2001-01-01';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool '{true@2001-01-01, false@2001-01-02, true@2001-01-03}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool '[true@2001-01-01, false@2001-01-02, true@2001-01-03]';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tbool '{[true@2001-01-01, false@2001-01-02, true@2001-01-03],[true@2001-01-04, true@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tbool WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tbox 'TBOXINT XT([1,3),[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '1@2001-01-01';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tint WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tbox 'TBOXFLOAT XT([1.5,2.5],[2001-01-01, 2001-01-03])';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '1.5@2001-01-01';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}';
SELECT COUNT(*) FROM tbl_tfloat WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext 'AAA@2001-01-01';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}';
SELECT COUNT(*) FROM tbl_ttext WHERE temp #&> tstzspan '[2001-06-01, 2001-07-01]';

-- Test the commutator
SELECT COUNT(*) FROM tbl_tbool WHERE tstzspan '[2001-01-01, 2001-06-01]' <<# temp;
SELECT COUNT(*) FROM tbl_ttext WHERE tstzspan '[2001-01-01, 2001-06-01]' <<# temp;

-------------------------------------------------------------------------------
-- The statistics of the values of a tint and of a tbigint column holding the
-- same numbers are the same. The histogram of the lengths of the value spans,
-- of kind 9, is read from pg_statistic, since pg_stats does not show it.
-- ANALYZE reads every row of the table, so its statistics do not depend on a
-- sample.
CREATE TEMP TABLE tbl_tnumber_lengths AS
SELECT v::tint AS ti, v::tbigint AS tb
FROM (SELECT format('[%s@2001-01-01, %s@2001-01-02]', g, g + (g * 37) % 101) AS v
  FROM generate_series(1, 1000) g) x;
ANALYZE tbl_tnumber_lengths;
SELECT ti.stakind2, tb.stakind2, array_length(ti.lengths, 1) AS num_lengths,
  ti.lengths[1] AS shortest, ti.lengths[array_length(ti.lengths, 1)] AS longest,
  ti.lengths = tb.lengths AS same_lengths
FROM (SELECT stakind2, stavalues2::text::float[] AS lengths FROM pg_statistic
    WHERE starelid = 'tbl_tnumber_lengths'::regclass AND staattnum = 1) ti,
  (SELECT stakind2, stavalues2::text::float[] AS lengths FROM pg_statistic
    WHERE starelid = 'tbl_tnumber_lengths'::regclass AND staattnum = 2) tb;
DROP TABLE tbl_tnumber_lengths;

-------------------------------------------------------------------------------
