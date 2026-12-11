<!--
  MobilityDB — Bins and tiles of months and years: implementation plan
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Bins and tiles of months and years: implementation plan

[The index](00-INDEX.md)

Every function binning or tiling time takes a width of months or years, as TimescaleDB's
`time_bucket` does, computed in MEOS and reached by every host through the bindings generated from
the MEOS catalog. A width of a fixed number of microseconds keeps its division, unchanged in answer
and in cost.

## The method

**Two kinds of width.** A width is either *fixed*: days and smaller units, a number of microseconds;
or *calendar*: months only, `n` months, a year being 12 (an `Interval` stores `'1 year'` as
`month = 12`). A width holding both months and days or microseconds (`'1 month 2 days'`) is refused,
as TimescaleDB refuses it: it has no partition of the time line that both parts agree on.

**A calendar bin is numbered, never accumulated.** For an instant `t`, an origin `o`, a width of `n`
months and a time zone `z`:

1. read `t` and `o` as calendar fields in `z` (`timestamp2tm` of the vendored PostgreSQL code);
2. `m = 12 (year_t - year_o) + (month_t - month_o)`, minus 1 when `t` lies before `o + m months`
   (the day and time of `t` within its month precede those of `o`);
3. the bin number is `k = floor(m / n)`; the bin is `[o + kn months, o + (k + 1)n months)`, each
   bound added to `o` itself in `z` (`timestamptz_pl_interval_internal`).

Every bound is computed from the origin, so an origin on the 31st, clamped to the 28th in February,
returns to the 31st in March rather than drifting; the bounds are strictly increasing, so the bins
partition the time line. Integer arithmetic throughout: no rounding, no tolerance. A date has no time
zone, and its month bins need none.

**Counts and streams carry the bin number.** The number of bins of a span is
`k(upper) - k(lower) + 1`, from the same numbering. A streaming state (`TboxGridState`,
`STboxGridState`) holds the width's kind, the months of a calendar width beside `tunits` of a fixed
one, and the current bin number, and recomputes each bound from the origin.

**The fixed path is not touched.** The calendar arithmetic is a second branch taken when the width
holds months; a fixed width reaches `timestamptz_bin_start` and its division alone.

## The decisions (settled by the owner)

**D1. The default origin is the width's, chosen by MEOS.** Every time origin of a bin, tile or split
defaults to `'-infinity'` (`timestamptz` or `date`), and MEOS reads an infinite origin as the default
origin of the width: Monday 2000-01-03 for a fixed width, 2000-01-01 for a calendar one, as
TimescaleDB's `time_bucket`. A bin origin is a finite instant, so infinity lies outside its domain, as
every MEOS sentinel does. Each signature keeps one literal default and stays `STRICT`, no overload is
added, and the generated bindings carry the literal from the catalog as they carry any default. The
manual states the default by the width.

**D2. The calendar is UTC unless a time zone is given.** The origin MEOS chooses is midnight UTC, and
every function binning time takes an optional `timezone text` argument in which the origin and the
calendar are read, as TimescaleDB's. A bin depends on no state of the host (the `TimeZone` setting of
PostgreSQL, the zone of `meos_initialize_timezone`, a thread's cache), so one value binned in
PostgreSQL, DuckDB, Spark or Python lands in one bin. A day or week bin of the default origin queried
outside UTC starts at UTC midnight (16:00 PST in `America/Los_Angeles`), which the 1.4 migration
notes state; a query wanting local midnight names its zone.

**D3. Years and centuries are calendar widths** of 12 and 1200 months, with no path of their own. A
width mixing months with days or smaller units is refused.

## The tasks

Parked: the tasks start once every binding is generated from the catalog (the generation plan,
#3928), so that M6 reaches MobilityDuck and PyMEOS by regeneration alone. Each task is one pull
request, in this order; each states its tests and its receipts.

| Task | Scope | Proof |
|---|---|---|
| M1 | MEOS: the kind of a width (refusal of mixed widths in place of `ensure_not_month_duration` for bins), the calendar bin of a timestamp and of a date, `timestamptz_get_bin`, `date_get_bin`, the default origin of a width (D1) | unit tests over every month length, leap years, origins on the 29th to 31st, negative bin numbers before the origin, DST changes in a named zone; the oracle below |
| M2 | MEOS: the bins of spans and span sets (`span_num_bins`, `span_bins`, `spanset_bins`) | the counts against the oracle's numbering |
| M3 | MEOS: the time bins and splits of temporal values and the time and value-time tiles of `TBox` (`TboxGridState`) | each piece of a split bounded by its bin, the union of the pieces the value |
| M4 | MEOS: the space-time tiles, splits and boxes (`STboxGridState`) | as M3 |
| M5 | MEOS: `tsample` and `tprecision` | a monthly `tprecision` against the oracle's bins |
| M6 | SQL: the defaults (D1), the `timezone` argument (D2), the manual (English and Spanish); the MEOS-API catalog regenerated, then MobilityDuck and PyMEOS | the regression tests of the `025` family in two time zones |

**The oracle.** Python's `datetime` with `zoneinfo`, the calendar arithmetic written independently of
MEOS: for every row, the bin's bounds are `o + kn` and `o + (k+1)n` months computed by year and month
fields, and `t` must lie in it. For `n = 1` and origin 2000-01-01, PostgreSQL's
`date_trunc('month', t, z)` is a second, independent oracle. A refuting set accompanies it: an answer
moved by one month, by one microsecond at a bound, and one computed in UTC where the zone is named,
each of which the oracle must reject.

**The speed.** The fixed path is measured before and after M1 to M4 on the tiling functions of the
`025` family (callgrind instructions, fixed widths): it stays where it is. The calendar path is
recorded for information: two calendar decompositions per instant against one division.

## Not in scope

The shifts and scales of time and the window aggregates (which already accept months), and the
durations that are not bins: `segmentMinDuration`, `segmentMaxDuration`, `minTimeDeltaSimplify`.
