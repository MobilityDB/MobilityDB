-------------------------------------------------------------------------------
-- Regression tests for the trgeometry temporal spatial-rel surface
-- (172_trgeo_tempspatialrels.in.sql).
--
-- Each function returns a tbool whose value at instant t is the static
-- spatial relation applied to the reference geometry placed at the pose the
-- temporal rigid geometry holds at t: cast the trgeometry to tgeometry and
-- delegate to the temporal spatial-rel kernel of tgeometry
-- (072_tgeo_tempspatialrels.in.sql). Each block checks that the direct
-- trgeometry overload agrees with the equivalent manual cast chain
-- (::tgeometry).
--
-- A temporal geometry keeps its value from one instant to the next, so the
-- cast states a trgeometry with step or discrete interpolation and raises an
-- error for one with linear interpolation, which moves and turns between its
-- instants. The relationships read that motion itself.
--
-------------------------------------------------------------------------------

SELECT tgeometry(trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]');
SELECT tIntersects(trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(5 0)');
SELECT tContains(geometry 'Polygon((-5 -5,15 -5,15 5,-5 5,-5 -5))', trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]');
SELECT asText(tgeometry(trgeometry 'Interp=Step;Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]'));

-- Test for NULL inputs since the functions are not STRICT
SELECT tContains(NULL::geometry, trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01');
SELECT tContains(geometry 'Polygon((-1 -1,-1 5,10 5,10 -1,-1 -1))', NULL::trgeometry);

-------------------------------------------------------------------------------
-- tContains, tCovers, tDisjoint, tIntersects, tTouches, tDwithin
-------------------------------------------------------------------------------

WITH t AS (
  SELECT trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-03]' AS seq1,
         trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(2 0),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-03]' AS seq2,
         geometry 'Polygon((-1 -1,-1 5,10 5,10 -1,-1 -1))' AS big_region,
         geometry 'Point(50 50)' AS far_point
)
SELECT
  asText(tContains(big_region, seq1)) = asText(tContains(big_region, seq1::tgeometry)) AS tc_geo_rg,
  asText(tContains(seq1, big_region)) = asText(tContains(seq1::tgeometry, big_region)) AS tc_rg_geo,
  asText(tContains(seq1, seq2)) = asText(tContains(seq1::tgeometry, seq2::tgeometry)) AS tc_rg_rg,
  asText(tCovers(big_region, seq1)) = asText(tCovers(big_region, seq1::tgeometry)) AS tcv_geo_rg,
  asText(tCovers(seq1, big_region)) = asText(tCovers(seq1::tgeometry, big_region)) AS tcv_rg_geo,
  asText(tCovers(seq1, seq2)) = asText(tCovers(seq1::tgeometry, seq2::tgeometry)) AS tcv_rg_rg,
  asText(tDisjoint(far_point, seq1)) = asText(tDisjoint(far_point, seq1::tgeometry)) AS tdj_geo_rg,
  asText(tDisjoint(seq1, far_point)) = asText(tDisjoint(seq1::tgeometry, far_point)) AS tdj_rg_geo,
  asText(tDisjoint(seq1, seq2)) = asText(tDisjoint(seq1::tgeometry, seq2::tgeometry)) AS tdj_rg_rg,
  asText(tIntersects(big_region, seq1)) = asText(tIntersects(big_region, seq1::tgeometry)) AS ti_geo_rg,
  asText(tIntersects(seq1, big_region)) = asText(tIntersects(seq1::tgeometry, big_region)) AS ti_rg_geo,
  asText(tIntersects(seq1, seq2)) = asText(tIntersects(seq1::tgeometry, seq2::tgeometry)) AS ti_rg_rg,
  asText(tTouches(big_region, seq1)) = asText(tTouches(big_region, seq1::tgeometry)) AS ttc_geo_rg,
  asText(tTouches(seq1, big_region)) = asText(tTouches(seq1::tgeometry, big_region)) AS ttc_rg_geo,
  asText(tTouches(seq1, seq2)) = asText(tTouches(seq1::tgeometry, seq2::tgeometry)) AS ttc_rg_rg,
  asText(tDwithin(big_region, seq1, 1.0)) = asText(tDwithin(big_region, seq1::tgeometry, 1.0)) AS tdw_geo_rg,
  asText(tDwithin(seq1, big_region, 1.0)) = asText(tDwithin(seq1::tgeometry, big_region, 1.0)) AS tdw_rg_geo,
  asText(tDwithin(seq1, seq2, 1.0)) = asText(tDwithin(seq1::tgeometry, seq2::tgeometry, 1.0)) AS tdw_rg_rg
FROM t;

-------------------------------------------------------------------------------
-- Direct values
-------------------------------------------------------------------------------

SELECT tContains(geometry 'Polygon((-1 -1,-1 5,10 5,10 -1,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-03]');
SELECT tCovers(geometry 'Polygon((-1 -1,-1 5,10 5,10 -1,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-03]');
SELECT tDisjoint(geometry 'Point(50 50)',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-03]');
SELECT tIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-03]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(2 0),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-03]');
SELECT tDwithin(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-03]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(2 0),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-03]', 1.0);

-------------------------------------------------------------------------------

-- A body in linear motion: the times at which it passes over a polygon, to the microsecond
SELECT tIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
SELECT tIntersects(geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT tIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 5,6 5,6 6,5 6,5 5))');
SELECT tIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(10 0),0)@2001-01-01,Pose(Point(0 0),0)@2001-01-02]');
SELECT tDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
SELECT tDisjoint(geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT tDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 5,6 5,6 6,5 6,5 5))');
SELECT tDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(10 0),0)@2001-01-01,Pose(Point(0 0),0)@2001-01-02]');
-- The answer is that of tDwithin at the distance 0
SELECT tIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))') = tDwithin(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))', 0.0);
-- A point that a body slides along until its vertex passes
SELECT tIntersects(trgeometry 'Polygon((-4 -4,4 -4,-2 2,-4 -4));[Pose(Point(-1 2),0)@2001-01-01,Pose(Point(2 -1),0)@2001-01-02,Pose(Point(8 -7),0)@2001-01-03]', geometry 'Point(1.5 -0.5)');
SELECT round(tDistance(trgeometry 'Polygon((-4 -4,4 -4,-2 2,-4 -4));[Pose(Point(-1 2),0)@2001-01-01,Pose(Point(2 -1),0)@2001-01-02,Pose(Point(8 -7),0)@2001-01-03]', geometry 'Point(1.5 -0.5)'), 6);
-- A distance that is an extremum of the walk keeps its value, the contact being elsewhere
SELECT tDwithin(trgeometry 'Polygon((-3 0,3 -4,-3 3,-3 0));[Pose(Point(0 -3),0)@2001-01-01,Pose(Point(4 1),0)@2001-01-02,Pose(Point(0 1),0)@2001-01-03]', geometry 'Point(0 0)', 0.0);
-- With step interpolation a body holds each pose
SELECT tIntersects(trgeometry 'Interp=Step;Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
SELECT tIntersects(trgeometry 'Interp=Step;Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))') = tIntersects(trgeometry 'Interp=Step;Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]'::tgeometry, geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
-- A body in three dimensions bounded by a polyhedral surface
SELECT tIntersects(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(5 0.1 0.1)');
SELECT tIntersects(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(5 0.1 5)');
SELECT tDisjoint(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(5 0.1 0.1)');
SELECT tIntersects(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(0.1 0.1 0.1)');
SELECT tDisjoint(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(0.1 0.1 0.1)');
SELECT tIntersects(trgeometry 'SRID=5676;PolyhedralSurface(((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1)),((2 0 1,4 0 1,4 2 1,2 2 1,2 0 1)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(0 0 0),1,0,0,0)@2001-01-02]', geometry 'SRID=5676;Point(3 1 1)');
SELECT tDisjoint(trgeometry 'SRID=5676;PolyhedralSurface(((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1)),((2 0 1,4 0 1,4 2 1,2 2 1,2 0 1)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(0 0 0),1,0,0,0)@2001-01-02]', geometry 'SRID=5676;Point(3 1 5)');
SELECT tIntersects(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(0.2 0.2 0)');
-- A body in two dimensions reads a geometry in three dimensions in two
SELECT tIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(5 1 7)');
SELECT tDisjoint(geometry 'Point(5 1 7)', trgeometry 'Interp=Step;Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT tDwithin(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(5 3 7)', 1.5);
-- Two bodies in linear motion that start to overlap between two instants: a
-- car of scene-0757 of nuScenes v1.0-mini and the footprint of the vehicle
-- recording it, both projected to the ground. eIntersects is true where
-- tIntersects is ever true, and aDisjoint false, from the contact on.
SELECT eIntersects(trgeometry 'Polygon((-2.35 -0.9,-2.35 0.9,2.35 0.9,2.35 -0.9,-2.35 -0.9));[Pose(Point(309.202946 668.650686),2.67835)@2018-08-30 12:25:17.149304-07, Pose(Point(309.173975 668.66787),2.678817)@2018-08-30 12:25:17.649169-07, Pose(Point(309.184429 668.663831),2.678596)@2018-08-30 12:25:18.149616-07, Pose(Point(309.185792 668.664064),2.678427)@2018-08-30 12:25:18.64948-07]', trgeometry 'Polygon((-2.3975 -1.045,-2.3975 1.045,2.3975 1.045,2.3975 -1.045,-2.3975 -1.045));[Pose(Point(314.395 666.879),2.704325)@2018-08-30 12:25:17.149304-07, Pose(Point(314.093 667.066),2.687517)@2018-08-30 12:25:17.649169-07, Pose(Point(313.791 667.253),2.670689)@2018-08-30 12:25:18.149616-07, Pose(Point(313.787 667.253),2.678445)@2018-08-30 12:25:18.64948-07]');
SELECT aDisjoint(trgeometry 'Polygon((-2.35 -0.9,-2.35 0.9,2.35 0.9,2.35 -0.9,-2.35 -0.9));[Pose(Point(309.202946 668.650686),2.67835)@2018-08-30 12:25:17.149304-07, Pose(Point(309.173975 668.66787),2.678817)@2018-08-30 12:25:17.649169-07, Pose(Point(309.184429 668.663831),2.678596)@2018-08-30 12:25:18.149616-07, Pose(Point(309.185792 668.664064),2.678427)@2018-08-30 12:25:18.64948-07]', trgeometry 'Polygon((-2.3975 -1.045,-2.3975 1.045,2.3975 1.045,2.3975 -1.045,-2.3975 -1.045));[Pose(Point(314.395 666.879),2.704325)@2018-08-30 12:25:17.149304-07, Pose(Point(314.093 667.066),2.687517)@2018-08-30 12:25:17.649169-07, Pose(Point(313.791 667.253),2.670689)@2018-08-30 12:25:18.149616-07, Pose(Point(313.787 667.253),2.678445)@2018-08-30 12:25:18.64948-07]');
SELECT tIntersects(trgeometry 'Polygon((-2.35 -0.9,-2.35 0.9,2.35 0.9,2.35 -0.9,-2.35 -0.9));[Pose(Point(309.202946 668.650686),2.67835)@2018-08-30 12:25:17.149304-07, Pose(Point(309.173975 668.66787),2.678817)@2018-08-30 12:25:17.649169-07, Pose(Point(309.184429 668.663831),2.678596)@2018-08-30 12:25:18.149616-07, Pose(Point(309.185792 668.664064),2.678427)@2018-08-30 12:25:18.64948-07]', trgeometry 'Polygon((-2.3975 -1.045,-2.3975 1.045,2.3975 1.045,2.3975 -1.045,-2.3975 -1.045));[Pose(Point(314.395 666.879),2.704325)@2018-08-30 12:25:17.149304-07, Pose(Point(314.093 667.066),2.687517)@2018-08-30 12:25:17.649169-07, Pose(Point(313.791 667.253),2.670689)@2018-08-30 12:25:18.149616-07, Pose(Point(313.787 667.253),2.678445)@2018-08-30 12:25:18.64948-07]');
-- A closed polyhedral surface bounds a solid: a point inside the body meets it
SELECT tDisjoint(geometry 'Point(0.1 0.1 0.1)', trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01');
-- A body that is not convex: inside the L, and in the plane of its base outside the L
SELECT tIntersects(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 3 0,1 3 0,1 1 0,4 1 0,4 0 0,0 0 0)),((0 0 2,4 0 2,4 1 2,1 1 2,1 3 2,0 3 2,0 0 2)),((0 0 0,4 0 0,4 0 2,0 0 2,0 0 0)),((4 0 0,4 1 0,4 1 2,4 0 2,4 0 0)),((4 1 0,1 1 0,1 1 2,4 1 2,4 1 0)),((1 1 0,1 3 0,1 3 2,1 1 2,1 1 0)),((1 3 0,0 3 0,0 3 2,1 3 2,1 3 0)),((0 3 0,0 0 0,0 0 2,0 3 2,0 3 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(0 0 0),0,0,0,1)@2001-01-02]', geometry 'Point(3 0.5 1)');
SELECT tIntersects(trgeometry 'PolyhedralSurface Z(((0 0 0,0 3 0,1 3 0,1 1 0,4 1 0,4 0 0,0 0 0)),((0 0 2,4 0 2,4 1 2,1 1 2,1 3 2,0 3 2,0 0 2)),((0 0 0,4 0 0,4 0 2,0 0 2,0 0 0)),((4 0 0,4 1 0,4 1 2,4 0 2,4 0 0)),((4 1 0,1 1 0,1 1 2,4 1 2,4 1 0)),((1 1 0,1 3 0,1 3 2,1 1 2,1 1 0)),((1 3 0,0 3 0,0 3 2,1 3 2,1 3 0)),((0 3 0,0 0 0,0 0 2,0 3 2,0 3 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(2 2 1)');
-- A point below the body on the line of one of its edges
SELECT tIntersects(trgeometry 'PolyhedralSurface Z(((0 0 0,0 3 0,2 3 0,2 0 0,0 0 0)),((0 0 1,2 0 1,2 3 1,0 3 1,0 0 1)),((0 0 0,2 0 0,2 0 1,0 0 1,0 0 0)),((0 3 0,0 3 1,2 3 1,2 3 0,0 3 0)),((0 0 0,0 0 1,0 3 1,0 3 0,0 0 0)),((2 0 0,2 3 0,2 3 1,2 0 1,2 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(0 0 -2)');
-- The solid is kept through the text and the binary of the value
SELECT tIntersects(trgeometry(asText(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01')), geometry 'Point(0.1 0.1 0.1)');
SELECT tIntersects(trgeometryFromBinary(asBinary(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01')), geometry 'Point(0.1 0.1 0.1)');
-- The holes of the faces bound the solid as their outer rings do: in the wall of a box with a tunnel, in the tunnel
SELECT tIntersects(trgeometry 'PolyhedralSurface Z(((0 0 0,0 9 0,9 9 0,9 0 0,0 0 0),(6 3 0,6 6 0,3 6 0,3 3 0,6 3 0)),((9 0 9,9 9 9,0 9 9,0 0 9,9 0 9),(3 3 9,3 6 9,6 6 9,6 3 9,3 3 9)),((0 0 0,9 0 0,9 0 9,0 0 9,0 0 0)),((9 0 0,9 9 0,9 9 9,9 0 9,9 0 0)),((9 9 0,0 9 0,0 9 9,9 9 9,9 9 0)),((0 9 0,0 0 0,0 0 9,0 9 9,0 9 0)),((3 3 9,6 3 9,6 3 0,3 3 0,3 3 9)),((6 3 9,6 6 9,6 6 0,6 3 0,6 3 9)),((6 6 9,3 6 9,3 6 0,6 6 0,6 6 9)),((3 6 9,3 3 9,3 3 0,3 6 0,3 6 9)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(1.5 1.5 4.5)');
SELECT tIntersects(trgeometry 'PolyhedralSurface Z(((0 0 0,0 9 0,9 9 0,9 0 0,0 0 0),(6 3 0,6 6 0,3 6 0,3 3 0,6 3 0)),((9 0 9,9 9 9,0 9 9,0 0 9,9 0 9),(3 3 9,3 6 9,6 6 9,6 3 9,3 3 9)),((0 0 0,9 0 0,9 0 9,0 0 9,0 0 0)),((9 0 0,9 9 0,9 9 9,9 0 9,9 0 0)),((9 9 0,0 9 0,0 9 9,9 9 9,9 9 0)),((0 9 0,0 0 0,0 0 9,0 9 9,0 9 0)),((3 3 9,6 3 9,6 3 0,3 3 0,3 3 9)),((6 3 9,6 6 9,6 6 0,6 3 0,6 3 9)),((6 6 9,3 6 9,3 6 0,6 6 0,6 6 9)),((3 6 9,3 3 9,3 3 0,3 6 0,3 6 9)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(4.5 4.5 4.5)');
-- A face with no ring, which the binary can state, bounds nothing: on a face of the tetrahedron, inside it
SELECT tIntersects(trgeometry '010F00008005000000010300008001000000040000000000000000000000000000000000000000000000000000000000000000000000000000000000F03F0000000000000000000000000000F03F000000000000000000000000000000000000000000000000000000000000000000000000000000000103000080010000000400000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000F03F0000000000000000000000000000F03F000000000000000000000000000000000000000000000000000000000000000001030000800100000004000000000000000000000000000000000000000000000000000000000000000000F03F0000000000000000000000000000000000000000000000000000000000000000000000000000F03F00000000000000000000000000000000000000000000000001030000800100000004000000000000000000F03F000000000000000000000000000000000000000000000000000000000000F03F000000000000000000000000000000000000000000000000000000000000F03F000000000000F03F00000000000000000000000000000000010300008000000000;Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(0.25 0.25 0)');
SELECT tIntersects(trgeometry '010F00008005000000010300008001000000040000000000000000000000000000000000000000000000000000000000000000000000000000000000F03F0000000000000000000000000000F03F000000000000000000000000000000000000000000000000000000000000000000000000000000000103000080010000000400000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000F03F0000000000000000000000000000F03F000000000000000000000000000000000000000000000000000000000000000001030000800100000004000000000000000000000000000000000000000000000000000000000000000000F03F0000000000000000000000000000000000000000000000000000000000000000000000000000F03F00000000000000000000000000000000000000000000000001030000800100000004000000000000000000F03F000000000000000000000000000000000000000000000000000000000000F03F000000000000000000000000000000000000000000000000000000000000F03F000000000000F03F00000000000000000000000000000000010300008000000000;Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(0.1 0.1 0.1)');
-- An open polyhedral surface is its faces
SELECT tIntersects(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01', geometry 'Point(0.1 0.1 0.1)');
-- The reference geometry a value returns is the one it was given
SELECT referenceGeometry(trgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01') = geometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)))';

-------------------------------------------------------------------------------
-- A body known at two instants alone has an answer at these instants alone
-------------------------------------------------------------------------------

WITH v(t) AS (SELECT
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0)@2001-01-01, Pose(Point(10 0), 0)@2001-01-02}')
SELECT interp(tgeometry(t)), duration(tgeometry(t)), asText(tgeometry(t)),
  tIntersects(t, geometry 'Point(0.5 0.5)'), tIntersects(geometry 'Point(0.5 0.5)', t),
  tDisjoint(t, geometry 'Point(0.5 0.5)'), tContains(geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))', t),
  tCovers(geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))', t), tTouches(t, geometry 'Point(0 0)'),
  tIntersects(t, t)
FROM v;
SELECT interp(tgeography(trgeometry 'SRID=4326;Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0)@2001-01-01, Pose(Point(10 0), 0)@2001-01-02}'));

-------------------------------------------------------------------------------
-- tContains, tCovers, tTouches of a body in linear motion
-------------------------------------------------------------------------------

-- A U-shaped body moves over a point, which is inside it at the two instants
-- and between its arms from 03:00 to 21:00
SELECT tCovers(trgeometry 'Polygon((0 0,5 0,5 3,4 3,4 1,1 1,1 3,0 3,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(-4 0),0)@2001-01-02]', geometry 'Point(0.5 2)');
SELECT tContains(trgeometry 'Polygon((0 0,5 0,5 3,4 3,4 1,1 1,1 3,0 3,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(-4 0),0)@2001-01-02]', geometry 'Point(0.5 2)');
SELECT tTouches(trgeometry 'Polygon((0 0,5 0,5 3,4 3,4 1,1 1,1 3,0 3,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(-4 0),0)@2001-01-02]', geometry 'Point(0.5 2)');
SELECT tTouches(geometry 'Point(0.5 2)', trgeometry 'Polygon((0 0,5 0,5 3,4 3,4 1,1 1,1 3,0 3,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(-4 0),0)@2001-01-02]');
SELECT tCovers(geometry 'Point(0.5 2)', trgeometry 'Polygon((0 0,5 0,5 3,4 3,4 1,1 1,1 3,0 3,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(-4 0),0)@2001-01-02]');
-- A square reaches a region at 03:00, is inside it from 06:00 to 15:00 and
-- leaves it at 18:00
SELECT tContains(geometry 'Polygon((0 -1,4 -1,4 2,0 2,0 -1))', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]');
SELECT tCovers(geometry 'Polygon((0 -1,4 -1,4 2,0 2,0 -1))', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]');
SELECT tTouches(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Polygon((0 -1,4 -1,4 2,0 2,0 -1))');
SELECT tContains(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Polygon((0 -1,4 -1,4 2,0 2,0 -1))');
-- A line on the side of the square is covered and not contained
SELECT tCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Linestring(1 0,1.5 0)');
SELECT tContains(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Linestring(1 0,1.5 0)');
SELECT tTouches(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Linestring(1 0,1.5 0)');
-- Several points, lines and polygons
SELECT tCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Multipoint(1 0.5,1.5 0.5)');
SELECT tTouches(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Multilinestring((3 1,4 2),(3 0,4 -2))');
SELECT tCovers(geometry 'Multipolygon(((0 -1,2 -1,2 2,0 2,0 -1)),((3 -1,5 -1,5 2,3 2,3 -1)))', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]');
-- A square crosses a region with a hole of its size, which it touches there
SELECT tTouches(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Polygon((-1 -2,5 -2,5 3,-1 3,-1 -2),(1 0,2 0,2 1,1 1,1 0))');
-- Two bodies in motion, one of which overtakes the other
SELECT tCovers(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-4 1),0)@2001-01-01, Pose(Point(12 1),0)@2001-01-02]');
SELECT tTouches(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-4 1),0)@2001-01-01, Pose(Point(12 1),0)@2001-01-02]');
-- A square turns in a box that its corners cross, and one it stays inside
SELECT tCovers(geometry 'Polygon((-1.2 -1.2,1.2 -1.2,1.2 1.2,-1.2 1.2,-1.2 -1.2))', trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),1.5707963267948966)@2001-01-02]');
SELECT tContains(geometry 'Polygon((-1.5 -1.5,1.5 -1.5,1.5 1.5,-1.5 1.5,-1.5 -1.5))', trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),1.5707963267948966)@2001-01-02]');
-- A corner at the distance 5 of the centre grazes a wall at that distance
SELECT tTouches(trgeometry 'Polygon((-3 -4,3 -4,3 4,-3 4,-3 -4));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),-2)@2001-01-02]', geometry 'Linestring(5 -9,5 9)');
-- Two corners graze the side of a region, one in each half of the turn
SELECT tTouches(trgeometry 'Polygon((-3 -4,3 -4,3 4,-3 4,-3 -4));[Pose(Point(0 0),-0.487194)@2001-01-01 00:00:00, Pose(Point(0 0),-3.118048)@2001-01-01 00:00:01]', geometry 'Polygon((5 -9,7 -9,7 9,5 9,5 -9))');
-- It is on a point at that distance at the same instants
SELECT tCovers(trgeometry 'Polygon((-3 -4,3 -4,3 4,-3 4,-3 -4));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),-2)@2001-01-02]', geometry 'Point(5 0)') = tTouches(trgeometry 'Polygon((-3 -4,3 -4,3 4,-3 4,-3 -4));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),-2)@2001-01-02]', geometry 'Point(5 0)');
-- A turn of more than a half turn goes the shorter way, through a half turn
SELECT tCovers(trgeometry 'Polygon((0 0,4 -1,4 1,0 0));[Pose(Point(0 0),-2)@2001-01-01, Pose(Point(0 0),2)@2001-01-02]', geometry 'Point(-2 0)');
-- A side a rounding away from the vertical meets a line at five sixths of the hour
SELECT tTouches(trgeometry 'Polygon((0 -6,3 -6,3 0,0 0,0 -6));[Pose(Point(2 3),1.5707963267948966)@2001-01-01 00:00:00, Pose(Point(2 -3),1.5707963267948966)@2001-01-01 01:00:00]', geometry 'Linestring(2 -2,1 -1,1 -2,-1 0)');
-- A contact halfway between two microseconds is at the even one
SELECT tTouches(trgeometry 'Polygon((-1 0,0 0,0 1,-1 1,-1 0));[Pose(Point(0 0),0)@2001-01-01 00:00:00.000001, Pose(Point(5 0),0)@2001-01-01 00:00:00.000006]', geometry 'Point(1.5 0.5)');
-- The bounds of the value, several sequences, and instants
SELECT tTouches(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));(Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02)', geometry 'Point(0 0.5)');
SELECT tCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02],[Pose(Point(4 0),0)@2001-01-03, Pose(Point(0 0),0)@2001-01-04]}', geometry 'Point(1 0.5)');
SELECT tCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02}', geometry 'Point(1 0.5)');
SELECT tCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01', geometry 'Point(1 0.5)');
-- A body in step interpolation against one in linear interpolation
SELECT tCovers(trgeometry 'Interp=Step;Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-4 1),0)@2001-01-01, Pose(Point(12 1),0)@2001-01-02]');
-- An empty geometry
SELECT tCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Point empty');
-- The speed of the centre is that of the corner about it, so that the corner
-- stays on the edge to the third order
SELECT tCovers(trgeometry 'Polygon((0 0,1 -1,2 0,0 0));[Pose(Point(1 2),-1)@2001-01-01, Pose(Point(1 -2),1)@2001-01-02]', geometry 'Polygon((-2 0,4 0,4 2,-2 2,-2 0))');

/* Errors */
SELECT tCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Circularstring(0 0,1 1,2 0)');
SELECT tCovers(trgeometry 'Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(5 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1 1)');
-- Three contacts at one time while the body moves and turns
SELECT tTouches(trgeometry 'Polygon((-6 -6,3 -6,6 -6,6 -3,3 -3,3 0,0 0,-6 -6));[Pose(Point(0 1),0)@2001-01-01, Pose(Point(0 -3),3.141592653589793)@2001-01-02]', geometry 'Multilinestring((0 -2,-1 2,2 -1),(-2 -2,1 0,0 1))');

-------------------------------------------------------------------------------
