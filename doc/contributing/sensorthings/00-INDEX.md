<!--
  MobilityDB — SensorThings API: index
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# MobilityAPI as a read-only OGC SensorThings API 2.0 service — Plan

[OGC SensorThings API 2.0](https://docs.ogc.org/is/23-019/23-019.html) (OGC 23-019,
published 2026-11-04) serves the observations of a Thing: its Locations and
HistoricalLocations, its Datastreams and their Observations, over OData 4.01 and
MQTT. MobilityDB stores the same data as temporal values: the positions of a
Thing are one `tgeompoint`, `tgeometry` or `tpose`, and the results of a
Datastream are one `tfloat`, `tint`, `tbool` or `ttext`. A SensorThings entity
set is a reading of those values, one entity per instant.

This plan makes MobilityAPI answer SensorThings 2.0 over MobilityDB, read-only,
beside its Moving Features tier, so one store answers both the observation view
and the trajectory view of the same data. The mapping of the data model and the
four points the standard leaves open, each with its resolution, are on the wiki
page [Mapping OGC SensorThings API onto MobilityDB](https://github.com/MobilityDB/MobilityDB/wiki/Mapping-OGC-SensorThings-API-onto-MobilityDB);
the rows are in [the implementation plan](IMPLEMENTATION-PLAN.md).

## The classes claimed

| class | URI under `http://www.opengis.net/spec/sensorthings/2.0/conf-class/` | claimed |
|---|---|---|
| A.4 Data Model | `datamodel/core` | yes |
| A.5 Abstract API, through A.6 Read | `api/abstract`, `api/read` | yes, by the resolution of point 4 of the wiki page: a service advertising no `req-class/api/cud` conforms to A.5 through A.6 |
| A.1 HTTP | `binding/http` | yes |
| A.3 MQTT | `binding/mqtt` | after the HTTP rows, publish and subscribe only, no `simple_create` |
| A.7 Create, Update and Delete | `api/cud` | no: MobilityAPI writes no data through SensorThings |
| A.2 WebSub | `binding/http/websub` | no |

The service document also carries the landing page of OGC API — Common Part 1
(Clause 12 of OGC 23-019), the class MobilityAPI already declares.

## Rules

- Every value is computed by a function MobilityDB declares; the tier composes
  calls and writes documents, and computes nothing itself. An entity of
  HistoricalLocations or Observations is an instant of a temporal value, read
  with `instants`, `instantN`, `getValue` and `getTimestamp`, and a `$filter`
  on its time or its place restricts the value with `atTime`, `atGeometry` or
  `eIntersects` before any instant is read.
- One row is one MobilityAPI pull request, with its tests in the service's
  suite; a MEOS or MobilityDB change a row needs is its own MobilityDB pull
  request, merged first.
- Each merged row is stated in `doc/specs/mobilityapi-ogc-api.md` in a
  MobilityDB pull request; the document states only what MobilityAPI master
  answers, and its version is set with a release alone.
- A point the standard leaves open is resolved by the stance of the wiki page
  [Standards conformance in MobilityDB](https://github.com/MobilityDB/MobilityDB/wiki/Standards-Conformance-in-MobilityDB),
  and its candidate resolution is filed with OGC only once every implementing
  row is merged and green.

## Acceptance of the whole

Every row merged or held with its reason stated; every abstract test of A.1,
A.4 and A.6 carries a test of the MobilityAPI suite; the user document states
the SensorThings classes MobilityAPI declares; the wiki ledger row states the
claim. The plan closes unmerged, its last comment naming the commit of the
user document that carries its insights.
