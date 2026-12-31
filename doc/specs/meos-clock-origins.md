<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Origins in clock times
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Origins in clock times — Interface Specification

| | |
|---|---|
| Version | v1.0.1 |
| Scope | The origins of the runs of a periodic value read on the clock of a time zone: the two forms of `origins` over a date set, what each keeps on the day of a change of offset, and the adapter that reads a NeTEx timetable into the relations of the GTFS adapter |
| Reference | `meos/include/meos.h` (`dateset_origins`, `dateset_origins_interval`), `meos/src/temporal/set.c`, `temporal_occurrence_origins` and `temporal_occurrences_rows` (`meos/src/temporal/temporal.c`), `Temporal_occurrences_supportfn` (`mobilitydb/src/temporal/temporal_supportfn.c`), `mobilitydb/sql/temporal/001_set.in.sql`, `meos/test/dateset_origins_test.c`, `mobilitydb/test/temporal/sql/022_temporal.sql`, the manual section on periodic values (`doc/temporal_types_p1.xml`, `doc/es/temporal_types_p1.xml`) |

## 1. Scope and intent

A periodic value is a temporal value describing one run from a reference
origin, its template, with the set of origins at which it runs again; the
occurrence of the template at an origin is the template shifted by the elapsed
duration between the two origins. This document states how the origins are
computed from the service dates of a timetable and the clock of its time zone,
for the two ways a timetable states its times: as elapsed times from the
origin of a service day (GTFS) or as clock times (NeTEx, TransXChange, HRDF,
iCalendar). It is prescriptive: the tests named in the Reference row are its
oracle, and PostgreSQL's `timestamp AT TIME ZONE` is the oracle of each
instant.

## 2. Notation

A date set is a value of `dateset`; a zone is a time zone as PostgreSQL reads
the zone of `AT TIME ZONE`: a full name such as `Europe/Oslo`, an
abbreviation, or an offset. A local time is an `interval` from the local
midnight. A change is a change of the offset of the zone, such as a
daylight-saving change.

## 3. The two forms

| SQL | MEOS | Origin of a date `d` |
|---|---|---|
| `origins(dateset, zone text)` | `dateset_origins(const Set *, const text *)` | the instant at which the clock of the zone reads noon on `d`, minus twelve hours |
| `origins(dateset, zone text, interval)` | `dateset_origins_interval(const Set *, const text *, const Interval *)` | `(d + local) AT TIME ZONE zone` |

Both return a `tstzset`, or NULL with an error for an unknown zone or a date
beyond the timestamps.

The first form is the origin of the General Transit Feed Specification, which
measures the times of a service day from noon minus twelve hours. It is the
local midnight of every day except those of a change, where it lies twelve
hours before the local noon as on every other day. The origins of distinct
dates are distinct and keep the order of the dates.

The second form is the instant at which the clock reads a given local time on
each date, as the schedules stated in clock times give the start of a run:
- a local time past 24:00 falls on the next day, as a NeTEx day offset states;
- a local time that the clock skips or reads twice on the day of a change is
  read as PostgreSQL reads it;
- two dates that an interval of months reads as the same local time give one
  instant, so the set may have fewer instants than dates.

## 4. A run moved to another day

The occurrence of a template at an origin keeps the distance of every instant
from its origin. With origins of the first form, a run keeps the elapsed times
of the feed on every date. With origins of the second form, taken from the
local start time of the run, it keeps the clock times of the timetable on
every date where the offset of the zone does not change during the run. A run
during which the clock changes is a template of its own: its elapsed times
differ from those of the same run on another date.

## 5. The day of a change

On the day of a change the two forms can place the same run one hour apart.
The data of a feed cannot choose between them, since a GTFS trip states one
set of times for all its dates: the producer of the feed decides whether its
times are elapsed times or clock times, and the user who knows the producer
chooses the form. A feed whose producer writes the clock times of its
timetable keeps them by taking the origins of each run from its local start
time.

The measure is the timetable of Oslo (Ruter), which Entur publishes both in
NeTEx and in GTFS. Over the exports valid from 2 December 2026 to 12 April
2027, the NeTEx adapter of Section 6 and the GTFS adapter build:

| | NeTEx | GTFS |
|---|---|---|
| Journeys | 59,553 | 59,553 |
| Templates | 59,553 | 59,553 |
| Occurrences | 2,031,736 | 2,031,736 |

All 59,553 paths are equal to the GTFS shapes (Hausdorff distance 0). Of the
occurrences, 341 differ, each the same trajectory one hour later read as clock
times, all on 28 March 2027, the day the clock of Europe/Oslo advances at
02:00:
- 238 runs start before the change, which the GTFS origin, noon minus twelve
  hours, places one hour before their clock times;
- 103 runs have passing times in the hour the clock skips, and keep their
  durations.

Every other occurrence is the same in both.

## 6. The NeTEx adapter

The adapter reads a NeTEx export of the Nordic profile into staging tables,
one per element read, its stops located by the national stop place register.
It maps fields and computes nothing: the database computes every date and
instant, as it does for a GTFS feed.
- The service dates of a journey are its dated service journeys and the dates
  of its day types: the days of the week of each day type within its operating
  periods (`weekdays`), with the operating days and dates assigned to it added
  and those assigned as not available removed.
- The origin of a run is the instant at which the clock reads its first
  passing time on its date, `origins(dates, zone, interval)`, and its template
  measures every passing time as the elapsed duration from the first one.
- A run during which the clock changes is a template of its own, read on its
  date, when the clock reads every one of its passing times; a run with a
  passing time that the clock skips has no clock time to keep there, and keeps
  its durations from its origin.
- A journey of a flexible line, served on demand within time windows, is left
  out, as GTFS states no trip for it.
- The path of a journey is the projections of the service links of its
  pattern.

In the Ruter export, the day types belong to four journeys of flexible lines,
so the computation of the service dates by `weekdays` over operating periods
is built but not exercised by that timetable.

## 7. Why the interface is what it is

### 7.1 One name over both forms

The clock-time form is an overload of `origins(dateset, zone text)`: an
operation takes one bare name, overloaded by argument type, and no suffix
invented to tell overloads apart (`doc/specs/meos-naming.md`, Section 6.2).
In MEOS, `dateset_origins_interval` names the type of the argument it adds.
The two forms differ by an argument, not by a concept.

### 7.2 The local time is an interval

The local time is an `interval` from the local midnight, as GTFS states its
offsets, so that a time past 24:00 needs no other form. MEOS has no time-of-day
type in its public headers, and a time of day could not state a NeTEx day
offset.

### 7.3 A skipped or repeated time is read as PostgreSQL reads it

Both forms convert the local clock reading with the conversion of
`AT TIME ZONE` (`pg_timestamp_zone`), the first one at noon, the second one at
the local time. A local time that does not exist, or exists twice, on the day
of a change therefore answers in MEOS what it answers in PostgreSQL, in every
engine that hosts MEOS, with no rule of its own.

### 7.4 The form is the user's choice

No form is right for every feed: Section 5 shows the two readings of the same
timetable differ only on the day of a change, and nothing in a GTFS feed tells
them apart. Both forms stay, and the manual states which keeps the clock times.

### 7.5 The occurrences are counted without building them

An occurrence meets a period exactly when its origin lies in an interval as
long as the period plus the duration of the template, so
`temporal_occurrence_origins` finds the origins by binary search and
`temporal_occurrences` builds one row for each origin it finds. The number of
rows of `occurrences` is therefore the number of values of the set
`temporal_occurrence_origins` answers, and 0 when it answers `NULL`. The tag
`@csqlrows` of `temporal_occurrences` states this relation in the catalog
(`doc/specs/meos-naming.md`, Section 5.2).

An engine that plans a query with the number of rows of a table function
reads it as follows.

| Arguments known while planning | Number of rows |
|---|---|
| All four are constant | Exact: the number of origins found, and 0 when an argument is null |
| The period is constant and the engine has statistics of the column of the origins | The estimate `temporal_occurrences_rows`, from the mean number of origins, the mean length of their time span and the mean duration of the template |
| Otherwise | The engine's own default |

A reference origin that is not finite is an error of the function, raised
when the query runs and never while it is planned. The number changes the
plan of a query and never its answer. A binding that is not a query engine
calls `temporal_occurrences`, which answers the rows and their number, and
needs no count beforehand.

## 8. Versioning and stability

A change of the answer of either form for a valid argument, of the order of
the result, or of the reading of a skipped or repeated local time bumps the
major version. A new form of `origins` over another time set bumps the minor
version. A correction of the text bumps the patch version.

## 9. Out of scope

- The parsing of each schedule format: it stays in its adapter, which maps
  fields and computes no date.
- TransXChange, HRDF and iCalendar adapters: they use the same function as the
  NeTEx adapter, but this document checks only NeTEx.
- A periodic type: a periodic value is a template and a set of origins served
  by the table function `occurrences`, never a type of its own.

## 10. References

- The manual section on periodic values, `doc/temporal_types_p1.xml` and
  `doc/es/temporal_types_p1.xml`: `weekdays`, `origins`, `occurrence`,
  `occurrenceOrigins`, `occurrences`.
- General Transit Feed Specification, `stop_times.txt`: times measured from
  noon minus twelve hours of the service day.
- NeTEx (CEN/TS 16614): service journeys, passing times, day types,
  operating periods and day offsets.
- PostgreSQL, `AT TIME ZONE`.

## 11. Consumers

MobilityDB exposes both forms in SQL; every binding generated from the MEOS
catalog exposes `dateset_origins` and `dateset_origins_interval`. The
adapters of MobilityDB-Periodic (https://github.com/MobilityDB/MobilityDB-Periodic)
read GTFS (`load_feed.py`, `build.sql`) and NeTEx (`netex_load.py`,
`netex.sql`), and `compare_netex.sh` compares the occurrences the two build
from the same timetable.

## 12. References to the implementation

The source files of the Reference row are authoritative: where this document
and they disagree, the tests decide. Corrections are filed as issues or pull
requests on MobilityDB.
