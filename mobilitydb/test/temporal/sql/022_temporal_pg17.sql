-------------------------------------------------------------------------------
-- An interval is infinite from PostgreSQL 17 on
-------------------------------------------------------------------------------

/* Errors */
SELECT shiftTime(tint '1@2001-01-01', 'infinity');
SELECT shiftTime(tint '{[1@2001-01-01, 2@2001-01-02], [1@2001-01-03, 2@2001-01-04]}', '-infinity');
SELECT scaleTime(tint '[1@2001-01-01, 2@2001-01-02]', 'infinity');
SELECT shiftScaleTime(tint '[1@2001-01-01, 2@2001-01-02]', 'infinity', '1 day');
SELECT tfloatSeqSetGaps(ARRAY[tfloat '1@2001-01-01', '3@2001-01-02'], 'infinity');

-------------------------------------------------------------------------------
