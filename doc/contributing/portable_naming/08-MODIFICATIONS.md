<!--
  MobilityDB — Portable Naming: Family 8 — Modifications: `insert`, `update`, `merge`
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Family 8 — Modifications: `insert`, `update`, `merge`

[Back to the index](00-INDEX.md)

`insert`, `update` and `merge` are keywords Flink 2.0.0's parser refuses unquoted; Spark 3.5.1
neither defines nor refuses them. MobilityDB declares at master `3e507c9695` `insert` 20 times,
`update` 20 times, and `merge` 53 times: 36 functions and 17 aggregates.

## What these functions are

They modify a whole temporal value: `insert(t1, t2, connect)` adds the instants of `t2` where
`t1` has none, `update(t1, t2, connect)` replaces `t1` by `t2` wherever `t2` is defined, and
`merge` joins temporal values that agree where they meet, two of them or an array. Users call
them by name, and the manual documents them in the Modifications section of the temporal
chapters, so PostgreSQL keeps these names (rule 2).

## The signatures

| Name | Operand types | Signatures | Wrapper | MEOS function |
|---|---|---|---|---|
| `insert` | the 20 temporal types, `(t, t, connect boolean DEFAULT TRUE)` | 20 | `Temporal_insert` | `temporal_insert` |
| `update` | the same 20 | 20 | `Temporal_update` | `temporal_update` |
| `merge` | 18 temporal types, `(t, t)` | 18 | `Temporal_merge` | `temporal_merge` |
| `merge` | the same 18, `(t[])` | 18 | `Temporal_merge_array` | `temporal_merge_array` |
| `merge` (aggregate) | 17 temporal types | 17 | `Temporal_merge_transfn` | |
| | **Total** | **93** | | |

The 20 temporal types are `tbool`, `tint`, `tbigint`, `tfloat`, `ttext`, `tjsonb`, `tgeompoint`,
`tgeogpoint`, `tgeometry`, `tgeography`, `tcbuffer`, `tnpoint`, `tpose`, `tposechain`,
`trgeometry`, `th3index`, `tquadbin`, `ts2cell`, `tpcpoint`, `tpcpatch`. The counts read the SQL
with its comments removed (`f6/live_fns.py`,
`f89/live-fns-3e50.txt`).

Two gaps show in the table:

- **The function `merge` lacks `tpcpoint` and `tpcpatch`** (18 of the 20 types), while `insert`,
  `update` and the `merge` aggregate cover them and `temporal_merge` is generic over every
  temporal type. The two SQL declarations and their tests are missing, nothing else.
- **The aggregate `merge` lacks `th3index`, `tquadbin` and `ts2cell`**, which carry `mergeAgg`
  alone. This one is by design: `mergeAgg` is the aggregate's canonical name over all 20 types, and
  the bare `merge` stays as the name of the types released before it.

## Final names by the decided rules

| Flink and Spark name | Replaces | Signatures |
|---|---|---|
| `temporalInsert` | `insert` | 20 |
| `temporalUpdate` | `update` | 20 |
| `temporalMerge` | the function `merge` | 36 (40 once the gap closes) |
| `mergeAgg` | the aggregate `merge` | 17, already declared as `mergeAgg` over 20 types |

- **The prefix is `temporal`** (rule 3 excludes only the internal classes `talpha`, `tnumber`,
  `tspatial`, `tgeo`, `tpoint`): each function takes whole temporal values of any type, and no
  base type has the operation (rule 4 does not apply), as for `temporalLowerInc` and
  `temporalHash`.
- **The aggregate takes no alternative name**: Flink and Spark register it as `mergeAgg`, its
  `Agg` spelling, which `@sqlaggfn merge(), mergeAgg()` already states on
  `Temporal_merge_transfn`. `temporalMerge` belongs to the function alone, since a scalar and an
  aggregate sharing a name fail at load in DuckDB.
- **The other modifications keep their names** (rule 7): `deleteTime`, `appendInstant` and
  `appendSequence` conflict with nothing, and each is its own operation with its own name,
  unlike `lowerInc`, which qualifies `lower`.

## What a deletion that connects removes

`deleteTime` with `connect` true, its default, removes the instants that the time value covers and connects
the last instant before and the first one after them, as the manual states, whatever the type of the
time value (the owner, 2026-12-29: "ensure your solution is the semantically correct and cleanest
and North Star solution"). A sequence set follows the rule of a sequence:

- the consecutive sequences whose time gaps the time value covers whole lose their instants as one
  sequence, so no instant remains at a deleted timestamp between them;
- a time gap that it covers only in part remains, and so does a connection that no sequence can
  hold, such as one between two routes of a network;
- a value whose first or last instant is removed starts or ends at the next instant that remains,
  with an inclusive bound; an excluded bound alone is not an instant, so nothing remains.

MobilityDB #4416, MERGED as `ed0a54f9fb`: `tcontseqarr_delete_tstzspanset_iter` of
`meos/src/temporal/temporal_modif.c`, the manual in English and Spanish and `022_temporal.sql`.
20000 random deletions agree with the answer read off the input; on master 12585 differ from it.

MobilityDB #4405, MERGED as `1b1d028815`: `insert`, `update` and `deleteTime` leave
apart the fragments of a temporal network point that are on two routes, as `merge` does (the owner,
2026-12-29: "as you recommend"), and `appendInstant` takes an instant on another route after a gap.

`appendInstant` keeps the start that a sequence excludes, and an instant at the timestamp of an
excluded end takes the place of that bound, for every type. MobilityDB #4420, MERGED as `1f231459f6`:
`tsequence_append_tinstant1` of `meos/src/temporal/temporal_modif.c`, `022_temporal.sql` and
`052_tpoint.sql`; 1118 of 19068 random appends differ from the value read from the same instants
without the change, and none with it.

MobilityDB #4418, MERGED as `56069a874f`: `insert`, `update`, `merge`,
`appendInstant` and the sequence sets refuse to put together temporal pose chains of different
numbers of links, with the error of a sequence; `ensure_spatial_validity` of
`meos/src/geo/tgeo_spatialfuncs.c` states it once.

The C functions over a geometry that take a geography, measured on 2026-12-30 (the SQL functions take
a geometry alone):

- `geo_points`, `geo_pointarr` and `line_point_n` answer the right points as a geometry; they answer
  a geography;
- `line_interpolate_point`, `line_substring`, `line_locate_point` and `tpoint_twcentroid` compute in
  the plane of the degrees. Half of `(0 60, 90 60)` is `(45 60)`, 868649 m away from that line; half
  of `(0 0, 0 60, 60 60)` is 6654073 m along it, where half of its length is 4942724 m; the centroid
  of a point that goes from 170 to -170 degrees on the equator is `(0 0)`.

A geography is not refused: the fraction of a length is a metric notion, defined on the ellipsoid and
on the sphere, and PostGIS answers `ST_LineInterpolatePoint`, `ST_LineSubstring` and
`ST_LineLocatePoint` for a geography (the owner, 2026-12-30, on the refusal proposed before: "imho
you are wrong"). What `ST_LineInterpolatePoint` of PostGIS 3.6.3 answers, over 400 random lines of
each kind:

- on the spheroid, its default, the point leaves the line, whose edges are great circles: by a median
  of 4.4 m and at most 41 m for edges of up to 8 degrees each way, by a median of 1420 m for
  world-wide ones;
- on the sphere (`use_spheroid => false`) the point is on the line, to less than a micrometre;
- the Z is not computed: `(0 0 10, 10 0 20)` at one half has Z `4.7e-310`, where the geometry has 15.

The rule is the one of sections 3.1 and 3.3 of the geodetic specification (MobilityDB #3992) and of
the argument `spheroid` in `doc/portable_sql.xml`: a position is on the great circle of its edge, and
a length is measured on the spheroid by default. The owner approved the surface on 2026-12-30
("agree"):

- `lineInterpolatePoint(geography, float, spheroid boolean DEFAULT true)`,
  `lineSubstring(geography, float, float, spheroid boolean DEFAULT true)`,
  `lineLocatePoint(geography, geography, spheroid boolean DEFAULT true)` and `twCentroid(tgeogpoint)`;
- the argument `spheroid` in the C functions `line_interpolate_point`, `line_substring` and
  `line_locate_point`, which rewrites the lines of their signatures and calls from the merged tasks:
  rewrites 72d44dc739, rewrites cbbe7e2c39;
- the function `geog_measure_spheroid`, which states the earth model of a measure once: the nearest
  approach instant and two temporal relationships call it in place of the copy the merged task gave
  them, with the same answers: rewrites 5777307bcc. The owner approved it on 2026-12-30
  ("yes please").

The three line functions take a geometry or a geography, as `segmentize` and `distance` do, so a line
given as a literal states its type: PostgreSQL refuses an untyped one as not unique.

`twCentroid(tgeogpoint)` takes no `spheroid`, although the approved list gave it one: it weighs
positions on the sphere by the time spent at each, so no length enters it and the argument would
change no answer.

The share of an edge before a position is the distance to its start over the sum of the distances to
its two ends. The distance to the start over the length of the edge is not the same in the two
directions of the edge, since the great circle is longer than the geodesic: it placed the half of
`(0 60, 90 60)` at `(44.999995 67.792346)`, not at 45 degrees. MobilityDB #4453, OPEN, head
`556c70f369`, branch `fix/points-of-a-geography`; the CGAL witness is claude-kits geog-line-kit, 6000
of 6000, and against GeographicLib a position differs by at most 0.03 micrometers and a part by at
most 0.5.
The search of a position ends when a step reaches the longitude and latitude of the step before, so it
decides by no tolerance.

The `spheroid` argument of the three C functions and the shared earth model, both approved, take the
place of lines of merged tasks:
`fix/points-of-a-geography` rewrites 5777307bcc, rewrites 72d44dc739, rewrites cbbe7e2c39.

## Checks

Neither engine defines, and neither parser refuses, `temporalInsert`, `temporalUpdate`,
`temporalMerge`, `mergeAgg`, `deleteTime`, `appendInstant` or `appendSequence`
(`analysis/f89-spark.tsv`, `f89-flink.tsv`, Spark's default and ANSI modes).
In the same runs Flink refuses `insert`, `update` and `merge`, and Spark neither defines nor
refuses them. None of the new names is a MobilityDB SQL name at `3e507c9695`.

The engines today: MobilityDuck main (`a3aab4e05`) registers `insert`, `update` and `merge` under
their PostgreSQL names, which DuckDB overloads by type, and the aggregate as `MergeAgg`
(`src/temporal/temporal_aggregates.cpp`; DuckDB matches names case-insensitively).
The surfaces JMEOS generates from the catalog of master `0be1b51060` carry all three under
their PostgreSQL names ([Set-returning functions](10-SET-RETURNING.md)): the Flink SQL
registrar calls `createTemporaryFunction("insert", Insert.class)`, `("update", Update.class)`
and `("merge", Merge.class)`, with 20, 20 and 4 of the 20, 20 and 112 catalog signatures
emitted (108 `merge` signatures filtered), and the Spark surface calls `register("insert")`,
`register("update")` and `register("merge")`. Flink's parser refuses the three names unquoted.

## Decisions

1. **PostgreSQL and DuckDB keep `insert`, `update` and `merge`**; Flink and Spark take
   `temporalInsert`, `temporalUpdate` and `temporalMerge` through `@altsqlfn` on `Temporal_insert`,
   `Temporal_update`, `Temporal_merge` and `Temporal_merge_array`; Flink and Spark carry these
   names alone (rule 1).
2. **The aggregate is `mergeAgg` in Flink and Spark**, with no `@altsqlfn`.
3. **The function `merge` gains `tpcpoint` and `tpcpatch`**, closing the gap under both names.
