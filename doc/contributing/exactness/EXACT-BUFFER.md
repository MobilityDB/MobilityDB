<!--
  MobilityDB — Exactness: Exact buffer
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Exact buffer

[Back to the index](00-INDEX.md)

MEOS computes the buffer, the relationships and the overlays of geometries natively. This document
states the pull requests that make the buffer exact on every input and the relationship of two
areas exact, in order, what each must prove, the decisions they owe the committers, and the open
items. The notes it cites are those of MobilityDB #2945 at `1d333712e6`
([`doc/contributing/geos_optional/`](https://github.com/MobilityDB/MobilityDB/tree/1d333712e6/doc/contributing/geos_optional));
"note 6 §6.5" is section 6.5 of
[`06-BUFFER.md`](https://github.com/MobilityDB/MobilityDB/blob/1d333712e6/doc/contributing/geos_optional/06-BUFFER.md),
and likewise for notes 2
([`02-JUDGING-AN-ANSWER.md`](https://github.com/MobilityDB/MobilityDB/blob/1d333712e6/doc/contributing/geos_optional/02-JUDGING-AN-ANSWER.md)),
4 ([`04-OPERATIONS.md`](https://github.com/MobilityDB/MobilityDB/blob/1d333712e6/doc/contributing/geos_optional/04-OPERATIONS.md))
and 7 ([`07-LESSONS.md`](https://github.com/MobilityDB/MobilityDB/blob/1d333712e6/doc/contributing/geos_optional/07-LESSONS.md)).
The step numbers are those the notes use.

## Rules every pull request follows

- **One topic per pull request.** Its commits are the logical steps of that topic, and no commit
  undoes an earlier one on the same branch.
- **Correctness is judged by the exact reference on the branch's own answers** (note 2, §2.1):
  CGAL for straight edges, a closed form or CGAL's circular-arc support for arcs. A comparison with
  master shows what changed and never what is right.
- **A decline is a failure** (note 2, §2.5). A change that turns an answer into a decline does not
  merge on the strength of the answers it keeps, and every data set states its decline floor.
- **Speed is the kernel speed** of section 4.1 of `doc/specs/meos-exact-geometry.md`: the instructions of GEOS called directly over those of MEOS, in one process (note 2, §2.6), at parity from 1, and a speed figure counts only when both sides answer the same rows.
- **Every number in a pull-request message is measured on its head**, and names its data set and
  its probe.

## The buffer ledger and the shared topology

| # | Step | What clears it |
|---|---|---|
| 7 | The buffer ledger (generator, probe, scorer) and a reduced exact-reference corpus enter the repository, with a test that runs them, if decision 1 is adopted | It reproduces the census of note 6 §6.5 on master, and its fault-injection control turns it red (note 7 §7.1) |
| 8 | The code the buffer and the overlay share for cutting boundary pieces where they cross and chaining them moves from `geo_buffer.c` to a file of its own, `geo_topology.c` (written, as the first four commits of the branch carrying the repair, note 6 §6.5) | Changes no answer: the ledger, the containment corpus and the real polygons read the same on its head as on its base, and CGAL agrees on every answer. The branch is on master `a362004728`, before MobilityDB #3040 builds the buffer of a polygon with round joins from an exact arrangement; it is rebuilt on master before it is proposed |
| 10 | The buffer answers a hole that shrinks to exactly a point | The lattice square of the ledger, `POLYGON((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))` buffered by 1, answers with the hole closed, and the holes narrower and wider than it answer with the exact area on either side; the 10 × 10 square at 6 400 000 written in decimal is not this case in doubles (note 6 §6.8) |
| 12 | The single-sided buffer | The reference answers of note 4 §4.11, parameters included, which PostGIS 3.6.3 and GEOS 3.14.1 called directly give alike for straight edges; a curve by its closed form. On a polygon those answers carry no band, which the committers confirm before the step is built |

The buffer stands at parity with GEOS called directly or above on the natural areas: MobilityDB #3040 (`8867a28596`) states a kernel speed of 1.01, 1.46 and 1.11 at distances 1, 50 and 500 and 2.00 on the small shapes, and MobilityDB #3159 (`3c25b6966f`) states 1.06 and 1.01 at distances 1 and 500 once no
ring of the natural areas takes the older piece overlay (note 6 §6.9).

## The user-facing chapter

| # | Step | What clears it |
|---|---|---|
| 15 | A chapter of the manual on the native engine, in English and Spanish, for a user deciding whether to trust it | Every example in it runs and its output is harvested, not written by hand; it states where MEOS differs from GEOS — circular arcs first, each judged by the closed form — and where it is slower or narrower |

## The relationships on the noded arrangement

| # | Step | What clears it |
|---|---|---|
| 16 | The relationship of two areal operands is read off the noded arrangement of `geo_arrange.c`, the one the buffer reads, so no constructed point is located and no tolerance decides a cell. Merged as #4346 (`7c3606b87a`): two areas whose edges cross at a point no third edge passes read every cell but the one of the two boundaries off the four sectors around it, two whose boundaries share no point locate their vertices, and every other pair is read off the arrangement; the members of a collection that overlap are one union read off the same arrangement | The sliver of note 4 §4.1 reads 212111212 at every L from 10^3 to 10^15, CGAL deciding its cells; every corpus of §4.1 agrees with CGAL on the branch's head; every relationship speed cell at parity or above |

## The buffer, exact on every input

The buffer of a polygon with round joins is read off the exact arrangement of its offset curves,
each join the arc of the circle about its vertex (MobilityDB #3205, `ddb9be7089`). These steps
bring every other input of the buffer to that arrangement, one pull request each, in this order;
the older path is deleted last. Each is judged by CGAL on its own head, by the exact distance from
a point to the input for round joins and by the exact union of the polygon, the rectangle each
edge sweeps and the corner pieces for bevel and mitre joins, and every one of its speed cells stands at parity or above. Inputs with extreme coordinates come after them (open
items).

| # | Step | What clears it |
|---|---|---|
| 17 | Lines with round joins and round caps: each line is walked out and back along its offset curve, and an offset whose written end does not lie strictly on its side of the edge it offsets declines rather than answers. MobilityDB #3442, merged as `781b7cd6b9` | Measured on its head on master `cdfa50524d`: of 336 lines with a first vertex at 2^20 to 2^60 and spans past 2^1000, 238 agree with CGAL, 0 wrong, 98 decline (with the side test forced true, 5 wrong: its control); of 36 960 straight queries 30 960 agree, 0 wrong, 6 000 decline, every closed line. Owed: the 1 576 queries on AIS lines, their decline floor against the older path, and the speed cells of lines and polygons |
| 18 | The buffer is built in a frame chosen from the geometry and the distance. Branch `fix/buffer-in-a-frame-next` (`edca70c85e`, in `bufline-exact-kit/frame.bundle`) | Built on step 17's head: CGAL agrees with every answer of the far-vertex, straight and AIS corpora, with no decline the line path alone answers; the open square of side s buffered by 8 s holds its centre (`049_geo_funcs`). **Superseded for lines and curves**: the frame wraps `meos_buffer`, the older path, and on master `2e5ae9c74b` a line, and a curve under round joins, never reaches it. Master alone answers the straight corpus 36 960 of 36 960 with CGAL, none declined, where the frame answered 35 960 and declined 1 000, and the far-vertex corpus 185 agree, 0 wrong, 151 declined, lines the frame does not touch. What it still governs is the older path's bevel and mitre joins, collections and the polygons the arrangement declines, which steps 20, 21 and 24 replace |
| 19 | Lines with square and flat caps | `LINESTRING(0 0,10 0)` buffered by 1 with `endcap=square` is the rectangle from (−1 −1) to (11 1), where master writes the degenerate ring `CURVEPOLYGON(COMPOUNDCURVE((0 1,0 1)))`; `LINESTRING(0 0,10 0,0 0.5)` with `endcap=flat` has no spurious second ring; CGAL agrees on corpora of both caps. MobilityDB #3861 (merged as `11e7caadec`): the strips of the end segments and the round buffer of the line between them, a square corner held as a tangent point past its circle; CGAL 1021872 of 1021872 on 1712 lines, round, flat and square, none declined; speed 11 of 11 buffer cells at parity with GEOS, flat and square lines by 50 at kernel speed 3.58 and 3.27 |
| 20 | Polygons with bevel joins: the join is the chord where the ring turns away from its offset side, and the offset runs back through the vertex where it turns towards it, so the winding number of the offset curve is the count of the polygon, edge rectangles and corner triangles holding a point, holes included. The arrangement the round and the bevel joins share is noded with fewer questions in MobilityDB #4196, MERGED as `4cfaea8e59` to `18590599c6`, five commits: the pairs of segments the merge pass shows apart left out of the noding, only the written crossings placed exactly, the ends of a segment read once against the line of another, the crossing placed from those orientations, and the positions of a crossing along its two segments read from the positions of their ends. #4180, MERGED as `de4ee8b1e0` to `d49897a41e`, thirteen commits: the join, the doubles filter for segments between tangent points, the offsets of a right turn ended where they cross, the lines of chords read from their centres, two segments from one vertex met there, the orientations of the arrangement rounded outward once, each end of the segments of a join placed once, where a join may be dropped decided in doubles first, and the vertex of a join placed only where a join passes through it | #4196: every answer byte-identical to master's at each commit, CGAL 1 313 of 1 313 round natural and every arrangement corpus (coll43, cc37, arcs29, circ31, caps19, mp23) on its head; round kernel speed 1.024, 1.129 and 1.800 (master 1.009, 1.087 and 1.753), all 26 cells at parity. #4180: CGAL on its head: 167 094 of 167 094 sharp queries and 159 846 of 159 846 natural, the round joins unchanged (1 313 of 1 313 natural) and every arrangement corpus; master's path answers 190 sharp and 1 486 natural queries otherwise than CGAL. Every cell at parity: the kernel speed on the natural areas reads 1.004, 1.070 and 1.003 at distances 1, 50 and 500, against 0.954, 0.990 and 0.886 without its last four commits, and master's path 1.006, 0.751 and 1.449; round joins 1.043, 1.138 and 1.823 |
| 21 | Polygons with mitre joins: the crossing of the two offset lines and, past the limit, the two cut points become exact segment ends; past the limit the corner is cut square to the bisector at limit × r from the vertex, as GEOS cuts it. #4204, merged as `7cadc030e5`: each corner is a point of the circle about the vertex carrying its mitre, placed in the roots of the two edge lengths and of the bisector, and read off the doubles in intervals with the turn (`ival_turn`) the arrangement also reads where it crosses and trims the offsets of two edges | Master writes a bevel past the limit, which disagrees with GEOS's limited mitre at 438 of 148 200 points at limit 5 and 1 008 at limit 1.5; on the head CGAL agrees with every query at limits 5, 1.5 and 1.1: 232 740 of 232 740, 239 940 of 239 940 and 253 782 of 253 782 sharp queries, and 167 322 of 167 322 natural at limit 5, with 167 094 of 167 094 sharp and 159 846 of 159 846 natural under bevel joins and the 1 313 natural polygons under round joins. The speed over GEOS on the 192 natural polygons at distances 1, 50 and 500 is 1.163, 1.140 and 1.014 with mitre joins and 1.005, 1.076 and 1.016 with bevel joins, and all 32 cells of the buffer target stand at parity or above |
| 22 | Polygons buffered by a negative distance with round joins, on the same arrangement. MobilityDB #3831, merged as `913d0f8d54` | CGAL agrees with every answer, the decline floor no higher than master's on the natural areas |
| 22a | Polygons and multipolygons shrunk with bevel and mitre joins, and triangles, TINs and polyhedral surfaces grown with them, on the same arrangement, so that the older mitre corner (`buffer_add_mitre_join`) answers none of them. MobilityDB #4552, merged as `2b2ae6d5e3`. A hole that encloses no area under round joins is MobilityDB #4558, merged as `99fa91de99`, which answers 3000 squares with such a hole as the shrunk square less the buffer of the line the hole draws. Wrong on master without it: the L of area 12 shrunk by 0.3 reads 7.65 for 7.56, and a triangle grown by 1 reads 21.66 for 27.49 | CGAL agrees on 725 564 of 725 596 points under bevel joins and mitre limits 5, 1.5 and 1, none declined, the other 32 within 5e-16 of an edge of the answer |
| 22b | Surfaces winding around no point, whose ring runs out and back along itself or repeats one point, buffered as the closed line of the ring or the disc about the point, with every join, alone and as a member of a multipolygon or a collection. The question is decided exactly by the segments leaving and reaching every vertex along a line (`buffer_walk_winds_around_nothing`), not by the area, which is 0 for a figure of eight too. MobilityDB #4533 (merged as `1146ffabf9`). Left: a TRIANGLE of three points on a line, such a ring with arcs under bevel and mitre joins, and a curve shell whose way back writes the circle of an arc with other points | `Polygon((0 0,2 0,4 0,0 0))` by 1 is of area 8 + pi, where 4.858407 is read without it; of 15 000 rings of area 0 on a small grid, 13 697 wind around no point as counted in exact integers, and their buffers have the areas of those of their lines, but one whose line is refused |
| 22c | A hole whose outline grown by the distance touches the shrunk shell at its point furthest right, which the labelling of the components of an arrangement loses: of two components reaching one x, the one winding around a point of the other is labelled first (`arr_tie_encloses`). MobilityDB #4550, merged as `62bee3b0cc` | `Polygon((0 0,10 0,10 10,0 10,0 0),(8 4,9 5,8 6,7 5,8 4))` by -0.5 has the area 75.3862, where 81 is read without it; of 722 195 points about 8589 surfaces judged in whole numbers none is wrong and none is refused |
| 23 | Points, inputs with circular arcs, and collections of mixed dimension | Each by CGAL, arcs by CGAL's circular-arc support. Multipoints: MobilityDB #3862 (merged as `6a53d51054`), each point's circle as two counterclockwise arcs in the arrangement, a lone circle's run of one stretch being no chain; CGAL 44728 of 44728 on 300 multipoints, none declined, kernel speed 2.70 by 1. Arcs: MobilityDB #3888 (merged as `2e5ae9c74b`, the placement bisection beneath the arcs): a circular string, compound curve or multicurve under round joins and caps, and a curve polygon or multisurface under round joins, read off the exact arrangement. The offset of an arc is the arc about its own centre C, of radius R + r where it runs counterclockwise and R - r where it runs clockwise, on the far side of C where R - r is negative; C is a rational of its three doubles and R the root of one (`tower_arc_circle`), so an offset is a centred arc whose circle the tower holds (`Edge.offset`, `tower_circle_of`), and its ends are points of the circles of r about the input ends on the lines through C (`TangentPoint.arc`, a pointer to the input `ExactArc`, which carries its circle in doubles once). A whole circle is walked as its two halves on its diameter. A ring turns counterclockwise where the exact shoelace sign of the ring through every point fixing it (`ring_area_sign`) and the turn of every arc agree, each arc adding two circular segments of its own sign; else the older path. A hole the distance may cover is left out where it is a whole circle, else the older path; so are flat and square caps of a curve. The placement of a meeting was the cost: `tower_bisect`, a search for the doubles about an exact value outside the nine of EXACT-ARITHMETIC 4.5, ran every step in the tier of the whole predicate, so one step the pairs of doubles could not tell sent all of them to expansions (226 million instructions for a string of three arcs on nearly one circle, 220 of them placing two crossings); the bracket now goes on across the tiers and the pair tier reads its quotient to pair precision (`tower_dd_quotient`), 6.15 million, the answers byte-identical, its own commit under the arcs. The size of a tangent point was the other cost: the fields of the input arc held inline grew `TangentPoint` from 64 bytes to 88, and its node table, hashed on the pointer by the high half of its product with the golden ratio, then cost 1.1 percent more on `buffer_natural_1`, a line corpus no arc reaches; padding the old layout to 88 bytes cost the same, and a full avalanche of the pointer cost more than it saved (2.4 million instructions); holding the arc out of line, as an edge holds its tangent points, keeps 64 bytes and the plain hash, 0.12 percent above the commit beneath, the rest the offset read in `arr_circle` and `arr_stretch_box`. CGAL (Gmpq with exact roots; a point in the buffer within the distance of a segment, of an arc in its sweep or of its ends, or inside a surface by an exact ray parity, the parity the judge first lacked): 41268 of 41268 on 200 arc geometries at three distances, 11087 of 11087 on 60 discs with and without circular holes, none declined; caps 123132 of 123132 and multipoints 44728 of 44728 unmoved; the older path answered a point in a covered circular hole as outside (the witness of 049_geo_funcs). Flat and square caps of curves: MobilityDB #3892 (merged as `a332ba87f5`), the strips of the end elements and the round buffer of the curve between them (`buffer_capped_curve_offsets`), the strip of an arc bounded by its two offsets about its centre C and the segments across its ends on the lines through C, a square corner the end of an offset pushed along the tangent of its circle (`TangentPoint.along` on an arc), every point in the root of the circle; CGAL (`cgal_buffer_curvecap`, on the arc judge's core) 57760 of 57760 on 120 curves at 0.3 and 0.97 of their end arcs' radius, every row answered on the arrangement (a trace build counting the route), the cut asked at 0.001 of the distance off it since no answer in doubles has a side on it; an end arc no larger than the distance leaves the curve to the older path, where the normal segment sweeps through C into a lobe a single curve winds around -1 times: on 40 curves at 1.6 of that radius the segment-ended curves are answered on the arrangement, 856 of 856, and the older path answers 2026 of 7692 wrongly. End arcs the distance exceeds: MobilityDB #3902 (merged as `edf90a6303`), the strip two sectors with their apex at the arc's centre C, of radius R + r over the sweep and r - R over the opposite one, each bounded by one curve (`buffer_arc_strip_past_centre`), C a tangent point of the circle's root (`TangentPoint.k` 2, the centre c / w of `tower_arc_circle`), an arc of a half turn, its radii on one line (`certa_sum2_sign`, as `cert_arc_minor` reads it), bounded by one curve along that line, since the two sectors' radii overlapping there made the arrangement decline; CGAL 8548 of 8548 on 40 curves at 1.6 of their end arcs' radius, every row answered on the arrangement (a trace build counting the route). End arcs whose radius is not told apart from the distance: MobilityDB #4458 (merged as `3c1a4ae079`), the two radii compared exactly as two circles are (`buffer_arc_radius_cmp`), one sector about C where they are equal; CGAL 55926 of 55926 at the radius of the arcs and at the double on each side of it, 13146 of 13146 within 16 units in the last place of it, two buffers of one arc staying on the older path. Curves with several arcs of exactly one circle written with different points (`CIRCULARSTRING(3 4,0 5,-5 0,-4 -3,0 -5)`), at every distance and under every cap: MobilityDB #4460 (merged as `375aff9781`), the circles whose centres and radii meet as intervals compared exactly and the equal ones held as one (`arr_circles_unite`); CGAL 69270 of 69270 on curves of two and three arcs of one circle, 58881 without it. A flat cap whose line meets the inner circle of another end arc about the same centre (`COMPOUNDCURVE((3 -6,3 -11),CIRCULARSTRING(3 -11,0 -2,8 -6))` at 3): MobilityDB #4473 (merged as `913eefeab0`), the offset of an arc never told from its radius member (`arr_tangent_on`), which holds the distance and not the radius of its circle, the exact meeting of the segment with the circle deciding; CGAL 32400 of 32400 on 810 buffers of curves with a vertex at the centre of one of their arcs, 6 of them not answered on the arrangement without it, and on every point of the eleven other corpora judged with it. Left: the certificate for curves, not started, which follows the restructure of the certificate of polygon buffers. Rings whose arcs turn both ways: MobilityDB #3901 (merged as `66d7c5b791`), a simple ring read at its point furthest along x, then y (`buffer_curve_ring_right_sense`), a vertex where the walk's turn decides or the point (cx + R, cy) of an arc's circle within the arc where the arc's sense does, compared exactly (`meet_point_circle_side`, `tower_circles_right_cmp` on the arc's circle as its offset by 0), the shoelace-and-arcs rule kept where it decides; CGAL 44638 of 44638 on 100 simple rings each holding arcs of both senses, every row answered on the arrangement, the generator's first rings with inward bulges of a quarter of the chord crossing at a triangle's 60 degrees (inward bulges now at most 0.12). Mixed collections: MobilityDB #3898 (merged as `afc094d22f`), the offset curves of every member of a geometry collection, nested ones and a multisurface of polygons and curve polygons included, read off one arrangement (`buffer_round_member_rings`, dispatching each member to the offsets it has alone, `buffer_member_offsets`), sound because the curves of every member wind around each point of its buffer at least once and around no other point; a line among them walked as a curve of segments, as a multicurve walks its lines, a lone line keeping its certified route and a lone point the older path, which writes its disc as its whole circle. The polygons, multipoints, curve polygons and curves read their buffer through that one route, its edge array reserved once at two edges a vertex (`memcpy` had grown it to 20.6M instructions on `buffer_natural_1`, 549M against 530M, at kernel speed 1.04 once reserved). CGAL (the curve-caps judge reading points and surfaces, each surface's inside by the parity of its own rings) 46392 of 46392 on 80 collections of two to five members, 41 holding a line, under every cap, every row answered on the arrangement (a trace build counting the route); every other corpus of step 23 unmoved. Holes of arcs: MobilityDB #3923 (merged as `6eb0dfcc96` and `b9f5a72a38`). The rings of an arrangement nest by the box of their nodes (`arr_ring_box`, `arr_surfaces`), since the circle of an arc of a hole may reach past the shell holding it and the box of the hole's pieces then wrote the hole as a second shell, filled; and a hole lying within the disc of the distance about the centre of the smallest circle enclosing its defining points (`mec_radius_cmp_support`), each arc tested exactly by `tower_arc_within_disc`, is left out and the buffer answered on the arrangement. CGAL 23520 of 23520 on 60 discs each holding one hole of three to six arcs and segments at 0.5, 0.95, 1.05, 1.2 and 1.6 of the hole's radius, where 889 answered wrongly (166 kept holes filled on the arrangement, 723 covered holes on the older path); every other corpus of step 23 unmoved; the buffer cells at kernel speed 1.02, 1.09, 1.76 and 1.30 against GEOS 3.14 called directly |
| 23a | Lines, multilines and collections of points, lines and polygons with bevel and mitre joins under any cap: the line walked out and back, the sum of the strips of its segments, the corner piece on the outer side of every turn and the pieces of its caps. MobilityDB #4508 (merged as `bd372bf0f2`) | CGAL agrees with every answer under round, flat and square caps, bevel joins and mitre limits 5 and 1.2, none declined; the kernel speed against GEOS on recorded vessel tracks reads 1.04 to 6.76 with bevel joins and 1.22 to 5.39 with mitre joins at 1, 50 and 500 metres |
| 23b | Curves with round joins whose offsets touch where one of them ends, or leave one point along one tangent: the end cuts the other offset, the curves leaving a point are ordered in the root of the offset of an arc, and a curve the arrangement leaves open raises an error instead of taking the older path. The circle of an arc whose ends nearly meet is measured from one of them, and an offset going nearly all the way around stays a side where its ends are written at one point. MobilityDB #4535 (merged as `48759a35c3`) | CGAL agrees with 721 824 of 721 824 points about generated curves, curve polygons and pairs of curves under every cap, none declined, where 456 differ and 560 are refused without it; of 6000 arcs whose ends are 3e-323 to 0.04 apart 5993 have the area of the ring about their circle, and 7 raise the error, 3 with a coordinate below the smallest normal double and 4 whose radius is next to the distance |
| 23c | Curves, curve polygons and multicurves with bevel and mitre joins under any cap, the corner at a vertex that of two edges along the tangents of the two elements there; a curve of one point repeated is that point whatever the joins. TAKEN by DESKTOP-B8RRPID (2027-01-01), branch `geo/buffer-curve-joins`, which buffers the ring with arcs running out and back of 22b too | CGAL agrees with every answer under every cap, bevel joins and mitre limits 5, 3, 1.2 and 1, and one buffer of 4800 is declined, where telling two crossings 2^-52 apart takes seven square roots |
| 23d | An arc under a flat cap at a distance one double off its radius, with an end level with its centre: the inner offset is a circle smaller than the rounding of its centre, and the side of the centre its end lies on is decided exactly (`arr_node_right_order`). Since 23b a question left open on a curve raises an error, so this one is refused on a base with #4535 and without this row. MobilityDB #4548 (merged as `8aac40edab`) | `Circularstring(-2944 -5376,-2304 -3456,-640 -2304)` by 3199.9999999999995 is of area 26357805.41617293, 2 R^2 atan(24 / 7); CGAL agrees on 167 310 of 167 310 points about the buffers of 240 curves at their radius and one double off it, none declined, where 892 are refused without it |
| 23e | Lines whose two round end caps touch in one point, the ends twice the distance apart. The arrangement answers them and the rounding certificate declines some: a cap written through points rounded to doubles is an arc of a circle a few 1e-16 off its own, which meets the other cap a second time beside the contact, so the written rings cross. The middle point of a written arc is free along the arc and is to be chosen so that the two written circles meet at the contact alone. TAKEN by P-ULB-PF59GXL3 (2027-01-02), branch `fix/buffer-touching-caps` | `LINESTRING(5 7,2 2,9 3,9 7)` by 2 is refused, the written circle about (5 7) having its centre 5.46e-16 above it; 12 of 300 such lines are refused, and none of them at 0.99 and 1.01 of the distance |
| 24 | The older buffer path is deleted, and polygons narrower than an ulp of the output decline as lines do | No input reaches the older path; the corpora of steps 17 to 23 read the same |

### Where these steps stand

- **The written answer keeps the exact topology.** The arrangement is exact and its answer is
  written in doubles; a rounding certificate decides, by exact signs alone, that the written rings
  keep the exact topology: non-neighbouring written pieces lie apart by more than the bounds of
  their rounding, with every written piece read and the edges paired by boxes grown by the largest
  margin a test of theirs reads; two neighbouring segments turn apart; a round join, segment and
  arc, and two neighbouring arcs meet only at their shared vertex; the input lies inside, every
  written piece lying within its bound of an exact piece at the distance r; every ring keeps its
  sense; a place a bound cannot clear is decided by the exact meeting tests on the written pieces.
  It is a diagnostic branch, `probe/rounding-certificate`, not on GitHub. CGAL's circle-segment
  traits judge the written answers: 1 199 of 1 199 natural areas right and certified; on the
  polygons narrower than an ulp, 16 of 16 wrong answers the certificate reads fail it and 8 right
  ones are certified, while 28 wrong and 2 right answers come from the older path, which
  `geom_buffer` takes where the arrangement declines and no certificate reads (step 24). No answer
  CGAL finds wrong is certified. An arc's bound includes a third form, H3: its distance to the
  exact circle interpolated over its three written points, which clears 16 of the 40 places of
  natural areas at distance 1 that the exact tests decided; CGAL's circle-segment traits still
  find 1 199 of 1 199 natural areas right and certified, and no wrong answer certified.
  **Owed: speed.** GEOS is only the speed arm here, the answers being CGAL's to judge. On #3259
  and step 17, with the pieces of each edge swept by their boxes, the kernel speed, in time, reads 0.7380 and 0.8803 on natural areas at distances 1 and 50, 0.9372 on the joints, 0.9804 on the jittered holes and 0.1938 on lines at distance 1; the arrangement alone reads 1.06 on natural areas at distance 1. Filters cannot close it: with
  every test of the certificate switched off, its separate pass over the written pieces, the second
  pairing of their edges and the checks on rings meeting and keeping their sense still read 1.11.
  The owner's direction is both halves together: the certificate's tests run inside the
  arrangement's own passes, on the pairs its noding already reads, and the arrangement itself is
  made cheaper; filters ahead of the tests come after. The certificate pairs the written pieces
  themselves by one sweep of their grown boxes, an edge read against itself only where it has three
  pieces or more: on 40 lines at distance 1 the native pass reads 182M instructions, 147M with the
  certificate off, and natural areas at distance 1 read 750M against GEOS's 569M. Of the
  certificate's 397M there, the pairing takes 152M, the bound of each piece 155M, and the joins,
  the turns and the senses 63M; without the certificate the native pass reads about 571M, so the
  arrangement itself owes the last of parity too. On #3532's head the certificate reads a kernel speed of 0.762 on natural areas at distance 1 (746.6M against 569M), 0.8929 at 50, 0.9960 on the joints and 0.9833 on the jittered holes, and every other buffer cell at parity, lines at distance 1 1.37. There the native
  pass reads 537M with the certificate off and 746M with it on, so the certificate costs 209M
  where parity leaves it about 31M. The buffer of each row runs twice in the probe (384
  certificates for 192 rows), so per timed pass, its pass over the written pieces reads about
  156M: the bound of each arc piece about 56M, the sweep of the grown boxes about 33M, the ends of
  each pair about 26M and the loop over the pairs about 41M. That is about 1 660 instructions a
  piece against a budget of about 250. Of the 264 892 pairs the sweep finds, 251 754 share an end
  and are exactly each piece and its successor in its ring, and 13 128 do not. Only 20 928 pairs
  reach a test. The chord bound H1 cannot stand in for the bound of an arc piece: on 84 866 of
  88 192 arcs it is more than 16 times the smaller of H2 and H3. Removing the sweep and evaluating
  H2 and H3 more cheaply still leaves about 100M, so the certificate must cost per test, not per
  piece. Neighbours are read where the arrangement writes its rings, from ring order. Pieces that
  share no end are read on the pairs its noding already sweeps, which today pad the boxes by D alone
  and so need a margin that covers the arcs.
- **MobilityDB #3523**, merged as `0b4cb5b029`, sorts once the nodes a box read of the buffer's
  node index gathers, rather than shifting each into place, where a box of n nodes costs n squared
  on a long piece. Shifting them puts the line cells below parity, 0.145, 0.228 and 0.131 at distances 1, 50 and 500; sorting reads 3.72, 5.03 and 2.41, and every buffer cell stands at parity. Each read
  returns the same nodes in the same order by construction; CGAL agrees with 1 313 of 1 313 natural
  areas, 4 794 of 4 794 line queries and 27 056 of 27 056 line queries at distances near 1.
- **The exact signs of arcs past their expansions' range** are MobilityDB #3532, merged as
  `f0ce0988a6`. Two of the polygons narrower than an ulp
  run past 300 s on master with the certificate off: one sign on the older path, its expansions
  hundreds of components long and every one NaN, products past 2^1000 having left the arena
  unsafe while six routines owning an arena never read it. Those six read their signs checked and,
  where expansions cannot tell one, compute again in `WideDyadic`, as `tower_pred_run` does for a
  tower, declining only where that cannot hold them either; a sign untold through underflow, at
  two arcs of one round cap whose centres lie an ulp apart, is answered rather than declined. CGAL
  agrees with 1 313 of 1 313 natural areas and 4 794 of 4 794 line queries, no decline among them.
- **MobilityDB #3259**, merged as `1755213c73`, places the four meetings of
  the offsets and circles in plain doubles (two offsets sharing a centre, two sharing none, an
  offset and a circle, two circles of one radius), the same bits as the filters under a bound that
  holds theirs, and writes the tangent and circle edges in their place: the kernel speed reads 1.06, 1.12 and 1.78 at distances 1, 50 and 500 and 1.32 on the joints, CGAL
  agreeing on 1 313 of 1 313 natural areas, whose 11 998 crossings of two circles all take the
  plain doubles. Its margin at distance 1 is what the certificate spends.
- **Step 17** is MobilityDB #3442, merged as `781b7cd6b9` with the certificate of the rings of a
  line buffer earned on it. CGAL, as an exact distance set, agrees with every answer of the
  head: 36 960 of 36 960 straight queries, 274 of the 336 far-vertex lines with 62 declined, and of the
  1 576 AIS line queries 1 530 agree, 11 decline and 35 run past 60 s. The kernel speed reads 1.57, 3.52 and 2.22 on lines at distances 1, 50 and 500, and every one of the ten buffer cells stands at parity, 1.00 at its closest. That witness samples points, so the rings as written stay for
  the certificate above, whose earlier runs refuse those of 51 guard rows and 4 AIS rows.
  By the owner's decision of 2026-11-09, step 17 carries the certificate for the buffers of lines,
  which it adds. Where the certificate fails, that buffer is declined. With the certificate on, on
  the head of #3532, the line cells read 0.728, 0.274 and 0.437. Its certificate is earned by three
  things: the case of neighbours with an arc closed in the lemma, CGAL refusing none of the written
  rings on the guard, straight and AIS line corpora, and speed on all ten buffer cells. #3442
  carries it as "Certify the rings of the buffer of a line as
  written in doubles" (`ArrangeCert`, passed by the buffer of a line alone), with its test, a moored
  line whose written arcs cross beside their shared vertex. The lemma states it in the doc comment of
  `buffer_line_rings_certified`: of one ring, a written form that is simple, decided exactly, and
  turns as the exact ring does; the bounds H are read between rings and against the line. Two
  neighbouring written arcs meet where any crossing `arcarc_meet_exact` finds lies within both, the
  shared end lying on both chords and so within neither; AIS row 191 is a ring of such arcs CGAL
  finds not simple, and the certificate declines it. On the head, CGAL's circle-segment
  traits refuse the written rings of no buffer it answers: guard 167 answered and 135 declined,
  straight 1600 answered, AIS 1474 answered and 54 declined, every buffer whose rings CGAL refuses
  among those declined; CGAL finds the rings of 2 guard and 50 AIS declined buffers valid. As an exact
  distance set it agrees with 185 of 185 guard, 36 960 of 36 960 straight and 1 474 of 1 474 AIS
  queries answered. Kernel speed: lines 1.38, 3.65 and 2.29, natural areas 1.06, 1.11 and 1.77, every
  buffer cell at parity; `distance_geo` 0.157 under the 320 limbs, `distance_curves` arcs on every row
  and so information only.
- **The certificate of polygon buffers** is TAKEN by the Bins session on P-ULB-PF59GXL3, branch
  `geo/buffer-polygon-certificate`, a draft not on GitHub, kept in claude-kits
  `buffer-cert-kit/landing`. The speed it needs is merged as MobilityDB #4480 (`936f0dc53f`): the
  arrangement of a round buffer read with fewer instructions, every answer the same, at 0.918,
  0.866 and 0.551 of the instructions of GEOS on natural areas at distances 1, 50 and 500 and
  0.717 on the joints. With the certificate these read 0.997, 0.942, 0.580 and 0.840. A shell
  keeps its sense without reading its area, since it stays farther than r - H from the input; the
  bound of an arc under half a turn holds at 60 digits on 347 arcs, the largest displacement 0.168
  of the bound. The answers of the 1 199 natural areas are the same, and the 72 polygons narrower
  than an ulp decline. The draft declines each polygon it does not certify, which on random polygons
  of a small grid takes in 1 676 of 5 000 self-crossing ones with round joins, 9 of 5 764 valid
  ones, and 4 699 of 5 000 flat ones at each join. DECIDED (the owner, 2026-12-31: "as you
  recommend"): a polygon is declined only where its distance is hidden by the rounding of its
  coordinates, and every other one keeps its answer, uncertified. The certificate then changes no
  answer of a polygon, so it stays a draft and rewrites nothing of `fa099fb800`; it lands with a
  way to answer what it cannot prove, a boundary that touches itself first.
- **The buffer of a surface by a distance its rounding hides**, MobilityDB
  #4502, merged as `1ebd549db8`, holds that decision for every geometry
  holding a surface, asked at the scale the buffer is taken at: declined unless the distance
  exceeds 40 eps of the largest coordinate plus the distance, 32 eps being the most an arc bulges
  that is written as its chord and the rest the rounding of the points the bulge is read on. At 32
  eps alone, a triangle with a thin tip had its tip cut off at 32.0056 eps. CGAL agrees with 2 898
  of 2 898 answers at 41 to 100000 eps and with 1 779 of 1 779 on thin tips at 40.02 to 45 eps,
  where 7 of 322 at 4 eps cross the input; the 72 polygons narrower than an ulp decline and the
  1 199 natural areas read the same, at the same cost. The rule is stated in section 8.1 of
  `doc/specs/meos-exact-geometry.md` and in the manual entry of `buffer`. The bound is that of a
  round join: the chord of a bevel join may pass a narrow tip by less than the rounding at any
  distance, and is answered.
- **`tDwithin` where one argument alone has Z**: MobilityDB #4495, merged as `828a30a918`: the
  distance is the one in 2D, and is solved per edge as for two arguments without Z, where it was
  read off a buffer. Of up to 6 000 random pairs all read the 2D answer, where 1 060 did not, 156
  of them with no answer. CGAL agrees with 2 000 of 2 000 answers half way along a segment, and
  with 1 706 without the change.
- **A geometry scaled before its buffer** (MobilityDB #4490, merged as `2091040b08`) is brought to
  a largest coordinate of 1, where a shape small beside its distance to the origin falls under the
  absolute tolerance the bevel and the mitre joins read: past 2^40 it loses its joins, or all of
  an erosion, with no error. MobilityDB #4497, merged as `66c4a1d707`, brings it to 2^40 from
  below 1 and to 2^100 from beyond it. 1 000 random shapes keep their area at each of ten scales
  from 2^-300 to 2^300, 10 000 of 10 000, where 20 had another and 50 were declined. CGAL agrees
  with 67 260 of 67 260 points asked against the bevel buffers of lines up to 2^48 from the
  origin, and with 58 387 without the change.
- **The crossings of arcs of one curve**, MobilityDB #4498, merged as `79f4e7f485`:
  the exact bisection of a coordinate starts from its quotient read in pairs of doubles. The line
  buffer of a circle drawn as ten arcs takes 0.18 to 0.63 seconds on a loaded machine, where it
  takes 7.1 to 9.2 without the change. CGAL agrees with every answer of 13 corpora.
- **The arcs whose circle the doubles do not hold**, MobilityDB #4505,
  merged as `17cf73d606`: an arc nearly straight, one whose ends nearly meet and one whose products underflow read
  their circle exactly, and the middle of a written offset is read off its chord and sagitta where
  the centre lies far. On 1 020 arcs whose middle point stands from one rounding to a tenth of the
  chord off it, the area and the perimeter of the written ring, read at 60 digits, are right on
  1 020, and on 215 without it, none of which has a middle point within 1e-7 of the chord.
- **The box of a tiny arc**: MobilityDB #4486, merged as `61388c7c48`. The box stored with a round
  buffer holds an arc smaller than about 1e-54, the squares its radius is read from being under the
  smallest normal double.
- **The arc whose ends nearly meet**, two changes. MobilityDB #4506, merged as `a38ad5dbc9`: an arc
  whose two ends the middle point sees under an acute angle, decided exactly, makes the whole turn
  its sweep rounds to nothing, where its buffer was empty. MobilityDB #4517,
  merged as `a70c28476d`: a piece of the ring written from one point back to it is
  kept where it passes half a turn, and the offset of an arc carries the bound its centre is known
  with; no line of a merged task is rewritten, CGAL agrees on its 13 witnesses and every speed cell
  of the buffer is at parity. Of 6 000 arcs whose ends are 1 to 100 roundings apart, 2 075 buffers
  are off their closed form 4πRr by more than 1e-6 on master, 249 with the arcs above, 37 with the
  first branch and none with both.
- **A negative distance of a curve polygon or a multisurface**, branch
  `fix/buffer-negative-curve-surfaces`, MobilityDB #4523, merged as `c1d6c7c9fb`: eroded with round
  joins as step 22 erodes a polygon, where the answer was an empty surface with no error, by a
  function of its own (`buffer_round_curve_erosion`) beside that of step 22, which stays as merged.
  CGAL agrees with 14 529 of 14 529 answers, 9 more being declined, and with 1 346 of 1 346 for
  multisurfaces holding a polygon beside a curve polygon. A mitre or bevel join, a triangle, a
  TIN, a polyhedral surface and a collection holding a surface raise an error for a negative
  distance, and a zero distance answers the surface itself. Alone, without the two branches
  beneath, it erodes a disc drawn as one nearly closed arc to a wrong area with no error.
- **Square caps with bevel or mitre joins on the older path**: the outline of a line or a curve
  leaves out the two sides of the cap, so `LINESTRING(0 0,10 0)` by 1 reads the area 0 for 24 and
  a ring whose ends stand 1e-11 apart loses its hole. MobilityDB #4503,
  merged as `0ecca2551d`, draws them (`buffer_add_cap`), every speed cell at parity. 53 760 of 53 760 points asked against random lines with
  flat and square caps read the closed form, where 11 124 did not. It lands before step 23a. Step
  23a answers the same lines on the arrangement and takes what the older path still reads wrongly
  under bevel joins: a segment shorter than the distance (`LINESTRING(106 150,62 148,69 160)` by
  32) and a line running back along itself (`LINESTRING(0 0,10 0,2 0)` by 1, 14.2 for 20 under
  flat caps).
- **The corner of a mitre join of a polygon**, MobilityDB #4512, merged as `62411c4d8d`: the corner
  is read off the cross product of its two edges, where the sum it was read off cancels about a tip
  whose edges nearly turn back and at a nearly straight vertex cut at a limit near 1. Of 2 800
  triangles with a tip 1e-1 to 1e-14 high, each has the area of its closed form to 1e-14, where 1
  882 are off by more than 1e-9 without it, by up to 1.8 million times. CGAL agrees with 992 490 of
  992 490 answers under the limits 5, 1.5 and 1, every speed cell at parity.
- **The older mitre route** (`buffer_add_mitre_join`) notches the corner it should fill, with no
  error: every erosion of a polygon that turns inward (`POLYGON((0 0,4 0,4 2,2 2,2 4,0 4,0 0))` by
  -0.3 reads 7.65 for 7.56), which is step 22a's. A growth the arrangement left open
  (`POLYGON((0 0,4 0,4 3,2 3.1,0 3,0 0))` by 1 under the limit 1) reads 29.5104, as GEOS, on
  step 23a, which also draws the mitre corner of a line.
- **Left by these**, not started: a nearly closed arc at coordinates near 1e8 buffered by exactly
  its radius may come out larger by one disc, in 3 of 8 000; a mitre join of a triangle leaves the
  corner out, and a polygon does not (step 22a); a curve ring that crosses
  itself beside its rightmost point is read with the other sense and not refused; the crossing
  of the cuts of two thin tips is off by 4e-5 of the distance where they are 3e-12 high; a
  polygon running back along itself may write a ring 1e-15 wide that is not simple.
- **The union a relationship reads for a collection** of areal members not shown apart
  (`relate_union_edges`) cuts an edge of one member only where an edge of another meets it,
  MobilityDB #3829 (merged as `9601c1c7da`): master cut a curve polygon's edge where an adjacent arc of the same
  member meets it tangentially, about 1e-12 inside the edge, and located a point wrongly in the
  buffer of a multipolygon of two polygons. CGAL agrees with 15402 of 15402 points about the 192
  natural-area multipolygons, master with 15394; every relationship speed cell at parity. It is
  master's engine; step 16 replaces it.
- **Step 22** is MobilityDB #3831 (merged as `913d0f8d54`): the erosion of a polygon or a
  multipolygon with round joins is the region the exact offset curves of the complement's parts
  wind around clockwise (`buffer_round_erosion`), read with a sense the caller fixes
  (`arrange_wound_tangent_surfaces_signed`). CGAL agrees with 62800 of 62800 erosion queries of the
  ledger and 12366 of 12366 of the 192 natural areas, with no decline, where #3817's head declines
  1120 and 8920; every buffer speed cell at parity.
- **Step 20** is merged as MobilityDB #4180, at parity as its row states. **Step 16** is merged as
  MobilityDB #4346 (`7c3606b87a`): CGAL agrees with 26004 of 26004 answers of areas that run thin along one
  another and with 13500 of 13500 of areas that share arcs. Left: `geom_covers` read off the
  same relationship, and the boundary of the union in exact pieces of the edges of the
  members, which row GO32 of GEODETIC-OPERATIONS.md needs.

Step 18 is built on step 17, since on the older line path the frame moves lines the older path
declines into the range where it answers them wrong; alone, the frame loses seven real polygons
that answer without it (note 6 §6.6). Step 20 renames the round-join functions of `geo_buffer.c`
to the join style, so whichever of steps 17 and 20 lands second rebases across the other. Step 16
adds one optional base weight per input curve to the merge of overlapping stretches in
`geo_arrange.c`, the file steps 20 to 22 change: whichever lands second rebases across it.

## Decisions owed by the committers

1. **Do the instruments and an exact-reference corpus enter the repository's tests?** The buffer
   ledger and the CGAL judges need data sets and CGAL as a test-only dependency.
2. **Is the decline floor a merge criterion for the repository?** The steps apply it: a pull
   request does not merge when it turns an answer into a decline, even if every answer it keeps is
   correct.
3. **The licence of the protected-area polygons** must be confirmed before any of them is
   committed as test data.

## Open items

- **108 of the 129 functions that reach the native overlay, union and relationship routes are not
  run one by one** (appendix A of the notes). Each shares a route with functions that are, and an
  input of theirs that no native route reads is refused, in every build.
- **Four CGAL disagreements of 32 668 on the buffer ledger** are not attributed (note 6 §6.5):
  they may be the judge rather than the engine, and are resolved before either is called wrong.
- **The closed-form deviations of the buffer ledger**, 44 of its outward rows and 48 of its holed
  erosions, sit at the scales 2^−24 and 2^−27 alone and are the probe's area function, which strokes
  the arcs: measured by `geo_area` in place of `lwgeom_area`, the closed-form arm reads 0 areas off
  the formula (note 6 §6.5), on #3831's head 0 of the 1400 closed-form rows, the worst 1.34e-12
  relative.
- **No exact-reference run is recorded for convex hull, oriented envelope and the simplicity
  test** (note 4 §4.6). The centroid has one: MobilityDB #3171 (`d51b32e664`) states CGAL agreeing
  with every answer of its head over 75 rows in six classes.
- **The buffer at extreme coordinates** follows steps 17 to 24: an exact product can exceed the
  fixed width of the exact arithmetic from coordinates near 10^301, and a sign test past overflow,
  the node index and the cost of arcs at such spreads are owed. Inputs reaching them decline.
- **The offset curve and make_valid are exposed by no function.** Their behaviour is decided
  (note 4 §4.10), and no step builds them until a function exposes them.
