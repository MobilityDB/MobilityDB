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

**THE NAMES.** The function takes its three names as its sibling `dateset_origins` does: the MEOS
function on the date set, its MobilityDB wrapper with the leading capital, and one SQL name in
camel case. The name is proposed in the pull request of CO1 for the owner's ruling.

## Part I — MEOS and MobilityDB

| Task | Change | State |
|---|---|---|
| CO1 | The origins of runs stated in clock times (NeTEx, TransXChange, HRDF, iCalendar): a MEOS function returning, for each date of a `dateset`, the instant at which the clock of a zone reads a given local time, so that the start of a run read on each of its dates is computed in MEOS as the origin of the elapsed times of GTFS is by `dateset_origins`. The occurrence of a template shifted by the difference of two such origins keeps its clock times on every date where the offset of the zone is constant over the run; a run during which the clock changes is a template of its own. The answer for a local time that the clock skips or reads twice on the date of a change is proposed in the same pull request for the owner's ruling (RC3c of #3933) | open |
| CO2 | The SQL function of CO1 over every date set, from the catalog, with its documentation in English and Spanish and its regression test, and the function in the bindings by their regeneration (RC6c of #3933) | open |

## Part II — the NeTEx adapter

| Task | Change | State |
|---|---|---|
| CO3 | A NeTEx adapter: service journeys, their passing times and day types read from a NeTEx export into the relations of the four steps of the GTFS adapter (service dates by `weekdays` over operating periods, operating days added or excluded, clock-time origins by CO1, the projections of the links as paths); checked on the timetable of Oslo (Ruter), published by Entur in NeTEx and in GTFS, against the occurrences the GTFS adapter builds (RC9b of #3933) | open |
