-------------------------------------------------------------------------------
-- An interval is infinite from PostgreSQL 17 on
-------------------------------------------------------------------------------

/* Errors */
SELECT wsum(temp, interval 'infinity') FROM (VALUES (tint '1@2001-01-01')) t(temp);
SELECT wmin(temp, interval 'infinity') FROM (VALUES (tfloat '[1@2001-01-01, 2@2001-01-02]')) t(temp);
SELECT wcount(temp, interval '-infinity') FROM (VALUES (tint '1@2001-01-01')) t(temp);

-------------------------------------------------------------------------------
