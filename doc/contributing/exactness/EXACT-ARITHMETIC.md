<!--
  MobilityDB — Exactness: The exact arithmetic of the geometry engine
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# The exact arithmetic of the geometry engine

**For discussion by the committers. Nothing here is merged.** Master at the time of writing:
`a4ac8e7b92`. Every function, type and constant is cited by name and file; every count is read on
that master.

## 1. Summary

Every exact answer of MEOS, a distance, a predicate, a relationship, a buffer or a hull, ends in
signs of polynomials of the input doubles. Those signs are computed by one arithmetic made of
tiers: a value in doubles with a bound on its error, a pair of doubles with a bound, an expansion
of doubles, and a wide dyadic number. A sign is read in the cheapest tier whose bound decides it,
and the last tier decides every finite input.

This note states that arithmetic as one layer of the engine, and the rule that keeps it one:

- **A. Three layers.** The user entries, the geometric algorithms, and the exact arithmetic
  (Section 2). The exact arithmetic is spread today over `meos/src/geo/geo_funcs.c` and
  `meos/include/geo/geo_funcs.h`, interleaved with the algorithms that use it.
- **B. One machinery per need.** The engine holds three tier ladders, two pair-of-doubles
  types, three wide-number types and nine searches for the nearest double, and of the 32
  geometric questions its 589 exact functions answer, 22 are answered by two or more functions
  built apart, which disagree on domain, on what "undecided" is, on sign conventions and on
  degenerate input; six of them keep a tolerance beside an exact sign for the same question
  (Section 4). Nothing stops a new exact question from adding its own; the rule of Section 5
  does, and the plan of Section 7 merges what exists, the defects first.
- **C. A seam at the user entries.** An entry checks its arguments and calls the engine once
  (Section 6). That seam keeps another geometry library possible behind the same entries; no
  such library is planned, and GEOS stays a test witness.

## 2. The three layers

| Layer | What it holds | Where it lives |
|---|---|---|
| User entries | The functions a caller of MEOS reaches, most of them named after their PostGIS counterpart: argument checks, then one call into the engine | `meos/src/geo/postgis_funcs.c` (70 entries carry `@note PostGIS function`), a few in `geo_funcs.c` and `geo_buffer.c` |
| Geometric algorithms | The distance walks, the relate engine (DE-9IM), the arrangement of edges and arcs, the buffer, the hulls, the centroid, the enclosing circle | `meos/src/geo/geo_funcs.c`, `geo_arrange.c`, `geo_buffer.c`, `postgis_funcs.c` |
| Exact arithmetic | The number representations, the tiers, and the exact signs every algorithm reads: orientation, incircle, the offset of a point from a segment or a plane, the meeting of an arc and a segment, the numbers of a tower of square roots | `meos/src/geo/geo_funcs.c` and `meos/include/geo/geo_funcs.h` |

An algorithm never computes a sign itself: it asks the arithmetic layer for it. The arithmetic
layer knows no geometry type: its inputs are doubles and arrays of doubles.

## 3. The tiers

### 3.1 Tier 0: doubles with a bound

The value is evaluated in doubles, and a bound on its error is computed from the magnitudes of
its terms, as Shewchuk bounds a determinant. Where the value stands clear of its bound its sign
is exact. The bound is a filter, never a tolerance: it decides whether the double can be trusted,
never what the answer is. Most calls end here.

- Written per predicate, inline, because it is the hot path: `cross_product_sign`,
  `dot_product_sign` and `triple_product_sign` are `static inline` in `geo_funcs.h`, each
  calling its exact stage, defined in `geo_funcs.c`, only where the bound cannot tell.
- Generic forms: `ArcsegFilter` (a value and its bound) with the `arcseg_f_*` operations, and
  the first pass of `polynomial_sign_filter`.
- Range: every term between 2^-900 and 2^900, or as the predicate states; outside it the tier
  declines and the next one reads the value.

### 3.2 Tier 1: pairs of doubles with a bound

The value is held as the unevaluated sum of two doubles, formed by the error-free transforms
`two_diff`, `two_product` and `two_sum`, with a bound on its distance to the exact value: about
104 bits. An exact zero, a pair of zeros with no error, is an exact zero, which tier 0 cannot
tell.

- `DDBound` with the `ddb_*` operations (`ddb_add`, `ddb_mul`, `ddb_dot3`, `ddb_cross3`,
  `ddb_sign`, `ddb_is_zero`).
- The pair functions `pair_mul`, `pair_add` and `pair_mid_sign`, whose bound the caller carries,
  and `polynomial_sign_pairs` and `incircle_sign_filter`, which carry their own.

### 3.3 Tier 2: expansions

The value is an expansion, a sum of doubles that do not overlap, held in increasing order of
magnitude, whose last component carries the sign of the whole (Shewchuk). Sums and products are
exact: `grow_expansion`, `scale_expansion`, `expansion_sum`, `expansion_product`, and
`compress_expansion` keeps them short.

- Range: exact where no product of components overflows or underflows. A degree-three sign of
  differences each within 2^-200 and 2^200 stays inside it (`vector_triple_sign`); a sign of
  degree six needs a narrower range, as `segment_square_least` states for its scaled values
  (lowest bit at or above 2^-179).
- Memory: `polynomial_sign_stack` forms each term in an arena of `POLY_STACK_ARENA` (2048)
  doubles and the total in two buffers of `POLY_STACK_TOTAL` (1024); `ArcsegArena` holds
  `ARCSEG_ARENA_SIZE` (4096) doubles on the stack and takes blocks past them. An arena records
  when a product may have left the exact range (`unsafe`), and the answer of that evaluation is
  discarded for the next tier's.

### 3.4 Tier 3: wide dyadic numbers

The value is a dyadic rational, a sign, an integer magnitude in 64-bit limbs and the weight of
its lowest bit. Every finite double is one, and sums and products are exact at any magnitude:
this tier decides every finite input.

- `WideDyadic`: a fixed capacity of `WIDE_DYADIC_LIMBS` (320) limbs, so one value takes about
  2.5 KB and a copy moves all of it; `wide_dyadic_add`, `wide_dyadic_mul`,
  `wide_dyadic_product_cmp`, `polynomial_sign_wide`.
- `TowerWide`: the same number with as many limbs as the value takes, allocated in the blocks of
  a `TowerCtx`.
- The two's complement integer of `WIDE_LIMBS` (66) limbs that `square_products_wide` sets, with
  `wide_add`, `wide_product`, `wide_magnitude` and `wide_sign`, for a sum of products of two
  doubles.

### 3.5 Rounding: the double nearest an exact value

A distance is answered as the double nearest its exact value. The double is found by comparing
the exact value with the midpoints between candidate doubles, each comparison an exact sign, so no
rounded value decides it. `nearest_double_exact` does this for any value a side function reads
exactly: a gallop from a candidate brackets the answer, and halving the bracket finds it.

### 3.6 What the tiers cost

Measured by callgrind on the cell "refuters at" of ED24 (the refuting face corpus, 320 rows, each
asked at the double nearest its distance), on the branch of MobilityDB #3484 over master
`9695710930`, with the probe `perf_facedwithin3d`, which times `geom_dwithin3d` against
`lwgeom_mindistance3d_tolerance` in one process:

| Where | Cost |
|---|---|
| The whole cell, native | 3.42M instructions, against 1.67M for `lwgeom_mindistance3d_tolerance` called directly (speed 0.488) |
| Tier 3 (`WideDyadic`), every function together | 0.63M, 19% of the cell |
| One tie of `plane_point_offset_sign` read in tier 3 | about 12K instructions; the 8 of its 32 calls that reach tier 3 take 0.10M |
| One row of lwgeom, for scale | about 5.2K instructions |

A single tie read in tier 3 costs more than lwgeom's whole answer to a row. A tier 2 between
tier 1 and tier 3 is what keeps a tie off tier 3.

## 4. The machinery the engine holds

### 4.1 Three tier ladders

| Ladder | How a question is written | Tiers | Call sites |
|---|---|---|---|
| The expression ladder: `tower_pred_run` over a `TowerCtx`, values `TowerX`, operations `tx_diff`, `tx_add`, `tx_sub`, `tx_scale`, `tx_mul`, `tx_sign`, `tx_zero` | Once, as a function of the `tx_*` operations (`TowerPred`); the same code runs in every tier | 0 (`ArcsegFilter`), 1 (`DDBound`), 2 (expansions in an `ArcsegArena`), 3 (`TowerWide`), each read where the one before cannot tell or leaves its range | 17 calls of `tower_pred_run` |
| The polynomial ladder: `polynomial_sign_exact`, then `polynomial_sign_wide` where the caller says the range is left | As a list of terms (`PolyTerm`: a coefficient times up to `POLY_TERM_MAXDEG` (6) exact sums) over exact sums (`ExactSum`: up to `EXACT_SUM_MAXTERMS` (4) doubles held as an expansion) | 0 (`polynomial_sign_filter`), 1 (`polynomial_sign_pairs`), 2 (`polynomial_sign_stack`, then the heap), 3 (`polynomial_sign_wide`, read by `segment_square_cmp` alone) | 54 calls of `polynomial_sign_exact`, 1 of `polynomial_sign_wide` |
| Hand-written ladders | Each predicate restates its value in each tier it has | as each one has them (Section 4.4) | each predicate its own |

The expression ladder is the most general. It takes any expression, not only an expanded
polynomial, it has all four tiers, and its tier 3 holds a value of any size. The polynomial
ladder is the most used.

### 4.2 Two pair-of-doubles types

`DDBound` carries its bound in the value; `pair_mul`, `pair_add`, `pair_mid_sign`, the pairs of
`polynomial_sign_pairs` and of `incircle_sign_filter` (`incircle_pair`) leave it to the caller.
Both stand for the same tier.

### 4.3 Three wide-number types

`WideDyadic` (fixed capacity), `TowerWide` (the size of the value) and the `WIDE_LIMBS` integer
of `square_products_wide` all hold an exact dyadic number in 64-bit limbs. `TowerWide` is the
general one: `WideDyadic` is the same number at a fixed capacity, and an integer of `WIDE_LIMBS`
limbs is one whose lowest bit has a fixed weight (`WIDE_LOWEST_BIT`).

### 4.4 The exact signs and the tiers each one has

| Sign | Degree | Tier 0 | Tier 1 | Tier 2 | Tier 3 | Calls |
|---|---|---|---|---|---|---|
| `cross_product_sign` (orientation in the plane) | 2 | inline in `geo_funcs.h` | | `cross_product_sign_exact`, scaled | `cross_product_sign_wide` | 109 |
| `dot_product_sign` | 2 | inline | | `dot_product_sign_exact` | none | 1 |
| `triple_product_sign` | 3 | inline | | `triple_product_sign_exact` | none | 6 |
| `incircle_sign` | 4 | in doubles | `incircle_sign_filter` | `incircle_sign_exact` | none | 3 |
| `vector_triple_sign` | 3 | none | `DDBound` | `triple_product_sign_exact` where every difference is exact | `WideDyadic` | 7 |
| `plane_cross_dot_sign` | 4 | none | `DDBound` | none | `WideDyadic` | 3 |
| `plane_point_offset_sign` | 6 | none | `DDBound` | none | `wide_dyadic_product_cmp` | 1 |
| `segment_interior_offset_sign` | 6 | none | none | none | `segment_interior_wide_values` | 1 |
| `point_segment_offset_sign` | 4 | none | none | `square_products_expansion` where `square_products_exact` holds | `square_products_wide` and `wide_product` | 6 |
| `segment_square_cmp` | 6 | `polynomial_sign_exact` | `polynomial_sign_exact` | `polynomial_sign_exact` | `polynomial_sign_wide` | 1 |
| the signs of an arc and a segment, of two arcs, of a tower | up to 8 | the expression ladder | the expression ladder | the expression ladder | the expression ladder | 17 |

The branch of MobilityDB #3484 (draft) adds tier 0 to `vector_triple_sign`,
`plane_point_offset_sign` and `segment_interior_offset_sign`, tier 1 to
`segment_interior_offset_sign` (`segment_interior_offset_filter`) and to
`point_segment_offset_sign` (`point_segment_side_sign_filter`); each is written in the predicate,
by hand, as Section 5 asks no new one to be.

Two gaps follow from the table:

- **No tier 2** in `plane_cross_dot_sign`, `plane_point_offset_sign` and
  `segment_interior_offset_sign`: a tie goes to tier 3, at the cost of Section 3.6.
- **No tier 3** in `dot_product_sign`, `triple_product_sign` and `incircle_sign`: their exact
  stages state they are exact where no product overflows or underflows, and their bodies call
  no stage of wide numbers after their expansions.

### 4.5 Nine searches for the nearest double

`nearest_double_exact` (any exact side), `wide_dyadic_nearest_root` (the root of a quotient of
`WideDyadic`), `ddb_nearest_root` (a root placed by `DDBound` residuals), `point_distance_nearest`,
the candidate moves of `point_distance_offset_filter`, the searches inside
`point_distance_offset_pair` and `point_distance_offset_inputs`, inside
`point_segment_distance_offset_exact` and its `_inputs` twin, and `mec_nearest` all find the
double nearest an exact value by moving a candidate across the midpoints to its neighbours.
`wide_dyadic_nearest_root`, `mec_nearest` and `nearest_double_exact` state the same gallop and
halving.

### 4.6 The same question answered more than once

Every function of the engine files that decides or computes exactly (589 on `a4ac8e7b92`, read by
its contract and, where the contract is silent, its body) is placed by the question it answers.
32 geometric questions come out, besides the arithmetic of Section 3; 22 of them are answered by
two or more functions built apart. The table keeps the questions with more than one
implementation; "survivor" is the one covering every finite double with the most callers.

| Question | Implementations | Survivor | What the others are |
|---|---|---|---|
| Orientation of three points in the plane | `cross_product_sign`, `cross_product_exact`, `relate_orientation`, `seg2d_side`, `certa_sum2_sign`, the inline sign of `cert_arc_minor`, `sum_point_orient`, `arr_cross_ival` | `cross_product_sign` (109 calls) | `cross_product_exact` answers another question, the cross product's value rounded once, which the vendored `lw_arc_frame` (`lwalgorithm.c`) and `lw_dist2d_arc_circle` (`measures.c`) read where their filter cannot trust the rounded product, so it stays; `certa_sum2_sign` and the sign of `cert_arc_minor` read `cross_product_sign` from C7 (#3603, merged); before it, the same sign on the polynomial ladder, exact only in its range; `relate_orientation` stops at its filter, so its 0 is collinear or undecided; `seg2d_side` reads `cross_product_sign` with the opposite sign from #3593 (C5); before it, `MEOS_EPSILON` on the cross product |
| Orientation of four points in 3D | `vector_triple_sign`, `triple_product_sign` and its `_exact` | `vector_triple_sign` | `triple_product_sign` is exact only where no product overflows or underflows, and reads `vector_triple_sign` from C8 (#3624, merged); `vector_triple_sign` itself answered 0 past 2^512 where two products of a component of `ddb_cross3` overflowed to one infinity and read as an exact zero, which #3617, merged, removes (a face and a segment crossing it inside, at 2^600, answered apart by `geom_dwithin3d`) |
| Sign of a dot product | `point_segment_dot_sign_inputs`, `dot_product_sign` and its `_exact` | `point_segment_dot_sign_inputs` | `dot_product_sign` is exact only in its range |
| Do two segments meet | `linesegm_intersect`, `wide_segment_meet`, `relate_edges_cross`, `cert_segs_cross_exact`, `cert_segs_meet` | `linesegm_intersect` | each calls a different set of contacts a meeting (Section 4.7) |
| Two points within a distance, a point against a centred circle | `point_within_distance_sign`, `point_distance_square_sum_sign`, `point_distance_square_sign_exact`, `point_distance_offset_pair_side_sign`, `certa_longer`, `centred_circle_side` | one sign of `\|p - q\|^2 - (t1 + ... + tn)^2` on `square_products_sign` | the first four differ only in signature; `certa_longer` and `centred_circle_side` read it on the polynomial ladder, in its range |
| A point against the circle through three points | `incircle_sign`, `arc_circle_side`, `point_arc_circle_side_pred` | none yet | `incircle_sign` has no tier 3; the two arc forms answer the opposite sense |
| A point within a distance of a segment | `point_segment_offset_sign`, `point_segm_within`, `geom_dwithin_end`, `cert_point_seg_far_exact` and `_slow`, `point_segment_beyond` and `_inputs` | `point_segment_offset_sign` | `point_segm_within` and `geom_dwithin_end` are one filter and one call; the certificates read it on the polynomial ladder |
| The double nearest the distance of a point to a segment | `point_segment_distance_offset_exact`, `point_segment_distance_offset_inputs` | the first, with the second as its wide route | |
| The double nearest an exact value | the nine searches of Section 4.5 | `nearest_double_exact` | each other one is a side function it reads |
| Ring orientation | `ring_area_sign`, `buffer_ring_signed_area`, `buffer_ring_area`, `cert_ring_keeps_sense` | `ring_area_sign` | `buffer_ring_signed_area` and `buffer_ring_area` are in doubles, about the origin |
| Point in polygon | `point_in_rings_exact`, `point_arc_ray_parity`, `dist_poly_seg_raycross`, `dist_geom_point_inside`, `pip_point_in_ring` | `point_in_rings_exact` and, for arcs, `point_arc_ray_parity` | from #3575 (C2) the other three read the exact sign (`pip_point_in_ring`) or the exact parities (`dist_poly_seg_raycross`, through `exact_arc_from_edge`); before it, doubles, `MEOS_GEOM_TOLERANCE` and `atan2` |
| The circle of an arc | `arcarc_centre_exact` and `arcarc_radius2_exact`, `arr_arc_centre_y_side`, `mec_exact_set` and `mec_beyond`, `exact_arc_bound`, `tower_arc_read`, `hull_exact` | `arcarc_centre_exact` | six arc models form the same circumcentre (Section 4.7); in the dyadic arithmetic `tower_arc_read` and `hull_exact` read one function, `tower_arc_circle`, in the form of `arcarc_centre_exact`, its turn read by `cross_product_sign` (MobilityDB #3878, merged as `e05e36ddfa`); the arena, double and interval forms wait on one arithmetic |
| A segment against an arc | the `arcseg_*` meetings, `tower_point_line_circle`, `arcsegm_cross` | the `arcseg_*` meetings on input segments, the tower on tower points | `arcsegm_cross`, which relate reads, answers by `arcsegm_meet_exact` from #3567 (C1); before it, a `1e-14` band, `MEOS_GEOM_TOLERANCE` and `atan2` read three proper crossings as none |
| Two arcs | `arcarc_meet_exact`, `tower_point_circles`, `arcarc_cross` | `arcarc_meet_exact` | `arcarc_cross`, which relate reads, answers by `arcarc_meet_exact` from #3595 (C6, merged), which also reads the second half of a whole circle from its other end, as `arcsegm_meet_exact` does; before it, a band on the half-chord and `MEOS_GEOM_TOLERANCE` on the fraction. The meeting points `relate_arc_arc_points` places stay in doubles |
| Within a distance of an arc | `point_arc_offset_sign` and its segment and arc siblings, the `*_within_pred` family on the expression ladder, the far certificates of the buffer | none yet | one family per arc model |
| The order of edges leaving a point | `edges_turn_cmp_exact`, `edges_turn_cmp_meet`, `arr_turn_cmp` | none yet | they differ in how the point is held: doubles, a tower meeting, intervals |
| The order of meetings along an edge | `meets_order_tower`, `meets_order_scaled` | the expression ladder | `meets_order_scaled` is the arena twin |
| A meeting point held exactly | `meet_tower_build`, `meet_point_exact` | the expression ladder | `meet_point_exact` is the arena twin |
| Nearest approach of two motions | `point_motion_nad_exact`, `point_motion_point_offset_exact`, `convex_motion_nad_exact` | none yet | two time models (Section 4.7) |
| Within a distance over time | `point_motion_dwithin_exact`, `point_motion_dwithin_period_exact`, `tcbuffer_region_within_roots` | `point_motion_dwithin_period_exact`, which states a point as a disc of radius 0 | from #3588 (C4, merged) the periods of a point or a disc against a geometry of segments come from one engine, `motion_edges_dwithin_periods`, built on the period logic of `point_motion_dwithin_period_exact`; `tcbuffer_region_within_roots`, in doubles with a `1e-18` tolerance, answers only a geometry carrying an arc |

### 4.7 What the duplicates disagree on

Built apart, the implementations of one question drift apart in contract:

- **Domain.** The polynomial ladder (54 calls from 25 functions) is exact only where no product
  overflows or underflows, and only `segment_square_cmp` goes on to `polynomial_sign_wide`; the
  twins it duplicates (`cross_product_sign`, `point_segment_offset_sign`,
  `point_within_distance_sign`) are exact for every finite double. EA1 measures the consequence: 50
  of 228 calls answered 0 for -1.
- **A tolerance beside an exact sign for the same question**: relate's crossings of a segment
  and an arc (`arcsegm_cross`, #3567) and of two arcs (`arcarc_cross`, #3595) answer by the exact
  arc meetings; `buffer_ring_signed_area` against `ring_area_sign`; and, for a geometry carrying an arc,
  `tcbuffer_region_within_roots` against `point_motion_dwithin_period_exact` (a geometry of
  segments is answered exactly from #3588). The ray casts
  `dist_poly_seg_raycross` and `pip_point_in_ring`, and with them the `inside` of
  `tcbuffer_disc_boundary_sign`, read exact signs from #3575.
- **What "undecided" is.** Seven spellings: 0, 2, 3, -1, -2, false, and "no crossing".
- **Opposite senses.** `seg2d_side` answers -1 where `cross_product_sign` answers 1;
  `arc_circle_side` and `point_arc_circle_side_pred` answer -1 inside where `incircle_sign`
  answers 1.
- **The same digits, different meanings.** `point_motion_dwithin_period_exact` returns 2 for
  within over a period and 1 for one instant; its filter returns 1 for the whole segment and 2 for
  some instant.
- **Degenerate input.** `linesegm_intersect` lets a first segment of no length meet nothing;
  `wide_segment_meet` reads it as a point. On collinear segments `cert_segs_cross_exact` answers
  true, `relate_edges_cross` false.
- **Bounds.** One expression, the sum of two products of differences, is filtered under five
  different bounds (`cross_product_sign`, `relate_orientation`, `arr_cross_ival`,
  `point_segment_dot_sign_inputs`, `sum_point_orient`).
- **Models.** The arc is held by `Edge`, `ExactArc`, `TowerArc`, `TowerCircle`, the exact hull
  (`HullAt`, `HullExact`), the intervals of `geo_arrange.c` and, in doubles with a tolerance,
  `HullFeature`; `MecExact` holds a whole circle through three points, and `ArcsegExact` is a
  number, the expansion the arena forms of the circle are computed in (Section 4.8). Two
  angular origins (+x for the turn of edges, (0, -1) for the hull), three time forms and two
  dating rules (Section 4.8), five carriers of tiers 0 and 1 (`DDBound`, the caller-bounded
  pairs, `ArcsegFilter`, the intervals of `geo_arrange.c`, `SumPoint`).

### 4.8 The arc models and the time models

Read on master `a4628bfc7d`, every claim at a function of `geo_funcs.c` unless another file is
named.

**The circle of an arc is formed by four exact functions.** `tower_arc_circle` forms it in the
arithmetic of a `DyadicCtx`, at every tier, for `TowerArc` (`tower_arc_read`), the exact hull
(`hull_exact`), `TowerCircle` (`tower_circle_of`), the turn of the buffer walk, the offset ends and
the smallest enclosing circle's check; the arc meetings of the arena form it again,
`arcarc_centre_exact` and `arcarc_radius2_exact` in expansions, the centre `M + N / D` with `D`
signed; `mec_exact_set` (`postgis_funcs.c`) holds a circle through three points in `ExactSum`
terms; `arr_circle` (`geo_arrange.c`) holds it in intervals. The segment-arc meeting holds no
centre, reading the incircle polynomials of S, M and E (`ARCSEG_POLYNOMIALS`). `Edge` keeps a
centre and a radius rounded to doubles and angles from `atan2`, which no exact question reads: they
read the points `sx` to `ey`.

**The arc is read through `ExactArc`** (its three points, a half circle, a circle in doubles with
a bound used as a filter) by the distances to an arc (`point_arc_within_exact`,
`arcsegm_within_exact`, `arcarc_within_exact`), the ray parity (`point_arc_ray_parity`), the
smallest enclosing circle (`tower_arc_within_disc`) and the buffer, and through its tower reading
`TowerArc` by five predicates and the periods within a distance (MobilityDB #3981). It comes from an
`Edge` by `exact_arc_from_edge`, which refuses a centred arc (the buffer's whole circles and
offset arcs): those read `TowerCircle`. The arena's arc questions read the `Edge` itself.

**`HullFeature`** copies an `Edge`'s centre, radius and angles in doubles, and `hull_arc_holds`
reads whether a direction falls on the arc within `MEOS_GEOM_TOLERANCE`; only the minimum rotated
rectangle reads it. The exact hull is `HullAt` and `HullExact`, ordered counterclockwise from
(0, -1).

**Time is held in three forms, dated by two rules.** Two points at integer instants (4 functions,
`point_motion_nad_exact`, `point_motion_dwithin_exact`, `point_motion_edges_distance_at`,
`point_motion_in_polygon_at`) answer in continuous time and date nothing. A fraction `n / D` of a
segment of `D` microseconds (about 14 public functions and 6 helpers: the periods within a distance,
`linear_cross_offset` and its edge and grid twins, `point_segment_nearest_microsecond`, the
geodetic within at an instant and its crossings, `dggs_geodetic_edge_offset` in `tcellindex.c`)
dates a bound by TRUNCATION. The crossings of `tsequence.c` (`floatsegm_crossing`,
`tnumbersegm_crossing`, `tfloatsegm_crossing`, and `tgeompointsegm_crossing` and
`geogpointsegm_angle_date` in `tpoint_spatialfuncs.c`) take the bounds of the segment as
timestamps and date a crossing to the NEAREST microsecond, a tie to the even timestamp
(`linear_crossing_nearest`). `convex_motion_nad_exact` and `convex_motion_meet_exact` read a
fraction of [0, 1] and date nothing.

**The microsecond search is copied.** `linear_cross_offset`, `grid_sign_last` (and its mirror
`grid_sign_first`) and `dggs_geodetic_edge_offset` are one search, the last microsecond whose
sign is still the start's, each with its own side function for `monotone_search` and its own clamp
of the estimate in doubles (`dwithin_grid_start` for the grid); `linear_crossing_nearest` is the
same search on half microseconds; `geog_dwithin_grid_walk` halves with `monotone_halve`.

**The rows that follow, each merged after a differential** (record the calls the speed cells and
the CGAL corpora make to both forms, replay both, count the disagreements; then one PR per row):

| Row | The merge | What it reads | Its differential |
|---|---|---|---|
| AM1 | MobilityDB #4211, MERGED as `cff0d387cb`. The arena's circle read from `tower_arc_circle` in the expansion tier: `tower_edge_circle` forms the circle of an `Edge` for `arcarc_centre_exact`, `hull_exact` and `tower_circle_of`, the arena borrowed by `dyadic_ctx_of_arena`, and `arcarc_radius2_exact` is removed; 4485 recorded calls, none differing, the arc relate and hull corpora with CGAL agreeing, kernel speed at or above 1 in the 26 relate, buffer and distance cells | the arc meetings, `edge_direction_exact`, `meet_point_exact`, `meets_order_scaled` | the arc-arc and arc-segment corpora of relate and of the buffer, and their speed cells |
| AM2 | MobilityDB #4212, MERGED as `58def5f0f6`. The CGAL `Min_circle_2` judge agrees on 857 of 857 point sets over the whole finite range and 1400 of 1400 ordinary geometries; kernel speed at or above 1 in the 26 relate, buffer and distance cells. `mec_exact_set` as the tiers of the same circle, read by `tower_support_circle`, each coordinate and the radius the double nearest the exact value; the expansion tier hands a value past its range to the wide tier | the smallest enclosing circle, `geom_to_cbuffer` | the MEC corpus with CGAL's `Min_circle_2`, the buffer corpora |
| AM3 | MobilityDB #4223, MERGED as `de9bf39a43`. The circle of an input arc read from `tower_arc_circle` (the owner, 2026-12-21: "as you recommend"): `arc_circle_doubles` gives its centre and radius in doubles from the filter tier `arc_circle_filter`, each within a bound `filter_coord` writes; `exact_arc_bound` sets the circle and error `ExactArc` carries from it, the side of the chord the exact turn of its points, the two ends of a half circle taken in one order so that both halves read the same doubles; the full-circle halves of `emit_arc_edge`, `arc_ordinates_at` (in place of `lw_arc_center`) and `arc_geometry` read it through `arc_circle_nearest`. No reader of `ExactArc` receives a centred or an offset arc: every caller of `exact_arc_from_edge` reads the edges of an input geometry, and the buffer's one `ExactArc` (`buffer_walk_arc`) is its input arc. Its judge of the centroid found AM7 | the circles of input arcs in distance, within, relate, the box, the ordinates, the centroid and the buffer's offset arcs | CGAL with exact circular-arc traits agrees on every row of nineteen cells: the buffers of curves (ah53 23520, cc37 8548 and 57760, arcs29 41268, circ31 11087, caps19 123132, mp23 44728, coll43 46392, rings 44638), the box 1506, the distance within of arcs (1440, 30, 30, 440 refuters, 13 witnesses), the relate of arcs (1188, 234, 126, 5898), each control refused in every moved row; mpmath at 60 digits on the exact circles: the ordinate of 802 points of the arc band within 1.73e-6 (`lw_arc_center` 2.17e-3), the centroid of 480 curves within 1.34e-15 of the largest coordinate (the hand circumcentre 4.48e-13); kernel speed 26 of 26 at parity (relate areal 1.085 to 44.5, relate 1.068 to 4.94, union 2.52 to 3.79, buffer 1.020 / 1.126 / 1.798, joints 1.341, distance 1.923, curves 2.034) |
| AM4 | MobilityDB #4230, MERGED as `93b048f33c`. `HullFeature`'s tolerance answered by the exact hull, the minimum rotated rectangle reading `HullExact`, and one angular origin; `hull_support` keeps its nullable point and feature, which no caller of the rectangle reads | `mrr_arc_rectangle` | CGAL with exact circular-arc traits judges the rectangle of 600 curves (circles, arcs, compound curves and curve polygons at every scale) to enclose the curve, its area at most the least area read at 60 digits plus 2^-36 of the largest coordinate: 600 of 600 agree, each control moving a side refused on exactly the 120 rows it moves; the rectangle of the four supports in doubles leaves part of the curve outside on 541 of 600; kernel speed 26 of 26 at parity (relate areal 1.085 to 44.5, relate 1.068 to 4.94, union 2.52 to 3.79, buffer 1.020 / 1.126 / 1.798, joints 1.341, distance 1.923, curves 2.034) |
| AM5 | MobilityDB #4218, MERGED as `6f61514a2d`. The arrangement reads the circle of an arc from `tower_edge_circle`: `arc_circle_filter` gives it in the filter tier with its origin (`edge_circle_origin`, `arc_input_origin`), an offset read as its input arc; `arr_circle`, `cert_arc_h`, `cert_circles_off_arcs` and the filter stage of `arc_circle_nearest` read it, and the side of an arc's centre is `arc_centre_y_side` through the tiers. CGAL with exact circular-arc traits: the nine buffer cells agree in every row (23520, 8548, 57760, 41268, 11087, 123132, 44728, 46392, 44638), every refusing control refusing every moved row. Kernel speed against GEOS 3.14.1, 26 of 26 cells at parity: relate areal 1.085 to 44.5, relate 1.084 to 4.94, union 2.52 to 3.79, buffer 1.022, 1.127, 1.799, joints 1.343, distance 2.001, curves 2.034 | the arrangement of the buffer of curves | the buffer corpora, the arrangement's cells |
| AM6 | The smallest enclosing circle of a curve geometry answered by the exact one: `geom_minimum_bounding_radius` (`postgis_funcs.c`), which `geom_to_cbuffer` and `tgeominst_tcbufferinst` read, answers every type but the point, the line, the triangle and the polygon by liblwgeom's `lwgeom_calculate_mbc` in doubles | the circular buffer of a curve | the MEC corpus with CGAL's `Min_circle_2` over curves |
| AM7 | MobilityDB #4222, MERGED as `dd8d794903`, found by AM3's judge of the centroid. `centroid_ring_holds_area` reads each arc of a ring through `arc_geometry`, the reading `centroid_add_ring` weighs it by: a circle written as one arc closing on itself, CIRCULARSTRING(P, Q, P), encloses its disc, where the turn test read it as straight and a curve polygon of such circles took the centroid of its circles as lines (a disc of radius 2 with a hole of radius 1/2 answered x = 1.9 for 61/30) | `geom_centroid` of curve polygons | `cgal_curve_centroid` (the circles in CGAL's rationals, the closed forms in 256-bit MPFR, band 2^-36 of the largest coordinate) agrees on 540 of 540 curves of the buffer corpora, the unchanged function answering 31 wrong; `centroid_test` reads the disc with its hole at 61/30; kernel speed 26 of 26 at parity |
| AM8 | MobilityDB #4242, MERGED as `7863d798f6`, found during AM4. Every relate walk meets a straight edge and an arc through `arcsegm_meet_exact` and places each meeting with `arcsegm_meet_point` (`relate_segarc_points`): an end of either exactly, one interior to both at the double nearest its root, searched on two doubles from a Newton step and in `DyadicWide` where a side is not told (`arcseg_root_nearest`); `arcsegm_intersect`, whose discriminant band of `1e-14` read two crossings near a touch as one, answers only an arc the exact meeting does not. A segment missing the box an arc edge keeps (`Edge.hull`, the box `exact_arc_bound` sets) meets it nowhere | the relate walks of an area against an area, a line against an area and two lines, where an arc meets a segment | CGAL with exact circular-arc traits: 180 of 180 areal cells of circles against their square pulled in by one unit in the last place (148 before), 432 of 432 against a side at their tangent pulled in by 1 to 64 units (248 before), 128 of 144 line matrices (44 before; the other 16 cross within the 1e-12 the walk merges parameters within); the arc relate cells unchanged; kernel speed 26 of 26 at parity, the matrix of the 12880 pairs 1.028 |
| AM9 | MobilityDB #4243, MERGED as `b2c4860c2e`, found during AM4. `geom_spatialrel` refutes contains and covers by the boxes of the two geometries only where the second is of a type that carries no arc (`gserialized_may_have_arc`), which `spatialrel_tgeo_geo_box` reads in place of its own list: the box of an arc is padded past its extent (`lw_arc_calculate_gbox_cartesian_2d`), so a square covering a circle was refuted | `geom_spatialrel` contains and covers, `spatialrel_tgeo_geo_box` | CGAL with exact circular-arc traits through the public functions: 120 of 120 circles against the square of their extent and that square pulled in by one unit in the last place, where the 12 tight squares against the curve polygons disagreed; 432 of 432 areal cells near a tangent; the arc relate cells unchanged; kernel speed 26 of 26 at parity, contains and covers 1.245 |
| AM10 | MobilityDB #4244, MERGED as `72e109aa22`, found during AM4. The boundary/exterior cell of an area against a linear geometry splits each boundary edge where an edge of the linear geometry crosses it, the linear edge read as the segment or the arc it is (`relate_any_edge_intersection`), before `relate_area_edge_intersection` meets it with the boundary edge, which answers no point for an edge of a linear geometry | the line/area walk of `relate_linear_area`, cell EB | CGAL with exact circular-arc traits judges this head's answers on the arc relate corpora; kernel speed 26 of 26 at parity, the relate cells 1.062 to 4.93 |
| AM11 | MobilityDB #4247, MERGED as `748c3b2b25`, found during AM4. Where a linear geometry meets an area, a stretch of an arc lies on a straight edge of the other nowhere: an arc lies on another only where they lie on one circle (`arc_same_circle`); a piece of an arc of the boundary off every such arc of the line lies outside it, and a piece of an arc of the line off every such arc of the boundary is read by parity (`relate_point_in_area_parity`). A line through a circle of radius 2e-13 related to it as 101FF02F2, and a closed curve against the rectangle pulled into it as 1F21F1FF2 | the line/area walk of `relate_linear_area`, cells EB and BI | CGAL with exact circular-arc traits judges this head's answers on the arc relate corpora; 240 pairs of lines against circles of radius 2^-60 to 2^4 read EB by construction, 240 of 240; kernel speed 26 of 26 at parity |
| AM12 | MobilityDB #4248, MERGED as `131a4a249f`, found during AM4. The portions of a straight edge of an area against a boundary of input segments and arcs are read by the crossings before each along the edge (`relate_area_segm_intervals_exact`): an arc crosses the edge moved an infinitesimal to its left at each exact meeting where it crosses the line (`arcsegm_meet_exact`) and next to an end on the edge by the side it leaves to (`arc_end_side_exact`, `arc_bends_left`). The side of a rectangle crossing a circle twice within 1e-12 of its length was one portion read outside the disc, and the corner of a square just inside a circle was read on it | the area/area walk of `relate_area_edge_intervals`, cells II, IB and BI | CGAL with exact circular-arc traits judges this head's answers on the arc relate corpora; kernel speed 26 of 26 at parity |
| AM13 | MobilityDB #4252, MERGED as `0429c7bebc`, found during AM4. The box of an arc read from its defining points holds every point of it: `arc_edge_hold` grows the box `arc_set_bbox` reads on the rounded centre and radius by the hull `arc_hull_box` sets, or by the whole circle moved out by the bound `coord_few_ulps` gives. Whether an edge of one geometry lies within a surface of the other is read at its start, an input vertex, and whether an edge of one area holds a point of the interior of the other at a point located exactly (`relate_area_edge_inside_area`): the middle of a segment where a double holds it (`relate_middle_exact`), and the middle point defining an arc. The rectangle across the arc through (0 0), (1 1e-9), (2 0) read apart from it, and the rectangle whose bottom is the top of the arc of height 1e-6 read as overlapping it, 2F2F01212 | the relate walks against an arc of a large radius, `relate_area_edge_inside_area` | CGAL with exact circular-arc traits judges this head's answers: 288 of 288 intersects of rectangles against arcs of height 1e-3 to 2^-60 (240 before), 432 of 432 areal cells, the arc relate corpora unchanged; kernel speed 26 of 26 at parity |
| AM14 | MobilityDB #4253, MERGED as `fde3692300`, found during AM13. A geometry that may carry an arc is boxed from its arcs, never by the box stored with it, which a PostGIS host computes on the circumcentre in doubles and on the chord where twice the cross product of an arc lies below 1e-8 (`gserialized_hold_gbox`); `geom_spatialrel`, `geo_magnitude`, the covers of `tpoint_geom_clip` and the distance context of a temporal circular buffer read that box. `geo_equals` refutes an equality where either value may carry an arc by the box of the vertices of each, read in place (`gs_vertex_box`), within a box holding the other. In SQL the rectangle across the arc of height 1e-9 read apart from it, and one arc spelled by two middle points read as unequal to itself | `geom_spatialrel`, `geo_equals`, `geo_magnitude`, `tpoint_geom_clip` covers, the temporal circular buffer distance | 049_geo_funcs on the boxes PostGIS 3.6.4 stores: intersects t, t, f and geoEquals t, t, f; CGAL with exact circular-arc traits agrees with this head on the arc relate corpora; kernel speed 26 of 26 at parity, the equality of the geometry corpus 2.11 |
| AM15 | MobilityDB #4260, MERGED as `a7a49f6bbd`, found during AM14. Where two arcs of distinct circles meet (`relate_arc_arc_points`, which the matrix, the predicates and the overlay of the union read) is read in the unit 2^e of the largest centre or radius, an exact scaling: the rounding bound of the square of the half-chord holds a product of three lengths, which past coordinates of 2^341 turned infinite and read every two secant circles as tangent. Two discs of radius 2^342 whose centres lie a radius apart read as touching (2F2F01212), and their union as the two discs apart | `relate_arc_arc_points` | 049_geo_funcs: the discs of radius 1e104 at 212101212, their union one curve polygon; CGAL with exact circular-arc traits agrees with this head on discs of radius 2^0 to 2^1000, 168 of 168 and 252 of 252, and on the arc relate corpora; kernel speed 26 of 26 at parity. The union pre-check reading `arcarc_intersect_points`, a second solver squaring raw coordinates and wrong from 2^512, is AM16 |
| AM16 | MobilityDB #4270, MERGED as `cf107f9187`, found during AM15. Whether two arcs meet (`arcarc_intersect`, which the overlay of the union reads to find the components that share a point) and the points the clipping of an arc against a geometry cuts at are read from `relate_arc_arc_points`, the one solver of where two arcs meet; the clipping asks `arc_same_circle` whether two arcs lie on one circle. `arcarc_intersect_points`, the second solver, is removed: it read the circles from the squares of the raw centres and radii, which leave the doubles past coordinates of 2^511, and judged concentric and tangent circles against the absolute MEOS_GEOM_TOLERANCE, so past 2^511 the union of two discs whose centres lie a radius apart returned the two discs apart | `arcarc_intersect`, `intervals_from_arc_subject`, `arc_same_circle`, `relate_arc_arc_points` | Two discs of radius 1e155 whose centres lie 1e155 apart read 212101212 and their union one curve polygon (049_geo_funcs); 28 disc pairs from 2^330 to 1e300 read the matrix and the union right; CGAL 168 of 168 intersects and 252 of 252 areal answers on discs of radius 2^k, k from 0 to 1000, and the arc relate corpora (tangent covers, tangent lines, arc ends, tangents, curved witnesses, swept pairs, flat arcs) agree; kernel speed 26 of 26 cells at parity against GEOS called directly |
| AM17 | MobilityDB #4276, MERGED as `a07d506916`, found during AM16. Where two arcs of distinct circles meet (`relate_arc_arc_points`) is decided on their input coordinates: the meetings of the circles within both by `arcarc_meet_exact`, placed by `arcarc_crossings_ival` from the exact terms, and a meeting at an end of either is that end lying on the other (`relate_point_on_edge`); `relate_arc_arc_meets_exact` makes the decision once for the solver and for `relate_edges_meet`. Arcs whose boxes, or whose circles past the bound of the circle each edge carries, lie apart meet nowhere before any exact term; the terms are read in expansions keeping their three largest components, whole expansions where a term is not held within a few units in its last place (`coord_few_ulps`). The clipping of an arc reads a stretch on a line only on an arc of the same circle (`arc_stretch_on_lines`). The circles read from centres and radii rounded from three points each, whose roundings exceed the distance between two circles that nearly coincide, so an arc clipped by an arc of decimal roundings of points of its circle came back whole | `relate_arc_arc_points`, `relate_edges_meet`, `arr_meet_arcs_exact`, `intervals_from_arc_subject` | 049_geo_funcs and meos/test/geo_test.c on the quarter written in decimals; 20 pairs at sizes 2, 2e6, 2e-6 and 2^41 met exactly in 20 (none before), intersects, contains, touches and covers right in 20 (intersects and touches in 10 before), a crossing within 1e-15 of an end included, CGAL 20 of 20 with its controls and the arc relate corpora; kernel speed 26 of 26 cells at parity against GEOS called directly, the curve matrix 1.004, contains 1.034 |
| AM18 | MobilityDB #4287, MERGED as `fa529fa887`, found during AM17. The relate matrix of a linear geometry and another linear or areal one places the ends of the curve on the input coordinates: `relate_point_in_linear` reads a point on an edge as `relate_point_on_edge` reads it, an input vertex on an arc exactly on its circle and within its span; a meeting next to an end is that end only where the end lies on both input curves (`relate_meeting_is_vertex`, a cut segment read as its input segment by `relate_input_edge`), counted among the sorted ends of the line within reach of the meeting (`relate_linear_ends_odd`, shared with `relate_linear_ends_boundary`); an end of a line splits a boundary arc where `relate_point_on_edge` places it. The matrix read an end on an arc, and a meeting at an end, within a tolerance, while the predicates decide them exactly: two arcs of decimal roundings crossing once read 001FF01F2, and a segment starting 1e-16 inside the circle of an arc read FF1FF0102 against it where intersects reads T | `relate_point_in_linear`, `relate_meeting_is_vertex`, `relate_meeting_in_linear`, `relate_linear_ends_odd`, `relate_input_edge`, `relate_linear_linear`, `relate_linear_area` | 049_geo_funcs: the 20 arc pairs of AM17 at sizes 2, 2e6, 2e-6 and 2^41 differ from their exact matrix in none (all 20 before), and the 28 segments from their ends against the arc and its closed area in none of 56; CGAL with exact circular-arc traits agrees with 180 of 180 matrix cells of the arcs (refusing 39 before), 252 of 252 of the segments and arcs, 249 of 249 of the segments and areas, with its accept and refuse controls, and the arc relate corpora; kernel speed 26 of 26 cells at parity against GEOS called directly, cost only, the geometry matrix 1.001 |
| AM19 | MobilityDB #4294, MERGED as `073fb2bcbb`, found during AM18. The relate matrix cuts an edge at each point the other geometry meets it and reads every piece between two consecutive cuts: `relate_add_parameter` holds a parameter once where it is already held, as at a vertex two boundary edges share, and any other, however near, is a cut of its own; `relate_intervals_cover` finds a gap of any length between the stretches covering an edge. Copies of `relate_add_parameter`, `relate_parameter_cmp`, `relate_any_edge_parameter` and `relate_edge_point` on the edges of an area are folded into them. A band of 1e-12 on the parameter, absolute on a quantity relative to the edge, merged the cuts: a segment of length 1e6 across a sliver 5e-7 wide read F01FF0212, and a square whose corner lies inside a circle, crossed 1e-13 of its sides from that corner, read IB F | `relate_add_parameter`, `relate_intervals_cover`, `relate_linear_area_interval`, `relate_area_edge_intervals`, `relate_union_edges`, `relate_comp_covered`, `relate_edges_cover`, `relate_line_piece_on_boundary` | 049_geo_funcs: 15 pairs at edge lengths 1, 1e6 and 2^60 with meetings 5e-13 of the edge apart differ from their exact matrix in none (all 15 before), and the square in the circle reads 212101212, IB 1 in exact rationals; CGAL with exact circular-arc traits agrees with 1620 of 1620 cells of 180 pairs at lengths 1 to 2^60 and widths 1e-14 to 1e-10 (refusing 132 before), with its accept and refuse controls, and the arc matrix and predicate corpora; kernel speed 26 of 26 cells at parity against GEOS called directly, cost only, the geometry matrix 1.002 |
| AM20 | MobilityDB #4295, MERGED as `0f13abdd22`, found during AM19. Two arcs of one circle ending at the points they are defined by meet as their input coordinates say: `relate_arc_point_side` places a point of the circle against an arc by the side of its chord the arc bulges to (`arc_chord_side`, which `arcseg_meet_shared` and `arcarc_meet_exact_ctx` also read), `relate_arcs_overlap` finds a shared stretch where an end of one lies strictly within the other or both share their ends on one side, and `relate_arc_overlap_ranges` cuts an arc at the ends of the other in the order its turn gives, keeping a piece where the arc enters the other (`relate_arc_enters`); the touching arcs meet at the ends of both, and the arc/arc branch of `relate_linear_area_edge_intersection` places the ends exactly. A band of 1e-12 on the parameter merged the ends: two arcs of a circle of radius 1.7e13 sharing a stretch sqrt(250) long read F010F0102 | `relate_arc_point_side`, `relate_arc_enters`, `arc_chord_side`, `relate_arcs_overlap`, `relate_arc_overlap_ranges`, `relate_arc_arc_points`, `relate_linear_area_edge_intersection` | 049_geo_funcs: 6 pairs of arcs through lattice points at radii 1.7e13 to 7e13 differ from their exact matrix in none (5 before); CGAL with exact circular-arc traits agrees with 168 of 168 cells of 24 pairs at N = 2^20 to 2^42 (refusing 5 before), with its accept and refuse controls, and the arc matrix corpora (1620 of 1620 near meetings, 252 of 252 segments and areas, 252 of 252 segments and arcs, 180 of 180 arc pairs) and predicate corpora (swept pairs 5898 of 5898 among them); kernel speed 26 of 26 cells at parity against GEOS called directly, cost only, the geometry matrix 1.001 |
| AM21 | MobilityDB #4321, merged as `61d4638b1b`, from #4292 (the cache of the relationships holds at most 128 MB of edges). An `Edge` holds what every edge reads: its ends, its box, `dx`, `dy`, `length`, `tol` and `etype`, 104 bytes. What only an arc reads (`cx` to `theta1`, `sx` to `ey`, `ccw`, `diameter`, `centred`, `offset`, `side`, `hulled`, `hull`), a segment between tangent points (`from`, `to`) or a cut segment (`cut`, `crossed`, `crosser`) lives in one record the edge points to (`EdgeExt`), the shared read-only record of zeros `EDGE_EXT_NONE` for a straight segment of the input, since a cut segment reads the ends of the input segment it is cut from as an arc reads its input points, so a straight segment of the input takes 112 bytes of the 336 an `Edge` holding every field in place takes, and the cache holds about three times the geometries within its limit | every reader of `Edge` in `geo_funcs.c`, `geo_arrange.c` and `postgis_funcs.c`: the relate walks, the buffer, the distances and the hulls | every relate, buffer and distance corpus answering bit for bit, with CGAL on the arc corpora; kernel speed of the 26 relate, buffer and distance cells against GEOS called directly; the time and memory of the `aContains` queries of MobilityDB #4292 on PostgreSQL 18 |
| AM22 | MobilityDB #4297, MERGED as `7034675833`, found during AM20. An input vertex lies on an arc exactly where its coordinates say so, through `point_on_arc_vertex`, which the scan of the boundary of an area (`relate_point_on_boundary_scan`), the test of a point on an edge (`relate_point_on_edge`) and the ray test of a point in a polygon (`point_in_polygon_impl`) read: on an arc ending at the points it is defined by, a vertex of its circle lies on the arc where it is an end or stands on the side of the chord the arc bulges to (`relate_arc_point_side`); an arc whose ends are constructed, cut or centred reads the angular span its rounded ends bound. A band of 1e-12 radians past the end of the span read a vertex sqrt(250) past the end of an arc of radius 1.7e13 as on it: 0FFFFF102 where it is FF0FFF102 | `point_on_arc_vertex`, `relate_point_on_boundary_scan`, `relate_point_on_edge`, `point_in_polygon_impl` | 049_geo_funcs: 12 pairs of a vertex past the end of an arc of radius 1.7e13 to 7e13 against the arc and its curve polygon, both orders, differ from their exact matrix in none (12 before); CGAL with exact circular-arc traits, reading points against a line or an area, agrees with 864 of 864 cells of 96 pairs at N = 2^20 to 2^42 (840 before), with its accept and refuse controls, and the arc matrix and predicate corpora; kernel speed 26 of 26 cells at parity against GEOS called directly, cost only, the geometry containment 1.02 |
| AM23 | Merged as https://github.com/MobilityDB/MobilityDB/pull/4303 (5e0f4b20e6), found during AM22. Two edges of a curve with arcs, or of two members of a multi-curve, meet only at the input vertices ending both exactly where the number of their meetings, decided on the input coordinates (`arcsegm_meet_exact`, `relate_arc_arc_points`), is no larger than the number of those vertices (`meos_edges_meet_only_at_shared`); a vertex ends an edge where it is one point with an end of it (`relate_vertex_ends_edge` over `relate_points_equal`). The rounded meetings compared with the vertices within the rounding of their coordinates (`relate_same_point`) read a second meeting a hair from a vertex as that vertex: a segment leaving the end of an arc at 2^20 and crossing it again 4.7e-10 away read as simple | `meos_edges_meet_only_at_shared`, `relate_vertex_ends_edge`, `meos_curve_edges_simple`, `meos_curves_meet_at_ends` | 049_geo_funcs rows of curves meeting a hair from a vertex; CGAL with exact circular-arc traits on 180 curves at N = 2^0 to 2^40 (one curve, and the arc and segment as two members), 600 polylines, 757 rings and 3000 multi-lines, each with its accept and refuse controls; the curves with arcs cost 264.7 million instructions against 265.4 million for the rounded comparison |
| AM25 | Closed, nothing to change, found during AM23. The certificate of two neighbouring pieces of a buffer (`cert_neighbours_meet`) compares no rounded point with the vertex they share: two segments are decided by exact orientations (`cert_segs_meet`); a segment and an arc by the exact kind of each meeting (`arcsegm_meet_exact`), a meeting interior to both counting as a second one at once and one at an end placed on that input end itself (`arcsegm_meet_point`, exact since MobilityDB #4242); two arcs by the exact within flags of `arcarc_meet_exact`. The rounded comparison AM23 removes from `meos_curve_edges_simple` has no copy here | `cert_neighbours_meet` | the code of `cert_neighbours_meet`, `arcsegm_meet_point` and `cert_segs_meet` at MobilityDB `d2e61e8117` |
| AM26 | MobilityDB #4310, MERGED as `aabdfef8ea`, found during AM23. A closed member of a multi-curve has no ends, and the meeting of two members once one carries an arc (`meos_curves_meet_at_ends`) takes the ends they share only where neither is closed, read by `meos_curve_edges_closed`, which `meos_curve_edges_simple` reads as well, as `pointarrs_segs_meet_at_ends` refuses a closed polyline; the exact circular-arc judge gives a closed chain no ends as well | `meos_curves_meet_at_ends`, `meos_curve_edges_closed`, `meos_curve_edges_simple` | 049_geo_funcs rows of three closed members, of a circle, an arc closed by a segment and a straight ring, with a line ending where it closes, both orders, and their simple controls; CGAL with exact circular-arc traits on 140 generated closed-member curves and on the 180, 600, 757 and 3000 curves of the simplicity corpora, with their controls |
| AM27 | Merged as https://github.com/MobilityDB/MobilityDB/pull/4305 (624ab0ef9f), found during AM23. The boundary of a linear geometry is read from its endpoints sorted by their coordinates (`RelateLinearEnds`), with a binary search to the first endpoint a point can equal (`relate_sorted_points_from`) and one count of the endpoints meeting a point (`relate_sorted_points_meeting`); a point of a linear geometry in the matrix of a point and a linear geometry, of a linear and an areal geometry and of two linear geometries is placed on that boundary without a scan of every edge; a scan cost the number of edges for every point asked | `relate_sorted_points_from`, `relate_sorted_points_meeting`, `relate_linear_ends_odd`, `relate_point_in_linear`, `relate_linear_linear` | CGAL with exact circular-arc traits on all 21034 decided cells of the 2485 linear pairs of the relate corpus, and on the 406 pairs of lines and multi-lines it decides with the accept and refuse controls of their exact matrices; kernel speed of the route against GEOS called directly on lines and multi-lines 2.946 |
| AM28 | MobilityDB #4306, MERGED as `60f9314711`, found during the witness of the range overlap in `relate_area_edge_intervals`. The relate matrix reads the parameter of a point on an arc through `arc_point_parameter`, which answers the input vertices ending the arc at 0 and 1 exactly, as the ends of a straight edge are, and its own copy `relate_arc_parameter` is removed. Read through the angles, the end of an arc whose ends lie on either side of the line through its centre read a few units in the last place short of 1, so the stretch an arc shares with its own copy on the other boundary left a sliver its midpoint placed inside the other area: a curve polygon of one circle in three arcs related to itself as 21211F2F2 rather than 2FFF1FFF2 | `arc_point_parameter`, `relate_linear_area_edge_intersection` | 049_geo_funcs rows of the unit circle in three arcs against itself and against the same arcs started one arc later; CGAL with exact circular-arc traits on 576 curve polygons of one circle in 3 to 6 arcs, each against itself and the same arcs started later, with the accept and refuse controls of their exact answers, and on the 12880 pairs of the relate corpus |
| AM29 | MobilityDB #4307, MERGED as `0eb1b5c9ac`. The stretch along which an edge of one area boundary runs on an edge of the other is read through `seg_range_overlap`, the range overlap `parseg2d_intersection` and `relate_meeting_in_linear` read, rather than a clamp in `fmin` and `fmax` of its own; the parameters are finite, as every MEOS value is, and on every finite pair the two forms answer the same stretch | `relate_area_edge_intervals` | CGAL with exact circular-arc traits on the 3598 area pairs of the areal corpora and of the relate corpus, and on the 576 curve polygons of one circle in arcs with the accept and refuse controls of their exact answers |
| AM30 | MobilityDB #4308, MERGED as `d2e61e8117`. How far an arc turns and how far a direction stands from its start are read through `arc_span_sweep` and `arc_span_offset` by the fifteen functions of the relate matrix, the buffer, the clip of a temporal point and the lift of ordinates that wrote them out, and `arc_angle_swept` is removed | `relate_edge_point`, `relate_area_edge_interior_point`, `relate_edge_tangent`, `buffer_make_arc`, `buffer_add_arc`, `buffer_areal_representative_point`, `buffer_boundary_representative_point`, `buffer_edge_normals`, `buffer_arcs_equal`, `buffer_arc_parameter`, `buffer_arc_sweep`, `buffer_ring_find_interior_point_edges`, `buffer_arc_signed_area`, `arc_within_closure`, `arc_ordinates_at` | the relate matrices of the 12880 pairs of the relate corpus and the buffers of 712 geometries under three join and end options at two radii identical to the parent's |
| AM31 | MobilityDB #4309, MERGED as `6a74d6cbbf`. Doubles are sorted through one comparator, `float8_qsort_cmp` beside `datum_cmp` in type_util.h: ten comparators of two doubles are removed, `hull_direction_cmp` and `relate_parameter_cmp` among them, and three comparators of a struct by one double field call it on that field | `float8_qsort_cmp`, `relate_interval_cmp`, `relate_member_xmin_cmp`, `tspatialarr_pair_cmp` | the relate matrices of the 12880 pairs of the relate corpus identical to the parent's |
| AM32 | MobilityDB #4311, MERGED as `4d15eca87f`. The side of its chord an arc bulges to is read through `arc_chord_side`, and its sense of travel through `arc_turns_ccw`, both in geo_funcs.h: `arr_arc_ccw` and `arr_arc_side` are removed, `ARCSEG_POLYNOMIALS` forms only the quadratic and the side of the chord P(t) stands on, and every reader of the bulge side or sense of an `Edge` reads the two. Answers identical on 12880 relate rows and 576 circle rows (CGAL agreeing with every one), buffers identical on 712 geometries. |
| AM33 | MobilityDB #4313, MERGED as `b4b85824c2`. Whether three consecutive vertices of a ring or a walk run on along one line is read through `walk_turn_sign` and its dot sign: `buffer_round_walk_offsets`, `buffer_ring_offset_edges`, and `refring_canonicalize`, with `refring_between` removed; `cover_read_ring` keeps its exact closed-segment test through `cover_on_segment`. |
| AM34 | MobilityDB #4315, MERGED as `626a812c2e`. The side of its chord an `ExactArc` bulges to is read through `exact_arc_chord_side` beside `arc_chord_side`: `point_arc_ray_parity`, `arc_circle_point_side` and `tangent_point_round`, while `motion_arc_ray_crosses` and `exact_arc_bound` keep the sign their merged commits wrote (`bfd696f3d3`, `de9bf39a43`); `exact_arc_from_edge` asserts that a half circle it reads turns counterclockwise. |
| AM35 | MobilityDB #4314, MERGED as `c242f85af2`. The sense of a `BufferWalkElem` is read through `buffer_walk_arc_sense` beside it, by `buffer_round_curve_offsets`, `buffer_arc_strip_offsets`, `buffer_curve_ring_right_sense` (twice) and `buffer_curve_ring_sense`. |
| AM36 | Parked with the buffers at extreme coordinates. Past 2^400 `exact_arc_bound` reads no circle in doubles and leaves the centre of the arc at (0, 0), which `tangent_point_round` takes for the centre itself, so the round buffer of a full circle is another shape: `CIRCULARSTRING(1e120 0,5e120 0,1e120 0)` by 1e120 passes through (0, -2e120) instead of (3e120, -3e120) and loses its hole, whereas the same circle at 1e100 is right. At the ends of a half circle the function also takes the normal of the chord, whereas the direction from the centre there runs along the diameter. |
| AM37 | MobilityDB #4322, merged as `252dfbaf6f`, found during AM36. A ray through the point of a centred arc furthest along x, where two pieces of it meet, is read by the half-open rule in `arr_piece_ray`, as at the point furthest along -x, so `arr_ring_within` tells the inner circle of a band from the outer one where the diameter giving the circle runs along x and the ends of both stand at one height; the buffer of a full circle by less than its radius is answered by the arrangement in every direction and at every scale, where the older path answers it empty for a circle of radius 2e-15 | `arr_piece_ray`, read by `arr_ring_within`, `arr_winding_at` and `arr_lines_points` | CGAL (`cgal_buffer_arc`) on 8856 points about 72 full circles at scales 1e-15 to 1e6, diameters along both axes and across them |
| AM24 | Merged as https://github.com/MobilityDB/MobilityDB/pull/4301 (041b35e041), found during AM23, which it comes before. The simplicity of a polyline, of a multi-line, of a curve with arcs and of two members of a multi-curve asks a pair of segments or edges only where their boxes meet, through the sweep of the arrangement (`arr_box_pairs` over `arr_box`, declared in `geo_arrange.h`); the segments of every line of a multi-line are swept together, and a multi-curve whose members are all straight is asked as the multi-line it is, on its input points. Two segments following one another meet beyond their shared point only where the walk turns back there (`walk_turn_sign`, which answers two segments on their input coordinates). Asking every pair cost the square of their count: `isSimple` on natural rings cut into two members read 0.008 of the speed of `GEOSisSimple`; the rounded meeting test of two straight members (`relate_same_point`) read members crossing 2^-52 before ends a unit in the last place apart as meeting at their ends | `arr_box_pairs`, `pointarrs_are_simple`, `pointarr_segs_apart`, `pointarrs_segs_meet_at_ends`, `seg2d_consecutive_meet`, `walk_turn_sign`, `meos_curve_edges_simple`, `meos_curves_meet_at_ends` | CGAL with exact circular-arc traits on the answers, each corpus with its accept and refuse controls: 60 multi-curves of straight members meeting a few units in the last place from their ends, the 600 polylines of the simplicity of a temporal point, 757 natural rings, 3000 natural multi-lines; kernel speed of the route against GEOS called directly on segment inputs: rings 1.045, multi-lines 1.404 |
| TM1 | One microsecond search: one side function and one clamp of the estimate for `linear_cross_offset`, `grid_sign_last` / `grid_sign_first` and `dggs_geodetic_edge_offset`, and `linear_crossing_nearest` on the same search over half microseconds | every dated bound | every corpus that dates a bound, answers bit for bit |
| TM2 | MobilityDB #3985, merged as `123cb0fcd0`. One dating rule for a within period, the region rule: it holds exactly the whole microseconds at which the two are within, a crossing dated by the first microsecond within where it enters and the last where it leaves, through one function (`grid_sign_within`) that `grid_sign_first` / `grid_sign_last`, the walk on the sphere and the spheroid read; a returned crossing instant keeps the nearest microsecond | every within form: the point, segment and arc engines, the temporal circular buffer and rigid geometry through them, the temporal geography point on the sphere and the spheroid | the C4 corpora under judges dating by the region rule, and a geodetic judge (`cgal_geowithin_judge`) of points on the equator or one meridian, whose sphere rows are its witness |
| TM5 | MobilityDB #4106 (OPEN at `f2e84b11ee` on master `58e214d216`, six commits: the helpers of the exact tiers, the walk engine, the speed of the sphere walk, the exact spheroid answer, the speed of the spheroid walk and the one set of helpers of the bounded values, MobilityDB #4162, #4170, #4171 and #4173 folded into it; TAKEN by the session of ED41 on DESKTOP-B8RRPID). The spheroid's within decision exact, as the sphere's is: the geodesic distance of Karney's inverse problem between the positions on the great circles of the segments, decided on bounded doubles, where they leave a microsecond open on bounded pairs of doubles (`geog_spheroid_dwithin_at_dd`), and where those do on exact intervals (`geog_spheroid_dwithin_at_wide`), the walks on the sphere and on the spheroid both nodes of the one within walk `dwithin_walk` of `geo_funcs.c` (MobilityDB #4162 folded into it), each crossing dated through `grid_sign_within`; a segment between antipodal positions refused, decided exactly (`lonlat_same_position`) | the temporal geography point on the spheroid | `spheroid_within_unit`, 600 rows judged by the CGAL equator judge and the Arb judge: 600 right, none refused (64 wrong on master); CGAL agrees with all 443 answers of the sphere corpus and all 157 of the spheroid on the equator (144 on master); kernel speed against `lwgeom_distance_spheroid` called directly, 40 rows per cell, on the spheroid 0.064 where the two meet, 3.120 far apart and 0.087 on long segments, on the sphere 0.210, 1.064 and 0.282; against master `1bd87876b6`, whose temporal within decides in doubles and is wrong on those 64 rows, the walk takes 8.1, 243 and 8.5 times fewer instructions on the spheroid and 5.3, 6.3 and 4.5 times fewer on the sphere ([The within walk of two geography points](#49-the-within-walk-of-two-geography-points)); each commit measured against its parent, no cell falling beyond noise, the criterion its draft line states, with the caps of exact dating: at most 0.36 on the spheroid where the two meet (64 crossings dated by two certified geodesics each) and at most 0.70 on the sphere (the assembly of the result); its redundancy audit holds no duplicate among its 145 symbols |
| TM3 | One time form: the two points at integer instants read as a segment of `D` microseconds | the 4 continuous-time functions | the nearest-approach corpora |
| TM4 | One polynomial grid: the quadratic of the point engine (`DWithinGrid`, `dwithin_grid_sign`) read as the degree-2 case of the polynomials and Sturm chains of the arc periods (MobilityDB #3981) | the periods within a distance | the C4 corpora, and their speed |

### 4.9 The within walk of two geography points

The speed of the temporal within of TM5 is read against two references, which answer two questions.

- **liblwgeom** (`lwgeom_distance_spheroid` on the trajectory, called directly) is the reference of the geodetic
  operations: it provides their primitives. It answers whether the point is ever within the distance, not when, so a
  temporal within below it is not slower at the same task.
- **Master** answers the same question, and states what a user gains or loses with the change. It is a reference of
  speed alone: its answer is wrong on 64 of the 600 judged rows of the spheroid, so no answer is judged against it.

Callgrind instructions of one pass over 40 rows (`tm5/speed` of the oracle kit), on master `1bd87876b6` and with the
five commits of MobilityDB #4106 merged into it:

| Surface | Rows | master | #4106 | times fewer | liblwgeom | #4106 against liblwgeom |
|---|---|---|---|---|---|---|
| spheroid | where the two meet | 57,967,852 | 7,165,521 | 8.1 | 422,319 | 0.059 |
| spheroid | far apart | 41,313,009 | 169,688 | 243 | 575,190 | 3.390 |
| spheroid | long segments | 44,954,353 | 5,285,016 | 8.5 | 515,072 | 0.097 |
| sphere | where the two meet | 4,468,930 | 837,517 | 5.3 | 244,182 | 0.292 |
| sphere | far apart | 1,076,698 | 169,928 | 6.3 | 246,725 | 1.452 |
| sphere | long segments | 2,886,784 | 641,256 | 4.5 | 250,796 | 0.391 |

The last column is the speed against liblwgeom, above 1 where the walk takes fewer instructions. The ever within of the
same rows (`edwithin_tgeo_geo`) does not read the walk, and takes the same instructions on both builds within 40.

## 5. The rule

**One machinery per need.** A new exact question is written on what the arithmetic layer
holds:

1. **Its sign is an expression of the input doubles, written once**, and the one ladder reads it
   in every tier. A question restates its value per tier only in its tier 0, where an inline
   filter specific to it is the hot path.
2. **Every sign has every tier.** Tier 0 or 1 decides most calls, tier 2 keeps ties off tier 3,
   and tier 3 makes it exact for every finite input. A sign missing a tier is a gap of this
   layer, closed here and not in the predicate.
3. **One type per tier**: one bounded value in doubles, one pair of doubles, one expansion with
   its arena, one wide number.
4. **One search for the nearest double**, reading any exact side.
5. **A question an algorithm needs and the layer lacks is added to the layer**, as a sign of the
   arithmetic, with its tiers, where every other algorithm reaches it.

Section 7 merges the machinery of Section 4 into this one, a step per pull request.

### 5.1 The three entry points of a temporal segment

The same rule holds one level up, where a temporal value meets time. Every exact question a
lifted function asks of a linear segment, against a value or against another segment, is one of
three, each written once per base type (the owner, 2026-11-13: "with location, interpolate and
dwithin exact for each base type the other exactness follow"):

1. **Locate**: whether, and at which parameter, a segment takes a value or meets another
   segment. The crossings of `=`, `<` and `>`, the restriction to a value and ever/always equal
   are read from it. For one coordinate it is the sign of the gap at an instant, a cross product
   of the doubles (EXACT-CROSSINGS.md, #3640). For several coordinates every pair of moving
   coordinates is collinear in its projection, `cross_product_sign` on the doubles, a coordinate
   that does not move equals the value exactly, and the crossing is then the one-coordinate
   crossing of the coordinate that moves most. Two segments meet where the differences of their
   ends are collinear, the same cross product. No ratio is compared against a band.
2. **Interpolate**: the value at an instant, the double nearest the exact value there. It is
   output only: no question is decided on a value it returns (the continuous-time rule).
3. **Dwithin**: whether two values lie within a distance at an instant, a sign of degree 2 in
   time, against a value, another segment or a geometry. `tDwithin`, ever/always dwithin, the
   kinks of a distance and the nearest approach (where the derivative of the squared distance,
   linear in time, crosses 0) are read from it, and a spatial relationship of a moving point
   with a geometry is its case at distance 0.

**Under all three, one dating**: a crossing is dated by the microsecond nearest it, found by
exact signs, a tie going to the even microsecond (EXACT-CROSSINGS.md, Section 9). The search
reads any exact sign at an instant, so a crossing found by locate and the same crossing found by
dwithin are dated alike, which EXACT-CROSSINGS.md Section 4 measures as the condition for the
forms of one crossing to agree.

What does not reduce to them keeps the same shape on its own arithmetic: a geodetic segment
(great circles), a 3D pose (SLERP), and the unary functions (`exp`, `sin`), each a sign at an
instant, exact where it is algebraic, within the band of its rounding where it is transcendental,
and dated by the same search.

The inventory on master `69eeb91c37`:

| Base type | Locate | Interpolate | Dwithin |
|---|---|---|---|
| float | `floatsegm_locate`: band, a fraction within 1e-6 of 0 or 1 is read as none; #3640 makes it the exact side and crossing (draft, the parity rule) | `floatsegm_interpolate`: the ratio and the value each rounded | not a primitive: the locate of `v - d` and `v + d` |
| planar point (2D, 3D) | `pointsegm_locate`: band, the closest point is constructed and accepted within 1e-6 | `pointsegm_interpolate`, per coordinate as float | `point_motion_dwithin_period_exact`, `point_motion_dwithin_at_exact`: exact, shared with the circular buffer; `tpointsegm_tdwithin_turnpt` keeps a band, `fabsl(t7 - t8) < MEOS_EPSILON`; against a geometry, `tpoint_linear_dwithin_geom` over its edges |
| geodetic point | `pointsegm_locate` on the sphere: band | `interpolate_point4d_spheroid` at a ratio in doubles | `tdwithin_tgeogpoint_geogpoint`, `tdwithin_tgeogpoint_geog`: its own walk on the spheroid |
| circular buffer | `cbuffersegm_locate`: serializes the centres and calls `pointsegm_locate`, then matches the ratio of the radius within 1e-6 | `cbuffersegm_interpolate` | `tcbuffersegm_tdwithin_turnpt`, `tcbuffersegm_tdwithin_at`: the shared exact kernel |
| network point | `npointsegm_locate`: band, a fraction within 1e-6 of 0 or 1 | `npointsegm_interpolate` on the position | through the geometry of the route, `edwithin_tgeo_tgeo` |
| 2D pose | `posesegm_locate`: the point's band, then the ratio of the angle matched within 1e-6; each link of a chain alike (`posechain.c`) | `posesegm_interpolate`: no turn below 1e-6 on master, exact in C11 | through the position |
| 3D pose | `posesegm_locate`: SLERP inverted by `acos`, matched within 1e-6 | SLERP | through the position |
| rigid geometry | not a primitive: its value is its pose's | the pose's | `trgeometry_dwithin_interval`, the distance motion of its poses |

The cells that hold a band are the work: locate for every type, the turning point of the planar
dwithin, and the interpolations, which round the ratio before the value. Dwithin is already one
kernel for the planar point and the circular buffer. The order follows Section 7: the
one-coordinate crossing and its dating (#3640) first, then the locate of several coordinates on
it, for the callers that locate a value they are given, classified call site by call site; a
caller locating a point MEOS constructs keeps its path until it stops constructing it.

## 6. The seam at the user entries

A user entry checks its arguments and calls the engine once: `geom_dwithin3d` validates its
operands, dispatches by dimension and type, and asks `geom_dwithin3d_faces` or the distance walk
for the answer. Kept that way, the engine behind the entries can change without changing any
entry or any caller.

- **What the seam allows.** Another geometry library behind the same entries, such as a build
  that answers through GEOS or CGAL, needs only the engine calls replaced. Its answers would
  differ where the libraries differ: MEOS answers the double nearest the exact value and reads
  circular arcs and faces in 3D as they are, which GEOS does not.
- **What is decided.** No such build is planned. Once every entry answers natively, GEOS leaves
  the shipped library and stays the witness of the tests where straight segments are compared;
  on master MEOS links no GEOS, and the stand-in header `meos/include/geos-none/geos_c.h` is
  all that remains of it.
- **What the seam asks.** An entry holds no geometry of its own: no walk, no sign, no loop over
  points. The entries of `postgis_funcs.c` are kept to that.

## 7. Plan

Each step is one pull request, judged as every pull request of these notes is: CGAL on the
head's answers, and the speed cells of every operation it touches, measured against GEOS called
directly.

### Order of the work

The consolidation comes before any new speed: a mechanism added for one question waits until the
layer holds it for every question. The phases, each a series of pull requests:

1. **The tolerances beside exact signs (C1 to C6).** Each question of Section 4.7 that keeps a
   tolerant route beside an exact one is answered by the exact one: relate's segment-arc crossing
   `arcsegm_cross` by the exact arc meetings (C1, #3567, merged) and its arc-arc crossing
   `arcarc_cross` likewise (C6, #3595, merged), the ray casts in
   doubles (`dist_poly_seg_raycross`, `pip_point_in_ring`, the `inside` of
   `tcbuffer_disc_boundary_sign`) by `point_in_rings_exact` and `point_arc_ray_parity` (C2,
   #3575, merged), the ring
   area in doubles of the buffer by `ring_area_sign` and `ring_encloses_no_area` (C3, #3820, merged), the within-times of a moving
   disc in `tcbuffer_region_within_roots` by `point_motion_dwithin_period_exact` (C4, #3588,
   merged, for a geometry of segments; the engine,
   `motion_edges_dwithin_periods`, reads the R-tree candidates of each segment through filters
   in doubles before its exact signs, #3941; a geometry carrying an arc, of a line or bounding an
   area, is MobilityDB #3981, merged as `bfd696f3d3`: an arc gives the periods of its two ends and, on the wedge of
   the arc, those of the band `|c(t) - O| = R +- (r(t) + d)`, the quartic
   `(s - R^2 - L^2)^2 - 4 R^2 L^2` whose roots a Sturm chain places in whole microseconds, and
   the ray parity of the gaps crosses an arc by its chord and the part of the disc it cuts off;
   the routes in doubles it replaces answer 14 of 42 closed-form checks wrongly at 2^-30 and
   2^-40, and CGAL with exact square roots agrees with every period it answers on 300 random
   arcs, 100 dyadic refuters, 52 rows of sub-microsecond periods, whole circles and the scales
   2^+-150, and 110 areas arcs bound, where the routes in doubles agree on 176, 64 and 62), and
   `seg2d_side` by
   `cross_product_sign` (C5, #3593, merged). These change answers, where the tolerance answers
   wrongly, so each comes with a witness CGAL judges. Relate on arcs near an end
   (#3598, merged): whether two boundary edges meet is decided by
   `arcsegm_meet_exact` and `arcarc_meet_exact`, the latter reading its signs in doubles
   carrying a bound on their error first, and the start of
   an uncut edge standing outside the other area is read exactly where the boundary walk skips an
   interval narrower than its band; on 396 pairs of curve polygons whose arcs cross or miss
   2^-38 to 2^-50 of the radius from an end, intersects agrees with CGAL on 396 of 396 (370
   before) and the areal relationships on 1188 of 1188 (1126 before), every relate cell at
   parity. MobilityDB #3984, merged as `6943fb2f3f`, reads the portions of a straight area edge against a straight
   other boundary from its crossings, in place of the parameters `relate_area_edge_intervals`
   merged within `MEOS_GEOM_TOLERANCE`: each crossing is a sign of the input doubles, ordered as
   the arrangement orders the points of the line of an edge (`arr_line_order`, the intervals of
   `arr_segment_position` and `arr_cross_ivals`, then the exact predicates), so no portion is
   dropped for its width; arcs and the pieces cut at a crossing no double holds keep the split
   parameters. CGAL agrees with every answer of its head on the five witnesses of its manifest,
   and every relate cell is at parity.
2. **The duplicates of one contract (C7 onwards).** The functions Section 4.6 shows answering the
   survivor's contract become calls to it, one question per pull request, each proven by a
   differential: `certa_sum2_sign` and the sign of
   `cert_arc_minor` (to `cross_product_sign`, the cross product of (a, c) and (-d, b): C7,
   #3603, merged, its differential 1960 rows, the two agreeing with
   `cross_product_sign` between 2^-300 and 2^300 and answering 0 for 1 or -1 on 580 and 400 rows
   beyond, where a product of the ladder leaves the doubles), `triple_product_sign` and `dot_product_sign` (to
   `vector_triple_sign` and `point_segment_dot_sign_inputs`: C8, #3624, merged, its differential 3200
   rows, the two agreeing between 2^-300 and 2^320, the unit sphere of the cell walks included, and
   answering 0 for 1 or -1 on 310 and 310 rows at 2^+-580 and beyond and on subnormal coordinates;
   its differential found `ddb_cross3` reading two equal infinite products as an exact zero, fixed
   first by #3617, merged), `certa_longer` and
   `centred_circle_side` (to `point_within_distance_sign`, the sign of `|p - q|^2 - d^2`: C9, #3630, merged, its
   differential 1240 rows, the two agreeing between 2^-300 and 2^300 and answering wrongly on 206
   and 400 rows at 2^+-600 and beyond and on subnormal differences), `cert_point_seg_far_exact`
   and `cert_point_seg_far_slow` (to `point_segment_offset_sign`: C10, #3631, merged, its differential 975 rows,
   the former answering within for farther on 184 rows from 2^+-300 on, where its product of four
   differences leaves the doubles, at the same cost on the buffer). `point_segm_within` keeps its
   filter in front of `point_segment_offset_sign`: the filter never answers wrongly on the 975 rows
   and decides most of them, and without it the distances to an arc cost 1.26 times as many
   instructions, so it is a tier of the survivor, not a second evaluation.
   Where the duplicate is exact in a narrower range than its survivor, the merge changes answers
   outside that range only, as EA1 finds for the polynomial ladder.
3. **One convention.** One meaning of "undecided" inside the layer (2) and one answer outside it
   (-1, 0, 1); one sense per question (`arc_circle_side` and `point_arc_circle_side_pred` take the
   sense of `incircle_sign`: #3632, merged, its readers in the clip engine, the arrangement and
   `point_arc_ray_parity` reading that sense, 49,608 queries answering alike with and without it,
   and the arc relate oracle in CGAL agreeing on 38,584 pairs of a curve polygon and a point); one
   rule for a segment of no length (a point, as `wide_segment_meet` reads it; `linesegm_intersect`
   lets a first segment of no length meet nothing, which no public answer shows in either order, so
   its callers are measured first: reading it as a point there leaves the clip engine emitting
   pieces of no length in a difference, so that rule changes only with the clip's reading of a
   point edge; the measuring found that a ring repeating a vertex made relate read two equal
   areas as neither containing nor covering each other, every natural area of the speed cells
   failing against itself written with a vertex repeated, which #3655, merged, fixes in the boundary walk,
   CGAL agreeing on those 384 pairs); one angular origin, which the measuring settles as two
   questions, not one: the hull walks from (0, -1) because that origin puts the start of its
   output ring where GEOS 3.14 puts it (the same ring, vertex for vertex, on the hulls of
   `MULTIPOINT((3 1),(0 2),(1 0),(4 3),(2 4),(1 3))` and of a square with a point inside), while
   the turn of edges orders directions from +x inside the engine and reaches no output, so
   neither moves. Each is a pull request touching every
   caller of what it changes. The two digits of `point_motion_dwithin_period_filter` (1 for the
   whole segment, 2 for an instant, the reverse of `point_motion_dwithin_period_exact`) are read
   right by every caller and keep -1 for "undecided": the rule, read off the census of the 76
   functions that may leave an answer undecided, is that a SIGN (-1, 0, 1) spells it 2, and an
   ENUMERATION (the 1/0 of the motion filters, the 0/1/2 of the period filter) a value no answer
   takes. The sign filters that spelled it 0, the same digit as an exact zero
   (`polynomial_sign_filter` and `polynomial_sign_pairs`, the two offset filter signs,
   `incircle_sign_filter`, `point_segm_within_filter`), spell it 2 in #3647, merged, their 15 readers
   with them, the six signs of the within-distance of a moving disc dropping their hand
   translation of 0 into 2; 5,015 differential rows answer alike with and without it, and CGAL
   agrees on the buffer witness (1313) and the arc relate pairs (38,584). The others conform:
   `hull_passes_filter` answers 0 or 1, 2 where not told and 3 where one of its four signs is
   not told, and `arr_offsets_meet` returns the count of meetings `towerseg_meet` returns, -1
   where the segments run along each other (an answer) and -2 where not told, both enumerations
   with values no answer takes; the boolean filters are one-sided certificates, true where proven
   and false where not, with no third answer to spell. The meaning of "undecided" is one.
   C11, after the conventions: the turn of a pose segment in 2D, read as no turn where
   `fabs(theta_delta) < MEOS_EPSILON` in `posesegm_interpolate`, is an exact sign, as C1-C6 read
   their tolerances (EXACT-POSE.md P1): `theta_delta == 0`, since the difference of two distinct
   doubles is never 0, the comparison `posesegm_locate` already makes (#3663, merged). A corpus of 60,000
   segments turning by 1e-15 to 1e-5 measures it (`~/claude-kits/oracle-kit`, `pose_turn_corpus.c`):
   every turn of 1e-6 or less (`MEOS_EPSILON` is 1e-6) kept the start angle, 44,894 rows, and
   44,809 interpolated poses were not located on their own segment. After it 22,460 are still not
   located, every one a turn under 1e-9, and rightly so: a constructed pose is rounded, so whether it
   lies on its own segment has the exact answer no, and the corpus's located column asked that
   question. The next step, decided by the owner on 2026-11-13 ("go with the exact 2D locate after
   C11"), is the locate itself: a 2D pose segment is a line in (x, y, theta) along which continuous
   time moves linearly, and a pose lies on it where one t answers every coordinate. The parameters
   of the coordinates that move are compared exactly, as signs of cross products of the input
   doubles; a coordinate that does not move equals the pose's exactly; and the common t lies in
   [0, 1]. The `MEOS_EPSILON` within which `posesegm_locate`, and `posechain` per link, match the
   ratio of the angle to the ratio of the position goes. Its witness: poses exactly on the line
   are found, and the same poses one ulp off in any coordinate are not, judged by CGAL's exact
   kernel on the doubles (collinearity in each projection), never by master. The same exact helper serves every caller of the 2D locate that asks
   about a value it is given, classified call site by call site (the owner, 2026-11-13, "go with
   your recommendation"): the 2D pose and each link of a pose chain, the planar temporal point
   restricted to a value, the position of a circular buffer; a caller locating a point MEOS
   constructs, and `datumsegm_locate` until its callers are read, keep their path and are the
   step after. A turn past pi is read on the unwrapped angle the interpolation
   computes. A 3D pose is located by the same rule (the owner, 2026-11-29: "yes continue as you
   suggested"), as [Temporal poses and pose chains](EXACT-POSE.md) P6 states it.
   The 2D pose is #3989, merged as `6e2321b59b`: its position is located by `pointsegm_meet_coord`, the test a
   temporal point already passes, and its angle at the ratio of the position by
   `cross_product_sign`, the turn decided on the double difference of the angles and read
   exactly only at +-`M_PI`; a pose MEOS interpolates lies on its segment only where rounding
   leaves it there, as an interpolated point does (the owner, 2026-11-29: one rule for points and
   poses); the dimension of a temporal pose and a pose is stated at the public entries, so the
   locate asserts. CGAL agrees on 1695 of 1695 rows; the locate runs at 0.337 and 0.430 of
   `GEOSIntersects` on its position (GEOS 3.14). Read call site by call site, the planar point and
   the circular buffer already decide a value they are given by their exact crossings
   (`tgeompointsegm_crossing`, `tcbuffersegm_crossing`) ahead of `datumsegm_locate`, and
   `pointsegm_locate` dates points MEOS constructs in the same call. The network point follows
   as its own change, #3990, merged as `3d90ce59b9`: `tfloatsegm_crossing` on the positions,
   `npointsegm_locate` and its 1e-6 band gone, CGAL 3000 of 3000. The 3D pose follows (EXACT-POSE.md P6), and
   `tposesegm_intersection_value` is declared and never called.
   C12, the division of a temporal number or a raster by a number, refused a divisor where
   `fabs(d) < MEOS_EPSILON` in `arithop_tnumber_number` and `raster_arithop`, and refuses it where
   `d == 0.0`, as the division by a temporal number, that of a pixel by a pixel and `float8_div`
   already did, a quotient past the largest double raising its overflow in `float8_div`: branch
   `fix/tnumber-division-exact-zero`, MobilityDB #4127, merged as `580789ab30`, rewriting `7f8831d8e6` by the owner's leave
   (2026-12-11), its witnesses `tfloat / 1e-10`, `tfloat / 2^-20` and a raster divided by 0.5e-6,
   each refused before.
4. **One arithmetic (EA1, EA4 to EA8, EA10, EA11).** One ladder, one pair type, one wide number, one
   search, every sign with every tier; then one arc model and one time model, each merge after a
   differential (Section 4.8, rows AM1 to AM4 and TM1 to TM5; TM2 dates a within period by the region
   rule, the owner's ruling of 2026-11-28); then the double nearest a transcendental value (EA8), read by
   the one search;
   then the near contacts of a turning body decided on the operands placed by the exact poses
   (EA11, the shared layer's step that the walk of the rigid geometry distance reads), on EA8's
   sine and cosine read in radians, its witness stated with the step.
5. **The arithmetic in its own file (EA3)**, moved in the shape the merges give it, so that each
   function moves once. The signs on coordinates shifted by multiples of 360 (EA9, #3577, merged) come
   ahead of it, in `geo_funcs.c`, since the cell walks read them, and EA3 moves them with the rest.

MobilityDB #3484 and EA2, its tier for the signs of degree six, come after: EA1 shows that no tier
of the engine brings a tie of degree six near the cost of lwgeom's answer to a row, so its speed
gate rests on the route it takes, not on a tier.

### EA1. Which ladder is the one ladder

The expression ladder and the polynomial ladder each answer what the other answers; one of them
is kept. The step measures the cost of one sign read both ways, on the same inputs, before
anything moves:

- `segment_square_cmp`, a degree-six polynomial on the polynomial ladder, written as a
  `TowerPred`;
- `plane_point_offset_sign`, written both ways, on the ties of "refuters at".

The expression ladder is the proposal, being the general one, provided its cost per sign is at
most that of the polynomial ladder. Two of its costs the polynomial ladder does not have: every
`tx_*` operation branches on the tier of its context, and `tower_pred_run` evaluates the whole
question again in each tier it reaches, where the polynomial ladder forms its terms once. Whether
they matter on a short sign is what the measurement decides. The ladder kept takes a
name of the arithmetic, not of the towers it first served.

**The measurement.** Every call the speed cells make to `polynomial_sign_exact` and to
`plane_point_offset_sign` on master `a4ac8e7b92` is recorded by a shim preloaded ahead of
`libmeos` (both are reached through its PLT), then answered by each form of its sign in a pass
of its own under callgrind. The forms, added to a measurement build only:

- the polynomial ladder itself (`polynomial_sign_exact`), and the same terms on the expression
  ladder (`tower_pred_run` over the terms);
- for `plane_point_offset_sign`: the function (`DDBound`, then `WideDyadic`), its value on the
  expression ladder with the normal formed once, and its value expanded into 45 terms of degree
  six on the polynomial ladder;
- each question's own first tiers (`polynomial_sign_filter`, or the `DDBound` tier of the
  function) ahead of the expression ladder from its expansions on, the shape EA2 gives a sign.

Calls recorded: buffer of the natural areas at distance 1 (716 polynomials), the enclosing circle
of regular polygons (936), the face corpora of ED24 at the distance (40 polynomials and 11 009
calls of `plane_point_offset_sign`), the refuting rows of ED21 (14). The union, relate and
curve-distance cells make neither call.

| Question | Calls | Polynomial ladder | Expression ladder | Own first tiers, then expression ladder |
|---|---|---|---|---|
| polynomials of the buffer | 716 | 459 | 1 812 | 455 |
| polynomials of the circle | 932 | 4 211 | 8 426 | 4 205 |
| polynomials of the circle, ties | 4 | 9 180 | 18 997 | 15 634 |
| polynomials of the faces, ties | 8 | 31 438 | 62 423 | 54 035 |
| polynomials of ED21, ties | 6 | 10 410 | 6 953 | 19 356 |

Instructions per call. A tie is a call whose exact sign is 0.

| `plane_point_offset_sign` | Calls | The function | Expression ladder, normal formed once | Own `DDBound` tier, then expression ladder | 45 terms on the polynomial ladder |
|---|---|---|---|---|---|
| refuting faces, ties | 104 | 12 877 | 10 212 | 14 626 | 84 524, 50 calls answered 0 for -1 |
| refuting faces, others | 124 | 5 929 | 13 498 | 12 037 | 44 079 |
| random faces | 2 991 | 2 109 | 1 691 | 2 050 | 9 593 |
| real faces | 7 790 | 1 376 | 1 669 | 1 327 | 8 663 |

What it shows:

1. **The expression ladder is exact unaided; the polynomial ladder is not.** Every form on the
   expression ladder agrees with the function on all 11 009 calls and with the polynomial
   ladder on all 1 706 polynomials. The 45-term form answers 0 for -1 on the 50 calls asked at
   the least subnormal distance, where `d^2` underflows in the expansions: the polynomial ladder
   is exact only where its caller keeps the range, as `segment_square_least` does before
   choosing `polynomial_sign_wide`.
2. **How a question is written costs more than which ladder reads it.** Expanded into monomials,
   `plane_point_offset_sign` costs 4 to 7 times the function; written with its normal formed
   once, on the expression ladder, 0.79 to 1.21 times it on the ties, the random and the real
   faces.
3. **On the same terms, the polynomial ladder is the cheaper.** The expression ladder costs 2.0
   to 4.1 times it where the first tiers decide; with the question's own first tiers ahead of
   it, the two cost the same there. On the ties the expression ladder from its expansions on
   costs 1.5 to 1.9 times the polynomial ladder's expansions on the stack.
4. **No tier 2 of the engine brings a tie of degree six near lwgeom's cost of a row** (about
   5.2K instructions on the face corpus): a tie costs 10 to 15K on every form.

The condition of the proposal is not met as it stands: the expression ladder is the one way to
write a question (results 1 and 2), and its tiers past the first cost more than the polynomial
ladder's (result 3).

**The expansions of the expression ladder, rebuilt.** Branch `perf/expansions-kept-compressed`
forms each sum and product of `arcseg_x_add` and `arcseg_x_mul` in the room past the arena's live
values and keeps only its compressed result (`arcseg_arena_room`, `arcseg_arena_keep`), as
`polynomial_sign_stack` lays out a term. On the same recorded calls every pass that reaches the
expansions costs 0.90 to 0.98 of master's, every other pass is unchanged, and every form agrees.
What remains between the two ladders on the ties is the work of `arcseg_x_mul` around each
product, about 112 instructions of its own (the operands and result copied by value, the checks of
an unsafe or wide arena, the range of the components), which a tie of about 168 products turns
into the whole gap. Handing the operands by address through an inline form and reading the range in
one comparison saves 0.6 to 2% more, the copy moving to the caller: not kept. The range checks are
what makes the expression ladder exact unaided, so the gap is their price.

**Decided (the owner, 2026-11-13):** the expression ladder is the one ladder, with
each question's own first tier ahead of it, which costs as the polynomial ladder where the first
tiers decide; a tie costs about 1.5 times the polynomial ladder's, and is exact for every finite
double.

**The build, in three steps.** First, the expansions kept compressed, merged as #3700
(`e69bcee29c` on master; its receipts strict CI, cppcheck, valgrind, smoke, the oracle on the curve polygons
and points at 2^0, 2^-300 and 2^300 and the buffer of 172 natural areas, and speed, 25 of the 26
cells at parity as on EA5); `arcseg_arena_room` takes a constant arena and answers whether the
room fits, each caller taking the room from its own arena. Second, the polynomial ladder past its
filters: its 51 calls of `polynomial_sign_exact` and one of `polynomial_sign_wide` in 26
functions (master `23f24644e0`) all reach two functions, so those two move and the callers stay.
`polynomial_sign_exact` keeps `polynomial_sign_filter` and reads the expression ladder from its
expansions on (`polynomial_sign_pred`, run by `tower_pred_run_expansions`, the tail
`tower_pred_run` shares), each sum formed when a term first reads it, and is exact for any
finite sums; `polynomial_sign_stack`, the evaluation on the heap and `polynomial_sign_wide`
leave, `segment_square_least` holding its sums unscaled where scaling loses bits. Measured
(branch `meas/ea1-poly-differential`): master's form and this one answer alike on the 104 043
calls of the unit tests, the dwithin walk, the S2 covers and the buffers; on 100 000
polynomials in sums from 2^-1000 to 2^1000, a third of them ties and a third one unit off one,
GMP agrees with this one on every polynomial and with master's on 59 211, master's failing
only where a product leaves its range (none to 2^20, 66 of 50 000 to 2^100). A call costs
441 to 435 instructions on the buffer, where the filters decide, 2664 to 3938 on the S2 corners
and 935 to 1279 on the dwithin walk, which reach the expansions. It is merged as #3709 (`fc64ae3893` on master), its
receipts strict CI, cppcheck, valgrind, smoke, the oracle (18 CGAL witnesses) and speed, 25 of
the 26 cells at parity as on EA5; strict CI's `meos/test` step found that the first form of the
predicate read sums its caller leaves unset, and the predicate forms a sum only when a term
reads it. Third, the ladder kept takes a name of the arithmetic: `Dyadic`, decided by the owner
on 2026-11-15, since every value it holds, at every tier, is a dyadic rational. The ladder's
context, value, operations and runner and the wide number are `DyadicCtx`, `DyadicX` and its
`dx_*` operations, `DyadicPred`, `dyadic_pred_run` and `dyadic_ctx_*`, `DyadicWide`,
`DyadicWideArena`, `DyadicWideMark` and `dyadic_wide_*`, and `polynomial_sign_dyadic`, in
place of `TowerCtx`, `TowerX`, `tx_*`, `TowerPred`, `tower_pred_run`, `tower_ctx_*`,
`TowerWide`, `TowerWideArena`, `TowerWideMark`, `tower_wide_*` and `polynomial_sign_tower`,
the names this document reads elsewhere. The names of a tower of quadratic extensions, whose
numbers the arithmetic computes (`Tower`, `TowerNum`, `TowerPoint`, `TowerArc`, `TowerMeet`,
`tower_*_k`, `tower_f_*`, `towerseg_*`), name those numbers and stay. The rename is
`claude-kits` `ea1-kit` `home/cpwork/ea1n/dyadic_rename.py`, which also replays it on a branch
reading the old names. It is merged as #3713 (`b2c0122cf4` on master), one commit of three
files: mapped back,
`geo_funcs.h` and `geo_trig.c` equal master byte for byte and `geo_funcs.c` holds its 216 248
tokens with nine lines rewrapped (`prove_rename.sh`); its receipts are strict CI, cppcheck,
valgrind, smoke, the oracle (18 CGAL witnesses) and speed.

### EA2. Tier 2 for the signs of degree six

`plane_point_offset_sign` and `segment_interior_offset_sign` read their ties on the ladder EA1
keeps, in place of going from `DDBound` to `WideDyadic`; `plane_cross_dot_sign` follows. This is
what MobilityDB #3484 needs to bring "refuters at" toward parity, and the distance walk of ED20,
ED21 and ED23 reaches `segment_interior_offset_sign` too.

Measured (2026-11-15, master `9b8665c2a7` with the names of EA1 step 3, branch
`meas/ea2-ties-differential`): `plane_point_offset_sign` answered both ways, its doubles and
`DDBound` then `DyadicWide` as it stands, and the same tiers then the expression ladder from its
expansions on, the question written once with its normal formed once. The two answer alike on
all 5 040 calls of the ED24 face corpora at the distance. Instructions per call, as it stands
then on the expression ladder: 2855 and 5208 on the 48 refuting faces, which reach the exact
tier, 364 and 359 on the 2 970 random faces, 190 and 185 on the 2 022 real faces, which the
first tiers decide. The wide number on its arena (EA5) is the cheaper exact tier of this sign,
by 1.82 times on its ties, where EA1 measured the wide number before its arena: the case for
EA2 for this sign is spent, and `plane_point_offset_sign` keeps `DyadicWide`.
`segment_interior_offset_sign`, measured the same way, its filter then the question of
`segment_interior_wide_values` and its sign written once on the expression ladder, answers alike
on its 3 260 calls of those corpora, at 4573 and 7695 instructions a call on the 72 refuting
faces (1.68 times), 1619 and 1610 on the 961 random ones and 787 and 800 on the 2 227 real
ones: it keeps `DyadicWide` too. `plane_cross_dot_sign`, measured the same way, answers alike on
its 16 624 calls of those corpora (84 refuting, 9 863 random, 6 677 real faces), and every one of
them returns from its doubles: no call reaches `DDBound`, so neither the wide number nor the
expression ladder runs, and the corpora cannot tell the two apart. It keeps `DyadicWide` until an
input reaching its ties shows the expression ladder the cheaper. EA2 closes there: none of its
three signs moves.

### EA3. The arithmetic in its own file

A pure move: the representations, the tiers, the ladders, the searches and the exact signs leave
`geo_funcs.c` for a file of their own, with a header of their own; the algorithms stay. The
filters of tier 0 and the operations of tiers 0 and 1, `static inline` or
`pg_attribute_always_inline` today (116 such definitions in `geo_funcs.c`), go into the header as
`static inline`, so that every algorithm file inlines them as `geo_funcs.c` does. The step moves
no code but declarations and definitions, and its speed cells show no cell slower than before.

The build of MEOS has no link-time optimisation (no `-flto` or `INTERPROCEDURAL_OPTIMIZATION` in
its CMake files): a function defined outside the file of its callers is not inlined in them, and
no test sees the difference. The step therefore counts, for each moved function, its calls left in the
machine code at every call site, before and after the move (`objdump -d` for the calls inside a
file, `objdump -dr` for the `R_X86_64_PLT32` relocations across files), and no count rises. The
`inline` keyword decides nothing here: the count does.

The move waits for a window with no open pull request on these files: on `a4ac8e7b92`,
MobilityDB #3484 and #3557 change `geo_funcs.c` and `postgis_funcs.c`, and the steps of
[Exact buffer](EXACT-BUFFER.md) from 18 on change `geo_funcs.c`, `geo_arrange.c` and
`geo_buffer.c`. The file is `meos/src/geo/geo_dyadic.c` and its header
`meos/include/geo/geo_dyadic.h` (Section 8, decided 2026-11-15).

The move is judged on its head alone, no build of its base read: a function the algorithms call
across the boundary is a tier reached on a tie (the expansions, the wide numbers, the ladder's
runner and arena, the searches) or a body large enough that a call is a small part of it, and the
operations of tiers 0 and 1 are static inline in the header; the head's own objects list every
call from `geo_funcs.o` into `geo_dyadic.o` against that rule. It is merged as #3751, two
commits written by the scripts of `claude-kits` `ea3-kit`: 190 definitions of
`geo_funcs.c` (4551 lines, read off the file by libclang, reaching no algorithm) and the 50
declarations of `geo_funcs.h` that are the arithmetic move verbatim, 33 `static` and 3 `uint64_t`
the only tokens removed, the header spelling `uint64` as a public header of MEOS does;
`polynomial_sign_exact`, a filter in doubles then the exact tail, becomes a static inline of the
header, as `cross_product_sign` is. 51 functions are called across the boundary, every one by the
rule but `point_segment_offset_sign`, which calls an extern of 512 bytes once or twice on every
call and has one call site. Its receipts are strict CI, cppcheck, valgrind, smoke, the oracle (the
judges of #3746 and #3722 through the moved arithmetic) and speed, 25 of 26 cells at parity.

### How a merge is proven

EA4 to EA6 each fold two or more implementations of one thing into one. Each starts with a
differential: the implementations exposed side by side in a measurement build and answered on
the same inputs, the calls the speed cells make recorded as EA1 records them, together with the
cases where the arithmetic is hard (exact ties, subnormal and huge magnitudes). A pair that
agrees everywhere is the evidence for the merge; a pair that disagrees is a defect, fixed first
in its own pull request. EA1 is such a differential, and it finds one: the polynomial ladder
answers a subnormal distance wrongly where its caller does not keep the range.

### EA4. One pair type

`DDBound` stands for tier 1: `pair_mul`, `pair_add`, `pair_mid_sign`, `incircle_pair` and the
pairs of `polynomial_sign_pairs` become `ddb_*` operations, their bounds carried in the value.

The readers on master `e52809b1ea`, each of which states its bound by hand where `DDBound`
carries it in the value: `pair_mid_sign`, `point_distance_offset_pair_side_sign`,
`point_segment_distance_offset_exact`, `segment_interior_mid_sign`,
`segment_interior_pairs_from`, `segment_pair_diff_sign`, `incircle_sign_filter` (through
`incircle_pair`) and `polynomial_sign_pairs`. The differential answers each both ways, its pairs
and `DDBound`, on the calls the speed cells record and on ties, subnormal and huge magnitudes;
the pull request then moves the readers and removes `pair_mul` and `pair_add`, judged by the
speed cells, since a bound carried costs a third double per value.

Measured (2026-11-13, `claude-kits` `ea4-kit`, branch `meas/ea4-pair-differential`): each reader's
pair tier answered both ways on the calls of the speed cells and of the 17 witnesses of the ED24
walk, and on ties, one-ulp moves and scales from 2^-1070 to 2^1000. No reader decides unlike on any
call, and no decided answer is wrong where an exact reference exists. `DDBound` decides more:
`point_distance_offset_pair_side_sign` 4480 of 38 108 calls the pairs leave to the next tier,
each about 8000 instructions saved there, `pair_mid_sign` 276 of 10 788, 24 hard cases; it costs
1.06 to 2.75 times the pairs per call at this tier (`pair_mid_sign` the most, 280 against 102).
`polynomial_sign_pairs` is the exception: carrying the bound loses 16 of its 947 decisions, and
it is the polynomial ladder's own first tier, so it leaves with that ladder, which EA1 retires,
not in EA4. The pull request moves the other readers and then removes `pair_mul` and `pair_add`
once nothing reads them, its speed cells judging `pair_mid_sign`.

EA4 is merged as #3675 (`ea113cd069` on master): the five
readers read `DDBound`, then `pair_mul` and `pair_add` leave. Its receipts are strict CI,
cppcheck, valgrind, smoke, the oracle (the 17 ED24 witnesses and `buffer_natural_1313`, with their
controls, against CGAL) and speed: the buffer reads a kernel speed of 1.1, 1.1, 1.8 and 1.4 on 1, 50 and 500 natural areas and the joints, and the distance 5.6; 25 of the 26 cells are at
parity, the 26th being the arcs, which GEOS times as straight segments.

### EA5. One wide number

`TowerWide`, the size of its value, stands for tier 3: `WideDyadic` and the `WIDE_LIMBS` integer
of `square_products_wide` become it. A value of tier 3 then costs the limbs it holds, not 320.

A fourth wide number, missing from Section 4.3, joins them: the fixed-point arrays of `uint32_t`
limbs of `geo_trig.c` (`fix_isqrt`, `fix_div_shift`, `fix_atan2_enclose`), which enclose the
correctly rounded degrees of an exact corner. Measured by the cell walks (D7, 2026-11-13,
`~/cpwork/cw6/cg.s2.out` on P-ULB-PF59GXL3): an S2 cover at level 16 spends 91% of its time in
those degrees, `fix_isqrt` 48% and `fix_div_shift` 32% inclusive, both working one bit at a time
over the limbs, about 1.5M instructions a corner, every caller of `fix_atan2_enclose` paying it,
the geodetic H3 dating of #3657 among them. Their division and square root become the wide
number's own, by words and by Newton's iteration, so that one speed-up serves every reader.

The measured case for it (relay of DESKTOP-B8RRPID, 2026-11-13, `ed24-kit/home/cpwork/ed24/exp`):
on the ED24 cell "refuting at" 513 calls of `plane_point_offset_sign`, `point_segment_offset_sign`
and `segment_interior_offset_sign` reach the exact tiers, 399 of them `WideDyadic` at 11-16K
instructions each, 6.5M of the cell's 10.5M, while every one's coordinates span at most 6 bits:
read as integers the tie costs about 100. A tier reading such coordinates as `int64`, built in
those three signs and `plane_cross_dot_sign` (branch `exp/ed24-stack-tier`), takes the cell from a speed of 0.500 to 0.6601, CGAL agreeing on 320/1440/120/6, and takes random "at" from 1.2 to 1.14 for its span check. It is not added as a tier of three signs: it is what EA5 gives every sign, a
value of a few bits costing one limb, so it enters as EA5's measure, the span check taken once
where the ladder leaves its doubles. What is left of the cell (2.55M against 1.68M) is not
arithmetic but the walk itself, which a fixed route for a point, segment or triangle against a
triangle answers in #3484.

Measured (2026-11-14, master `ab15a473fa`, `claude-kits` `ea5-kit`, branch
`meas/ea5-wide-differential`): every reader of the three wide numbers answered both ways, on the
recorded calls of the speed cells, the ED24 witnesses and the S2 corners, and on ties and limbs up
to 1024, agrees with `TowerWide` (247 063 operations shadowed, 0 differences; the hard cases right
against GMP and MPFR). No reader loses a decision, so none is left out. `TowerWide` on master
allocates each value and is slower than `WideDyadic`; on an arena it costs a fifth to a half:
`plane_point_offset_sign` 16.2K to 3.3K instructions, `segment_interior_offset_sign` 23.4K to
11.6K, `point_segment_side_sign_inputs` 30.4K to 11.3K, `square_products_sign` 4.8K to 3.2K;
division by words and Newton's square root take `fix_div_shift` from 61.4K to 1.15K and `fix_isqrt`
from 127.8K to 4.1K, an enclosed corner from 1.1-1.4M to 0.25-0.30M. On master `ab15a473fa` the
"refuting at" cell reaches tier 3 in 62 calls, 0.75M of 3.23M (2.70M on `TowerWide`), and an S2
cover at level 16 never reaches `fix_*`, the `ddb_vector_*` prefilter answering all 1164 corners
at about 12K each (143.6M both ways); the two figures above are from builds without them. The degrees still pay
`fix_*` where the prefilter cannot tell: the S2 corner rows of the unit tests go from 404M to 153M
and the geodetic dating test from 863M to 472M. The case for EA5 is therefore the one wide number
and those readers, not the cover.

The pull request, in order: `TowerCtx` takes arena blocks, subtraction, comparison and a product
by one limb; division by words and Newton's square root, `fix_isqrt` and `fix_div_shift` reading
them; the sign tails of `geo_funcs.c`; `square_products_wide` and `wide_product`; the other
`WideDyadic` readers family by family; then `WideDyadic` and `WIDE_LIMBS` leave and the two
`wide_sign` become one. Products go through `wide_mul64`, so the code builds with MSVC.

EA5 is merged as #3676 (`eccb946b5d` on master), in nine commits: the arena; division and square root; the sign tails; the square products; the arcs, the
linear sums, the moving discs and gaps, and the nearest double with the motion distances and the
degrees, a family each; then `WideDyadic` leaves, `WIDE_LIMBS` leaving with its last reader in
the square products. Every wide answer agrees with GMP or MPFR on the recorded calls and hard
cases (619 089 roots and quotients, 1820 corner degrees, 630 000 arcs, sums and discs); the 178
doubled corners of `s2_corner_unit` read the same bits for 135.5M instructions against 407.4M; a
longitude through the enclosure costs 200K against 1.11M, a latitude 212K against 1.41M. Its
receipts are strict CI, cppcheck, valgrind, smoke, the oracle (18 CGAL witnesses with their
controls) and speed, 25 of the 26 cells at parity; no speed cell reaches tier 3.

### EA6. One search for the nearest double

`nearest_double_exact` stands for the search: `wide_dyadic_nearest_root`, `ddb_nearest_root` and
the candidate moves of `point_distance_offset_filter` become side functions it reads.

Measured (2026-11-14, master `eccb946b5d`, `claude-kits` `ea6-kit`, branch
`meas/ea6-nearest-differential`): the one search is `nearest_double_search`, a gallop and halving
over bit patterns whose side gives the sign of the value against the upper midpoint of a double,
or 2 where a filter on doubles cannot tell, its first two steps of one double and its top
infinity. `nearest_double_exact` reads it with its signature and `NearestSide` unchanged; the
root of a wide quotient (`tower_wide_nearest_root`, as EA5 named it), `ddb_nearest_root` and the
offset filter are its sides, the two filters asking at most eight sides and keeping the candidate
they read last. Each of the four answered both ways on the calls of the speed cells, the 17 ED24
witnesses, the S2 covers, the unit tests, 12 000 pairs of planar temporal points and the offset
distances (94 925, 94 539, 9 127 and 3 801 calls) answers alike and decides and declines alike;
over 53 000 ties, near ties and magnitudes from 2^-1074 past the largest double, judged by MPFR,
no answer is wrong. The one difference is a value past the midpoint above the largest double,
which master's search caps at the largest double and the one search rounds to infinity, as MPFR
does. A call costs 4% more for `nearest_double_exact` and the wide root, 5% for the offset filter,
20 to 33% for `ddb_nearest_root` (the same residuals, the cost of the side itself).

EA6 is merged as #3686 (`7dce0ed93e` on master), four commits: the search read by
`nearest_double_exact`, then the wide root, the offset filter and the DDBound root as its sides.
Its receipts are strict CI, cppcheck, valgrind, smoke, the oracle (18 CGAL witnesses with 36
controls) and speed, 25 of the 26 cells at parity as on EA5. The other searches of Section 4.5
read it as sides in #3746: the first test of `point_distance_exact` and `point_distance_nearest` (a
filter on doubles, then `point_distance_midpoint_sign`), the walks of `point_distance_offset_pair`
and `point_distance_offset_inputs`, and the copies of the gallop in
`point_segment_distance_offset_exact` and its `_inputs` twin. Judged in MPFR, its rounding read
back in `CGAL::Gmpq`, the head answers all of 41 610 point distances, 16 708 distances less a
radius and 17 400 point-segment distances less a radius, ties on midpoints included, where the
same quantities in doubles answer 19 799, 10 004 and 10 872 wrongly; speed 25 of 26 cells at parity
on the relate and distance cells. `mec_nearest` (`postgis_funcs.c`) searches signed doubles in a
file the one search is not visible from: after EA3 it reads the search from `geo_dyadic.h`, its sign
split on `mec_beyond`.

### EA7. Every sign with every tier

The gaps of Section 4.4 close on the one ladder: tier 2 where it is missing (after EA2), tier 3
for `incircle_sign`, with a witness past the range of its expansions. `dot_product_sign` and
`triple_product_sign` need none of their own: C8 (#3624, merged) reads them by `point_segment_dot_sign_inputs` and
`vector_triple_sign`, which carry it.

`exp/3576-on-3652` (DESKTOP-B8RRPID's #3576) adds a certificate to `vector_triple_sign`: when the
first two differences and their cross product are exact in doubles, the determinant is a
twelve-term expansion of the third vector's exact pairs, taking the hair triangles from a kernel speed of 0.800 to 1.02. It runs ahead of the branch that already settles the all-exact case, and costs
the ED24 cell "refuting at" 5.89 to 6.21: it joins that branch as one widened precondition,
so only a call whose third vector is inexact takes the new path, and is not a second exact
branch of the same sign.

The witness of `incircle_sign` (2026-11-14, master `e723878d0b`): its sign is homogeneous of
degree 4 in the coordinate differences, so scaling four points by a power of two leaves it
unchanged, and every scale outside 2^-250 to 2^250 answered wrongly, a point inside or outside a
circle reading 0. Two stages caused it. The exact stage forms each product as one of four
components of the differences, which overflows past 2^256 and underflows below 2^-268 in their
lowest bits. The first stage, the determinant in doubles against Shewchuk's bound, assumes no
product underflows: four points in general position near 2^-268 give a determinant of -2^-1074
against a bound of 0. The exact stage reads the sign on `TowerWide` (`incircle_sign_wide`)
outside that range, as `cross_product_sign_exact` reads `cross_product_sign_wide`, and the first
stage decides only where every nonzero difference lies from 2^-240 to 2^250. Judged by GMP on
every scale from 2^-1070 to 2^1020 and on 198 447 configurations of mixed magnitudes, 599 919
rows, none is wrong; CGAL's circular-arc judge agrees with the head on 38 584 pairs of a curve
polygon and a point at 2^0, 2^-300 and 2^300. It is merged as #3694 (`23f24644e0` on master),
test first, its receipts strict CI, cppcheck, valgrind, smoke, the oracle and speed. Tier 2
where Section 4.4 finds none is answered by EA2: on the two signs whose ties the corpora reach,
the expansions of the expression ladder cost more than `DyadicWide` on its arena, and the third
reaches no tie, so those signs go from `DDBound` to tier 3 and EA7 is closed.

### EA8. The double nearest a transcendental value

The one search (EA6) rounds a value its exact signs can compare, a polynomial in doubles. The cell
walks ([MobilityDB #3544](https://github.com/MobilityDB/MobilityDB/pull/3544), decisions D6 and
D7) need the double nearest a transcendental value: the cosine and sine of input degrees, a
geodetic position being the vector of the correctly rounded cos(lat)·cos(lon), cos(lat)·sin(lon)
and sin(lat); the longitude and latitude of an exact S2 corner, the angles of a rational point; and
the latitude of a QUADBIN row, atan(sinh(...)) of a rational. EA8 adds no second search: a series
evaluated in the wide tier encloses the value with a certified bound, and the one search reads that
enclosure as a side function, refining it until it lies clear of the midpoint between two doubles.
The values that are rational, at multiples of 30 degrees (Niven: the only rational sines and
cosines at rational degrees), come from a table, so the cosine of 90 and the sine of 180 are 0
exactly. Its witness is MPFR at 300 to 2400 bits, as the oracles of the cell walks read it
(`h3_geodetic_oracle.py` of the oracle kit, its `d6`).

The sine and cosine of degrees are merged as #3637, ahead of EA4 to EA6, which
change no contract it reads: the search `nearest_double_exact` and its hook `NearestSide` are
exported from `geo_funcs.c`, and `wide_dyadic_cmp_fixed` compares the midpoint the search reads
with a signed fixed-point value, so `WideDyadic` stays opaque to the new file `geo_trig.c` when
EA5 replaces it. The angle is reduced to [0, 45] degrees by subtractions that are exact
(Sterbenz); pi (Machin's formula) and the Taylor series of the sine and cosine are enclosed in
fixed-point integers rounded outward, the next term of each alternating series bounding what it
leaves out; a value exactly 0 is +0, and a nonzero value below half the least subnormal the
zero of its sign. On 35766 positions (the vertices of the H3 cells of resolutions 0 to 2,
random positions, the doubles beside the multiples of 30, angles beyond a turn, the special
values) the head answers every component of the vector `lonlat_vector_nearest` returns, judged
in MPFR with directed rounding (`mpfr_d6` of the oracle kit) and by mpmath intervals; the vector
of PostGIS's `ll2cart`, which MEOS reads today, differs on 32730 of the positions (60757 of
107298 components), the sine of the latitude alone on 4219 of the 12937 vertices. A vector
costs 233 thousand instructions, pi read from a table of floor(pi 2^2048). The geodetic owner of
the H3 cells (row CW4 of #3544) reads it.

The fraction of a geodetic arc at which it meets the great circle of a cell edge, the angle
atan2(|p0 x x|, p0 . x) over the angle of the arc, is compared with a rational exactly
(`geodetic_arc_fraction_cmp` in `geo_trig.c`, #3649), the question the truncation of a geodetic
crossing to its microsecond asks: the vectors in `WideDyadic`, each angle enclosed in fixed-point
integers by an arctangent halved twice and two outward-rounded series, the precision doubling
until the difference lies clear of 0. `geo_funcs.c` exports `wide_dyadic_alloc`,
`wide_dyadic_set_double`, `wide_dyadic_add`, `wide_dyadic_sub`, `wide_dyadic_mul` and
`wide_dyadic_to_fixed`, the struct opaque, the signatures EA5 keeps. On 4360 rows judged in
CGAL::Gmpq and MPFR's atan2 and by mpmath intervals, the head answers every row; the fraction
read in doubles is wrong on 596 of the 4000 crossing rows. Merged as #3649; the geodetic H3 cover
of #3657 dates its crossings by it. The witnesses of the row, D6, the geodetic owner and the
fraction, are `ea8/` of the oracle kit (claude-kits `a5daa8d`). The angles of an exact S2 corner
are on master (`vector_lon_nearest`, `vector_lat_nearest`, the cell walks' step D7).

The latitude of a QUADBIN row, atan(sinh(pi r)) in degrees for the row r = 1 - 2 y / n, a double
exactly, is `mercator_lat_nearest` (`geo_trig.c`): bounded pairs of doubles first
(`ddb_mercator_lat_nearest`, the latitude written 2 atan(m / (m + 2)) for m = e^(pi r) - 1, which
keeps its relative accuracy near the equator), and where their bound cannot tell, the one search on
an enclosure in fixed point of the Gudermannian 2 atan(e^t) - pi/2. Judged in MPFR with directed
rounding, the rounding read in `CGAL::Gmpq`, on 101 549 rows (every row boundary and centroid of the
zooms 0 to 14, 3000 random rows a zoom from 15 to 26), the formula of the base rounds 34 127 wrongly
and the head none, the bounded pairs deciding every row; the 2 124 rows of |r| at most 2^-900 reach
the enclosure, and the head answers all of them. The limit of the grid moves with it, from
85.0511287798066 to 85.05112877980659. A row read first costs 13.6 thousand instructions and a row
read again 64, `quadbin_row_latitude` keeping the rows read last per thread. It is merged as
#3722 (`d6eeed48a3` on master); its judge, corpora and probes are `ea8m/` of the oracle kit.
The arctangent in pairs of doubles that the row latitudes and the S2 corners read first divides
the terms of its series by `ddb_div_int`, the division by an exact integer, merged as #3731: on the
planar cover of 10 vessel-like tracks at zoom 18 it takes 0.62 of the instructions it took, the
cover 0.91, the judges of `ea8m/` and of the S2 corners agreeing on every row.
The vertices of an H3 cell, the points of its boundary and of a directed edge and its center are
the doubles nearest the degrees of the values the formula of H3 4.6.0 gives them, every constant
read on its decimal literal (decision D8 of the cell walks, `doc/specs/meos-cell-walks.md`). libh3
computes them with the trigonometry of the C library, whose doubles differ from one machine to
another: for one release, glibc and compiler, the GitHub runner reads other doubles than a
workstation for 41 of 47 coordinates of the vertices of eight cells of resolutions 0 and 1.
`h3_vertex.c` reads the integer inputs of the formula from the core library of H3 vendored under
`h3lib/`: a face of the icosahedron, a resolution and a point of the lattice, or the crossing of a
segment of the lattice with a face edge, whose existence it decides on the integers.
`gnomonic_face_point_nearest` (`geo_trig.c`) rounds each longitude and latitude first in pairs of
doubles under one bound stated for the whole evaluation (`dd_gnomonic_point_nearest`, as
`point_distance_offset_dd` reads its value), then in bounded pairs of doubles
(`ddb_gnomonic_face_point_nearest`) and, where their bound cannot tell, on an exact enclosure
through `nearest_double_exact`. One arithmetic of the arctangent (`atan_ratio_degrees_core`)
serves both tiers, and the operations on pairs of doubles (`dd_mul`, `dd_add`, `dd_div`,
`dd_sqrt`) are the values their bounded twins compute, so the QUADBIN row latitudes and the S2
corners read the same arithmetic. On every cell of resolutions 0 to 3 (48008 cells), an interval
evaluation of the formula in MPFI, its rounding read in `CGAL::Gmpq` (`d8_judge`), agrees with
every outline the head states and refuses libh3's on 47987 cells; an mpmath transcription agrees
with all 1 196 914 outline and 199 220 center coordinates of the census. Against libh3 called
directly, by callgrind on the 6846 cells of resolutions 0 to 2, the outline and the center of a
cell cost 15.5 thousand instructions against 9.3 thousand, 1.66 times, whether libmeos is linked or loaded at run time, the pairs under one bound
deciding every point. The vendored library is MobilityDB #3873, merged as `c725de45ea`; the
vertices are MobilityDB #3875, merged as `b9d568596b`, which the owner accepted at that cost; the
installation of H3 in CI reads the loader cache whole (MobilityDB #3911, merged as `ae4eec487c`).
Left to the cell walks: the two `atan(sinh)` sites of `raster_quadbin.c`, which their raster walk
rewrites.

### EA9. The signs on coordinates shifted by multiples of 360

A cell straddling the antimeridian is read with vertices shifted by 360 degrees, and the shift is
not exact in doubles: 21.599649137590685 + 360 rounds, and two cells then no longer state the
vertex they share with the same number. The orientation sign (`cross_product_sign`) and the
location of a point in rings (`point_in_rings_exact`) take each coordinate as a double plus an
exact integer multiple of 360, a sum read exactly through the one ladder of EA1, so the cells read
no second point-in-ring of their own. #3577, merged, carries it in `geo_funcs.c`, ahead of EA3, which
moves `cross_product_sign_offset` and `point_in_ring_offset_exact` with the rest
of the layer: the cell walks of MobilityDB #3544 read them first. Its unit test
(`shift_signs_unit.c`) holds 6 rows on which the sign of the shifted doubles is wrong, and its
witness on the cells is the planar oracle of the cell walks (`cgal_h3_planar.cpp` of the oracle kit, the
shifts exact in `CGAL::Gmpq`), whose control reading the shift in doubles leaves 158 positions
of its acceptance set held by no cell or by two.

### EA10. The shoelace sums, one family

The engine sums the shoelace of a ring in five places. `ring_area_sign` reads its sign, from a
sum in doubles to an expansion and to `DyadicWide` (`ring_shoelace_wide`); `geom_area_exact`
reads the exact area on the same `ring_shoelace_wide`; the area of MobilityDB #3557 sums each
ring in 128-bit integers, then in pairs of doubles, and places the area among the doubles
through `nearest_double_search`. The two others are in doubles and take the sum about the
origin, where each term carries the square of a coordinate: `buffer_ring_signed_area`, over the
pieces of a buffer ring, and `buffer_ring_area`, over a point array. They answer the orientation
of a ring (`geo_buffer.c`, `buffer_ring_area(pa) < 0.0`), a ring enclosing nothing as an area
within `MEOS_GEOM_TOLERANCE` (`buffer_ring_encloses_no_area`, `buffer_areal_is_degenerate`), and
a hole surviving the radius (`fabs(buffer_ring_area(ring)) < M_PI * radius * radius`). At
projected coordinates such a sum loses the area: a ring of 1e-6 at 1e6 reads 0, one of 1e-4
reads 2.44e-4.

C3 moves the orientation and the empty ring onto `ring_area_sign` and `ring_encloses_no_area`,
and the hole onto a sum about the first vertex (branch `fix/buffer-ring-area`). On master
`a17e4f934d` the orientation answers wrongly at projected coordinates: a 0.02 square at 6.4e6
eroded by 0.001 reads 4.8314e-4, the outward buffer, where at the origin it reads 3.24e-4, and a
holed square eroded there keeps its hole without growing it; the branch answers both as at the
origin, and the 1840 queries of the buffer ledger byte-identically. The two defects the correct
areas were said to expose answer on that master: a hole of half-width equal to the radius closes,
and the nearly closed lines of the gap map decline in none of their 30 cells. Its oracle is
the erosion: `cgal_buffer` reads a negative distance as the erosion, a point lying in it where it
lies inside P, by the exact parity of the edges a ray crosses, at least r from the boundary of P
(`oracle-kit`, `cpwork/bufring`). The erosion it judges first answered wrongly where it holds
nothing, and MobilityDB #3817 (merged as `c705e37e1f`) answers it empty: where the box is narrower than the diameter,
where the contracted exterior passes through itself (the test of the holes,
`buffer_contracted_ring_inverted`, read against the exterior's own edges), and where a grown hole
lies around the contracted exterior (`buffer_erosion_place_holes`). On the 400 eroded squares and
holed squares of the buffer ledger CGAL agrees on 61680 of 61680 answered queries (59432 before)
and on the 192 real polygons on 3446 of 3446 (2988 of 3074 before), the declines a subset of the
ones before; every buffer speed cell is at parity. C3 (MobilityDB #3820, merged as `d9674bc0d4`) stacks on it: on the erosions of 36 small
squares and holed squares at 6.4e6, 1e6 and 5.5e5 CGAL agrees on 5808 of 5808, where #3817 alone
agrees on 5430 of 5684 and declines 124. The test of a ring the
buffer constructs, `fabs(buffer_ring_signed_area(pieces)) <= MEOS_GEOM_TOLERANCE`, stays with the
construction of the buffer's joints.

`ring_area_sign` takes its first tier about the first vertex, one product a vertex, the form
GEOS and PostGIS take, on the coordinates read in place (MobilityDB #3815, merged as `23fe8a8a5c`). On the 1147
rings of the 192 real polygons of the speed cells the tier decides all 1147, where the sum about
the origin decides 943, and the function costs 0.62 of its instructions; the buffer runs at kernel speed 1.05, 1.10 and 1.76 against GEOSBuffer at radius 1, 50 and 500 and at 1.34 on the joints. CGAL
judges every sign, 192 of 192 real rows and 2871 of 2871 polygon rows of the area ledger
(`oracle-kit`, `cpwork/ringsign`). On the ledger the tier decides 4193 of 5716 rings, where the
sum about the origin decides 4269: rings joining vertices within 1e-150 of the origin to vertices
at units, at 1e150 or near the largest double cancel to an exact zero about the first vertex or
overflow their differences, and the expansion or `DyadicWide` decides them.

### EA11. The near contacts of a turning body

The distance of two rigid geometries in linear motion is a function of the family of
`trgeo_distsolve.c`, a sum of terms `(a2 t^2 + a1 t + a0) cos(w t) + (b2 t^2 + b1 t + b0) sin(w t)`
with coefficients in doubles computed from the sines and cosines of the angles of the poses, and the
walk of the closest features (`trgeo_distwalk.c`) reads its values in those doubles. Where a body
turns past a geometry within a few units in the last place, a value at an event of the walk is
below what the doubles separate from 0: at the change of feature where a turning square's corner
passes a point at a least distance of 7.8e-16 to 9.2e-16 (50 digits), the cross function of the
next edge rounds to 0, and `eIntersects` answers true on 8 of 12 such passes; with the point inside
the square by two or three times that gap, the walk reads 1.1e-16 to 4.4e-16, and `eIntersects`
answers false on 10 of 24. EA11 decides each run of events at a distance of at most the square root
of the walk's tolerance on the operands placed by the exact poses, over the time from the event
before the run to the one after it (`distevents_settle`): two convex bodies are apart where, in each
cell of that time, an edge of one has every vertex of the other strictly outside by the Taylor bound
with which the root finder excludes a root from a cell, and meet where a vertex of one is strictly
inside the other or an edge of each crosses the other (`rigid_convex_apart`, `geo_trig.c`); bodies
apart take the double nearest their distance at each event (`rigid_convex_distance`), bodies that
meet the distance 0 at a time at which they meet, and a run the precision decides neither way keeps
master's answer. The sines and cosines of radians are reduced by the quadrant on the enclosure of
pi and enclosed by `wide_interval_sincos`, as EA8 encloses those of degrees. The bounded doubles of
tier 0 prove none of the 12 gaps, their bound on a placed coordinate being 0.95e-15 to 1.64e-15. It
comes first, ahead of EA1 to EA10, by the owner's ruling of 2026-11-19 ("bugs are high priority");
its witness is 7 rows of `173_trgeo_distance_walk` (5 passes, 2 contacts) and the 18 passes of
`graze2d.py` with their 24 refuters, judged at 50 digits. A pass reads its positive distance at the
time of the walk's event, not at the time of its least distance. Merged as MobilityDB #3851
(`d2a7ca45ca`, 2026-11-19).

### EA12. One search for every monotone sign

The engine finds two kinds of answer among ordered keys by a side that changes once: the double
nearest an exact value among the bit patterns of the doubles, which EA6 gives one search, and the
microsecond of a crossing among the microseconds of a period. On master `1f59b32c28` the gallop and
halving are written ten times: `nearest_double_search` and the walks of
`point_motion_point_offset_exact`, `segment_interior_distance` and `mec_nearest` for the doubles,
and `grid_sign_last`, `grid_sign_first`, `linear_cross_offset`, `dggs_geodetic_edge_offset`, the
walk of `geog_dwithin_grid_walk` and `floatsegm_crossing_search` for the microseconds, and the proof
of a nearest microsecond from an offset and its bound twice, in `floatsegm_offset_filter` and
`geogpointsegm_angle_date`. EA12 keeps one: `monotone_search` in `geo_dyadic.h`, the gallop of
`nearest_double_search` over any range of keys with its side answering 1, 0 or 2, and
`monotone_halve`, its halving, which a search with a bracket and no candidate reads alone;
`nearest_double_search` is `monotone_search` over the bit patterns, and every other search reads one
of them with a side of its own. `offset_nearest_bounded` in `tsequence.h` is the one proof of a
nearest microsecond, which the float crossings and the geodetic dates read. The nearest crossing
of any sign linear in the offset, `linear_crossing_nearest`, with the one sign at the middle of two
microseconds where a bound leaves the crossing between them, is MobilityDB #3841, merged as
`d3add96551`, whose product of two temporal floats reads it on its derivative.

MobilityDB #3848, merged as `687f768c8d`. Measured: a measurement build compiles each
rewritten function twice, as master states it and as EA12 states it, and answers both on every call,
stopping at any difference of result, output argument or decline (claude-kits
`oracle-kit/home/cpwork/one-search`, `make_diff_build.py`). The 379 tests of the SQL suite, the 7997
pairs of the geography mirror corpus, 120000 crossings of two float segments at a tie and near a
bound over the scales 2^-600 to 2^470, and 20000 point sets on and off circles through Pythagorean
triples made 42.6 million calls, every one alike, and the 379 outputs of the SQL suite are those
committed.

### EA13. One certificate of an exact zero

No bound tells a zero, so without a certificate a tie of the ladder falls to the expansions on their arena,
about 9000 instructions a sign, though the inputs of a tie span few bits and their products are exact
in pairs of doubles. Two signs stated that certificate for themselves, the all-exact branches of
`cross_product_sign_exact` and `vector_triple_sign`. EA13 states it once for every polynomial:
`polynomial_sign_exact_pairs`, between the two filters and the expansions of `polynomial_sign_exact`,
keeps each term as a pair of doubles where its parts add up to at most two components
(`two_product`, `grow_expansion`, no product below `DDB_EXACT_PRODUCT`, as `ddb_mul` reads one), adds
the terms exactly into one expansion whose largest component carries the sign, a zero included, and
answers 2 for a term past a pair, which the expansions decide as before. The two filters keep their
contract of answering only a sign bounded away from zero, which their direct readers in `geo_funcs.c`
rely on.

MobilityDB #3859. Measured: a measurement build reads every undecided sign both
ways and stops at any difference: the MEOS tests, the 379 tests of the SQL suite, whose outputs are
those committed, and 62000 products of two temporal floats at random, at a tie, near a bound and
scaled from 2^-600 to 2^470. The certificate decides 176666 of the 854991 signs the filters leave,
each as the expansions answer. On the product of two temporal floats the sign at a tie costs 4088
instructions against about 9500, the product of two segments at a tie 10385 against about 15100 and
near a bound 7969 against about 10400; the random rows never reach the stage.

## 8. Decisions asked of the committers

1. The one ladder: the expression ladder with each question's own first tier ahead of it, at
   about 1.5 times the polynomial ladder's cost on a tie (EA1), the price of being exact for
   every finite double without its caller keeping a range. Decided by the owner on 2026-11-13
   ("yes accept the expression ladder"); EA4 and EA5 merge onto it.
2. The order of Section 7: the tolerances beside exact signs first, the duplicates of one contract
   next, one convention, then one arithmetic, the speed of MobilityDB #3484 after.
3. The conventions of phase 3: "undecided" is 2 inside the layer, an answer outside it is -1, 0
   or 1, the sense of a circle question is that of `incircle_sign`, a segment of no length is a
   point.
4. The names of the arithmetic's file and header (EA3), and of the ladder (EA1), as the layer
   names them rather than the first question each served. The ladder and the wide number are
   named `Dyadic`, decided by the owner on 2026-11-15 ("go I like it very much"): every value
   the arithmetic holds is a dyadic rational (EA1, step 3). The file and header of EA3 are
   `meos/src/geo/geo_dyadic.c` and `meos/include/geo/geo_dyadic.h`, decided by the owner on
   2026-11-15 ("approve and continue").
5. The window of EA3: one in which no pull request on these files is open, MobilityDB #3484
   and #3557 being two such pull requests, and step 18 of [Exact buffer](EXACT-BUFFER.md) not
   started.
6. The seam of Section 6 as the rule of the user entries, with no other library planned.
