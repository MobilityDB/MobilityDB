<!--
  MobilityDB — Exactness: index
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Exactness

MEOS computes its geometric and numeric answers natively. These notes state, operation by
operation, how close each answer is to the exact one, measured, the oracle that judges it, and the
pull requests that make it exact, in order. A note that asks the committers for a decision says
so; nothing a note proposes is merged until its own pull request is. The names, the engines and
the bindings are specified in `doc/specs/meos-naming.md` and `doc/specs/meos-new-binding.md` and in
the chapter of the manual on portable SQL.

## Rules every pull request follows

- **One topic per pull request.** Its commits are the logical steps of that topic, and no commit
  undoes an earlier one on the same branch.
- **Correctness is judged by the exact reference on the branch's own answers**: CGAL's exact
  rational kernel on the doubles the engine holds for straight edges, a closed form or CGAL's
  circular-arc support for arcs. A comparison with master shows what changed and never what is
  right.
- **A decline is a failure.** A change that turns an answer into a decline does not merge on the
  strength of the answers it keeps, and every data set states its decline floor.
- **Speed is the kernel speed** of section 4.1 of `doc/specs/meos-exact-geometry.md`: the instructions of GEOS called directly over those of MEOS, in one process, at parity from 1, and a speed
  figure counts only when both sides answer the same rows.
- **Every number in a pull-request message is measured on its head**, and names its data set and
  its probe.

## The notes

| Note | What it states |
|---|---|
| [Exact distance](EXACT-DISTANCE.md) | Every distance MEOS computes, measured against the double nearest the exact distance, the oracle that judges it, and the pull requests that make each one answer that double (ED1–ED19), and how an exact distance is computed |
| [Exact buffer](EXACT-BUFFER.md) | The pull requests that make the buffer exact on every input and the relationship of two areas exact, in order, what each must prove, and the decisions and open items they leave |
| [Geodetic operations](GEODETIC-OPERATIONS.md) | The rules that decide which operations a temporal geography supports and how exactly, the places where MobilityDB departs from them, measured against PostGIS geography, and the branches that correct them |
| [Geodetic boxes](GEODETIC-BOXES.md) | The operations that read a geodetic box as something other than the longitude/latitude rectangle the manual defines, measured, and the pull requests that correct them |
| [Exact crossings in the lifting infrastructure](EXACT-CROSSINGS.md) | Which microsecond dates a crossing that falls between two microseconds, and whether ever/always and the temporal result read the crossing in the same time |
| [What the exact crossings establish](EXACT-CROSSINGS-INSIGHTS.md) | The rules the exact-crossing pull requests make hold, the families of input on which a crossing or a meeting is decided exactly, how each answer is judged, what keeps the exact walks fast, and what is left |
| [Any number of turning points in a binary lift](N-TURNING-POINTS.md) | Whether the lifting of a function of two arguments accepts any number of turning points per segment, as the unary lift already does, so that the temporal rigid geometries and the geodetic points stop keeping walks of their own |
| [The temporal rigid geometries](../trgeometry/00-INDEX.md) | MobilityDB #3441 holds, as one plan of that type, the distance of non-convex and holed geometries with its feasibility, and the relationships of a rigid geometry in linear motion. |
| Every MEOS value is a finite number, MobilityDB #3352 (closed) | The rule (NaN and ±Infinity refused at every entry point, a result of finite operands beyond the doubles an error, a result within them answered, a division by zero an error, -0 equal to 0), the census of where MEOS does not apply it, and the pull requests that apply it, every one merged: the NaN work, the finite rule (MobilityDB #3361) and the double error value. The one topic it leaves, the exact area of a geometry, stands below |
| [Exact text output of floating-point values](EXACT-FLOAT-TEXT.md) | Whether the default text of a floating-point value becomes the shortest form that reads back as the same double, and in which notation |
| [Temporal poses and pose chains](EXACT-POSE.md) | Where a pose and a pose chain are answered approximately (the turn of a 2D pose decided by a tolerance, a composed joint as a constructed point, a composed joint held constant between two instants, the SLERP quaternion, the geographic composition), the exact answer of each, the survivors of the consolidation each reads, and their order after it |
| [The exact arithmetic of the geometry engine](EXACT-ARITHMETIC.md) | The three layers of the engine (user entries, geometric algorithms, exact arithmetic), the tiers every exact sign is read in, the machinery the engine holds for each, the rule of one machinery per need, the seam at the user entries, and the steps that merge the machinery into one |
| [The merged tasks and the rewrites approved](MERGED-TASKS.md) | The commits whose lines a later pull request keeps, and the approvals of the user to rewrite some of them |

## Where things stand

- **Every distance answers the double nearest the exact distance**: every row of
  [Exact distance](EXACT-DISTANCE.md) to ED18 is merged, ED15 last as MobilityDB #3269
  (`d06cb0d010`) and #3272 (`0c6883d4e7`), and ED17's relate items (4) to (6) as #3226. ED19, the
  temporal distance of a rigid body, is MobilityDB #3375 (`ba50756731`) and ED20, whether two static
  geometries of straight edges are within a distance, #3385 (`957a7a1e9f`). The engine is
  specified for its users in `doc/specs/meos-exact-geometry.md`, MobilityDB #3372, merged as `fe8c187b2b`, whose
  version v0.2.0 covers the distances, predicates and relationships. The work that starts after it,
  [Exact crossings](EXACT-CROSSINGS.md) steps 2–4, [Any number of turning points](N-TURNING-POINTS.md)
  and [The distance of non-convex and holed geometries](../trgeometry/NON-CONVEX-DISTANCE.md), interleaved as those
  notes order it, is open to start.
- **The smallest circle enclosing a geometry is exact**: MobilityDB #3105 (`adbb2ebad1`) searches
  the double nearest its radius by a polynomial of degree six, a term of an exact polynomial
  multiplying up to six exact sums (`POLY_TERM_MAXDEG` of `meos/include/geo/geo_funcs.h`).
  Its shuffle (`mec_shuffle` of `meos/src/geo/postgis_funcs.c`) draws from the C library's
  `rand()` on master; MobilityDB #3292 (branch `fix/enclosing-circle-shuffle-own-generator`,
  `e7ecbb2163`) draws from a `pg_prng` generator of its own call. CGAL agrees with every circle of
  its head over the 1400 geometries of the corpus, and the circle cells read a kernel speed of 2.4, 1.1, 1.3 and 3.7.
- **The buffer drops a hole by the exact radius of the smallest circle enclosing it**:
  `mec_radius_cmp` of `meos/src/geo/postgis_funcs.c` compares that radius with the distance from the
  points defining the circle, which it never constructs.
- **The buffer of a polygon with round joins is exact**: MobilityDB #3205 (`ddb9be7089`) reads it
  off the exact arrangement of its offset curves; CGAL's circle-segment traits agree on 3979820 of
  3979820 sharp queries and 1313 of 1313 natural areas. Every other input of the buffer follows in
  [Exact buffer](EXACT-BUFFER.md), steps 17 to 24.
- **A tower question stops computing in expansions once they leave their exact range**: MobilityDB
  #3211 (`30f7513014`). `tx_add` and `tx_mul` of `meos/src/geo/geo_funcs.c` return their first
  operand once the arena is unsafe, the run's answer being discarded for the one in WideDyadic. Left
  from the same report: the order of a segment and an arc leaving one tangent point alike
  (ARR_TURN), and the winding numbers about a node of a ring whose spike revisits its own
  coordinates (ARR_DEPTH).
- **The buffer at extreme coordinates follows steps 17 to 24 of [Exact buffer](EXACT-BUFFER.md)**,
  as the owner decided on 2026-10-27: a shape whose tower needs more than 160 limbs declines; a
  distance below the rounding of the coordinates, where the written offsets fall onto the input,
  is declined once the older path is removed; the sign of a cross product whose terms overflow
  (`cross_product_sign`) is its own pull request.
- **The buffer places the meetings and edges of its arrangement at less cost**: MobilityDB #3259
  (draft), branch `perf/place-the-corner-crossing-in-doubles` (`43fa350c5b` on master
  `91f8d676e7`), computes the crossing of two offsets sharing a centre (every concave corner), of
  two offsets sharing none, the meeting of an offset with a circle and the crossing of two circles
  of one radius in the order their filters do, so the coordinates are the same bits, under one
  bound written out from the filters' rules, the filters placing what that bound leaves, and
  writes the tangent and circle edges in their place.
- **The written buffer keeps the exact topology where a rounding certificate says so**: every one
  of its decisions is an exact sign, CGAL finds no answer it certifies wrong (1 199 of 1 199
  natural areas certified), and it owes its speed (kernel speed 0.9569 at distance 1);
  [Exact buffer](EXACT-BUFFER.md), where these steps stand.
- **The area of a geometry is the double nearest its exact value**: `geom_area` answers it at
  every magnitude, an area beyond the largest double raising "value out of range" and a geometry
  holding a circular arc keeping its measure in doubles. MobilityDB #3557 (merged as
  `051f7e0920`) sums the rings of a geometry in one 128-bit integer on the unit of its box,
  one product a vertex on the coordinates themselves, four vertices a step, then in pairs of
  doubles with a bound on their rounding, placed among the doubles by `nearest_double_search`,
  then on `DyadicWide`: 3000 of 3000 rows answer the double nearest the exact area, as CGAL
  judges them, at kernel speed 0.818 on the natural cell and 0.699 on the area ledger (1.46M and
  12.9M instructions against GEOSArea's 1.19M and 8.99M) and route speed 8.9 and 6.4. The gap to
  GEOSArea's kernel is the exact sum itself: GEOS runs the same one-product loop in doubles and
  answers no nearest double, the integer loop converts each coordinate to its integer and sums in
  128 bits, about four instructions a vertex more, and no cheaper exact form exists on real
  coordinates, whose differences carry about 43 bits. The owner accepts that cost for the merge
  (2026-11-18, "then please explain all this in the body of the PR so we can merge it"), with no
  hardware fused multiply-add. It closes the last open topic of MobilityDB #3352.
- **The specification states the buffer**: MobilityDB #3843, merged as `eb44541013`, gives
  `doc/specs/meos-exact-geometry.md` (v0.4.0) a section on the buffers the engine reads off the
  exact arrangement (polygons and erosions with round joins, lines with round joins and caps), their
  witnesses, what CGAL measured and their kernel speed, how a buffer's area is measured (arcs as
  arcs: the 48 closed-form deviations of chords at `2^-24` and `2^-27` are the measure, not the
  buffer), the union a relationship reads for a collection, and the buffers left on the older path.
  Each later step of [Exact buffer](EXACT-BUFFER.md) states its buffers there in its own commit.
- **Three answers the companion of the book Mobility Data Science reads**: MobilityDB #4017, merged
  as `ac917d4dfe`, keeps every distinct position of a temporal point in its trajectory, positions
  within 1e-6 of each other included, so that the geodetic length of a trajectory is the WGS84
  geodesic length of all its positions; #4018, merged as `5ca4d64957`, keeps the bounds of a step
  value and a linear value in their lift; #4019, merged as `632e1da118`, decides exactly whether a
  trip meets a point of a clip, so that `eIntersects` and `atValue` agree on a point one ulp off
  the trip.
- **The exact engine reads each layout and states each formula in one place** (the owner,
  2026-12-05: "please factorize everything possible to remove the NUMEROUS clones in the exact
  geometric engine"; census of 151 clusters of clones on master `2b258c9db8`): MobilityDB #4066
  (branch `perf/serialized-walk`, MERGED as `3c8b224649`) reads the rings of a serialized polygon through one set of
  readers, shares them, and walks the coordinates of a geometry in place once
  (`gs_walk_coords`), for the test that they are finite and for its largest magnitude; it
  rewrites the reader of `pt_linepoly_distance2d` from `2334c439ab`. MobilityDB #4067 (branch
  `refactor/square-product-terms`, MERGED as `62a17753cc`) builds the products of the exact squared-distance signs
  in `geo_dyadic.h` (`square_products_distance`, `square_products_dot`,
  `square_products_sum_square`, `square_products_sign_given`), which six writers call.
  MobilityDB #4068 (branch `refactor/nearest-search-exact`, MERGED as `4e8352570a`) finds the double nearest an
  exact value from a candidate in one place, `nearest_double_search_from` and
  `nearest_double_search_exact` in `geo_dyadic.c`, which thirteen searches call.
  MobilityDB #4070 (branch `refactor/two-square-sum`, MERGED as `cd562361c7`) sums the squares of values held
  with their rounding error in one place, `two_square_sum` in `geo_dyadic.h`, which five filters
  of the exact distances call.
  MobilityDB #4071 (branch `refactor/geo-round-walk`, MERGED as `224c1538c1`) rounds the coordinates of a geometry
  of any of the fifteen types through one walk of its point arrays, `geom_ptarrays_walk` in
  `geo_funcs.c`, in place of a pair of functions per type; it rewrites `aa6168947d`.
  MobilityDB #4072 (branch `refactor/empty-at-relationship-entries`, MERGED as `78160fe49e` and
  `2df3aa715b`) answers an empty geometry at the entry of each of the thirteen ever/always
  relationships of a temporal geometry and a temporal circular buffer with a geometry, the
  kernels below them asserting a geometry that is not empty, and asserts it below the entry of
  the rounding.
  MobilityDB #4074 (branch `fix/one-point-empty-member`, MERGED as `5addf3536c`) decides that a geometry is one
  point in one function of the relate engine, `relate_is_one_point`, which `geo_is_one_point`
  calls, and answers a temporal point containing or covering a geometry in one function,
  `tpoint_contains_geo`, with its ever and always twin `ea_tpoint_contains_geo`; CGAL agrees on
  its 752 rows, and contains and covers read a kernel speed of 1.62 and 1.61.
  MobilityDB #4054 (branch `perf/read-in-place-hot-paths`, MERGED as `8835a8f2a0`) reads two
  geography points in place, through `gs_lwpoint_view`, for the geodetic azimuth and distance;
  CGAL finds the views of 4000 geography points equal to their extended WKB, and the azimuth and distance read a speed of 1.11 and 1.10 against PostGIS 3.6.4 called directly.
  MobilityDB #4077 (MERGED as `62ed2d50c5`) answers an empty geometry at
  the entry of the ever/always covers, as contains answers it, and asserts a geometry that is
  not empty in `ea_spatialrel_tspatial_geo`; 7,872 empty-geometry calls and 80,000 random pairs
  answer as before, CGAL agrees on the 986 rows of g95-geometry, and covers reads a kernel speed of 1.88 and 1.61.
  MobilityDB #4080 (MERGED as `dfb75b5982`) builds the geometry of a box with Z from
  its eight corners, set once (`box3d_corners`), and every polygon of four of them through one
  function (`box3d_face`); CGAL agrees on the 4,000 boxes of box3d (the eight shapes, planar and
  geodetic).
  MobilityDB #4081 (MERGED as `bbb0953923`) reads the distance of a moving disc to
  an edge through one kernel of each kind: the minimization (`dist_minfun`), the pieces of a
  straight edge (`dist_segm_edge_pieces`), the arc (`dist_segm_arc_dt`), the walk of the witness
  (`dist_segm_witness_walk`), the entry of a unit (`dist_unit_enter`) and the squared distance
  to a point (`dist_point_quad_coefs`); CGAL agrees on 30,704 rows of the nearest approach of a
  moving point and of a point or buffer at rest, and the distance of geometries reads a kernel speed of 5.68.
  MobilityDB #4082 (MERGED as `8247705dc8`) reads the nearest approach
  distance, instant and shortest line of a planar temporal point and of a temporal circular
  buffer against a geometry through one function each (`dist_temporal_nad`, `dist_temporal_nai`,
  `dist_temporal_shortestline`), which walk the units of the value once
  (`dist_temporal_units`), and scales far operands in one place
  (`dist_temporal_far_scaled`); CGAL agrees on the same 30,704 rows, and the distance of geometries reads a kernel speed of 5.68.
  MobilityDB #4083 (MERGED as `679dca98d8`) keeps the mask of the dimensions
  an operand of a relationship draws with its edges (`relate_operand_dim_mask`), so a geometry a
  context holds walks its rings for it once; CGAL agrees on 342 pairs of areas and trips, and the
  touches of areal pairs reads a kernel speed of 1.06, every relate cell at parity. The
  mask the extents test reads (`relate_extents_apart`) moves with the exact deciding of two
  geometries apart.
  MobilityDB #4084 (MERGED as `23978435a6`) reads the position of a
  crossing of two segments at any finite coordinates: `linesegm_intersect_at` divides the two
  cross products in doubles where both are normal and through `linesegm_cross_param_wide`
  otherwise, so no position is NaN beyond 2^512 or below 2^-512; CGAL agrees on 1,200 crossing
  points, 342 pairs of areas and trips and 4,560 nearest approaches, every relate and distance
  cell at parity with GEOS called directly.
  MobilityDB #4085 (merged as `b7fa6f7593`) reads a unit of a disc swept
  against a geometry as one value, `DistUnit` in `tgeo_distance.h`, which the three kernels of
  the nearest approach and the visit of the walk of the units take (`dist_unit_at_rest` sets the
  unit of an instant), and the distance of a disc at rest through one function,
  `dist_disc_nad`, in place of the two copies in `cbuffer.c` and `tcbuffer_distance.c`; CGAL
  agrees on the same 30,704 rows, and the distance of geometries reads a kernel speed of 5.68. - **Open pull requests** of this plan on 2026-11-20: this one, MobilityDB #3859, #3861 and #3862.
