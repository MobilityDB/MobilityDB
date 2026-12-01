

-- The names of MobilityDB 1.3 kept during 1.4 answer as their replacements


SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom_point t2
  WHERE atValues(t1.temp, t2.g) IS DISTINCT FROM atValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeogpoint t1, tbl_geog_point t2
  WHERE atValues(t1.temp, t2.g) IS DISTINCT FROM atValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE atValues(t1.temp, t2.g) IS DISTINCT FROM atValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeography t1, tbl_geography t2
  WHERE atValues(t1.temp, t2.g) IS DISTINCT FROM atValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom_point t2
  WHERE minusValues(t1.temp, t2.g) IS DISTINCT FROM minusValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeogpoint t1, tbl_geog_point t2
  WHERE minusValues(t1.temp, t2.g) IS DISTINCT FROM minusValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE minusValues(t1.temp, t2.g) IS DISTINCT FROM minusValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeography t1, tbl_geography t2
  WHERE minusValues(t1.temp, t2.g) IS DISTINCT FROM minusValue(t1.temp, t2.g);

SELECT COUNT(*) FROM tbl_tgeompoint
  WHERE valueSet(temp) IS DISTINCT FROM getValues(temp);

SELECT COUNT(*) FROM tbl_tgeogpoint
  WHERE valueSet(temp) IS DISTINCT FROM getValues(temp);

SELECT COUNT(*) FROM tbl_tgeometry
  WHERE valueSet(temp) IS DISTINCT FROM getValues(temp);

SELECT COUNT(*) FROM tbl_tgeography
  WHERE valueSet(temp) IS DISTINCT FROM getValues(temp);

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tContains(t2.g, t1.temp, NULL) IS DISTINCT FROM tContains(t2.g, t1.temp) OR
    tContains(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tContains(t2.g, t1.temp), true) OR
    tContains(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tContains(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tContains(t2.g, t1.temp, NULL) IS DISTINCT FROM tContains(t2.g, t1.temp) OR
    tContains(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tContains(t2.g, t1.temp), true) OR
    tContains(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tContains(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tContains(t1.temp, t2.g, NULL) IS DISTINCT FROM tContains(t1.temp, t2.g) OR
    tContains(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tContains(t1.temp, t2.g), true) OR
    tContains(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tContains(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_tgeometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tContains(t1.temp, t2.temp, NULL) IS DISTINCT FROM tContains(t1.temp, t2.temp) OR
    tContains(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tContains(t1.temp, t2.temp), true) OR
    tContains(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tContains(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tCovers(t2.g, t1.temp, NULL) IS DISTINCT FROM tCovers(t2.g, t1.temp) OR
    tCovers(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tCovers(t2.g, t1.temp), true) OR
    tCovers(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tCovers(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tCovers(t1.temp, t2.g, NULL) IS DISTINCT FROM tCovers(t1.temp, t2.g) OR
    tCovers(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tCovers(t1.temp, t2.g), true) OR
    tCovers(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tCovers(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_tgeometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tCovers(t1.temp, t2.temp, NULL) IS DISTINCT FROM tCovers(t1.temp, t2.temp) OR
    tCovers(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tCovers(t1.temp, t2.temp), true) OR
    tCovers(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tCovers(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t2.g, t1.temp, NULL) IS DISTINCT FROM tDisjoint(t2.g, t1.temp) OR
    tDisjoint(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tDisjoint(t2.g, t1.temp), true) OR
    tDisjoint(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tDisjoint(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t2.g, t1.temp, NULL) IS DISTINCT FROM tDisjoint(t2.g, t1.temp) OR
    tDisjoint(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tDisjoint(t2.g, t1.temp), true) OR
    tDisjoint(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tDisjoint(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeogpoint t1, tbl_tgeogpoint t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t1.temp, t2.temp, NULL) IS DISTINCT FROM tDisjoint(t1.temp, t2.temp) OR
    tDisjoint(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), true) OR
    tDisjoint(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeography t1, tbl_tgeography t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t1.temp, t2.temp, NULL) IS DISTINCT FROM tDisjoint(t1.temp, t2.temp) OR
    tDisjoint(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), true) OR
    tDisjoint(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t1.temp, t2.g, NULL) IS DISTINCT FROM tDisjoint(t1.temp, t2.g) OR
    tDisjoint(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.g), true) OR
    tDisjoint(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_tgeometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t1.temp, t2.temp, NULL) IS DISTINCT FROM tDisjoint(t1.temp, t2.temp) OR
    tDisjoint(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), true) OR
    tDisjoint(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t1.temp, t2.g, NULL) IS DISTINCT FROM tDisjoint(t1.temp, t2.g) OR
    tDisjoint(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.g), true) OR
    tDisjoint(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_tgeompoint t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDisjoint(t1.temp, t2.temp, NULL) IS DISTINCT FROM tDisjoint(t1.temp, t2.temp) OR
    tDisjoint(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), true) OR
    tDisjoint(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tDisjoint(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDwithin(t2.g, t1.temp, 1.0, NULL) IS DISTINCT FROM tDwithin(t2.g, t1.temp, 1.0) OR
    tDwithin(t2.g, t1.temp, 1.0, true) IS DISTINCT FROM atValue(tDwithin(t2.g, t1.temp, 1.0), true) OR
    tDwithin(t2.g, t1.temp, 1.0, false) IS DISTINCT FROM atValue(tDwithin(t2.g, t1.temp, 1.0), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDwithin(t2.g, t1.temp, 1.0, NULL) IS DISTINCT FROM tDwithin(t2.g, t1.temp, 1.0) OR
    tDwithin(t2.g, t1.temp, 1.0, true) IS DISTINCT FROM atValue(tDwithin(t2.g, t1.temp, 1.0), true) OR
    tDwithin(t2.g, t1.temp, 1.0, false) IS DISTINCT FROM atValue(tDwithin(t2.g, t1.temp, 1.0), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDwithin(t1.temp, t2.g, 1.0, NULL) IS DISTINCT FROM tDwithin(t1.temp, t2.g, 1.0) OR
    tDwithin(t1.temp, t2.g, 1.0, true) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.g, 1.0), true) OR
    tDwithin(t1.temp, t2.g, 1.0, false) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.g, 1.0), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_tgeometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDwithin(t1.temp, t2.temp, 1.0, NULL) IS DISTINCT FROM tDwithin(t1.temp, t2.temp, 1.0) OR
    tDwithin(t1.temp, t2.temp, 1.0, true) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.temp, 1.0), true) OR
    tDwithin(t1.temp, t2.temp, 1.0, false) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.temp, 1.0), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDwithin(t1.temp, t2.g, 1.0, NULL) IS DISTINCT FROM tDwithin(t1.temp, t2.g, 1.0) OR
    tDwithin(t1.temp, t2.g, 1.0, true) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.g, 1.0), true) OR
    tDwithin(t1.temp, t2.g, 1.0, false) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.g, 1.0), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_tgeompoint t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tDwithin(t1.temp, t2.temp, 1.0, NULL) IS DISTINCT FROM tDwithin(t1.temp, t2.temp, 1.0) OR
    tDwithin(t1.temp, t2.temp, 1.0, true) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.temp, 1.0), true) OR
    tDwithin(t1.temp, t2.temp, 1.0, false) IS DISTINCT FROM atValue(tDwithin(t1.temp, t2.temp, 1.0), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t2.g, t1.temp, NULL) IS DISTINCT FROM tIntersects(t2.g, t1.temp) OR
    tIntersects(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tIntersects(t2.g, t1.temp), true) OR
    tIntersects(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tIntersects(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t2.g, t1.temp, NULL) IS DISTINCT FROM tIntersects(t2.g, t1.temp) OR
    tIntersects(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tIntersects(t2.g, t1.temp), true) OR
    tIntersects(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tIntersects(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeogpoint t1, tbl_tgeogpoint t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t1.temp, t2.temp, NULL) IS DISTINCT FROM tIntersects(t1.temp, t2.temp) OR
    tIntersects(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), true) OR
    tIntersects(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeography t1, tbl_tgeography t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t1.temp, t2.temp, NULL) IS DISTINCT FROM tIntersects(t1.temp, t2.temp) OR
    tIntersects(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), true) OR
    tIntersects(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t1.temp, t2.g, NULL) IS DISTINCT FROM tIntersects(t1.temp, t2.g) OR
    tIntersects(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.g), true) OR
    tIntersects(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_tgeometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t1.temp, t2.temp, NULL) IS DISTINCT FROM tIntersects(t1.temp, t2.temp) OR
    tIntersects(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), true) OR
    tIntersects(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t1.temp, t2.g, NULL) IS DISTINCT FROM tIntersects(t1.temp, t2.g) OR
    tIntersects(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.g), true) OR
    tIntersects(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_tgeompoint t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tIntersects(t1.temp, t2.temp, NULL) IS DISTINCT FROM tIntersects(t1.temp, t2.temp) OR
    tIntersects(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), true) OR
    tIntersects(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tIntersects(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tTouches(t2.g, t1.temp, NULL) IS DISTINCT FROM tTouches(t2.g, t1.temp) OR
    tTouches(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tTouches(t2.g, t1.temp), true) OR
    tTouches(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tTouches(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tTouches(t2.g, t1.temp, NULL) IS DISTINCT FROM tTouches(t2.g, t1.temp) OR
    tTouches(t2.g, t1.temp, true) IS DISTINCT FROM atValue(tTouches(t2.g, t1.temp), true) OR
    tTouches(t2.g, t1.temp, false) IS DISTINCT FROM atValue(tTouches(t2.g, t1.temp), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_geometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tTouches(t1.temp, t2.g, NULL) IS DISTINCT FROM tTouches(t1.temp, t2.g) OR
    tTouches(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tTouches(t1.temp, t2.g), true) OR
    tTouches(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tTouches(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeometry t1, tbl_tgeometry t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tTouches(t1.temp, t2.temp, NULL) IS DISTINCT FROM tTouches(t1.temp, t2.temp) OR
    tTouches(t1.temp, t2.temp, true) IS DISTINCT FROM atValue(tTouches(t1.temp, t2.temp), true) OR
    tTouches(t1.temp, t2.temp, false) IS DISTINCT FROM atValue(tTouches(t1.temp, t2.temp), false));

SELECT COUNT(*) FROM tbl_tgeompoint t1, tbl_geom t2
  WHERE t1.k % 4 = 0 AND t2.k % 4 = 0 AND (
    tTouches(t1.temp, t2.g, NULL) IS DISTINCT FROM tTouches(t1.temp, t2.g) OR
    tTouches(t1.temp, t2.g, true) IS DISTINCT FROM atValue(tTouches(t1.temp, t2.g), true) OR
    tTouches(t1.temp, t2.g, false) IS DISTINCT FROM atValue(tTouches(t1.temp, t2.g), false));

SELECT COUNT(*) FROM tbl_tgeompoint3d t1, tbl_geom t2, tbl_floatspan t3
  WHERE t1.k % 10 = 0 AND t2.k % 10 = 0 AND t3.k % 10 = 0 AND
    atGeometry(t1.temp, t2.g, t3.f) IS DISTINCT FROM
    atElevation(atGeometry(t1.temp, t2.g), t3.f);

SELECT COUNT(*) FROM tbl_tgeompoint3d t1, tbl_geom t2, tbl_floatspan t3
  WHERE t1.k % 10 = 0 AND t2.k % 10 = 0 AND t3.k % 10 = 0 AND
    minusGeometry(t1.temp, t2.g, t3.f) IS DISTINCT FROM
    merge(minusGeometry(t1.temp, t2.g), minusElevation(atGeometry(t1.temp, t2.g), t3.f));

-- The restriction and its complement partition the time of the value

SELECT COUNT(*) FROM tbl_tgeompoint3d t1, tbl_geom t2, tbl_floatspan t3
  WHERE t1.k % 10 = 0 AND t2.k % 10 = 0 AND t3.k % 10 = 0 AND (
    getTime(atGeometry(t1.temp, t2.g, t3.f)) &&
      getTime(minusGeometry(t1.temp, t2.g, t3.f)) OR
    COALESCE(getTime(atGeometry(t1.temp, t2.g, t3.f)) +
      getTime(minusGeometry(t1.temp, t2.g, t3.f)),
      getTime(atGeometry(t1.temp, t2.g, t3.f)),
      getTime(minusGeometry(t1.temp, t2.g, t3.f))) <> getTime(t1.temp));

SELECT COUNT(*) FROM tbl_tgeompoint
  WHERE k % 10 = 0 AND
    transform_gk(setSRID(temp, 4326)) IS DISTINCT FROM transformGK(setSRID(temp, 4326));

SELECT to_regprocedure('create_trip(record[], timestamptz, boolean, text)')::text;


-- The deprecated names of the spatiotemporal types and their comments


SELECT p.oid::regprocedure, obj_description(p.oid, 'pg_proc')
  FROM pg_proc p
  WHERE obj_description(p.oid, 'pg_proc') LIKE 'Deprecated, removed in MobilityDB 1.5%'
    AND pg_get_function_identity_arguments(p.oid) ~ '(tgeompoint|tgeogpoint|tgeometry|tgeography|geometry|record)'
  ORDER BY p.oid::regprocedure::text;
