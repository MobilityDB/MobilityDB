

-- The names of MobilityDB 1.3 kept during 1.4 answer as their replacements


SELECT COUNT(*) FROM tbl_tnpoint t1, tbl_npoint t2
  WHERE atValues(t1.temp, t2.np) IS DISTINCT FROM atValue(t1.temp, t2.np);

SELECT COUNT(*) FROM tbl_tnpoint t1, tbl_npoint t2
  WHERE minusValues(t1.temp, t2.np) IS DISTINCT FROM minusValue(t1.temp, t2.np);


-- The deprecated names of the network points and their comments


SELECT p.oid::regprocedure, obj_description(p.oid, 'pg_proc')
  FROM pg_proc p
  WHERE obj_description(p.oid, 'pg_proc') LIKE 'Deprecated, removed in MobilityDB 1.5%'
    AND pg_get_function_identity_arguments(p.oid) ~ 'tnpoint'
  ORDER BY p.oid::regprocedure::text;
