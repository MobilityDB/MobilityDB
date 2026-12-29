<!--
  MobilityDB — Bins and tiles of months and years: implementation plan
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Bins and tiles of months and years: implementation plan

[The index](00-INDEX.md) · [The specification](SPECIFICATION.md)

Every function binning or tiling time takes a width of months or years, as TimescaleDB's
`time_bucket` does, computed in MEOS and reached by every host through the bindings generated from
the MEOS catalog. A width of a fixed number of microseconds keeps its division, unchanged in answer
and in cost.

## The method

[The specification](SPECIFICATION.md) states the three kinds of width, the origin, the zone, the bin
of an instant and the signatures. The implementation follows from it.

**One numbering for months and days.** One function numbers the bin of an instant, and one gives the
bound of a number, for a width of months and for a width of days in a named zone. Dates take the same
months without a zone. The bounds add months and days with `timestamptz_pl_interval_internal` of the
vendored PostgreSQL code.

**The elapsed path is not touched.** An elapsed width, and a width of days in UTC, reaches
`timestamptz_bin_start` and its division alone; the calendar is a second branch.

**A grid of the calendar holds its bounds.** A streaming state (`TboxGridState`, `STboxGridState`) of
a fixed width advances by its `tunits`. One of a calendar width holds the bounds of its bins, one more
than their number, each computed from the origin, so the splits and the tiles read the same bounds. The
empty bin of a day the zone skips is neither counted nor returned.

## The decisions (settled by the owner)

**D1. The default origin is the width's, chosen by MEOS.** Every time origin of a bin, tile or split
defaults to `'-infinity'` (`timestamptz` or `date`), and MEOS reads an infinite origin as the default
origin of the width: Monday 2000-01-03 for a fixed width, 2000-01-01 for a calendar one, as
TimescaleDB's `time_bucket`. A bin origin is a finite instant, so infinity lies outside its domain, as
every MEOS sentinel does. Each signature keeps one literal default and stays `STRICT`, no overload is
added, and the generated bindings carry the literal from the catalog as they carry any default. The
manual states the default by the width.

**D2. The calendar is UTC unless a time zone is given.** The origin MEOS chooses is midnight UTC, and
every function binning time takes an optional time zone argument in which the origin and the
calendar are read, as TimescaleDB's. The argument is `zone text DEFAULT 'UTC'`, named as the one of
`origins(dateset, zone text)`; its literal default keeps one signature per function and `STRICT`. A
bin depends on no state of the host (the `TimeZone` setting of PostgreSQL, the zone of
`meos_initialize_timezone`, a thread's cache), so one value binned in PostgreSQL, DuckDB, Spark or
Python lands in one bin. A day or week bin of the default origin queried outside UTC starts at UTC
midnight (16:00 PST in `America/Los_Angeles`), which the 1.4 migration notes state; a query wanting
local midnight names its zone.

**D3. Years and centuries are calendar widths** of 12 and 1200 months, with no path of their own. A
width mixing months with days or smaller units is refused.

**D4. In a named zone a width of days counts the days of the calendar, and a width holding a time
counts elapsed time.** A day lasts 23 or 25 hours when the clock changes, so bins of 24 hours counted
from a local midnight of winter start at 01:00 all summer, and a query naming its zone to get local
midnight (D2) would not get it. PostgreSQL has both readings: `date_bin`, which takes no zone, counts
24 hours; `date_trunc` with a zone, and the addition of `'1 day'`, follow the calendar. The zone
argument selects the second, as it does in TimescaleDB. A query wanting 24 elapsed hours writes
`'24 hours'`. The alternative, `'1 day'` as 24 hours in every zone, keeps one division for every width
under a month and loses local midnight.

**D5. The zone is the last input argument.** In SQL it follows `borderInc`, `bitmatrix` and `interp`,
so that a call by position keeps its meaning; in C it is a `const text *zone` before the arguments the
function writes. The functions of dates take none.

## The tasks

M1 to M6 are TAKEN: "Bins" on P-ULB-PF59GXL3, branch `feat/month-bins`, MobilityDB #4389. The bindings M6
reaches are generated from the catalog: the binding census reads 0 hand-written lines on MobilityDuck
main `c0cc9bd3` and PyMEOS main `9b5c46e0`. The tasks are the commits of one pull request, in this
order, so that no master bins by months in one function and refuses them in another; each commit
states its tests and its receipts. M1 to M5 change the C signatures (D5) and their SQL wrappers pass
UTC; M6 gives the wrappers the argument.

| Task | Scope | Proof |
|---|---|---|
| M1 (#4389) | MEOS: the kind of a width (refusal of mixed widths in place of `ensure_not_month_duration` for bins), the calendar bin of a timestamp (months, and days in a named zone) and of a date (months), `timestamptz_get_bin`, `tstzspan_get_bin`, `date_get_bin`, `datespan_get_bin`, the default origin of a width (D1) | unit tests over every month length, leap years, origins on the 29th to 31st, negative bin numbers before the origin, clock changes and a skipped day in a named zone; the oracle below |
| M2 (#4389, one commit with M1) | MEOS: the bins of spans and span sets (`span_bins`, `spanset_bins` and their typed functions) | the lists against the oracle's |
| M3 (#4389) | MEOS: the time bins and splits of temporal values and the time and value-time tiles of `TBox` (`TboxGridState`) | each piece of a split bounded by its bin, the union of the pieces the value: 12000 splits, 46499 pieces, 0 wrong |
| M4 (#4389) | MEOS: the space-time tiles, splits and boxes (`STboxGridState`) | as M3: 2400 values, 50401 tiles, 32602 pieces, 0 wrong |
| M5 (#4389) | MEOS: `tsample` and `tprecision` | the precision of a bin is the time-weighted average of the value over it, a sample its value at the start of the bin: 4800 values, 25196 bins, 20754 samples, 0 wrong |
| M6 (SQL and manual in #4389; PyMEOS-CFFI #138, PyMEOS #202 and its tests #204, GoMEOS #145, MEOS.js #170, MEOS.NET #149 and JMEOS #311; MobilityDuck #711 open) | SQL: the defaults (D1), the `zone` argument (D2), the manual (English and Spanish), the migration notes; the MEOS-API catalog regenerated, then MobilityDuck and PyMEOS | the regression tests of the `025` family in two time zones |

**The oracle.** Python's `datetime` with `zoneinfo`, the calendar arithmetic written independently of
MEOS: the bounds of a grid are listed from the origin, and the bin of `t` is the last one starting at
or before `t`. The rule of the specification gives that bin on all of 108000 instants, over six zones,
three origins and widths of 1 and 7 days and 1 and 3 months, the days skipped by `Pacific/Kwajalein`
and `Pacific/Apia` among them. For `n = 1` and the default origin, PostgreSQL's
`date_trunc('month', t, z)` and `date_trunc('day', t, z)` are a second, independent oracle. A refuting
set accompanies it, each answer of which the oracle must reject: one moved by a bin, one by a
microsecond at a bound, one computed in UTC where the zone is named, one comparing local times in
step 3 of the rule, and one stepping back once where the bin before is empty.

**The speed.** The fixed path is measured before and after M1 to M4 on the tiling functions of the
`025` family (callgrind instructions, `Release`, every family, widths of 1 day and 6 hours over 250
days), each function giving the same number of answers:

| Function | After over before |
|---|---|
| bins of a span and of a temporal value | 1.000 to 1.002 |
| boxes and space-time splits of a temporal value | 1.000 to 1.001 |
| time and value-time splits | 1.001 to 1.006 |
| `tprecision`, `tsample` | 1.002, 1.010 to 1.016 |
| the bin of one instant | 1.026 |
| the tiles of a box | 1.022 to 1.054 |

A tile costs about 16 instructions more, the test of whether the grid holds its bounds; one loop
serves both kinds of grids. The calendar path costs the calendar decompositions of the instant and of
the bounds against one division.
