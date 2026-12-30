<!--
  MobilityDB — Exactness: The geodetic boxes
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# The geodetic boxes

[Back to the index](00-INDEX.md)

A geodetic `stbox` states a minimum and a maximum longitude and latitude. The manual
(`doc/box_types.xml`) defines its spatial extent as the longitude/latitude rectangle that covers
the value: "The box of a geodetic temporal point holds the great circles it travels between its
positions". Several operations read the box as something else: a geography polygon whose edges
are great circles, or a planar box in which a distance in metres is added to degrees. This
document states the defects, measured on MobilityDB master `985fdb26b7` with the probe
`999_probe_earth.test.sql` (kept outside the tree), and the pull requests that correct them.

**The campaign is deferred** while the target is the Spark and Flink surfaces. The family 12 earth
model (decision 10 of the native geometry operations, `doc/contributing/portable_naming/12-NATIVE-GEOMETRY.md` of MobilityDB #2861) keeps the distance
operators over geography on the spheroid and does not wait on it; their index-ordered search does.

## What is measured

| Operation | Input | Answer | The rectangle's answer |
|---|---|---|---|
| `nearestApproachDistance(stbox, geography)` | `GEODSTBOX X((4,51),(6,52))`, `Point(5 50)` | 111713.5 m | at most 111238.7 m, the distance to `Point(5 51)`, a point of the box |
| `ORDER BY trip \|=\| geography 'Point(4.35 50.85)' LIMIT 20` over a GiST index on 2,000 `tgeogpoint` | | `ERROR: index returned tuples in wrong order` | the 20 nearest |
| `stbox(geography)` | `Linestring(0 50, 60 50)` | `GEODSTBOX X((0,50),(60,50))` | latitude up to 54.004979, the great circle's midpoint |
| `stbox(geography)` | `Linestring(170 0, -170 0)` | `GEODSTBOX X((-170,0),(170,0))` | the 20 degrees across the antimeridian |
| `tgeography && stbox` | the line above, `GEODSTBOX X((29,54),(31,55))` | 0 rows | 1 row: the line passes latitude 54.004979 at longitude 30 |
| `area(stbox, false)` | `GEODSTBOX X((0,0),(60,60))` | 37638683639267 m² | 36810833880023 m², R² Δλ (sin φ₂ − sin φ₁) |

The box distance converts the box to a geography polygon (`stbox_geo`): its south edge, a great
circle, rises north of the parallel the box states, so a point on that parallel lies outside the
polygon and nearer the query than the polygon is. The index distance (`Tspatial_gist_distance`,
the SP-GiST leaf sibling) calls the same box distance, which is then no lower bound of what the
operator computes. PostGIS keeps its geography `<->` on the sphere for this reason
(`geography_distance_knn`: "must use sphere, can't get index to harmonize with spheroid").

## What reads a geodetic box (read, not run)

| Function | Reading today | Rectangle |
|---|---|---|
| `stbox_geo`, `stbox_to_geo` | a polygon marked geodetic, great-circle edges | no |
| `stbox_area`, `stbox_perimeter` | `geog_area`, `geog_perimeter` of that polygon | no |
| `stbox_spatial_dist` (`stbox_nad`, `nad_stbox_stbox`), `nad_stbox_geo`, `nad_tgeo_stbox` | the geography distance to that polygon | no |
| `stbox_gist_distance`, the SP-GiST leaf distance | `nad_stbox_stbox` | no |
| `distance_stbox_nodebox` (SP-GiST inner nodes) | `hypot` of the degree gaps | not a bound in metres near the poles |
| `stbox_expand_space_set` (`expandSpace`), `makeExpandExpr` (the `eDwithin`/`aDwithin` index condition) | metres added to degrees | no |
| `geo_set_stbox` for a geography other than a point | `lwgeom_calculate_gbox_cartesian` | no: no great-circle bulge, no antimeridian |
| `tgeoinstarr_set_stbox`, `tgeoinstarr_extend_stbox_geodetic` (`tgeogpoint`) | the great-circle extreme of each segment, the full longitude range across the antimeridian | yes |
| `tpointseq_linear_at_stbox_geodetic` | the arcs entering and leaving the rectangle | yes |
| `tgeoinst_restrict_stbox_iter` (a `tgeography` instant) | `geom_intersection2d` with the polygon of `stbox_geo` | no |
| `inter_stbox_stbox`, the topological and position operators, `stbox_expand`, `stbox_quad_split`, the GiST penalty | the coordinates | yes |
| `stbox_expand`, `stbox_round_set`, `stbox_expand_space_set`, `nd_box_from_stbox` | read Z whenever the box is geodetic | the Z flag is the input's: a 2D geodetic box has none, so `expandSpace` refuses to shrink it |

The callers of `stbox_geo` in the network point, pose, rigid geometry and circular buffer families
(`tnpoint_distance.c`, `tpose_distance.c`, `pose.c`, `trgeo_distance.c`, `tcbuffer_distance.c`,
`cbuffer.c`) take the same polygon for a geodetic box. A geodetic box never has `xmin > xmax`:
`stbox_set` orders the bounds, and a value crossing the antimeridian takes the full longitude
range. The manual sentence "Geodetic boxes always have a Z dimension" (`doc/box_types.xml`)
states what the code does not.

## The plan

Each a pull request against master, with its regression tests and its manual entries in English
and Spanish:

| PR | Topic | What it changes |
|---|---|---|
| GB1 | The box of a geography covers it | `geo_set_stbox` extends the latitude over each great-circle edge and takes the shorter side across the antimeridian, through `dggs_lonlat_segment_extend_box`, as `tgeoinstarr_extend_stbox_geodetic` does for `tgeogpoint`; `&&` finds the line above |
| GB2 | The distance to a geodetic box is the distance to its rectangle | the nearest point of a rectangle lies on the query's meridian when the query's longitude is inside, else on the facing meridian edge at the foot of the perpendicular: on the sphere in closed form, on the spheroid by minimising the geodesic distance along that edge; the index distances take the closed-form lower bound on reduced latitudes scaled by (1 − f) a, which holds because the spheroid is that sphere shortened by (1 − f) along its axis; `distance_stbox_nodebox` in metres for a geodetic box; the index-ordered search answers the 20 nearest and agrees with the sequential scan |
| GB3 | The area and the perimeter of a geodetic box | the zone area of the rectangle, R² Δλ (sin φ₂ − sin φ₁) on the sphere and its authalic form on the spheroid; the perimeter two meridian arcs and two parallel arcs. `stbox_area` and `stbox_perimeter` read the polygon of the four corners (`stbox_geo`), whose parallels are great circles. Measured on master `39fb6d8ca8` on the sphere, by the ledger of GB5 (`~/cpwork/gb5/ledger.c`, 413 boxes of every width and latitude, against the zone area): the area of 358 boxes is off by more than 1e-6 of it, the worst by a factor of 4.04, a box spanning every longitude by all of it (the ring's two parallels run from −180 to 180, one point, so the polygon has no area), and the box `GEODSTBOX X((0,40),(90,50))` by 14.9 % The fix, branch `fix/geodetic-box-area`: `geodstbox_area` and `geodstbox_perimeter` measure the region in closed form, the authalic area in a form that does not cancel, the meridian arcs by `spheroid_distance`, the parallels `N cos φ Δλ`, a band of every longitude bounded by its two parallels; `geodetic_box_measure_test` passes its 24 checks against the closed forms at 50 digits (mpmath, `cpwork/gb3/gen_gb3.py`), where the polygon of the corners fails 18. MERGED as MobilityDB #4104 (`5883c5d66c`, head `3bbeae0f38`): a judge linking CGAL (`~/cpwork/gbmeasure/cgal_box_measure.cpp`, every value from its definition with Gmpfr at 128 bits, the meridian by Simpson's rule) agrees with all 3012 boxes of its corpus on the area and perimeter on the sphere and the spheroid and on the Earth-centred coordinates of a corner and back, and refuses each of the 3010 rows whose spheroid area is taken on the sphere of radius a; the distance cells of the speed probe at parity with GEOS called directly (`distance_geo` at kernel speed 6.94); its rewrite of `72d44dc739` in `stbox_perimeter` is recorded in #2861 |
| GB4 | Expanding a geodetic box by a distance | `expandSpace` in metres: the latitude by the distance over the smallest meridian radius, the longitude over the parallel nearest the pole, the full longitude range once the expansion reaches a pole, so the `eDwithin` index condition keeps every match; a 2D geodetic box has no Z in `stbox_expand`, `stbox_round_set`, `stbox_expand_space_set`, `nd_box_from_stbox`; the manual sentence on Z. OPEN: #4452, branch `fix/geodetic-expand-metres` at `03263ff730` (the owner 2026-12-29: "expandSpace as you recomend"). The bound is b^2 / a, the least radius of curvature, and no margin enters it (the owner, the same day: "the exact campaign remove any margins"): the bounds are rounded outward. Measured before it, over a GiST index on `tgeogpoint` against a scan: 0 rows for 1 about `Point(-179.9999 0)` and about `Point(180 89.9999)` at 100 metres, 1 for 2 about `Point(-180 10)` at 0 metres. With it, in 7 queries over 5,100 instants about the antimeridian, a pole and a high latitude, the scan and the GiST and SP-GiST indexes find the same rows, where both indexes missed 8, 1 and 100 of them in three queries. Left: `eDwithin` takes two points closer than its tolerance as one, so a scan may keep a row that lies past the distance by less than that and an index does not |
| GB5 | The geography of a geodetic box | a geography polygon cannot state a parallel: the polygon of the four corners that `geography(stbox)` and `stbox_geo` build joins them by great circles, so it is not the box. Measured on master `39fb6d8ca8` (`~/cpwork/gb5/ledger.c`, 413 boxes): an edge of 378 boxes strays from its parallel by more than 1e-6 degrees, the worst by 71 degrees; the box `GEODSTBOX X((0,40),(90,50))` holds `Point(45 45)` while its polygon does not, and its polygon holds `Point(45 55)`; and the conversion rounds the corners off the bounds (40 reads 39.99999999999999). Whether a value lies in a geodetic box is decided on the bounds of the box, never on a polygon (the owner 2026-11-13: "go with your recommendation"). GB5a, a polygon whose parallels are densified, needs a tolerance of its own, a third beside the two MEOS owns, and is left (the owner 2026-11-13: "IMHO we should avoid the tolerance or leave it for the moment"); `geography(stbox)` keeps the polygon of the four corners. GB5b, taken by the G102 lane of #2861 (index generation): the meeting of a geodetic region with a geodetic box read on its bounds, which the restriction to a box of an instant of a temporal geography calls in place of `stbox_geo` (`tgeoinst_restrict_stbox_iter`), and that of `th3index` and `ts2cell` through the `cell_meets_box` slot of `DggsCellOps`; open |
| GB6 | A geodetic box lies above or below another and never left or right of it | the latitudes of a box are an interval of a line and its longitudes an interval of a circle, so every longitude is both east and west of every other. `left_stbox_stbox`, `overleft_stbox_stbox`, `right_stbox_stbox`, `overright_stbox_stbox` and their tpcbox twins raise on a geodetic box (`ensure_not_geodetic`), the temporal forms through the boxes of their values, and `index_op_is_valid` hands the index paths to the operator to raise; `th3index` and `ts2cell` declare no `<<`, `&<`, `>>`, `&>` (posops template guarded by `geodetic_target`): #4262, judged by CGAL on 809 pairs of planar and geodetic boxes. `tgeogpoint` and `tgeography` gain `<<|`, `&<|`, `|>>`, `|&>` and their index members (the y axis of `boxtypes.yaml`): #4266, with no index disagreeing with a scan. The ellipsoid of the SRID enters neither, the boxes being in degrees; spec #3992 section 6 |
| GB8 | The box of a geography polygon that holds a pole reaches it | `geo_set_stbox` extends the box over the edges alone, and a ring around a pole encloses positions north or south of all of them: the box of `Polygon((0 60,90 60,180 60,-90 60,0 60))` ends near latitude 67.8, so `tCovers` of it and `tgeogpoint '[Point(10 80)@2001-01-01, Point(20 80)@2001-01-02]'` is false and `atGeometry` is NULL, while `tIntersects` is true; the box takes every longitude and the latitude of the pole the polygon covers; MERGED as MobilityDB #4345 (`d5e7ac0334`): CGAL agrees on 6000 of 6000 polygons around, beside and at a pole. Left: the box of a geography point or line at a pole keeps its own longitudes, so `&&` with another longitude there is false where `tIntersects` is true |

GB2 also settles the distance from a geodetic box to a geography other than a point: zero when
the geography meets the rectangle, else the least distance between the geography's great-circle
edges and the rectangle's edges, the meridian edges being geodesics and the parallel edges not;
open.

**State.** Deferred. The branch `fix/geodetic-knn-bound`, on MobilityDB master `985fdb26b7`,
holds no commit.
