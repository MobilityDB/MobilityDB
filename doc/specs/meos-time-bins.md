<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Bins of time
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Bins of time — Interface Specification

| | |
|---|---|
| Version | v1.0.0 |
| Scope | What a bin of time is for every width, origin and time zone: the functions that bin, tile, split, sample or reduce the precision of time, in MEOS and in every host |
| Reference | `meos/src/temporal/temporal_tile.c` (`timestamptz_get_bin`, `date_get_bin`, `tstzspan_bins`), `meos/src/temporal/temporal.c` (`ensure_positive_duration`), `meos/test/bin_tile_test.c`, `mobilitydb/test/temporal/sql/025_temporal_tile.sql`, the manual chapter on analytics (`doc/temporal_types_analytics.xml`, `doc/es/temporal_types_analytics.xml`) |

## 1. Scope and intent

A bin of time is a half-open span `[start, next start)`, and the bins of one
width, one origin and one time zone partition the time line. This document
states which bins they are, for widths of months and years as for widths of
days and hours. It is prescriptive: every function that bins, tiles, splits,
samples or reduces the precision of time answers by it.

## 2. Notation

A width is an `interval`, a zone a time zone as PostgreSQL reads the zone of
`AT TIME ZONE`, and a local time what a clock of the zone shows. An instant is
a `timestamptz`. A change is a change of the offset of the zone, such as a
daylight-saving change.

## 3. The three kinds of width

The fields of the interval state the kind, as PostgreSQL stores them: months,
days, and microseconds. `'1 year'` is 12 months, `'1 century'` 1200 months,
`'1 week'` 7 days, and `'24 hours'` is a time, not a day.

| Kind | Fields | Examples | A bin lasts |
|---|---|---|---|
| Months | months alone | `'1 month'`, `'3 months'`, `'1 year'` | 28 to 31 days per month |
| Days | days alone | `'1 day'`, `'1 week'` | days of the calendar of the zone |
| Elapsed | a time, with or without days | `'1 hour'`, `'24 hours'`, `'1 day 12 hours'` | a fixed number of microseconds, a day counting 24 hours |

A width is refused when it is:
- zero, negative or infinite;
- months with days or a time, such as `'1 month 2 days'`, whose two parts agree
  on no partition of the time line;
- days and a time whose microseconds exceed an integer of 64 bits, some 292000
  years.

A bin of dates takes months, or a width of a whole number of days, `'24 hours'`
among them, and has no time zone. The bins of months are computed on
timestamps, so a date after 294276 AD, the last year of the timestamps, has
bins of days and no bin of months.

In UTC every day has 24 hours, so a width of days and the elapsed width of as
many hours have the same bins.

## 4. The origin

The bins are counted from the origin, in both directions. An infinite origin,
the default `'-infinity'`, stands for the default origin of the width, at
midnight in the zone:

| Kind | Default origin |
|---|---|
| Months | 2000-01-01 |
| Days, elapsed | Monday 2000-01-03 |

So a week starts on Monday, a month on its first day, and a quarter in January,
April, July or October.

## 5. The time zone

The zone is the calendar in which months and days are counted and in which the
default origin is midnight. It is UTC unless the argument `zone` names another.
No bin depends on the `TimeZone` setting of PostgreSQL or on the zone given to
`meos_initialize_timezone`, which only print it.

A bound is a local time turned into an instant as PostgreSQL turns it: a local
time that the clock skips is read with the offset before the change, and one
that it reads twice with the offset after the change. Both are the later of the
two instants that the local time can name.

## 6. The bin of an instant

Let `t` be the instant, `o` the origin, `n` the number of months or days of the
width, and `z` the zone. `bound(i)` is `o` plus `i` months, or `i` days, on the
calendar of `z`: the local date moves, the local time stays, and a day past the
end of the month is the last day of the month.

1. Read `t` and `o` as local times in `z`, and let `d` be the difference of
   their dates: in months, `12 (year_t - year_o) + (month_t - month_o)`; in
   days, the difference of their Julian days.
2. `k = floor(d / n)`.
3. While `t < bound(k n)`, compared as instants, `k = k - 1`.
4. The bin is `[bound(k n), bound((k + 1) n))`, and its number is `k`.

The bin of an elapsed width `w`, in microseconds, is
`[o + k w, o + (k + 1) w)` with `k = floor((t - o) / w)`, in every zone.

Three properties follow:
- **No drift.** Every bound is computed from the origin and none from the bound
  before it. By 1 month from January 31, the bins start on January 31,
  February 28 and March 31.
- **A partition.** The bounds never decrease, so every instant is in exactly
  one bin.
- **Exactness.** The arithmetic is on integers, with no rounding and no
  tolerance.

Step 3 compares instants, since local times are not in the order of the
instants where the clock reads an hour twice. In `Europe/Brussels`, from the
origin 2010-10-25 02:30 by 3 months, the bound of 2054-10-25 is 02:30 after the
change, while 02:45 before the change is earlier than it and later by the
clock.

Step 3 repeats, since a bin can be empty. A zone that moves across the date
line skips a day: `Pacific/Kwajalein` has no 1993-08-21 and `Pacific/Apia` no
2011-12-30. The bin of that day by 1 day starts and ends at the same instant,
so it holds no instant, no function returns it, and a list of bins goes from
the day before to the day after. The number of bins of a span is therefore the
number of its nonempty bins, not the difference of two bin numbers.

## 7. Examples

With the default origin, in `Europe/Brussels` (winter `+01`, summer `+02`), in
local times:

| Width | Instant | Bin |
|---|---|---|
| `1 day` | 2026-07-01 12:00 | [2026-07-01 00:00, 2026-07-02 00:00) |
| `1 day` | 2026-03-29 12:00 | [2026-03-29 00:00, 2026-03-30 00:00), 23 hours |
| `24 hours` | 2026-07-01 12:00 | [2026-07-01 01:00, 2026-07-02 01:00) |
| `1 week` | 2026-07-01 12:00 | [2026-06-29 00:00, 2026-07-06 00:00) |
| `1 month` | 2026-07-01 12:00 | [2026-07-01 00:00, 2026-08-01 00:00) |
| `3 months` | 2026-07-01 12:00 | [2026-07-01 00:00, 2026-10-01 00:00) |
| `1 hour` | 2026-10-25 02:30`+02` | [2026-10-25 02:00`+02`, 2026-10-25 02:00`+01`) |
| `1 hour` | 2026-10-25 02:30`+01` | [2026-10-25 02:00`+01`, 2026-10-25 03:00`+01`) |

The zone decides the month: 2026-06-30 22:30 UTC is in June in UTC, and in July
in `Europe/Brussels`, where it is 2026-07-01 00:30.

## 8. The signatures

In SQL, a function taking a `timestamptz` origin takes the zone as its last
argument:

```
getBin(timestamptz, duration interval, torigin timestamptz DEFAULT '-infinity',
  zone text DEFAULT 'UTC')
bins(tstzspan, duration interval, torigin timestamptz DEFAULT '-infinity',
  borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
getBin(date, duration interval, torigin date DEFAULT '-infinity')
```

In C, a function taking a `TimestampTz torigin` takes `const text *zone` as its
last input argument, before the arguments that it writes:

```
timestamptz_get_bin(t, duration, torigin, zone)
tstzspan_bins(s, duration, torigin, border_inc, zone, count)
temporal_tsample(temp, duration, torigin, interp, zone)
date_get_bin(d, duration, torigin)
```

A `NULL` zone is an error in C, as in `dateset_origins`, and so is a zone that
PostgreSQL does not know. The functions of dates take no zone.

## 9. Why the interface is what it is

### 9.1 The default origin is infinite

The default origin depends on the width: a Monday for weeks, the first day of a
year for months. A signature has one literal default, so the default is a value
outside the domain of an origin, `'-infinity'`, which MEOS reads as the origin
of the width. Each function keeps one signature and stays `STRICT`, and the MEOS
catalog carries the default as any other.

### 9.2 The calendar is UTC unless a zone is given

A bin depends on its arguments and on no state of the host, so that one value
binned in PostgreSQL, DuckDB, Spark or Python lands in one bin. A query that
wants local midnight names its zone, and its bins then start at local midnight
in summer and winter alike.

### 9.3 A day is a day of the calendar, and 24 hours are elapsed

A day lasts 23 or 25 hours when the clock changes, so bins of 24 hours counted
from a local midnight of winter start at 01:00 all summer. PostgreSQL has both
readings: `date_bin` counts elapsed time, while `date_trunc` with a zone and the
addition of `'1 day'` follow the calendar. The width states which one is meant:
`'1 day'` or `'24 hours'`.

### 9.4 The zone is the last argument

It follows `borderInc`, `bitmatrix` and `interp`, so that a call by position
keeps its meaning.

### 9.5 The same question in PostgreSQL and TimescaleDB

| Function | Zone | `1 day` | Hours | Months |
|---|---|---|---|---|
| `date_bin(stride, ts, origin)` | none | 24 hours | elapsed | refused |
| `date_trunc(unit, ts, zone)` | argument, or `TimeZone` | day of the calendar | the repeated hour is two hours | calendar |
| `ts + interval` | `TimeZone` | day of the calendar | elapsed | calendar |
| `time_bucket(width, ts, timezone)` | argument | day of the calendar | local time, moved back when it follows `ts` | calendar |
| MobilityDB | `zone`, UTC by default | day of the calendar | elapsed | calendar |

The default origins are those of `time_bucket`. MobilityDB departs from it on
hours in a named zone alone: `time_bucket` converts the instant to a local time,
buckets it, and converts the result back, which maps the two readings of a
repeated hour to one local time that its code then corrects; elapsed hours keep
the two apart.

## 10. How the rule is checked

The oracle is Python's `datetime` with `zoneinfo`, a calendar arithmetic written
independently of MEOS: the bounds of the bins are listed from the origin, and
the bin of `t` is the last one starting at or before `t`. The rule of Section 6
gives that bin on all of 108000 instants, over six zones, three origins and
widths of 1 and 7 days and 1 and 3 months, the days skipped by
`Pacific/Kwajalein` and `Pacific/Apia` among them. PostgreSQL's
`date_trunc('month', t, z)` and `date_trunc('day', t, z)` are a second oracle
for a width of one unit and the default origin.

The functions over values are checked by what they mean: each piece of a split
lies in its bin and the union of the pieces is the value, a sample is the value
at the start of its bin, and the precision of a bin is the time-weighted average
of the value over it.

## 11. Versioning and stability

A change of the bin of an instant for valid arguments, of a default origin, or
of the default zone bumps the major version. A new kind of width bumps the minor
version. A correction of the text bumps the patch version.

## 12. Out of scope

- The shifts and scales of time and the window aggregates, which take an
  interval and return no bin.
- The durations that are not widths of bins, such as those of
  `segmentMinDuration` and `minTimeDeltaSimplify`.
- The bins of values and of space, which have no calendar.

## 13. References

- [Origins in clock times](meos-clock-origins.md): the other functions reading a
  local time in a named zone.
- [Finite values](meos-finite-values.md): the refusal of infinite arguments.
- PostgreSQL: `date_bin`, `date_trunc`, `AT TIME ZONE`.
- TimescaleDB: `time_bucket`.

## 14. Consumers

MobilityDB exposes the functions in SQL, and every binding generated from the
MEOS catalog exposes them.

## 15. References to the implementation

The source files of the Reference row are authoritative: where this document
and they disagree, the tests decide. Corrections are filed as issues or pull
requests on MobilityDB.
