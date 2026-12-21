<!--
  MobilityDB — Origins in clock times and the NeTEx adapter: index
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Origins in clock times and the NeTEx adapter

[The implementation plan](IMPLEMENTATION-PLAN.md)

A periodic temporal value is a template, an ordinary temporal value, with the set of origins at
which it starts again; `occurrences` instantiates it on demand (the manual entry
`ttype_occurrences`). The General Transit Feed Specification states the times of a trip as
elapsed durations from the origin of its service day, local noon minus twelve hours, which
`origins(dateset, zone)` computes in MEOS, so the GTFS adapter computes no date.

NeTEx, TransXChange, HRDF and iCalendar state their times on the clock of a zone instead. The
origin of a run of such a schedule on a date is the instant at which the clock of the zone reads
the first time of the run on that date. A template shifted by the difference of two such origins
keeps its clock times on every date on which the offset of the zone stays constant during the run;
a run during which the clock changes is a template of its own.

This plan gives those formats what GTFS has: the origins of their runs computed in MEOS, from SQL
and every binding, and a NeTEx adapter that computes no date, checked against the GTFS adapter on
a timetable published in both formats.

**THE RULING (the owner, 2026-11-26), which this plan keeps.** Periodicity is served by a table
function parallel to `generate_series()`: no periodic type, no periodicity flag inside `Temporal`,
no wrapper type with an input prefix, no periodicity-aware overload of the existing functions. The
parsing of each format stays in its adapter; every date is computed in MEOS.
