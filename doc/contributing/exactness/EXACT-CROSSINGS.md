<!--
  MobilityDB — Exactness: Exact crossings in the lifting infrastructure
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Exact crossings in the lifting infrastructure

**For discussion by the committers. Nothing here is merged or pushed.**
Master at the time of writing: `ed610318f8`.

## 1. Summary

A temporal value with **linear** interpolation crosses a value (or another temporal value)
inside a segment. MEOS must find that crossing to answer comparisons, spatial relationships,
distances and their ever/always forms. Discrete and step values never need it: they are
evaluated at their instants only. The scope is therefore every operation where **at least one
operand is linear**, including a linear operand against a step one.

On master, finding and dating a crossing has three defects:

- **A. A band drops real crossings.** A crossing closer than `1e-6` of the segment to either
  end is ignored. On a one-day segment that is 86.4 ms, 86,400 microseconds where the answer
  can be wrong.
- **B. The result at the crossing instant comes from a rounded value.** The walk interpolates
  the value at the instant it chose and compares that rounded value. It can then state a result
  that holds at no microsecond.
- **C. The band does not protect short segments.** The band is relative to the segment, so on
  a 1 ms segment a crossing inside the first microsecond passes it, and the walk builds two
  instants at the same timestamp:

  ```sql
  SELECT tfloat '[0@2001-01-01 00:00:00, 1@2001-01-01 00:00:00.001]' #<= 0.0005;
  -- master:   ERROR  Timestamps for temporal value must be increasing:
  --                  2001-01-01 00:00:00+00, 2001-01-01 00:00:00+00
  -- proposed: {[t@2001-01-01 00:00:00, t@2001-01-01 00:00:00.000001],
  --            (f@2001-01-01 00:00:00.000001, f@2001-01-01 00:00:00.001]}
  ```

Deciding with exact signs on the doubles, never with a band or an interpolated value, fixes all
three. The fix has one hard constraint and needs one decision:

- **Constraint (section 4):** the same crossing appears in several lifted forms, and master
  dates it at the same instant in all of them. Any fix must keep that, so it can only be done
  through **one shared primitive**, never walk by walk.
- **Decision (section 7):** which microsecond dates a crossing that falls between two
  microseconds. The recommendation is **the nearest microsecond, decided exactly, with a tie going
  to the even microsecond**: for instants, the rule that [Exact distance](EXACT-DISTANCE.md)
  applies to values.

The exact locator on its own costs 2.5–2.7× master's, about 15 ns per crossing. The whole
comparison still executes fewer instructions than master: −2.4% when half the segments cross,
−12.1% when none do (section 6, Performance).

## 2. A simple case

```sql
SELECT tfloat '[2@2001-01-01, 1@2001-01-02]' #<= 1.0000001;
```

The value falls from 2 to 1 over one day. It reaches 1.0000001 86399991359.99999 µs after the
start, just before 23:59:59.991360, and stays `<= 1.0000001` until the end. At 23:59:59.995,
for example, the value is 1.0000000579.

| | Result |
|---|---|
| master | `{[f@2001-01-01 00:00:00, t@2001-01-02 00:00:00]}`: false until the last instant, wrong over 8.64 ms |
| proposed | `{[f@2001-01-01 00:00:00, t@2001-01-01 23:59:59.99136, t@2001-01-02 00:00:00]}` |

`atGeometry` on a `tgeompoint` finds the same crossing correctly, because its code path
(`tpoint_geom_clip.c`) has no band. `tDwithin` on a `tgeompoint` has the same defect through
another band, `fabsl(t7 - t8) < MEOS_EPSILON` in `tpointsegm_tdwithin_turnpt`. It answers false
at 24:00, where the distance is exactly 1:

```sql
SELECT tDwithin(tgeompoint '[Point(2 0)@2001-01-01, Point(1 0)@2001-01-02]',
  geometry 'Point(0 0)', 1.0000001);
-- master: {[f@2001-01-01 00:00:00+00, t@2001-01-01 23:59:59.991359+00],
--          (f@2001-01-01 23:59:59.991359+00, f@2001-01-02 00:00:00+00]}
```

## 3. Where crossings are computed

Every `LiftedFunctionInfo` filled in MEOS was inventoried: 145 fillings. Every crossing or
turning-point computation in `lifting.c` sits behind a test that an operand is linear. The
walks that compute one:

| Result | Walk | Locator |
|---|---|---|
| Discontinuous, against a base value (`#=` `#<` …, spatial relationships) | `tfunc_tlinearseq_base_discfn` | `floatsegm_locate` (band) |
| Discontinuous, two temporals, both linear or linear against step | `tfunc_tcontseq_tcontseq_discfn` | `tnumbersegm_intersection` (band) or `tpfn_temp` |
| Continuous with turning points, against a base value (distance, bearing) | `tfunc_tlinearseq_base_turnpt` | `tpfn_base`, e.g. `tnumbersegm_intersection` (band) |
| Continuous with turning points, two temporals | `tfunc_tcontseq_tcontseq_single`, `tfunc_tlinearseq_tstepseq` | `tpfn_temp` (band, and `t7 - t8` for `tDwithin`) |
| Unary with turning points (`exp`, `ln`, `log10`, `sin`, `cos`, `tan`) | `tfunc_tlinearseq_turnpt`, `_set`, `_adaptive` | `tpfn_unary`, `tpfn_set`, bisection |
| Ever/always, against a base value or two temporals | `eafunc_tlinearseq_base`, `eafunc_tcontseq_tcontseq_discfn` | `floatsegm_locate` / `tnumbersegm_intersection` (band) |

The three kinds of result are wrong in different ways:

- **Discontinuous** (true/false): wrong answers at microseconds (A, B), or an error (C).
- **Continuous with a turning point**: a wrong value, at most slope × 1 µs, because the kink is
  placed at a rounded instant.
- **Ever/always**: wrong true/false answers from the band. This walk reads time as continuous:
  it takes the value as reached if it lies strictly between the end values. It never needs to
  date the crossing, so the exact existence test alone fixes it.

The discontinuous walk against a static value, `tfunc_tlinearseq_base_discfn`, computed its
result at a crossing on the value interpolated at the instant dating the crossing rather than on
the static value, so `x #= v` read false at a crossing it had found, for tfloat, tcbuffer,
tgeompoint and tnpoint alike. MobilityDB #3378 (`2812882904`) computes it on the static value, as the ever/always
walk does. The instant at which that result is stated stays master's, which this plan corrects.

The locator of a circular buffer, `cbuffersegm_locate`, builds three serialized points from the
centres of the segment's ends and of the value, only to call `pointsegm_locate` on them, for
every segment it reads. On 10 000 pairs of a trip and a static disc, this conversion takes 28% of
the time of `tcbuffer #= cbuffer`, and `?=` and `#=` cost 1.29 and 1.37 times their tgeompoint
counterparts. Reading the centres' coordinates instead answers the same and takes 1.60 and 1.67
times less time, but leaves the tolerance of `pointsegm_locate` in place, so it is not done
separately: the exact locator of section 5, called on the coordinates, removes both the tolerance
and the conversion.

Two further facts from the inventory:

- `cross_type` is read in `lifting.c` but set by no filling on master, so its branch never runs.
- The linear-against-step continuous walk asked for no turning points at all, and the
  circular-buffer distance declared no turning-point function unless both operands were linear.
  A distance therefore lost its minimum between two instants. This is independent of the band
  and is fixed by PR #2873, merged (section 9).

## 4. The constraint: one crossing, several forms

For a linear tfloat crossing a value v, the same crossing appears as:

- `x #<= v`: discontinuous, found by `floatsegm_locate`;
- `tdistance(x, v)`: continuous with a kink at the crossing, found by
  `tfloat_base_distance_turnpt`, which calls `tnumbersegm_intersection`;
- `x #<= v` with v a constant tfloat: discontinuous, found by `tnumbersegm_intersection`;
- `ever x = v`: continuous time, never dated.

Over 100,000 random crossings:

| Build | `#<=` float vs distance kink | `#<=` float vs `#<=` tfloat |
|---|---|---|
| master | 0 differ | 0 differ |
| exact dating in the comparison walk only | 50,024 differ by 1 µs | 50,024 differ by 1 µs |

Master is wrong near a bound but consistent: all forms date a crossing at the same instant.
Changing one walk breaks that, so that `tdistance(x, v)` reaches 0 one microsecond away from
where `x #<= v` changes. **The fix must be one primitive that every locator uses**:
`floatsegm_locate`, `tnumbersegm_intersection` and the turning-point functions, and through
them every walk, discontinuous, continuous and ever/always, in one change.

Ever and always read the crossing in continuous time, so `ever x = v` is true whenever v lies
strictly between the end values. The temporal result reads time on the microsecond grid, so
`x #= v` is true only at a microsecond where the value is reached exactly. The two can disagree
about the same crossing, by design: section 8 of
[What the exact crossings establish](EXACT-CROSSINGS-INSIGHTS.md) states what each form answers and
measures it.

## 5. The proposed code

One primitive per family: the **exact side of a segment at an instant**, the sign of a
determinant in the doubles. It uses `cross_product_sign`, master's filtered sign with an exact
fallback.

```c
/* The exact sign of x(t) - value on the segment [start@lower, end@upper] */
static int
tfloatsegm_side(double start, double end, double value, TimestampTz lower,
  TimestampTz upper, TimestampTz t)
{
  return - cross_product_sign(0.0, start, (double) (upper - lower), end,
    0.0, start, (double) (t - lower), value);
}

/* The microsecond dating the crossing, strictly inside the segment, or false
 * when that microsecond is a bound (no instant separates the crossing from it) */
static bool
tfloatsegm_crossing(double start, double end, double value, TimestampTz lower,
  TimestampTz upper, TimestampTz *t)
{
  if (value <= Min(start, end) || value >= Max(start, end))
    return false;                       /* exact: no crossing inside */
  TimestampTz d = upper - lower;
  double dd = (double) d;
  int dir = (end > start) ? 1 : -1;
  /* The nearest microsecond m is the one whose window (m - 1/2, m + 1/2]
   * holds the crossing: the estimate from the fraction is confirmed by the
   * exact signs at the two ends of its window */
  TimestampTz m = llrintl((long double) d *
    ((long double) (value - start) / (end - start)));
  while (m > 0 && dir * - cross_product_sign(0.0, start, dd, end, 0.0, start,
      (double) m - 0.5, value) >= 0)
    m--;
  while (m < d && dir * - cross_product_sign(0.0, start, dd, end, 0.0, start,
      (double) m + 0.5, value) < 0)
    m++;
  /* A crossing exactly at m + 1/2 is a tie, which goes to the even
   * timestamp: the parity is that of lower + m, not of m, so that the
   * crossing gets the same instant whatever instant its segment starts at */
  if (((lower + m) & 1) && m < d && cross_product_sign(0.0, start, dd, end,
      0.0, start, (double) m + 0.5, value) == 0)
    m++;
  if (m <= 0 || m >= d)
    return false;                       /* on a bound */
  *t = lower + m;
  return true;
}
```

In the walks, the result at the crossing instant comes from the exact side there, never from an
interpolated value. On a monotone segment a comparison takes one of three values:

```c
/* master */
tpvalue1 = tsegment_value_at_timestamptz(startvalue, endvalue, ..., tpt1);
tpresult = tfunc_base_base(tpvalue1, value, lfinfo);

/* proposed */
int sd = tfloatsegm_side(s, e, v, start->t, end->t, tpt1);
tpresult = (sd == 0) ? tfunc_base_base(value, value, lfinfo)  /* exactly on it */
         : (dir * sd < 0) ? startresult : endresult;
```

| Family | Side at instant m | Exact sign |
|---|---|---|
| tfloat vs float | `d(v - s) - (e - s)m` | `cross_product_sign` (master) |
| tfloat vs tfloat | `(x1s - x2s)(d - m) + (x1e - x2e)m` | `cross_product_sign` (master); not yet prototyped |
| tpoint `tDwithin` | `|P1(m) - P2(m)|² - dist²`, degree 2 | polynomial sign with an expansion fallback (exists for the circular buffer, not yet on master) |
| circular buffer | the same, with radii | same |
| turning points (min/max, bearing) | sign of the derivative | same pattern |

## 6. Proof

The prototype covers only the comparison walk against a base value
(`tfunc_tlinearseq_base_discfn`). It is evidence for the method, not the proposed change, which
must be the shared primitive of section 4.

**Oracle.** At each microsecond m the true side of the segment is the sign of
`duration * (value - start) - (end - start) * m`, a 2×2 determinant in the doubles decided
exactly. No tolerance and no rounded value enters the truth.

**Corpus.** Random one-segment tfloats, durations from 1 ms to 10 days, magnitudes from 1e-3 to
1e3, crossings near either bound, anywhere, or on a whole microsecond, the value optionally one
ulp away. `#<=`, `#<`, `#=`, `#>=` are read at the bounds and at the microseconds around the
crossing.

| Corpus | master | prototype |
|---|---|---|
| 20,000 cases (156,083 checks per operator) | 60,291 wrong checks | **0 wrong** |
| 200,000 cases (1,560,247 checks per operator) | stops with the error of defect C | **0 wrong** |

Master on the 20,000 cases:

| op | wrong near lower | near upper | anywhere | on a whole µs | cases wrong: band / found |
|---|---|---|---|---|---|
| `#<=` | 8988 | 9180 | 3 | 1341 | 6057 / 1341 |
| `#<`  | 8988 | 9180 | 3 | 1368 | 6057 / 1368 |
| `#=`  | 0 | 0 | 0 | 1701 | 0 / 1701 |
| `#>=` | 8988 | 9180 | 3 | 1368 | 6057 / 1368 |

The "found" failures are defect B. In one example the crossing lies in (562, 563] µs, and master
states `#<=` and `#=` true at 562, where the segment has not reached the value. The same harness
finds 60,291 wrong checks on master, so its 0 on the prototype is a measurement, not a blind
pass.

### Performance

The exact locator does more arithmetic than `floatsegm_locate`. It also lets the walk drop work
master does around the locator. Both effects were measured on the same machine, which other
work shares, so only ratios measured inside one process, or instruction counts, are reported.

**Method.**

- *Locator alone:* master's `tfloatsegm_intersection_value` (called from `libmeos`) and the
  exact locator are timed in the same process on the same 2 million segments (1 s to 10 min, a
  crossing inside each), 5 rounds. Only the ratio is meaningful.
- *Whole operation:* `tfloat #<= float` on a 1,000-instant random walk, two workloads: about
  half the segments cross the value, or none do. Counted in instructions with callgrind (exact
  and independent of machine load), and timed in wall-clock time against an untouched control
  (`tfloat + float`) in the same process, the builds interleaved.
- *Builds:* master, the exact locator confirming its estimate with 4 signs, and the proposed one
  confirming it with 2.

**The locator alone.** The proposed form rounds the fraction to the nearest microsecond and
confirms it with the exact signs at the two ends of its half-microsecond window. One filtered
sign is two products, a subtraction and a bound. The exact expansion runs only when the filter
cannot decide: 4 times in 8 million signs.

| Locator | Sign evaluations per call | Time relative to master |
|---|---|---|
| master (fraction and band) | 0 | 1.00 |
| exact, 4 signs | 4 | 3.4–3.8 |
| **exact, 2 signs (proposed)** | **2** | **2.5–2.7** |

That is about 15 ns more per crossing on this machine (master about 9 ns per call, indicative
only). The 2-sign and 4-sign forms return the same instant on all 10 million calls.

**The whole operation, in instructions (callgrind).**

| Workload | master | exact, 4 signs | exact, 2 signs (proposed) | change |
|---|---|---|---|---|
| about half the segments cross | 51,871,235 | 50,799,709 | 50,600,622 | **−2.4%** |
| no segment crosses | 23,085,998 | 20,266,669 | 20,286,689 | **−12.1%** |

**Where the instructions go** (both workloads together, inclusive counts):

| Function | master | proposed |
|---|---|---|
| `tfunc_tlinearseq_base_discfn` (the whole walk) | 64,574,833 | 57,350,816 |
| `tsequence_make` (building the result) | 20,897,069 | 21,247,571 |
| `tinstant_make` (building the result) | 15,303,962 | 15,382,251 |
| `datum_eq` | 8,080,180 | 5,920,000 |
| `tsegment_intersection_value` (dispatch, bound tests, locator) | 5,798,530 | inlined in the walk |
| `tsegment_value_at_timestamptz` (interpolation at the crossing) | 1,173,786 | not called |

Building the result is about 60% of the walk, and locating the crossing is a small part of it.
The exact path replaces the generic `datum_eq` and base-type dispatch of
`tsegment_intersection_value`, and the interpolation and comparison at the crossing instant,
with inline comparisons of the doubles and signs. That saving covers the extra 15 ns per
crossing and more.

**Wall-clock time** (median ratio to the untouched control over 18 rounds per build, builds
interleaved; lower is faster):

| Run | Build | About half cross | None cross |
|---|---|---|---|
| 1 | master | 3.029 | 1.145 |
| 1 | exact, 4 signs | 3.242 | 0.999 |
| 2 | master | 2.960 | 1.166 |
| 2 | exact, 4 signs | 3.141 | 0.949 |
| 2 | exact, 2 signs (proposed) | 3.365 | 1.043 |

Run to run, the same build moves by about ±10% here (in run 2 the 2-sign form reads slower
than the 4-sign one although it executes fewer instructions). The wall-clock differences are
therefore inside the noise, and the instruction counts are the measurement that decides.

## 7. The decision: which microsecond dates a crossing

With B fixed, every microsecond of the result is right whichever neighbouring microsecond dates
the crossing, because the walk reads the true side there. The rule decides only the error in
continuous time and which existing outputs move.

| Rule | Error in continuous time | #2852 case (crossing 0.0000096 µs before 12:00) |
|---|---|---|
| truncation (master's `(TimestampTz)(d * f)`) | < 1 µs, always early | `t` from just after 11:59:59.999999: the expected output moves |
| first microsecond at or after | < 1 µs, always late | 12:00, unchanged; a crossing just after a bound moves by 1 µs |
| **nearest microsecond (recommended)** | **≤ 0.5 µs** | 12:00, unchanged on both sides |

**The recommendation: the nearest microsecond, decided exactly, a tie going to the even
microsecond.** The reasons:

- **It is the rule of exact distance, applied to instants.** [Exact distance](EXACT-DISTANCE.md)
  answers a distance with the double nearest the exact quantity, a tie going to the double whose
  last bit is even. A `TimestampTz` is a count of microseconds, so the instant of an exact crossing
  is answered the same way: the microsecond nearest to it, a tie (the exact crossing at
  `m + 1/2`, where the exact sign is 0) going to the even one. Truncation is rounding toward
  zero, which no distance in MEOS accepts.
- **The error is smaller and has no direction.** The nearest microsecond is at most 0.5 µs from
  the crossing, on either side. Truncation is up to 1 µs away and always early, and that bias
  shows in aggregates. In `028_tbool_boolops_tbl` (section 8), 18 of the 100 fixture rows of
  `MAX(duration(whenTrue(temp #> 5)))` move by one microsecond.
- **Master truncates a rounded product, not the crossing.** `lower + (TimestampTz)(duration * f)`
  rounds `f` and then the product before it truncates. An exact crossing that falls **on** a whole
  microsecond is often dated one microsecond early: 0.7 of a day is computed as
  60479999999.99999 µs and stated as 16:47:59.999999. An exact corner of a cell walk falls in two
  different microseconds, so a walk holds the tile beside the corner for 1 µs and `spaceSplit`
  drops the corner instant. Computing truncation exactly would fix these too, but at the same cost
  the nearest microsecond is strictly better.
- **It decides no value.** Every quantity is computed exactly over continuous time. With B fixed,
  every microsecond of the result is right whichever neighbour dates the crossing. The rule only
  sets how far the stated instant lies from the true one.

**Neither `rint` nor a cast is this rule.** `rint(duration * f)` errs near a half microsecond, as
the cast errs near a whole one, since both read a rounded product. `tfloatsegm_crossing`
(section 5) confirms the window `(m - 1/2, m + 1/2]` with exact signs, and settles a tie exactly.

**Ties.** A tie is a crossing exactly at `m + 1/2` µs from the start of its segment, for example
a value rising from 0 to 1 over 3 µs, crossing 0.5 at 1.5 µs. It is detected **exactly**: `m + 0.5`
and the segment duration are exact doubles (below 2^52 µs, about 142 years), so the sign of the
segment's function at `m + 0.5`, decided by `cross_product_sign` with its exact fallback, is 0
exactly when the crossing is a tie, and never by rounding. The limit is the one
`cross_product_sign` documents: exact where no product of coordinate differences overflows or
underflows. The tie goes to the **even timestamp**:
- the parity is taken on the timestamp `lower + m`, never on the offset `m`. A crossing appears in
  segments that start at different instants (a synchronized segment starts where the other operand
  has an instant), and every form must date it at the same instant (section 4);
- it is unbiased, like ties-to-even on doubles, which [Exact distance](EXACT-DISTANCE.md)
  uses. Ties to the earlier or the later microsecond would be biased one way;
- it does not depend on the direction of the segment (rising or falling), nor on which operand is
  first;
- an even timestamp that is a bound of the segment means the crossing belongs to the bound, as for
  any crossing whose nearest microsecond is a bound.

The families whose sign is a polynomial of degree 2 (`tDwithin`, circular buffers, turning points)
detect a tie the same way, by the exact sign of the polynomial at `m + 0.5`.

**How it is adopted: never as a sweep.** A convention the tree shares is never rewritten site by
site, nor changed on its own without a fix that needs it. The nearest microsecond enters only
through the shared primitive of steps 2–5 (section 9). It switches every form of a crossing at
once, in the pull requests whose removal of the bands moves expected outputs anyway. Each moved
output is classified (dating only, or a correction) and moves by at most one microsecond.

**Outside those steps**, every site that dates a crossing, a new one included, keeps master's
truncation, computed exactly where the code is exact. One crossing carries the same instant in all
its forms (section 4), so no site switches on its own.

## 8. Blast radius

**Code (master `ed610318f8`).**

- `floatsegm_locate` / `tsegment_intersection_value` is called by the lifting walks
  (`tfunc_tlinearseq_base_discfn`, `eafunc_tlinearseq_base`), the restrictions
  (`tsegment_restrict_value`, `tnumbersegm_restrict_span`), the tiling
  (`temporal_tile_meos.c`), and the circular buffer and pose.
- `tnumbersegm_intersection` (tfloat against tfloat, and the tfloat distance kink) carries the
  same band.
- **Fraction bands** deciding a crossing or turning point: 16 lines in 8 files:
  `tsequence.c` (2), `tnumber_mathfuncs.c` (3), `tgeo_distance.c` (5),
  `tpoint_spatialfuncs.c` (2), `tgeo_spatialrels.c` (1, the `tDwithin` one), and
  `tcbuffer_distance.c`, `npoint.c`, `raster_quadbin.c` (1 each).
- **Sites that date a crossing** with `lower + (TimestampTz)(duration * f)`: at least 36, in
  12 files across temporal, geo, cbuffer and pose.

**Expected outputs.** The full regression suite (337 tests, all families, PostgreSQL 18) was
run on the prototype. Two tests move:

| Test | What moves | Kind |
|---|---|---|
| `030_temporal_compops` | `tfloat '[1@2001-01-01, 3@2001-01-11]' #< 1.000001` and its mirror: master states the bound's value over the 432,000 µs before the crossing; the prototype states the crossing at 00:00:00.432 and 23:59:59.568 | correction of defect A |
| `028_tbool_boolops_tbl` | `MAX(duration(whenTrue(temp #> 5))) FROM tbl_tfloat`: `03:36:45.567922` → `03:36:45.567923`; 18 of the 100 fixture rows move by ±1 µs, none by more | dating convention only |

This covers the comparison walk alone. The shared primitive reaches every form of section 4,
so its own run will move more outputs, and each will be classified the same way before it is
adopted.

## 9. Plan

**One rule for the whole tree:**

1. **Whether a crossing exists** inside a segment is decided by an exact sign on the doubles,
   never by a band on the fraction.
2. **The instant that dates it** is the nearest microsecond, fixed by exact signs, a tie going
   to the even microsecond. If that microsecond is a bound, the crossing belongs to the bound.
3. **The result at a crossing** is the result at the exact crossing over continuous time, never
   one computed from a value interpolated at the instant that dates it. Only that instant is
   rounded, so the value stated may differ from the value at its microsecond: the short segment
   of section 1 crosses 0.0005 just past half a microsecond, is dated at 1 µs and is true there;
   a crossing dated at a bound makes `?=` true with no instant at which `#=` is true.

**Steps.** Each is its own PR, with its own witness, the regression suite, and the fixture
diffs classified:

1. **Independent of the band, first:** the linear-against-step walk and the circular-buffer
   distance lose turning points (section 3): PR #2873, merged. The distance of a linear tfloat
   `[0, 2]` and a step constant 1 now reaches 0 at the midpoint, as it does against a linear
   operand.
2. **The shared primitive** for tfloat (the float locator, `tnumbersegm_intersection`, the
   tfloat turning points), with every walk that uses them switching at once: comparisons,
   distances, ever/always, restrictions. Consistency across the forms of section 4 is part of
   its witness. MobilityDB #3640, merged as `b8be143a79`: the float locators agree with the exact nearest
   microsecond on all 533988 float segments of the crossprobe corpus (332138 of 548989 before
   it); five expected outputs move, each row confirmed on exact rationals. Callgrind against
   master `83a67de4ea`, with about half of the segments crossing and with none: the comparisons
   with a float 0.971 and 0.935, `#=` with a float 0.659 and 0.934, `#=` of two temporal floats
   0.935 and 0.965, atSpan 0.984 and 0.996, atValue 0.969 and 1.000, sin and cos 0.990 and
   0.998, abs 0.994 and 0.986, the distance of two temporal floats 0.992 and 0.988, every walk at
   or below master.
   The value split it switches counts its bins by MobilityDB #3641, merged as `31764297c1`:
   `span_num_bins` and `tile_dim_count` read the quotient of two bins of one grid over the size
   as the nearest whole number, so `bins(floatspan '[1, 2]', 0.3)` holds the bin `[1.8, 2.1)` and
   `valueSplit` of that segment writes no piece past its arrays. The split places a value on a
   grid starting at its first bin, which rounds apart from the grid of the count, so
   `valueSplit` of `[0.1, 2.2]` by 0.7 leaves out the piece from 2.1 to 2.2; placing every value
   on the grid of the origin follows #3640, whose value split it rewrites.
   The ever and always walk of two temporal sequences, `eafunc_tcontseq_tcontseq_discfn`, reads
   only values the two sequences take, MobilityDB #3650, a draft: the end instant where the common
   period holds it, the open piece after an excluded start, and a step value up to its jump, never
   the value it jumps to. `tfloat '[1@2001-01-01, 2@2001-01-02)' ?= tfloat '[0@2001-01-01,
   2@2001-01-02)'` is false, the two meeting only at the excluded end. Callgrind against master
   `9b1cebc9b6` reads every walk within 0.1 percent of master, the geodetic within distance and
   the always covers of two circular buffers 27 to 41 percent below, and the ever covers of two
   circular buffers never covering 50 percent above: a segment with no turning point is read in
   its middle, since the turning point functions of the geodetic within distance and of the
   circular buffers can miss a meeting inside the segment, which step 3 decides exactly.
   The crossing branch of the same walk
   is #3640's, so #3650 rebases over it. The planar
   ever within distance of two temporal points, `ea_dwithin_tpoint_tpoint_exact`, reads its
   intervals closed in the same way: MobilityDB #3680, merged as `3057291650`, answers the ever within at
   instants the two share, an interval whose least squared distance is the square of the
   distance at one end alone being within where the sequences hold that end; CGAL agrees on
   40000 random pairs with frequent meetings at an excluded bound.
3. **tpoint and circular buffer:** `tDwithin` and its ever/always forms, and the distance
   turning points, through the same primitive with the exact polynomial sign.
   The turning points of the containment of two circular buffers come first, MobilityDB #3671,
   merged as `83a67de4ea`: `tcbuffersegm_contains_turnpt` decides a segment over which the clearance vanishes, a
   touch inside a segment and a point on the boundary at an end exactly, where the squared
   clearance alone hides the sign of the difference of the radii and reads a double root as none
   or as two. CGAL, with exact square roots, agrees with every
   answer of 40008 pairs of linear sequences over inclusive bounds; an ever or always walk decided
   at its first segment counts 10 instructions more than master, of 17000. With it, #3650 reads a
   segment of the circular buffers at its turning points alone.
   The meeting of two temporal points is decided on their shared time parameter, exactly, before
   it is dated, for the planar and the geodetic points alike. On master `615eddb294` two points
   meeting between two microseconds read as never meeting: `ever_eq_tgeo_tgeo` and
   `eintersects_tgeo_tgeo` answer false on 15 of 15 meetings at an odd number of microseconds
   (A from `(-h 0)` to `(h 0)`, B from `(0 -h)` to `(0 h)`, h = 0.1, 1, 10, D = 3 to 3600000003 us),
   tgeompoint and tgeogpoint alike, since the walks compare the two positions constructed at the
   dated instant (DESKTOP-B8RRPID's probe, 36 rows a type). The PLANAR case is decided by
   `tgeompointsegm_meet`: the difference of the points moves linearly from `start1 - start2` to
   `end1 - end2`, so they meet strictly inside the period where every coordinate of it changes
   sign strictly or is zero at both ends and the two differences are collinear, a zero
   `cross_product_sign` in each pair of coordinates; both walks then read the one point they meet
   at, as they do for geodetic points (MobilityDB #3670, merged, the
   owner's go of 2026-11-13; CGAL agrees on 4000 rows of 2D and 3D meetings, their one-ulp moves
   and random pairs). The GEODETIC case stays this step's: its band, `geogpoint_meeting_band`,
   goes with it, since a band at a point the engine constructs is removed by no longer
   constructing the point (the open question of #3656). MobilityDB #3693, merged as `8ed17f5485`, decides it where
   the doubles of the ends prove it, the band removed: on the equator, on one meridian, a segment
   and its reverse, and a segment and its mirror across the equator; two segments on different
   great circles stay undecided, and [what the exact crossings establish](EXACT-CROSSINGS-INSIGHTS.md)
   section 7 orders the pull requests that decide them. The first of them, MobilityDB #3696,
   merged as `5a1dbe03a2`, builds the correctly rounded `sin`, `cos`, `sinpi`, `cospi` and
   `atan2` of CORE-MATH, vendored under `core-math/`, into MEOS wherever the compiler has an
   unsigned 128-bit integer. MobilityDB #3705, merged as `f3336c4d07`, dates the meeting of a segment and its
   mirror across the equator whose end latitudes are not opposite, from the parameter computed
   with a bound on its error over that trigonometry, wherever the bound proves the nearest
   microsecond; CGAL::Gmpfr at 400 bits agrees on 7997 pairs, 193 over 1 to 30 years stated
   without an instant within 2^-47 of the period of a tie. By the owner's ruling of 2026-11-14,
   a pair neither proved to meet nor separated keeps its answer, so the certified separation of
   two segments goes with the refusal of the undecided pairs, the measured last step of the
   section 7 order. MobilityDB #3714, merged as `d89ea6519b`, meets two segments at the middle of their period
   where a half turn exchanging the ends of each proves it, about the axis through a point of
   the equator or about the axis of the poles, on one great circle or on two; an MPFR judge at
   2400 bits reading no family agrees on 5437 pairs.
   MobilityDB #3733, merged as `8381bfceae`, meets a point segment and a point value as the segment standing still
   at that value: tsegment_intersection_value reads a planar point through
   tgeompointsegm_crossing and a geography point through tgeogpointsegm_crossing, so no band of
   MEOS_EPSILON locates a point on a segment, and the ever walk against a value decides a point
   in continuous time; CGAL and MPFR agree on 3000 planar and 3000 geodetic pairs in both forms.
   MobilityDB #3741, merged as `c970ec2d1c`, reads one point of the sphere as one geography value: equality,
   order, sort key and hash read the longitude -180 as 180 and that of a pole as 0, and a
   temporal geography is compared by its period rather than its box, which is written in the
   longitudes the value spells; a CGAL::Gmpq judge agrees on 4000 pairs.
   MobilityDB #3756, merged as `23819c336f`, decides the redundant instants of a sequence on the doubles with no
   tolerance: geography points on the equator, on one meridian or at the middle a half turn
   proves, poses whose angle turns linearly, and the instants a restriction adds, each cut on a
   segment of the input and recognized bit for bit by the join; an MPFR judge at 2400 bits
   agrees on 4000 rows of three geography instants, where a 1e-9 band disagrees on 1511. It
   costs 1.21, 1.14 and 1.42 times the instructions on three tiling cells.
   MobilityDB #3811, merged as `9bcd02758b`, meets a geography segment and its mirror across the plane of a
   meridian where the first crosses it, the mirror decided on the doubles of the ends, and
   dates the meeting from the angle at which the first reaches the plane; of the 437,601
   pairs of segments of real AIS trips whose boxes overlap, 481 are such mirrors, and an MPFR
   judge agrees with the answers on the 794 pairs no other family decides. A bound on the
   distance of the two positions over the period, read in doubles and in wide arithmetic,
   with a first-order bound in wide arithmetic near the closest approach, proves apart every
   pair of those trips that no family proves to meet: 298,696 apart strictly inside the
   period and 114,286 meeting only at a bound, and a CGAL judge agrees on all 412,982. On
   the 5437 built pairs, 91 stay undecided, exactly those whose latitude 0 is moved to the
   smallest subnormal double, all of them pairs that never meet. By the owner's ruling of
   2026-11-19 a pair neither proved to meet nor separated is answered as no meeting, which
   is the answer of all 91, so the separation is a measure and no part of the engine; this
   closes the section 7 order.
   MobilityDB #3976, merged as `7fe448feeb`, meets a circular buffer segment and a circular
   buffer value as the point of centre and radius standing still at that value:
   tsegment_intersection_value reads
   it through tcbuffersegm_crossing, the cross products of pointsegm_meet_coord on the stored
   doubles dated by tnumbersegm_crossing to the nearest microsecond, and the ever walk against
   a value through tcbuffersegm_meet, so `cbuffersegm_locate`, its three serialized points and
   its band of MEOS_EPSILON are removed. A value 1e-9 off the segment in radius or centre no
   longer meets it, and a meeting `pointsegm_locate` dated at 23:59:59.999999 is dated at the
   midnight the doubles round to; a CGAL::Gmpq judge agrees on 6408 rows of benchmark
   segments against values in their middle, at their ends and moved by 1e-9. In the
   publication run of the paired tcbuffer benchmark on master `7fe448feeb` (median round of
   five, median spread 0.5%), `?=` with a static disc takes 0.58 times its tgeompoint
   counterpart and `#=` 0.61, against 1.47-1.89 and 1.07-1.54 before.
   A planar meeting `tgeompointsegm_meet` decides is still DATED by truncation:
   `tsegment_intersection` reaches `tgeompointsegm_distance_turnpt`, which states
   `lower + (TimestampTz) (duration * fraction)` of a closest-approach fraction and drops a
   fraction within `MEOS_EPSILON` of a bound, so a meeting decided true near a bound reads no
   instant. These are the 6848 planar disagreements of the crossprobe corpus, all one
   microsecond early. Every moving coordinate of the difference of the two points crosses zero
   at the one parameter of the meeting, so the crossing of #3640 on one such coordinate dates
   it to the exact nearest microsecond, with its bound ownership: MobilityDB #3683, merged as `b32c6db39f`,
   `tgeompointsegm_crossing`, the point twin of `tnumbersegm_crossing`, and the ever and always
   walk deciding a planar meeting in continuous time whichever microsecond dates it; CGAL agrees
   on the 15001 planar crossprobe rows and 9000 meetings near a bound.
4. **The remaining turning points:** unary functions, bearing, `tnumber_mathfuncs.c`.
   MobilityDB #3841, merged as `d3add96551`, dates the extremum of the product of two temporal floats, which the
   quotient also adds, at its nearest microsecond, a tie going to the even timestamp, on the shared
   machinery alone (EA12 of [the exact arithmetic](EXACT-ARITHMETIC.md)): `tfloat_arithop_turnpt`
   reads the signs of the derivative at the ends with no arithmetic where the four products share
   the sign of their factors, otherwise in doubles with a bound or as cross products of the doubles,
   proves the microsecond from the offset and its bound (`offset_nearest_bounded`), and elsewhere
   `linear_crossing_nearest` dates it from the exact sign of the derivative read by
   `polynomial_sign_exact`, the one sign at the middle of two microseconds where the bound leaves the
   extremum between them. A judge in exact rationals agrees with all 62000 pairs of claude-kits
   `oracle-kit/home/cpwork/exact-turnpt`; on 10000 of them the formula it replaces truncates 3035
   extrema, drops 1213 within 1e-6 of a bound, states 184 whose nearest microsecond is a bound and
   places 403 further off. Instructions of the product against that formula called in the same
   process: 1.027 on random values, 1.031 over long periods, 1.053 over wide binades, 1.88 for
   extrema within 3 microseconds of a bound and 2.70 for extrema at a tie, where the one exact sign
   proving a zero is read on the exact tier of the shared ladder, a cost the owner accepted on
   2026-11-19. Left in this step:
   the bearing, whose north passage turns 2π into 0, a jump no continuous linear result states, so
   dating it needs a ruling on how the result states the jump; and the instant of `exp`, `ln` and
   `log10` where the chord departs most from the curve, a transcendental offset whose nearest
   microsecond needs error bounds on `expm1` and `log` that the vendored CORE-MATH does not provide.
5. **The raster grid walks** of `raster_quadbin.c`: `tpointseq_raster_point_traverse` dates each
   line of the grid a trip crosses as `inst1->t + (TimestampTz) (dt * s)` and reads the value at
   the fraction `s`, a hair off the line it crosses. The nearest-pixel walk,
   `tpointseq_raster_value_traverse`, dates a crossing by the truncation of its exact instant by
   rule, the pixel left holding that microsecond (CW9 of the cell walks plan, MobilityDB #3544,
   ruled by the owner on 2026-11-15), so it is no part of this step. Witness, the second listing of Sect. "Nearest and Bilinear Values" of
   chapter 5 of the Vol2 book, over the raster `Depth` of the companion's
   `chapter5/map_algebra.sql`:

   ```sql
   SELECT asText(rasterValue(tgeompoint '[SRID=25832;Point(600020 6400150)@2025-01-01 08:00,
     SRID=25832;Point(600380 6400150)@2025-01-01 08:06]', Rast, 1, true, 'bilinear'))
   FROM Depth;
   ```

   The trip runs along the centers of the third row, whose values 10, 12 and 14 lie on a line,
   so the answer the book prints merges them: `[9@08:00:00, 9@08:00:30, 10@08:02:10,
   14@08:05:30, 14@08:06:00]`. Master `c2fa764b22` dates the crossing of the center at exactly
   08:03:50 one microsecond early and reads its value there, so the points stop being collinear
   and stay: `[9@08:00:00, 9@08:00:30, 10@08:02:10, 11@08:03:00,
   12.0000000000001@08:03:49.999999, 13.000000000000203@08:04:40, 14@08:05:30,
   14@08:06:00]`. The turning-point listing that follows it in the book, whose crossings fall on
   whole minutes of a trip of 4 minutes, already answers as printed. The companion's
   `chapter5/expected/fields_along_trips.out` still holds the error this listing raised before
   `rasterValue` read bilinear values along a trip; it takes the printed answer when this step
   merges.
   MobilityDB #3823, merged as `5fd29b0597`, dates each crossing of a line of pixel edges or of pixel centres at its
   nearest microsecond, a tie going to the even timestamp, from the exact truncation of the
   crossing over twice as many half microseconds (`raster_cross_nearest`, the offset callback of
   a grid taking a line of pixel centres), reads the value on the line itself, and dates the
   extremum inside a half-pixel square at its nearest microsecond with no band about the ends of
   its piece; 500_raster answers the book's listing as printed. Over 4000 trips crossing rasters
   of 3 to 6 pixels a side, a judge in exact rationals counts 5015 instants of master's answers
   that are the truncation of a crossing and not its nearest microsecond, and 17 with the
   change, all in segments of 7 and 1001 microseconds crossing 3 to 11 lines, where several
   crossings and extrema share a microsecond.

Steps 2–5 carry the dating rule of section 7. If the committers keep truncation instead, the
steps still apply with truncation computed exactly. The #2852 expected output then moves by one
microsecond, to a result that is equally correct at every microsecond.

**Schedule.** DECIDED BY THE OWNER 2026-11-12: steps 2–5 proceed beside the open rows of
[Exact distance](EXACT-DISTANCE.md) (ED24, #3484, is a draft), not after them. The dating rule of
section 7 enters only through the shared primitive, every lifted form of a crossing at once. A
geodetic meeting is decided, in a pull request apart, where the two great-circle points at the
instant of closest approach lie within a distance band sized to the rounding of their construction
(`tgeogpointsegm_intersection`), and the two crossing walks of `lifting.c` evaluate the function on
one point there; that pull request keeps master's dating, and step 3 decides the geodetic meeting on
the parameter of the segments, without constructing the points, and removes the band. Steps 2–5 share their readers in `lifting.c` with
[Any number of turning points in the lifting](N-TURNING-POINTS.md). The order is: that note's
first pull request (one turning-point callback per arity, with the same results), then steps 2–5
here on the merged readers, then that note's intervals of any number and its rigid geometries.

**EX1: the temporal distance of a point and a geometry at a crossing, MobilityDB #4186, MERGED
as `b8677365ce`.** By
rule 3, the temporal distance states 0 at the instant dating a crossing of a temporal point and a
geometry. On master `d781631cb3`, `tdistance_tgeo_geo` states the distance at the dated
microsecond instead: a trip from `POINT(17.25 35)` to `POINT(13.75 54.25)` over one minute
crosses `LINESTRING(13 51.5, 24 27.5)` about 37 s in, and its least value is 6.93e-08; CGAL
disagrees with the least value on 130 of the 227 rows of the g94 distance witness
(`cpwork/g94/oracle/distfns.manifest` of the oracle kit, label `g94-tdistance`). #4186 states each
turning point of a segment against a geometry of points and segments at its exact event
(`point_motion_edge_event`): the closest approach to a vertex, the crossing of the line of an
edge and the passes of the foot of the point over the ends of an edge, each dated at its nearest
microsecond through `linear_crossing_nearest` and stating its value over continuous time. The
nearest approach instant, and the nearest approach to a point at rest, date the same event at the
same microsecond. On its head the witness agrees 227 of 227, and `nad_tgeo_geo`, `nai_tgeo_geo`
and `shortestline_tgeo_geo` 228 of 228. Open: a geometry with an arc keeps its reading at the
dated microsecond, the crossings of a circle being roots of a quadratic; EX1 is done for arcs when
they are dated through the same primitive.

**The meeting of two temporal 2D poses, MobilityDB #4191, MERGED as `7aa0e54ff9` (step 3
for the poses).** Two segments of temporal 2D poses take one pose where their positions are one
and their angles are one. On master `cbeae707da`, `tposesegm_intersection` decides the meeting on
the positions alone and the lifting compares the two poses at the microsecond dating it, so a
meeting between two microseconds is lost, and the positions alone cannot place a meeting of the
angles at one position. #4191 decides both exactly (`pose2dsegm_meet`), dates the meeting of moving positions
through `tnumbersegm_crossing` and a meeting of the angles alone through `wide_frac_nearest`, and
gives both lifting sites one predicate, `tsegment_meet_decided`, naming the types whose meeting is
decided exactly: floats, points and 2D poses. A CGAL oracle in rationals agrees on 6923 of 6923
pairs (`cpwork/pose-meet/oracle/meet.manifest`, label `tpose-meet`); the positions alone disagree
on 2822. The temporal 3D poses join the predicate through #4199; the temporal network points
through #4195, merged.

**The meeting of two temporal circular buffers, MobilityDB #4192, MERGED as `f0adfc3cdc` (branch
`fix/tcbuffer-meeting-exact`, step 3 for the circular buffers).** Two segments of temporal circular
buffers take one buffer where their centres are one and their radii are one. On master `7aa0e54ff9`,
`tcbuffersegm_intersection` dates the nearest approach of the two points (x, y, radius) in doubles,
truncated to the microsecond, and the lifting compares the two buffers interpolated there, so a
meeting between two microseconds is lost. #4192 decides it exactly through `tcbuffersegm_crossing`,
which takes two segments, a buffer standing still being a segment whose two ends are that buffer:
`pointsegm_meet_coord` on the three coordinates and `tnumbersegm_crossing` on one that changes
sign. `tcbuffersegm_intersection` is removed, and `tsegment_meet_decided` names the circular
buffers. A CGAL oracle in rationals agrees on 7000 of 7000 pairs
(`cpwork/cbuf-meet/oracle/cbuf.manifest`, label `tcbuffer-meet`); the centres alone disagree on
2114. The composition of `pointsegm_meet_coord` and `tnumbersegm_crossing` recurs in five
crossings; three of them (points, pointcloud points, circular buffers) have its plain shape, the
geography points state the meeting before dating it and the 2D poses read the coordinate for the
angles too, so it stays at each site.

**The meeting of two temporal pointcloud points, MobilityDB #4193, MERGED as `59e90056bc` (branch
`fix/tpcpoint-meeting-read`, step 3 for the pointcloud points).** `tsegment_intersection` decides the
meeting of two pointcloud point segments exactly (`tpcpointsegm_crossing`), but on master
`f0adfc3cdc` `tsegment_meet_decided` leaves them out, so the lifting compares the two points
interpolated at the microsecond dating the meeting, which differ wherever it falls between two
microseconds. #4193 names them in the predicate. A CGAL oracle in rationals agrees on 7000 of
7000 pairs of points of a schema of three double dimensions
(`cpwork/pc-meet/oracle/pc.manifest`, label `tpcpoint-meet`); the points compared as interpolated
at the dated microsecond disagree on 2770, every meeting of the corpus.

**The meeting of two temporal network points, MobilityDB #4195, MERGED as `311ba5dcc9` (branch
`fix/tnpoint-meeting-route`, step 3 for the network points).** On master `f3539bd4dc`,
`tnpointsegm_intersection` converts the four ends of two
network point segments into geometry points and decides the meeting of the chords between them,
which leave the route wherever it bends between the ends. `tnpointsegm_crossing` decides the
meeting on the route: two segments on one route meet where their positions cross
(`tnumbersegm_crossing`), two segments on two routes never meet, and `tsegment_meet_decided` names
the network points. A CGAL oracle in rationals agrees on 7000 of 7000 pairs of segments on the
routes of four vertices or more (`cpwork/tnpoint-meet/oracle/np.manifest`, label
`tnpoint-meet`); the meeting of the chords disagrees on 5439 of them.

**The meeting of two temporal 3D poses, MobilityDB #4199, merged as `83e9c39c57` (branch
`fix/tpose3d-meeting-exact`, step 3 for the 3D poses).** On master `868c7c1123`,
`tposesegm_intersection` decides the meeting of two 3D pose segments on their positions alone and
the lifting compares the two poses at the microsecond dating it, so a meeting between two
microseconds is lost, a pair whose rotations differ by less than an ulp reads as a meeting, and
the positions alone cannot place a meeting of the rotations at one position. `pose3dsegm_meet`
decides it exactly: where the positions move apart, at the fraction they share
(`pointsegm_meet_frac`), dated through `tnumbersegm_crossing`; where they are one, on the planes
of R^4 the two turns span: no shared line, never; one plane, the turn `p1 p2*` against the
rotation `q3 q1*`; one shared line `X`, both turns reaching `X` at one ratio, compared by
`atan2_ratios_cmp`. Two ratios of two turns about two axes that the enclosures do not separate
at `ANGLE_LAST_BITS` and that are no rational of a denominator up to 2^20 raise an error: the
equality of two ratios of angles is beyond any known decision procedure. `tsegment_meet_decided`
names every pose type, the 3D temporal rigid geometries included. A CGAL oracle in rationals and
MPFR at 4096 bits agrees on 6600 of 6600 pairs of segments (`cpwork/pose3d-meet/oracle/pose3d.manifest`,
label `tpose3d-meet`), master on 4183; the positions alone disagree on 3223. At head `81c8b12993`
the exact fraction of two integers is the public `wide_frac_of_int64` of `geo_dyadic.c` that
`geo_funcs.c`, `geo_trig.c` and `pose.c` share, `pose3d_relative_hemi` reads
`pose3d_relative_hemi_wide` and `pose3d_split_run` reads `pose3d_turn_plane`; the oracle agrees on
6600 of 6600, and the kernel speed is at parity with GEOS on all 26 cells (`distance_geo` 2.007).

**The meetings of temporal pose chains and rigid geometries, MobilityDB #4202, merged as `b4be7d987e` (branch
`fix/tposechain-meeting-exact`, step 3 for the pose chains).** On master `63424f353b`,
`posechainsegm_locate` compares the ratios of the 3D links of two chains within `MEOS_EPSILON`,
the meeting of two chains is read from the composed positions and dated by truncation, and a
temporal rigid geometry meets a value at the truncated fraction of the period (`datumsegm_locate`).
`posechainsegm_meet` decides it exactly through `posesegms_meet`: each pair of links states where it
meets as a place (`PoseMeetPlace`: never, throughout, at an exact fraction, at the ratio of a
rotation on a turn), the places are intersected, and the one left is dated once at the nearest
microsecond. A value is a segment standing still at it, so poses, chains and rigid geometries meet
values through the same kernel; the layer that located a pose on a segment as a ratio
(`posesegm_locate` and its family) and `tgeompointsegm_intersection` are removed. A CGAL oracle in
rationals and MPFR at 4096 bits agrees on 3600 of 3600 pairs of chain segments
(`cpwork/posechain-meet/oracle/chain.manifest`, label `tposechain-meet`), the code it replaces on
2579; the accept control agrees on 3600 of 3600 and the refuse control, the first link alone,
answers otherwise on 837, every one refuted. The pose oracles answer as before (6923 2D and 6600 3D
pairs, 82473 of 82473 dated values, label `tpose-date`), and the kernel speed is at parity with GEOS
on all 26 cells (`distance_geo` 2.007).

**The cell walks on the H3 release.** The rows of the five H3 unit tests of MEOS
(`meos/test/unit/h3`: the ring crossings, the cells holding a position, the planar walks and covers,
the geodetic covers) are the answers of the exact oracles of the cell walks
(`doc/specs/meos-cell-walks.md`) on the outlines H3 4.6.0 states, the one release
`H3_REQUIRED_VERSION` names, and the Test MEOS compilation workflow runs them after building MEOS:
MobilityDB #3856. On the outlines of 4.6.0 the rows computed on 4.2.0 failed on 13, 24, 18, 4 and 5
rows, the oracles giving MEOS's answers on every one of them; judged again on 4.6.0, the 35 tests of
the MEOS build pass. Each row keeps the kind it is there for: a ring row dated by the doubles at
another microsecond, a position the library's `latLngToCell` places in another cell.
