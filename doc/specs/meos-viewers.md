<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Viewers
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Viewers — Behaviour Specification

| | |
|---|---|
| Version | v1.4.0 |
| Scope | How a viewer shows moving objects: where it reads them, what it asks MEOS for each frame, how it draws a gap, a shape and a value, and what every viewer has in common |
| Reference | `meos/src/geo/tpoint_spatialfuncs.c` (`tpoint_coords`, `tpoint_as_mvtgeom`), `meos/src/temporal/temporal_restrict.c` (`temporal_value_at_timestamptz`), `viewer/` and `deckgl/` of [MEOS.js](https://github.com/MobilityDB/MEOS.js) |

## 1. Scope and intent

A viewer shows the moving objects of any engine that holds them, and holds no
code of its own for an engine. Its trips are MEOS values, so the position it
draws at a time is the one a query answers at that time. This document states
the parts a viewer is made of, the functions of MEOS it draws with and the
conventions that make one trip look the same in every viewer. The chapter on
visualization of the manual shows the same functions to a user of SQL.

## 2. Notation

A *trip* is a temporal point, the path of one object with its times. The *clock*
is the time a viewer shows, and a *frame* is one drawing of the map at a time of
the clock. A *gap* is a time between two sequences of a trip, at which the trip
has no value.

## 3. The parts

| Part | Members | What it does |
|---|---|---|
| Engines that hold trips | MobilityDB, MobilityDuck, MobilitySpark | Answer a query over stored trips |
| Engines that process streams | MobilityFlink, MobilityKafka, MobilityNebula | Answer each position as it arrives |
| Service | MobilityAPI | Serves the trips of every engine by one protocol, OGC API Moving Features (`mobilityapi-ogc-api.md`) |
| Libraries | MEOS.js in the browser, PyMEOS in Python | Decode the values and compute with MEOS where the viewer runs |
| Viewers | One for each environment (section 10) | Draw what MEOS answers |

Four rules follow.

1. A viewer states no temporal semantics of its own. Whether a trip has a value
   at a time, what a restriction keeps, and how fast an object moves are
   functions of MEOS.
2. A viewer reads its trips from a file of MEOS values or from MobilityAPI
   (section 4). An engine reaches every viewer once MobilityAPI has a backend
   for it.
3. The code browser viewers share is in MEOS.js, never copied into a viewer.
4. One query gives every viewer the same data, whichever engine answers it. A
   check of a viewer compares that data and not the pixels.

**Decision: the engine is a setting of the service, not code of the viewer.** A
driver for each engine in each viewer is rejected: with six engines and six
viewers it is thirty-six pieces of code that can disagree, where the service has
one backend for each engine and each viewer one reader.

**Decision: the shared code has no repository of its own.** The browser part is
two entry points of MEOS.js, `meos.js/viewer`, which depends on no map library,
and `meos.js/deckgl`; the Python part is PyMEOS. A separate library of display
code would be a third copy of the reading of a trip.

## 4. The source of the trips

| Source | Form | Read by |
|---|---|---|
| File | One temporal point per line, in extended hexadecimal WKB, SRID 4326 | `tgeompointsFromHexWKB` of `meos.js/viewer`, `from_hexwkb` of PyMEOS |
| Collection of MobilityAPI | The temporal geometry of each moving feature, in binary WKB when the client accepts it and in MF-JSON otherwise, the features page by page | `tgeompointsFromCollection` of `meos.js/viewer` |
| Vector tiles | The geometry and the times of `asMVTGeom` | A decoder of vector tiles (`meos-vector-tiles.md`) |

The file is the text `asHexEWKB` writes, so a database loads it as it is and
another engine writes it as it is. A viewer in the browser takes the collection
from the parameter `cid` of its address, `?cid=<collection>`.

The SRID travels in the value. A web map draws longitude and latitude, so the
trips are transformed once, when the file is written or by the query, and not at
each frame.

**Decision: the binary WKB is the form between an engine and a viewer.** Every
type has it, MEOS reads it in one call, and it keeps every coordinate and
timestamp. Apache Arrow is rejected as a second form: the arrays a viewer draws
from are those `tpoint_coords` answers from the WKB, and section 9 measures
them.

## 5. The position at a time

A viewer holds each trip as a MEOS value and draws at each frame what
`valueAtTimestamp` answers at the clock. The answer is NULL before the trip,
after it and in its gaps, and the viewer then draws nothing: an object is not
shown where MEOS does not state that it is.

The clock is an integer of microseconds, the unit of a timestamp of MEOS. A
floating-point number of milliseconds is rejected, since the clock could then
stand beside an instant and never on it.

A viewer that draws many trips reads the coordinates and the timestamps of the
instants once, with `tpoint_coords`, and places a point between two instants of
a linear sequence by the straight line between them. This is the interpolation
the sequence states, and the only one a viewer or a graphics card makes. Which
sequence holds the time, and whether its bounds include it, is still the
answer of MEOS.

**Decision: a viewer may interpolate between two instants that MEOS answers, and
between no others.** Calling MEOS for each trip and frame alone is rejected
because it leaves no time for the frame when the trips are many: for 23,875
trips it takes 30.9 ms, and a frame at 60 frames per second lasts 16.7 ms. The
arrays take 0.23 ms, and the coordinates of the two ways differ by at most
7.1e-15 degrees (section 9).

## 6. Gaps

The trail of an object is drawn sequence by sequence. No line joins the end of a
sequence to the start of the next, since no observation states where the object
is between them. The two libraries answer one path per sequence, each with its own times.

In a stream the trip is not known whole. Each position MobilityAPI answers has a
member `sequence`, the number of its sequence, and a viewer starts a new path
when the number changes. Each event has a member `watermark`, the time before
which no position is to come, and the clock of a viewer stops at it: beyond it a
viewer cannot tell an object that has left from one that has not reported.

**Decision: a gap is stated by the data.** Splitting a path in the viewer where
two instants are far apart is rejected: each viewer would choose its own
distance, and the paths drawn would not be those a query measures. The gap is
decided where the trip is built, by the arguments `maxdist` and `maxt` of
`appendInstant` and of `tgeompointSeqSetGaps`.

## 7. Shapes and values

A trip can move with a shape. The shape at a time is the value of its type at
that time, so a viewer draws it as it draws a position.

| Type | Drawn as | From |
|---|---|---|
| `tgeompoint`, `tgeogpoint` | A point | The value |
| `tnpoint` | A point | Its conversion to `tgeompoint`, in the engine that holds the network |
| `tcbuffer` | A circle | The center and the radius of the value |
| `tgeometry`, `tgeography`, `trgeometry` | A polygon | The value |
| `tpose` | An arrow or an icon turned to its orientation | The point of the value and its `yaw`, in radians counterclockwise from the x axis |
| `th3index`, `tquadbin`, `ts2cell` | A polygon, a hexagon for H3 | `cellToBoundary` of the value |
| `tpcpoint`, `tpcpatch` | The points of the value, colored by their time or their elevation | The value, and `points` for a patch |
| `tfloat`, `tint` | A chart whose cursor is the clock | The values and times of each sequence |
| `ttext`, `tbool` | A line of bars, one for each value | `segments` |

In MEOS.js, `shapesAt` answers the shape of each value at a time, `shapesLayer`
the layers that draw them, and `valueSeries` the points of the chart. The radius
of a circle is a length on the ground, so a viewer in longitude and latitude
draws it in meters.

A path is colored by a value of the same instants, such as the speed of the trip.
The speed of a linear trip is constant between two instants, so a segment has
one color. A text gives its color to the part of the path during which it holds,
the trip restricted to the time of that value.

A raster is a layer below the trips. The value under a trip is the temporal
number `rasterValue` answers from the trip and the raster, drawn as any `tfloat`.

**Decision: the value under a trip changes where the trip enters another pixel.**
Reading the raster at the reported positions alone is rejected: a pixel crossed
between two reports is then absent from the chart, and so is the time at which
the value passes a threshold. The cells of a trip follow the same rule: a cell
crossed between two instants is drawn.

## 8. What every viewer shares

| | Convention |
|---|---|
| Clock | Coordinated Universal Time, written as such |
| Controls | One panel above the map: the state, the clock, a slider over the period of the trips, play, and the speed |
| Speed | 60 times that of the trips at the start |
| Moving point | A circle of radius 4 pixels, color `rgb(23, 120, 190)`, opacity 0.9, with a white border in the browser |
| Path | The color of the point, fainter |

In QGIS the panel is the temporal controller, and a point has no white border:
the border takes the drawing of 5439 points from 35.2 ms to 45.1 ms.

## 9. Measured choices

The two sets are those of one day: the ships of the Danish waters, 5439 trips and
7,516,525 instants, and the public transport vehicles of Brussels, 23,875 trips
and 1,513,338 instants. The times in the browser are those of an NVIDIA GeForce
RTX 3060 Laptop GPU, those of the positions of an AMD Ryzen 9 5900HX.

| Choice | Taken | Rejected | Ships | Vehicles |
|---|---|---|---|---|
| What the graphics card reads, load of all the trips | Typed arrays | GeoJSON | 3.4 s against 17.2 s | 0.39 s against 1.31 s |
| How the arrays are read from a value, load of all the trips | `tpoint_coords` | Parsing the MF-JSON | 10.6 s against 12.5 s | 1.6 s against 2.2 s |
| How the positions of a frame are computed | The arrays | MEOS for each trip | 0.78 ms against 20.5 ms | 0.23 ms against 30.9 ms |
| How a map is cut into tiles, time to the first frame | By space and time | By space | 1.0 s against 8.7 s | 0.55 s against 2.3 s |

- Up to 500 vehicles the forms load alike. The arrays are faster by more as the
  trips grow.
- Tiles cut by space and time (`spaceTimeSplit`) hold two hours of the trips, so
  the map holds a few hours and not the day: a frame of all the ships follows
  another after 30 ms, against 167 ms.
- Trips restricted to a period and simplified, `atTime` then
  `douglasPeuckerSimplify`, take as long in the browser as in the database, 1.7 s
  against 1.5 s for all the ships. The browser holds all the trips to do so, 208
  MiB, and draws nothing meanwhile, so a viewer of many trips asks the engine
  and a viewer of a few computes in the page.

The measurements and the programs that make them are in the directory `bench` of
MobilityDeck and of MOVE.

## 10. A viewer for each environment

| Environment | Viewer |
|---|---|
| Browser, many trips on the graphics card, tiles, shapes, streams | MobilityDeck |
| Browser, together with other layers and OGC services | MobilityOpenLayers |
| Browser, the lightest page | MobilityLeaflet |
| Browser, over the layers a map server publishes, GeoServer or MapServer | MobilityWMS |
| Desktop GIS | MOVE, a plugin of QGIS |
| Notebook | Jupyter with PyMEOS, MEOS.js, JMEOS, GoMEOS or meos-rs |

**Decision: a map server publishes the paths and not the times.** GeoServer and
MapServer read plain geometries, so MobilityDB computes the path of each trip
with `trajectory` and the server publishes it as any layer; the page draws the
moving points over it. A data store of temporal types and the dimension `TIME` of a Web Map Service
are rejected: an image holds one time and loses what the trip is between two.

**Decision: one viewer for each environment.** A second viewer in an environment
repeats the first, and each change of the libraries is then made twice. GeoServer
and MapServer are one environment: both answer the Web Map Service and the Web
Feature Service of the OGC, and the page reads the address of the server from a
setting.

## 11. Versioning and stability

The two sources of section 4, the parameter `cid`, the rule on gaps and the rule
on interpolation are stable. The conventions of section 8 can change, in every
viewer together. The figures of section 9 are those of the machines it names; a
change that reverses one of them changes the choice.

## 12. Out of scope

- The classes and the resources of the service, which `mobilityapi-ogc-api.md`
  states, its streams included.
- The content of a tile, which `meos-vector-tiles.md` states.
- The styling of the background map.
- A tool of QGIS that runs a query in MobilityDB: it would serve one engine,
  where PyMEOS computes for the trips of every engine.

## 13. References

- OGC API — Moving Features — Part 1: Core, and OGC Moving Features Encoding
  Extension — JSON.
- Mapbox Vector Tile Specification 2.1.
- `TripsLayer`, `ScatterplotLayer`, `PolygonLayer` and `H3HexagonLayer` of
  [deck.gl](https://deck.gl).
- The chapter on visualization of the manual, and the notebooks of the
  repositories `PyMEOS-Examples`, `MEOS.js-Examples`, `JMEOS-Examples`,
  `GoMEOS-Examples` and `meos-rs-examples`.

## 14. Consumers

The viewers of section 10 follow this document. The workshop of MobilityDB runs
them over the six engines of section 3, and its check asks that each engine give
the same trips. A new viewer is complete when it plays the trips of a file and of
a collection, shows no object in a gap, and passes that check.

## 15. References to the implementation

The code named above is authoritative; a difference between it and this document
is a defect of one of them, to be reported in the repository.
