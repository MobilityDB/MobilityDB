<!--
  MobilityDB — Bins and tiles of months and years: index
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Bins and tiles of months and years

[The specification](SPECIFICATION.md) · [The implementation plan](IMPLEMENTATION-PLAN.md)

A bin of a time width is a half-open span `[start, next start)`, and the bins of one width and one
origin partition the time line. MEOS computes them for widths of a fixed number of microseconds
(days, hours, weeks) and refuses a width holding months, so a monthly or yearly bin, the most common
grouping of analytics after the day, cannot be asked of MobilityDB, MobilityDuck or any binding. The
calendar month partitions the time line just as well; its bins only differ in length (28 to 31
days). TimescaleDB's `time_bucket` bins by months and years, PostgreSQL's `date_bin` does not.

## The reference: TimescaleDB's `time_bucket`

The default time origin of MEOS is TimescaleDB's ([`time_bucket`][tb], [about time buckets][ab]):

| Width | Default origin | Time zone of the calendar |
|---|---|---|
| under a month | Monday 2000-01-03 | UTC, or the `timezone` argument |
| months, years, centuries | 2000-01-01 | UTC, or the `timezone` argument |

A width mixing months with days or smaller units is refused. Given a time zone, the origin is read
in that zone, so day, month and year boundaries fall at its local midnight.

## Where MEOS stands

**The refusal.** `ensure_not_month_duration` (`meos/src/temporal/temporal.c`) refuses any width
holding months ("Cannot have month intervals"). It is reached through `ensure_positive_duration`
(time bins of timestamps, temporal values, boxes and grids, `tsample`, `tprecision`) and
`ensure_valid_day_duration` (date bins, which also refuse sub-day widths).

**The arithmetic.** A width is turned into microseconds once (`interval_units`), and every bin is
reached by division from the origin: `timestamptz_bin_start` and `date_bin_start`
(`meos/src/temporal/temporal_tile.c`). The bin counts (`span_num_bins`, `tile_count_mult`) and the
streaming states of the tiles carry that integer: `TboxGridState.tunits`
(`meos/include/temporal/temporal_tile.h`) and `STboxGridState.tunits`
(`meos/include/geo/tgeo_tile.h`). `interval_units` is read in `temporal_tile.c`,
`temporal_analytics.c` (`tsample`, `tprecision`), `tgeo_tile.c` and `tpoint_spatialfuncs.c`.

**Months already move time forward in MEOS.** `positive_window` accepts months for the window of an
aggregate, "since a month moves a timestamp forward whatever its length", and the vendored
`timestamptz_pl_interval_internal` (`pgtypes/utils/timestamp.c`) adds months on the calendar of a
time zone, the current one (`session_timezone`: the `TimeZone` setting in PostgreSQL, the zone of
`meos_initialize_timezone` in MEOS) unless one is given.

**MobilityDB reads its default origin in the `TimeZone` setting.** The SQL default is the text
`'2000-01-03'`, cast to `timestamptz` when the function is called, so in the current zone. The
regression suite runs in `America/Los_Angeles`, where
`getBin(timestamptz '2001-01-01', '1 week')` answers
`[Mon Jan 01 00:00:00 2001 PST, Mon Jan 08 00:00:00 2001 PST)`: a bin starts at local midnight,
where TimescaleDB's starts at UTC midnight. The difference does not show for widths of hours or
less; for days and weeks it does, and for months it decides which month an instant belongs to.

**The SQL surface taking a time width**, by number of signatures: `timeSplit` 20, `tsample` 19,
`tprecision` 18, `spaceTimeSplit` 10, `spaceTimeBoxes` 10, `timeBoxes` 8, `timeBins` 5,
`timeTiles` 4, `bins` 4 (time), `valueTimeTiles` 3, `valueTimeSplit` 3, `valueTimeBoxes` 3, with
`getBin`, `getTBoxTimeTile`, `getStboxTimeTile`, `getValueTimeTile`, `getSpaceTimeTile` and
`spaceTimeTiles`. Not in scope:
the shifts and scales of time (`shiftTime`, `scaleTime`), the window aggregates (which already take
months), and the durations that are not bins (`segmentMinDuration`, `minTimeDeltaSimplify`).

**The date origin.** `bins(datespan)`, `bins(datespanset)` and `getBin(date)` default to Monday
2000-01-03, as every other time bin (MobilityDB #4120).

**A time zone is an argument of MEOS already.** `origins(dateset, zone text)` and
`origins(dateset, zone text, interval)` read a local time in a named zone, in C as
`const text *zone` (`dateset_origins_interval`), and `add_timestamptz_interval_at_zone` of `pgtypes`
adds months on the calendar of a named zone. The bins name their argument as they do.

[tb]: https://docs.timescale.com/api/latest/hyperfunctions/time_bucket
[ab]: https://docs.timescale.com/use-timescale/latest/time-buckets/about-time-buckets
