<!--
  MobilityDB — Origins in clock times and the NeTEx adapter: implementation plan
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Origins in clock times and the NeTEx adapter: the implementation plan

[Back to the index](00-INDEX.md)

Each task is one pull request. The rows continue rows RC3c, RC6c and RC9b of the plan of the
periodic temporal values, MobilityDB #3933, which its campaign leaves open.

**THE NAMES.** The function is an overload of its sibling `origins(dateset, zone text)`, which
`dateset_origins` serves: one bare SQL name over every form, `origins(dateset, zone text, interval)`,
its MEOS function on the date set taking the type token of its added argument, and its MobilityDB
wrapper with the leading capital; `canon-verify.py` confirms the three before the pull request.
The local time is an `interval` from local midnight, as GTFS states its offsets, so that a time past
24:00 (a NeTEx day offset) needs no other form; MEOS has no time-of-day type in its public headers.

**THE CLOSING.** Every task is done. The insights of the campaign, the two forms of `origins`,
what each keeps on the day of a change, why the data of a feed cannot choose between them, and the
NeTEx adapter with its Ruter measure, are stated in `doc/specs/meos-clock-origins.md` (#4271).

## Part I — MEOS and MobilityDB

| Task | Change | State |
|---|---|---|
| CO1 | The origins of runs stated in clock times (NeTEx, TransXChange, HRDF, iCalendar): a MEOS function returning, for each date of a `dateset`, the instant at which the clock of a zone reads a given local time, so that the start of a run read on each of its dates is computed in MEOS as the origin of the elapsed times of GTFS is by `dateset_origins`. The occurrence of a template shifted by the difference of two such origins keeps its clock times on every date where the offset of the zone is constant over the run; a run during which the clock changes is a template of its own. A local time that the clock skips or reads twice on the date of a change is converted by `pg_timestamp_zone`, as `dateset_origins` converts its noon, so it answers as PostgreSQL's `timestamp AT TIME ZONE` does (RC3c of #3933) | MERGED as #4217: `dateset_origins_interval`, the instant of `(date + interval) AT TIME ZONE zone` per date, `dateset_origins_test` 17 of 17 with 7 answers of PostgreSQL 18 |
| CO2 | The SQL function of CO1 over every date set, from the catalog, with its documentation in English and Spanish and its regression test, and the function in the bindings by their regeneration (RC6c of #3933) | MERGED as #4224: `origins(dateset, zone text, interval)`, manual en+es, four statements in `022_temporal` whose instants equal PostgreSQL 18's; the bindings take it at their next regeneration |
| CO4 | The manual states which form of `origins` keeps the clock times of a GTFS feed: on the day of a change the two forms can place a run one hour apart, and a feed whose producer writes the clock times of its timetable keeps them by taking the origins of each run from its local start time, in English and Spanish. The data cannot choose the form, since a GTFS trip states one set of times for all its dates; the Ruter check of CO3 measures the difference (341 of 2031736 occurrences, all on 28 March 2027) | MERGED as #4246 (`9379e5ce64`): the manual, en+es, states that the origins of each run taken from its local start time keep the clock times of a feed |

## Part II — the NeTEx adapter

| Task | Change | State |
|---|---|---|
| CO3 | A NeTEx adapter: service journeys, their passing times and day types read from a NeTEx export into the relations of the four steps of the GTFS adapter (service dates by `weekdays` over operating periods, operating days added or excluded, clock-time origins by CO1, the projections of the links as paths); checked on the timetable of Oslo (Ruter), published by Entur in NeTEx and in GTFS, against the occurrences the GTFS adapter builds (RC9b of #3933) | DONE in MobilityDB-Periodic 54473f3 (`netex_load.py`, `netex.sql`, `compare_netex.sh`): on the Ruter exports of its release, 2 December 2026 to 12 April 2027, both sides have 59553 journeys, 59553 templates and 2031736 occurrences, and all 59553 paths equal the GTFS shapes (Hausdorff 0); 341 occurrences differ, each the same trajectory one hour later in NeTEx, all on 28 March 2027: 238 runs before the change, which the GTFS origin, noon minus 12 hours, places one hour before their clock times, and 103 runs with passing times in the skipped hour, which keep their durations. The export's DayTypes belong to four journeys of FlexibleLines, so `weekdays` over operating periods is built but not exercised by Ruter |
