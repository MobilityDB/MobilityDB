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
-- The statistics of a column hold finite lengths, near the largest double as
-- well. A span longer than it is left out of the histograms, and its row counts
-- as one with a value.
CREATE TEMP TABLE tbl_far_lengths AS
SELECT span(-v, v) AS fs, format('[%s@2001-01-01, %s@2001-01-02]', -v, v)::tfloat AS tf
FROM (VALUES (1.0::float), (2.0::float), (4e307::float), (8e307::float)) t(v);
ANALYZE tbl_far_lengths;
SELECT a.attname, stavalues2::text::float[] AS lengths
FROM pg_statistic s JOIN pg_attribute a ON s.starelid = a.attrelid AND s.staattnum = a.attnum
WHERE starelid = 'tbl_far_lengths'::regclass ORDER BY attnum;
-- The estimates are in [0, 1], also for a constant longer than the largest double
SELECT op, c, spanSel('tbl_far_lengths'::regclass, 'fs', format('%s(floatspan,floatspan)', op)::regoperator,
  c::floatspan) BETWEEN 0 AND 1 AS valid
FROM unnest(ARRAY['@>', '<@', '&&', '<<', '&<', '&>', '>>']) op,
  unnest(ARRAY['[-7e307, 7e307]', '[-1.7e308, 1.7e308]']) c
ORDER BY 1, 2;
INSERT INTO tbl_far_lengths VALUES
  ('[-1.7e308, 1.7e308]', '[-1.7e308@2001-01-01, 1.7e308@2001-01-02]');
ANALYZE tbl_far_lengths;
SELECT a.attname, stanullfrac, stavalues2::text::float[] AS lengths
FROM pg_statistic s JOIN pg_attribute a ON s.starelid = a.attrelid AND s.staattnum = a.attnum
WHERE starelid = 'tbl_far_lengths'::regclass ORDER BY attnum;
-- Every span of the column is longer than the largest double
DELETE FROM tbl_far_lengths WHERE upper(fs) < 1e308;
ANALYZE tbl_far_lengths;
SELECT a.attname, stanullfrac, stakind1, COALESCE(cardinality(stavalues1::text::float[]), 0) AS lengths
FROM pg_statistic s JOIN pg_attribute a ON s.starelid = a.attrelid AND s.staattnum = a.attnum
WHERE starelid = 'tbl_far_lengths'::regclass ORDER BY attnum;
SELECT COUNT(*) FROM tbl_far_lengths WHERE fs @> 1.0;
/* Errors */
SELECT width(fs) FROM tbl_far_lengths;
DROP TABLE tbl_far_lengths;

-------------------------------------------------------------------------------
-- The planner estimates the comparison of a column of temporal numbers with a
-- box of another number type, whose execution raises the error

EXPLAIN (COSTS OFF) SELECT * FROM tbl_tint WHERE temp && tbox 'TBOXFLOAT X([1,50])';
EXPLAIN (COSTS OFF) SELECT * FROM tbl_tfloat WHERE temp @> tbox 'TBOXINT XT([1,50],[2001-01-01, 2001-01-03])';
/* Errors */
SELECT COUNT(*) FROM tbl_tint WHERE temp && tbox 'TBOXFLOAT X([1,50])';

-------------------------------------------------------------------------------
