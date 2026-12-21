<!--
  MobilityDB — Periodic temporal values: implementation plan
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Periodic temporal values: the implementation plan

[Back to the index](00-INDEX.md)

Part 0 drafts the article in full and defines in it the implementation that fulfills its
objective; Parts I to IV build that implementation, each task one pull request; Part V measures it
and completes the article.

**THE NAMES.** Each function takes its three names as its sibling `temporal_shift_time` does: the
MEOS function, its MobilityDB wrapper with the leading capital (`@csqlfn #Temporal_shift_time()`),
and one bare SQL name in camel case overloaded over every temporal type (`shiftTime`). Hence
`temporal_occurrence`, `Temporal_occurrence`, `occurrence`; `temporal_occurrence_origins`,
`Temporal_occurrence_origins`, `occurrenceOrigins`; `temporal_occurrences`,
`Temporal_occurrences`, `occurrences`; and, on the date set as `dateset_shift` is,
`dateset_origins`, `Dateset_origins`, `origins`.

## The timeline

**THE HORIZON (the owner, 2026-11-26).** The article is finished, measurements included, by
2026-12-14. Each pull request is merged as soon as its receipts are earned, so the timeline is set
by the work and its receipts, never by review.

| Milestone | Tasks | Target |
|---|---|---|
| M1, the bibliography checked against the publishers' records | RC2 | 2026-11-28 |
| M2, MEOS: origins, one occurrence, the selected origins, the occurrences | RC3, RC4, RC5 | 2026-12-01 |
| M3, MobilityDB: the SQL functions, the table function with its planner support, the test against materialized occurrences | RC6, RC7, RC8 | 2026-12-03 |
| M4, the GTFS adapter and the table function in MobilityDuck and MobilitySpark | RC9, RC10 | 2026-12-05 |
| M5, the benchmark harness: loaders of the three representations, the workloads Q1 to Q8, the row-for-row check, the synthetic feed generator | RC11 | 2026-12-07 |
| M6, the benchmark run: every workload, the window sweep, ten runs each, the answers checked | RC11 | 2026-12-10 |
| M7, the article complete: results against the cost analysis, figures, both authors' review | RC12 | 2026-12-14 |

M3 and M5 overlap: the harness is written against the SQL functions named above while RC6 to RC8
earn their receipts. A milestone that slips moves every later one by the same amount; the slip and
its cause are recorded in the row of the task.

## Part 0 — the article and its blueprint

| Task | Change | State |
|---|---|---|
| RC0 | The article drafted in full, from the thesis of S. Swirydowicz (its survey of periodicity in databases and of periodic pattern mining, its GTFS setting, its grouping of trips) and the design sketch it led to: model, time-zone semantics, algebra, query processing, cost analysis, implementation in MEOS and MobilityDB, GTFS case study, evaluation design. The article states that it derives from the thesis and reports none of the thesis's intermediate measurements | drafted: *Periodic Spatiotemporal Data as a Table Function: A Template-and-Origins Model for MobilityDB*, 13 pages |
| RC1 | The blueprint: the sections of the article that define the implementation (model, algebra, query processing, implementation), summarized in [the index](00-INDEX.md#the-blueprint); every later task cites the element it builds | drafted |
| RC2 | The bibliography checked against the publishers' records; the owner's review of the draft | done: 26 of 26 entries confirmed against Crossref and the publishers, 17 with a DOI; Niézette and Stévenne (CIKM 1992, pages 161–168) is in the proceedings the International Society for Mini and Microcomputers publishes (ISBN 1-880843-03-X), not in the Springer volume of selected papers (LNCS 752) |

## Part I — MEOS

| Task | Change | State |
|---|---|---|
| RC3 | `dateset_origins(const Set *dates, const text *zone)`: the origins of a set of service dates, local noon minus 12 hours in the zone, the one function that reads a time zone. Tests on both daylight-saving changes of a year and on a zone without them | done: MobilityDB #3938 (`b992f82ff0`), with RC4 and RC5; `meos/test/dateset_origins_test.c`, 7 cases |
| RC3a | The seven public functions taking the name of a time zone answer one they do not know by an error: `timestamp_zone`, `timestamptz_make_at_timezone` and `timestamptz_trunc_zone` crashed under an error handler that returns, found by the probe of RC3 | done: MobilityDB #3935, on master as `337de30270` through #3938; `meos/test/time_zone_test.c`, 14 cases |
| RC3b | `datespan_weekdays(const Span *dates, int weekdays)`: the dates of a date span falling on the given weekdays, as a `dateset`, with bit 0 for Monday to bit 6 for Sunday as ISO 8601 numbers the days. The one calendar rule every schedule format states (GTFS `calendar`, NeTEx `DayType` over an `OperatingPeriod`, HRDF bit fields, the weekly `RRULE` of iCalendar), so that an adapter maps fields and computes no date; exceptions stay the `dateset` union and difference. Tests on a span crossing a year, an empty mask, all seven days, and a span shorter than a week. The names are proposed for the owner's ruling | done: MobilityDB #4032 (`b3d7f70e9b`); `meos/test/datespan_weekdays_test.c`, 139 cases, against the dates PostgreSQL answers on 384 rows |
| RC3c | The origins of runs stated in clock times (NeTEx, TransXChange, HRDF, iCalendar): a MEOS function returning, for each date of a `dateset`, the instant at which the clock of a zone reads a given local time, so that the start of a run read on each of its dates is computed in MEOS as the origin of the elapsed times of GTFS is by `dateset_origins`. The occurrence of a template shifted by the difference of two such origins keeps its clock times on every date where the offset of the zone is constant over the run (the article's Proposition on clock times); a run during which the clock changes is a template of its own. The name is proposed in the pull request for the owner's ruling | moved to the plan of the origins in clock times and the NeTEx adapter, MobilityDB #4214, row CO1 |
| RC4 | `temporal_occurrence(const Temporal *temp, TimestampTz ref, TimestampTz origin)` and `temporal_occurrence_origins(const Temporal *temp, TimestampTz ref, const Set *origins, const Span *window)`: one occurrence, and the origins whose occurrences meet a window by two binary searches, with the inclusivity of the window and of the support carried over. Tests on occurrences that start before the window and end in it | done: MobilityDB #3938 (`ff73bd8a0a`); `meos/test/temporal_occurrence_test.c`, 10 cases and 85488 periods against the definition |
| RC5 | `temporal_occurrences(const Temporal *temp, TimestampTz ref, const Set *origins, const Span *window, int *count)`: the occurrences at those origins, built in order | done: MobilityDB #3938 (`dbd591309b`); `meos/test/temporal_occurrences_test.c`, 19800 periods |

Each function goes into the MEOS catalog and is generated into every binding; none needs code
written by hand in a binding.

## Part II — MobilityDB

| Task | Change | State |
|---|---|---|
| RC6 | `origins(dateset, text)`, `occurrence(T, timestamptz, timestamptz)` and `occurrenceOrigins(T, timestamptz, tstzset, tstzspan)` for every temporal type, from the catalog | done: MobilityDB #3939 (`ec36629b81`), with RC7 and RC8 |
| RC6b | `weekdays(datespan, integer) RETURNS dateset` over `Datespan_weekdays`, from the catalog, with the documentation of RC3b's function in English and Spanish; the GTFS chapter of RC9 builds the service dates of `calendar.txt` with it | done: MobilityDB #4038 (`b82e55de88`); the article's GTFS adapter builds the dates of `calendar.txt` with it |
| RC6c | The SQL function of RC3c over every date set, from the catalog, with its documentation in English and Spanish | moved to the plan of the origins in clock times and the NeTEx adapter, MobilityDB #4214, row CO2 |
| RC7 | `occurrences(T, timestamptz, tstzset, tstzspan) RETURNS SETOF (origin timestamptz, occurrence T)`, value per call, with a planner support function returning the number of selected origins | done: MobilityDB #3939, `RETURNS TABLE(origin timestamptz, occurrence T)`; the support function `temporal_occurrences_supportfn` in MobilityDB #4035, exact with constant arguments (2, 3 and 1 rows estimated where the query returns 2, 3 and 0) and estimated from the statistics of the columns by the MEOS function `temporal_occurrences_rows` otherwise (1400 and 6200 where the query returns 1400 and 5602, against 200000 without it); the cost of `occurrence` is open |
| RC8 | The regression test that compares `occurrences` with fully materialized occurrences row for row, on dates on both sides of a daylight-saving change, stop times beyond 24:00, occurrences crossing the window bounds, and service dates added and removed | done: MobilityDB #3939, in `022_temporal` and `052_tpoint` |

## Part III — the GTFS adapter

| Task | Change | State |
|---|---|---|
| RC9 | The GTFS chapter of the MobilityDB workshop loading trips as templates with origins: service dates from `calendar.txt` and `calendar_dates.txt`, templates at the origin of a reference date, trips grouped by path and relative timing, origins from `origins(dates, agency_timezone)` | done, MobilityDB-workshop #37 (f3ed41e032): the chapter and `data/gtfs_data.zip` build each trip as a template with the origins of its service days and read the trips of a period with `occurrences`, for MobilityDB master; the replay on the bundled feed gives the 9769 trips with the start and end the kit computes |
| RC9b | A NeTEx adapter: service journeys, their passing times and day types read from a NeTEx export into the relations of the four steps of the article (service dates by `weekdays` over operating periods, operating days added or excluded, clock-time origins by RC3c, the projections of the links as paths); checked on the timetable of Oslo (Ruter), published by Entur in NeTEx and in GTFS, against the occurrences the GTFS adapter builds | moved to the plan of the origins in clock times and the NeTEx adapter, MobilityDB #4214, row CO3 |

## Part IV — the hosts beyond PostgreSQL

| Task | Change | State |
|---|---|---|
| RC10 | `occurrences` as a table function in the bindings whose host has them (MobilityDuck, MobilitySpark), from the generated functions | MobilityDuck done: #580 merged (the generator reads a set or span argument of a split shape, so `occurrences` is generated, 20 registrations, test 19 assertions as MobilityDB answers). MobilitySpark done: #104 merged as `d9d8e5d734` (`GeneratedSqlSurfaceTest` 25/25, the four functions generated from the catalog); in main: MobilitySpark #105 (`dbad519513`: the statistics of a band of nodata read through the `summarystats*` accessors), MobilityDB #3944 (`5717559b0e`: the statistics of a band with no value count no pixel, as PostgreSQL answers) and JMEOS #248 (the jar builds against master) |

## Part V — the evaluation and the article

| Task | Change | State |
|---|---|---|
| RC11 | The evaluation of the article: materialized occurrences, templates with the source calendar resolved at query time, and templates with origins in both indexing forms, on the STIB-MIVB feeds, a large feed with long service periods, and synthetic feeds; the workloads Q1 to Q8; every answer of the periodic form checked against the materialized one | done: `periodicity-kit` of `MobilityDB/claude-kits`; R3g groups the trips sharing their stops and relative times under one template (STIB: 3937 trips, 523 templates; Switzerland: 2618815 trips, 191405 templates, 66835201 runs); the ten-run passes on the pinned Swiss feed `gtfs_fp2026_20261121.zip` and on STIB-MIVB, with and without its shapes, answer every query of every representation as the materialized one does (106 and 82 checks, no row missing or extra) |
| RC11b | The second campaign of the article, on Ruter (Oslo) from the national feed of Norway: 59,553 trips, 2.03 million occurrences over 131 days, trajectories following the shapes (`SHAPES=1` of the recurrence kit), measured as the Swiss campaign is; with STIB-MIVB, which follows its shapes in the same kit, it isolates the size of an occurrence | done: the ten-run pass on Ruter answers every query of every representation as the materialized one does (94 checks, no row missing or extra), and the article compares it with the Swiss and STIB-MIVB campaigns |
| RC12 | The article completed with the measurements of RC11 against the cost analysis it states | done: the article *Periodic Spatiotemporal Data as a Table Function: A Template-and-Origins Model for MobilityDB* reports the three campaigns against its cost analysis in its Evaluation |

**THE DATA AND THE MACHINE (the owner, 2026-11-26).** The large feed is the Swiss national GTFS
feed of opentransportdata.swiss: one integrated timetable, services spanning the whole timetable
year and therefore both daylight-saving changes, and every mode. The timetable year that starts
in December 2026 is downloaded once and pinned by its version and date; the article reports the
notices of the MobilityData GTFS validator on it and on the STIB-MIVB feed. The benchmark runs on
the machine that holds the book databases, whose disk holds the materialized representation of a
whole year and on which no other work runs during a measurement, so that absolute times are valid;
the code and its receipts are earned on the development machine, and the harness reaches the
benchmark machine through the `MobilityDB/claude-kits` repository.
