<!--
  MobilityDB — Visualization: implementation plan
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Every viewer over every engine: the implementation plan

[Back to the index](00-INDEX.md) · [Assessment](ASSESSMENT.md)

## The steps, one pull request each

| Step | Repository | Change | State |
|---|---|---|---|
| VS1 | MobilityDeck | The stream example: the front end of MobilityFlink-Deck becomes `stream/`, its history kept, its data path and its interpolation in JavaScript giving way to those of MobilityAPI's map (`tutorial-stream/map`), which moves into MobilityDeck with it: MEOS.js computes each position with `valueAtTimestamp` on one clock, reading MobilityAPI's stream (Part 4) through its Flink bridge, and the replay, follow and statistics of MobilityFlink-Deck stay. The README of MobilityAPI's tutorial points to it; MobilityFlink-Deck is then archived, its README pointing to MobilityDeck (the owner, 2026-11-22) | MobilityFlink-Deck's code and history in `stream/`: MobilityDeck #5, merged; MobilityFlink-Deck archived, its README pointing there (MobilityFlink-Deck #1). MobilityAPI's map and its history in `stream/map`, built by MobilityDeck's CI on meos.js 2.0.0-beta.1, each position `positionAt`: MobilityDeck #6, merged; the follow, the list of the ships at the clock and the statistics of MobilityFlink-Deck on its fleet page: MobilityDeck #7, merged; MobilityAPI's tutorial pointing to `stream/map`, its copy of the map removed: MobilityAPI #121, merged. The fleet reading its ships through V9, a new sequence of a ship wherever its stream numbers one, its clock following the stream: MobilityDeck #8, merged; the single-feature page leaving a gap of its feature, no position and no trail across it: MobilityDeck #9, merged; the speed chart of the fleet over a collection without ship types, one series of type Other: MobilityAPI #127, merged |
| VS2 | MobilityDeck | The examples on the stack of MobilityAPI's map (deck.gl 9, Vite, MapLibre): `files/` reads its trips from a file through `meos.js/deckgl`, in place of `geojsonvt/`; `mvt/` reads the tiles of `asMVTGeom`, slicing the times of a MultiLineString at the running offset and leaving a Point out of `TripsLayer`; the types MOVE draws (`tgeompoint`, `tgeogpoint`, `tcbuffer`, `tnpoint`) drawn too, the pages of MEOS.js-examples linked | `files/`: MobilityDeck #4, merged; the 154 BerlinMOD trips of MobilityDB, transformed once to SRID 4326 and written as extended WKB carrying it, checked in CI (`npm ci`, `npm run data`, `npm test`, `npm run build`) on meos.js 2.0.0-beta.1. Open: `mvt/`, which needs a MobilityDB with `pg_tileserv`, and the other types |
| VS3 | MobilityAPI, MobilityDeck | The same display from every engine: one query through each backend of MobilityAPI answers the same MF-JSON, hence the same data of `TripsLayer`; the check compares that data, not pixels | MobilityAPI's DuckDB backend linking the DuckDB that MobilityDuck is built for: MobilityAPI #128, merged; its DuckDB connections in UTC: MobilityAPI #129, merged; the stored temporal properties found over every engine: MobilityAPI #130, merged; its sampling interval in SQL DuckDB reads as PostgreSQL does: MobilityAPI #131, merged; MobilityDuck's box constructors reading their arguments in SQL order: MobilityDuck #664, merged; MobilityDuck's SRID functions of a box, transform among them: MobilityDuck #665, merged; the box of a bbox query built by stboxX, which every engine reads: MobilityAPI #132, merged; MobilitySpark called by the function names the catalog states: MobilityAPI #133, merged; MobilityDuck's relationships of two geometries under their MobilityDB names: MobilityDuck #670, merged; MobilityDuck's functions of a geometry that answer text, relate(geometry, geometry) among them: MobilityDuck #671, open; each function the catalog renames for an engine holding one function per name called by that name over MobilitySpark, transform over a box as stboxTransform: MobilityAPI #134, open; the && of a filter written as the function MobilityDB declares behind it for the pair of operand types, which every engine reads: MobilityAPI #135, open; the cast of a box to a geometry written as geometry(stbox), the function MobilityDB declares it with, so the bbox requests answer over MobilitySpark the features they answer over MobilityDB: MobilityAPI #137, open; the Spark session in UTC and its timestamps read in that zone, so a feature's time over MobilitySpark is the instant MobilityDB writes: MobilityAPI #136, open; a feature answered as absent only when the engine finds no row, and a failed query as the engine's error: MobilityAPI #138, open; the static geometry of a feature written by asGeoJSON, the writer of MEOS every engine declares, so a feature answers over MobilitySpark: MobilityAPI #139, open; a period or a set of instants read from text with the reader of its type, tstzspanFromText or tstzsetFromText, which every engine reads, so the datetime filters answer over MobilitySpark: MobilityAPI #140, open. Open: a sampling interval MobilitySpark reads, the reference system of a trajectory over MobilityDuck, and the check in CI |
| VS4 | MobilityDeck, MOVE | The frame and load times, measured as MOVE measured its own, on data like AIS and like STIB: `TripsLayer` fed typed arrays against GeoJSON, and the arrays of `tpoint_coords` against the MF-JSON `meos.js/deckgl` parses; tiles cut by space alone against tiles cut by space and time (`spaceTimeSplit`); trips restricted and simplified by `meos.js` in the browser against the same computation in the engine; in MOVE, MEOS per feature and frame (`pymeos_cffi`, the fastest way of MOVE-bench) against NumPy over the arrays of `tpoint_coords` prepared once per trip. The examples keep the faster of each pair, the measurements recorded beside them | after V1, V2 |
| VS5 | MOVE | MOVE reads its trips through MobilityAPI or from files, decodes and restricts them with PyMEOS, and computes each frame the way VS4 keeps; its NumPy interpolation of M-encoded pieces goes, and with it the materialized views it builds in MobilityDB; PyMEOS installs into the Python of QGIS on Linux, macOS and Windows (the owner, 2026-11-24) | after VS4, V3 |
| VS6 | MobilityDeck, MEOS.js | The types beyond points: a `tgeometry` and a `trgeometry` drawn as the polygon of each frame, a `th3index` as its hexagon (`H3HexagonLayer`), a `tcbuffer` as its circle, and a `tfloat` or `tint` attribute as a chart whose cursor follows the clock; the value of each frame is `valueAtTimestamp`, the shape of an instant the one its type states | after V6 |
| VS7 | MobilityDeck | One clock for the past and the stream: a stored trip read through MobilityAPI Part 1 and a live one through Part 4, the slider passing from the one to the other, a live trip showing the watermark of its stream | after V5, V9 |
| VS8 | MobilityOpenLayers, MobilityLeaflet, MobilityGeoServer, Franchise | The viewer of each environment on the stack, one pull request in each repository: MobilityOpenLayers (OpenLayers 10) and MobilityLeaflet (Leaflet 1.9, its FastAPI server and SQL functions removed) read their trips from a file or a MobilityAPI collection through `meos.js/viewer`, each position `positionAt` on a clock held as a `bigint`; MobilityGeoServer publishes, as plain geometries, what MobilityDB computes; the notebook environment is the Jupyter notebooks the ecosystem has, MobilityDataScienceBookVol2's JupySQL `%%sql` cells over MobilityDB and MobilitySpark, MobilityDataScienceBook's, and the JupyterLite notebook of MEOS.js-examples, so Franchise is archived, its README pointing to them, and MobilityDeck carries no notebooks of its own (the owner, 2026-12-03) | MobilityOpenLayers #3 and MobilityLeaflet #1, merged: each reads the 154 trips, checked in CI on meos.js 2.0.0-beta.1; Franchise #1, merged, and Franchise archived; MobilityGeoServer open |
| VS9 | MobilityDB-workshop | The demo, any viewer over any engine: a participant chooses a viewer (MobilityDeck, MobilityOpenLayers, MobilityLeaflet, the notebooks, MOVE in QGIS) and an engine (MobilityDB, MobilityDuck, MobilitySpark, the stream of MobilityFlink or MobilityKafka) and plays the same trips; the engine is the backend MobilityAPI serves and the viewer reads it through `meos.js/viewer` or PyMEOS, so every pair is a choice of two names among those VS3 checks; one compose file starts MobilityAPI, the engines and the browser viewers, MOVE running in the participant's QGIS (the owner, 2026-11-27) | after VS3, VS8 |

## The prerequisites, outside the viewers

| Row | Repository | What | State |
|---|---|---|---|
| V1 | MobilityDB | The coordinates and timestamps of each instant: `double *tpoint_coords(const Temporal *temp, double **ycoords, double **zcoords, TimestampTz **times, int *count)`, the inverse of `tpointseq_make_coords`, no SQL function (row G121 of MobilityDB #2861) | done: MobilityDB #3966, merged as `53d7dbd645` |
| V2 | MEOS.js, PyMEOS | The bindings the viewers install, released from one tag of MobilityDB (rows X5 to X8 of MobilityDB #3928): MEOS.js 2.0.0 carries `meos.js/viewer` and decides the redundant instants of a sequence exactly | `meos.js/viewer`: MEOS.js #68, merged as `f328ad7d55`. No release of the bindings yet: the ecosystem follows master until every binding has been tested on real applications (the owner, 2026-12-03); the one exception is meos.js 2.0.0-beta.1, a pre-release on GitHub of MEOS.js, not on npm, so the viewers' CI installs it, built with the module of MobilityDB `ba766b34d9` |
| V3 | PyMEOS-CFFI | Windows wheels, so the Python of QGIS on Windows installs PyMEOS | open |
| V4 | MobilityAPI | `asBinary` as its binary response (row IO-B24 of MobilityDB #3788) | done: MobilityAPI #112, merged as `1164b7873f`, read by `meos.js/viewer` (MEOS.js #74) |
| V5 | MobilityAPI, MobilityFlink | The watermark of a stream carried through the bridge to each event | open |
| V6 | MEOS.js | `meos.js/deckgl` drawing polygons, hexagons, circles and series of values | open |
| V7 | MobilityAPI | A backend for MobilityNebula; VS3 compares three engines without it | open |
| V8 | MobilityQGIS | Archived, its README pointing to MOVE (the owner, 2026-11-27) | done: MobilityQGIS #2, merged, and the repository archived |
| V9 | MobilityAPI | A continuous query over the moving features of a whole collection, `/collections/{cid}/tgsequence/queries`, each event carrying its feature's identifier, claiming no OGC class as the queries of one feature do (the owner, 2026-11-27) | the positions of every moving feature of a collection in timestamp order, each with its feature's identifier, sampled on request: MobilityAPI #123, merged; each position of this query and of the query of one feature numbering its sequence, so no path is drawn across a gap: MobilityAPI #125, merged; the positions of a collection played on the clock of their timestamps at a speed, every ship moving at one pace: MobilityAPI #126, merged |
| V10 | MobilityDB | `asMVTGeom` of a sequence set answers lines alone, one timestamp per vertex in order, a step set one MULTIPOINT, so `ST_AsMVT` encodes every tile | branch `fix/mvtgeom-no-collection` of another lane, awaiting the owner |

## The order

What is left of VS1, VS2 and VS8, VS3, and V3 and V9 proceed at once and in parallel. VS4 follows
V1 and V2, VS5 VS4 and V3, VS6 V6, VS7 V5 and V9, VS9 VS3 and VS8. The browser viewers install
meos.js 2.0.0-beta.1 from its GitHub pre-release until the bindings are released (V2).

The risk: MOVE on Windows rests on V3, which the build of PyMEOS-CFFI does not produce.

## Left out, and why

- **A new repository for the shared display code.** `meos.js/viewer` and `meos.js/deckgl` are that
  code for the browser and PyMEOS for QGIS; a third home would copy them.
- **Apache Arrow as the transport.** The binary interchange of every type and engine is `asBinary`
  (row IO-B24 of MobilityDB #3788), and the flat arrays `TripsLayer` reads are `tpoint_coords`
  (V1). Arrow returns only if VS4 measures a cost these two leave.
- **A GeoServer data store or a WMS `TIME` dimension.** A tile or a map image holds the value of a
  type at one time and loses its interpolation; the tiles come from `asMVTGeom`, and the temporal
  value from MobilityAPI.
- **A QGIS Processing provider.** It sends MOVE's computation back to SQL in MobilityDB alone, where
  VS5 moves it to MEOS in the client for every engine.
- **A conformance suite across viewers.** VS3 is that suite: the same query through each engine
  gives the same data of each layer, compared as data, not pixels.
- **A fork of a third-party notebook application.** The notebook environment is served by the
  ecosystem's own Jupyter notebooks (VS8).
