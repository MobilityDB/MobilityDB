<!--
  MobilityDB — SensorThings API: implementation plan
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# MobilityAPI as a read-only OGC SensorThings API 2.0 service — Implementation plan

[Back to the index](00-INDEX.md)

MobilityAPI master at the start: `1164b7873f`. MobilityDB master at the start:
`39fba7d509`.

| row | what | state |
|---|---|---|
| STA1 | The SensorThings entities are read from the store of MobilityAPI's Moving Features collections, with no registration of their own (the owner, 2026-11-30: "agree"): a Thing is a moving feature, its id `(cid, fid)` and its `properties` those of its row in the collection's table; its HistoricalLocations are the instants of that row's `trip`, and its Location the last of them; a Datastream is a row `(cid, fid, name)` of `mf_tproperty`, its `resultType` derived from `ptype` and `uom` (`tfloat` a `Quantity` in `uom`, `tint` a `Count`, `tbool` a `Boolean`, `ttext` a `Text`); an ObservedProperty is one property name of a collection, `(cid, name)`, shared by the Things carrying it; a Sensor is one per collection, written from the collection's `title` and `description`, since a Datastream links to exactly one Sensor (Table 11) and a Moving Features collection names none; Features and FeatureTypes are empty sets, their relations being optional. Data written through the Moving Features API is read as SensorThings with no copy. A registration over tables loaded otherwise, in the shape of a raster collection's (`coverageMeta`), is left out. | decided; the mapping is code of STA2 |
| STA2 | The data model, conformance class A.4 (Requirements 1 to 9): each entity type of STA1 written with its attributes and relations. A HistoricalLocation's Location is the geometry of its instant, written in `application/geo+json`, or in `application/geopose+json` through `asGeoPose` for a `tpose`; an Observation's `phenomenonTime` is its instant's timestamp, its `result` the instant's value. The identifier of an instant is its Thing or Datastream and its timestamp. | open |
| STA3 | The read paths and the HTTP binding, Requirements 10 and 33 to 34 (abstract tests A.1, A.2 and the paths of A.6): the service root `/v2.0`, its service document with `serverSettings` and its conformance list, the OGC API — Common landing page elements of Clause 12, the `$metadata` document in CSDL JSON, entity sets, single entities, attributes, raw values (`$value`) and relation references (`$ref`). | open, after STA2 |
| STA4 | The query options, Requirements 11 to 18, 20 and 21: `$select`, `$select=distinct:`, `$expand` with nested options, `$top`, `$skip`, `$count`, `$orderby`, `$format` and server-driven pagination with `@nextLink`. Paging over HistoricalLocations or Observations reads the instants of the temporal value by position (`instantN`), never the whole value. | open, after STA3 |
| STA5 | `$filter`, Requirement 19: comparison, logical and arithmetic operators, the string and arithmetic functions, the time functions over `TM_Object` and `TM_Interval` (Section 9.3: `interval`, and the function answering the current time), and `geo.distance`, `geo.intersects`, `geo.length` and `st_contains` to `st_within` through PostGIS. A filter on `phenomenonTime` of a Datastream's Observations restricts its temporal value with `atTime`; a filter on the Location of a Thing's HistoricalLocations restricts its temporal value with `atGeometry`, decided first by `eIntersects`. | open, after STA4 |
| STA6 | The interpolation of a Thing's positions and of a Datastream's results, points 1 and 2 of the wiki page: an `interpolation` attribute on Thing and Datastream, declared in `$metadata` as a data model extension, its value the `interp` of the temporal value in the vocabulary of OGC Moving Features, `Discrete` when the value states no other (the owner, 2026-11-30: "keep Discrete as the default"). | open, after STA3 |
| STA7 | The conformance tests: every abstract test of A.1, A.4 and A.6 carries a test of the MobilityAPI suite against a fixture of Things and Datastreams in the database its continuous-integration run loads, as the 45 abstract tests of Moving Features Part 1 do. A.5 is declared through A.6, by point 4 of the wiki page. | open, after STA5 |
| STA8 | The MQTT binding, conformance class A.3 without `simple_create`: publish and subscribe on the paths of A.6, with `$select`, `$expand` and `$filter` (Section 11.4), through a broker the service answers on: MobilityAPI's streams connect to one as a client (`paho.mqtt.golang`) and its tests start one (`mochi-mqtt`), so the row states whether the tier embeds that broker or publishes through an external one. | open, after STA7 |
| STA9 | The speed of a time window and a spatial window over the Observations and HistoricalLocations of one Thing, MobilityAPI over MobilityDB against FROST-Server over the same data loaded through its own API, as ratios on one machine. | open, after STA5 |
| STA10 | The user document `doc/specs/mobilityapi-ogc-api.md`: a section stating the SensorThings classes MobilityAPI declares, raised one minor version with each merged row; the wiki ledger row states the claim. A MobilityDB pull request per raise. | open, with each of STA2 to STA8 |
| STA11 | The candidate resolutions of the four points of the wiki page, drafted for the owner to file with the SensorThings Standards Working Group, with STA2 to STA7 on MobilityAPI master and green as their evidence. | open, after STA7 |

## Left out

- A.7 Create, Update and Delete and A.2 WebSub: the service writes no data
  through SensorThings, and a store taking writes is FROST-Server's role.
- The backends of MobilityAPI beyond MobilityDB (MobilityDuck, MobilitySpark):
  each answers SensorThings once the tier reads them through the backend
  interface, after STA7.
- The OMS classes OGC 23-019 leaves to a future extension (Section 7.5):
  Deployment, Observing Procedure, Sample, Sampling and the preparation classes.

## The order

STA1, then STA2 and STA3; STA4, STA5 and STA6 after STA3; STA7 closes the HTTP
claim; STA8 and STA9 follow STA7; STA10 accompanies each row; STA11 is last.
