<!--
  MobilityDB — Bins and tiles of months and years: specification
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Bins and tiles of months and years: specification

[The index](00-INDEX.md) · [The implementation plan](IMPLEMENTATION-PLAN.md)

What a bin of time is, for every width, origin and time zone. Every function binning, tiling,
splitting or sampling time answers by it, in MEOS and in every host.

## The three kinds of width

The fields of the `Interval` state the kind, as PostgreSQL stores them: months, days, and
microseconds. `'1 year'` is 12 months, `'1 century'` 1200 months, `'1 week'` 7 days, and `'24 hours'`
is a time, not a day.

| Kind | Fields | Examples | A bin lasts |
|---|---|---|---|
| Months | months alone | `'1 month'`, `'3 months'`, `'1 year'` | 28 to 31 days per month |
| Days | days alone | `'1 day'`, `'1 week'` | days of the calendar of the zone |
| Elapsed | a time, with or without days | `'1 hour'`, `'24 hours'`, `'1 day 12 hours'` | a fixed number of microseconds, a day counting 24 hours |

A width is refused when it is zero or negative, or when it holds months with days or a time
(`'1 month 2 days'`): its two parts agree on no partition of the time line. A bin of dates takes
months, or a width of a whole number of days, `'24 hours'` among them; a date has no time zone.

A width of days and a time is refused when its microseconds exceed an integer of 64 bits, some
292000 years. The bins of months are computed on timestamps, so a date after 294276 AD, the last year
of the timestamps, has bins of days and no bin of months.

In UTC every day has 24 hours, so a width of days and the elapsed width of as many hours have the
same bins, and both are computed by the division of the elapsed kind.

## The origin

The bins are counted from the origin, in both directions. An infinite origin, the default
`'-infinity'`, stands for the default origin of the width, at midnight in the zone:

| Kind | Default origin |
|---|---|
| Months | 2000-01-01 |
| Days, elapsed | Monday 2000-01-03 |

so a week starts on Monday, a month on its first day, a quarter in January, April, July or October. A
bin origin is a finite instant, so infinity is outside its domain.

## The time zone

The zone is the calendar in which months and days are counted and in which the default origin is
midnight. It is UTC unless the argument `zone` names another, and is read as PostgreSQL reads the zone
of `AT TIME ZONE`. No bin depends on the `TimeZone` setting of PostgreSQL or on the zone given to
`meos_initialize_timezone`; these only print it.

A bound is a local time turned into an instant as PostgreSQL turns it: a local time the clock skips
is read with the offset before the change, and one it reads twice with the offset after the change.
Both are the later of the two instants the local time can name.

## The bin of an instant

Let `t` be the instant, `o` the origin, `n` the number of months or days of the width, and `z` the
zone. `bound(i)` is `o` plus `i` months, or `i` days, on the calendar of `z`: the local date moves, the
local time stays, and a day past the end of the month is the last day of the month.

1. Read `t` and `o` as local times in `z`, and let `d` be the difference of their dates: in months,
   `12 (year_t - year_o) + (month_t - month_o)`; in days, the difference of their Julian days.
2. `k = floor(d / n)`.
3. While `t < bound(k n)`, compared as instants, `k = k - 1`.
4. The bin is `[bound(k n), bound((k + 1) n))`, and its number is `k`.

Three properties follow.

- **No drift.** Every bound is computed from the origin and none from the bound before it. By 1 month
  from January 31st, the bins start on January 31st, February 28th and March 31st.
- **A partition.** The bounds never decrease, so every instant is in exactly one bin.
- **Exact.** The arithmetic is on integers: no rounding and no tolerance.

**Step 3 compares instants, not local times.** Where the clock reads an hour twice the two orders
differ. In `Europe/Brussels`, from the origin 2010-10-25 02:30 by 3 months, the bound of 2054-10-25 is
02:30 after the change; 02:45 before the change is earlier than it, and later by the clock.

**Step 3 repeats, since a bin can be empty.** A zone that moves across the date line skips a day:
`Pacific/Kwajalein` has no 1993-08-21 and `Pacific/Apia` no 2011-12-30. The bin of that day by 1 day
starts and ends at the same instant. It holds no instant, no function returns it, and a list of bins
goes from the day before to the day after. The number of bins of a span is therefore the number of
its nonempty bins, not the difference of two bin numbers.

The bin of an elapsed width is `[o + k w, o + (k + 1) w)` with `k = floor((t - o) / w)`, `w` being the
width in microseconds, in every zone.

## Examples

With the default origin, in `Europe/Brussels` (winter `+01`, summer `+02`), local times:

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

The zone decides the month: 2026-06-30 22:30 UTC is in June in UTC, and in July in `Europe/Brussels`,
where it is 2026-07-01 00:30.

## The same question in PostgreSQL and TimescaleDB

| Function | Zone | `1 day` | Hours | Months |
|---|---|---|---|---|
| `date_bin(stride, ts, origin)` | none | 24 hours | elapsed | refused |
| `date_trunc(unit, ts, zone)` | argument, or `TimeZone` | day of the calendar | the repeated hour is two hours | calendar |
| `ts + interval` | `TimeZone` | day of the calendar | elapsed | calendar |
| `time_bucket(width, ts, timezone)` | argument | day of the calendar | local time, moved back when it follows `ts` | calendar |
| MobilityDB | `zone`, UTC by default | day of the calendar | elapsed | calendar |

Without a zone MobilityDB answers as `date_bin`, and with one as `date_trunc`, for any number of units
and any origin. It departs from `time_bucket` on hours in a named zone alone: `time_bucket` converts
the instant to a local time, buckets it, and converts the result back, which maps the two readings of
a repeated hour to one local time that its code then corrects; elapsed hours keep the two apart.

## The signatures

**SQL.** A function taking a `timestamptz` origin takes the zone as its last argument, after
`borderInc` and `bitmatrix`, so that a call by position keeps its meaning:

| Signature | Becomes |
|---|---|
| `getBin(timestamptz, duration interval, torigin timestamptz DEFAULT '2000-01-03')` | `getBin(timestamptz, duration interval, torigin timestamptz DEFAULT '-infinity', zone text DEFAULT 'UTC')` |
| `bins(tstzspan, ..., torigin timestamptz DEFAULT '2000-01-03', borderInc boolean DEFAULT TRUE)` | `bins(tstzspan, ..., torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')` |
| `getBin(date, duration interval, torigin date DEFAULT '2000-01-03')` | `getBin(date, duration interval, torigin date DEFAULT '-infinity')` |

It has one signature per function, with literal defaults, and stays `STRICT`. On master 129
signatures default a `timestamptz` origin and 3 a `date` one.

**C.** A function taking a `TimestampTz torigin` takes `const text *zone` as its last input argument,
before the arguments it writes:

| Signature | Becomes |
|---|---|
| `timestamptz_get_bin(t, duration, torigin)` | `timestamptz_get_bin(t, duration, torigin, zone)` |
| `tstzspan_bins(s, duration, torigin, border_inc, count)` | `tstzspan_bins(s, duration, torigin, border_inc, zone, count)` |
| `temporal_tsample(temp, duration, torigin, interp)` | `temporal_tsample(temp, duration, torigin, interp, zone)` |
| `date_get_bin(d, duration, torigin)` | unchanged, as every function of a `DateADT torigin` |

They are the 30 functions of `meos.h`, 7 of `meos_geo.h`, 2 of `meos_rgeo.h` and 5 of
`meos_internal.h` with a `TimestampTz torigin`; the 4 of `meos.h` with a `DateADT torigin` keep their
signature. A `NULL` zone is an error, as in `dateset_origins`, and so is a zone PostgreSQL does not
know.

## What changes for a user

- A width of months or years is answered where it raised an error.
- A width of days or weeks with the default origin starts at UTC midnight, not at the midnight of the
  `TimeZone` setting. A query wanting local midnight names its zone, and its bins then start at local
  midnight in summer and winter alike.
- An elapsed width with the default origin keeps its bins where the offset of the `TimeZone` setting
  on 2000-01-03 is a multiple of the width, as for `'1 hour'` in every zone of whole hours.

## Not in scope

The shifts and scales of time and the window aggregates, which accept months, and the durations that
are not bins: `segmentMinDuration`, `segmentMaxDuration`, `minTimeDeltaSimplify`.
