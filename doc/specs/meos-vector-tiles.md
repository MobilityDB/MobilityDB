<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Vector Tiles
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Vector Tiles — Behaviour Specification

| | |
|---|---|
| Version | v1.4.0 |
| Scope | What a temporal point becomes in a Mapbox Vector Tile: the geometry and the times `asMVTGeom` answers, how the point is simplified to the resolution of the tile, and how a stop is stated |
| Reference | `meos/src/geo/tpoint_spatialfuncs.c` (`tpoint_as_mvtgeom`, `tpoint_mvt`, `tpointseq_grid`, `tpointseq_grid_stops`, `tpointseqset_decouple`), `mobilitydb/sql/geo/076_tpoint_analytics.in.sql` |

## 1. Scope and intent

A vector tile holds geometries with integer coordinates and no time. This
document states how a temporal point crosses into one so that a viewer can
animate it: `asMVTGeom` answers a geometry in the coordinates of the tile and an
array of times, one per vertex, in the order of the vertices. `ST_AsMVT` of
PostGIS encodes the geometry; the times travel as an attribute of the feature.

## 2. Notation

A *unit* is one step of the integer grid of the tile, the width of the tile
divided by its extent. A *stop* is a run of consecutive instants whose points
fall on one position of that grid.

## 3. The function

```
asMVTGeom(tpoint, bounds stbox, extent integer = 4096, buffer integer = 256,
  clip boolean = true, syncdist boolean = true) → (geom, times)
```

| Argument | Meaning |
|---|---|
| `bounds` | the box of the tile, without its buffer |
| `extent` | the units along a side of the tile |
| `buffer` | the units kept around the tile |
| `clip` | whether the point is cut to the tile and its buffer |
| `syncdist` | how the point is simplified (section 4) |

The MEOS function is `tpoint_as_mvtgeom`, with the same arguments in the same
order.

## 4. The simplification

A tile shows nothing below half a unit, so the point is simplified by the
Douglas-Peucker algorithm with that tolerance. `syncdist` chooses the distance,
with the name, the meaning and the default it has in `douglasPeuckerSimplify`
and `maxDistSimplify`.

- **`syncdist` true, the synchronized distance.** An instant leaves only when
  the point interpolated at its own time stays within half a unit of it. The
  position at every time is kept to the resolution of the tile and of its times
  (section 7), and with it the speeds and the stops.
- **`syncdist` false, the spatial distance.** An instant leaves when the path
  without it stays within half a unit of its point. The shape of the path is
  kept with fewer vertices, and between two of them the point moves at one
  speed: a stop on a straight road is lost, and a position can be as far from
  its time as the road is straight. Consecutive instants on one position keep
  one of them, whose time is not specified.

**Decision: `syncdist` is an argument, true by default.** The function answers
times, and times serve an animation, for which the manual prefers the
synchronized distance; a static map passes false and gets lighter tiles. Fixing
either distance is rejected: the spatial one alone gives wrong positions to
every animation, the synchronized one alone gives a static map vertices it does
not need.

Measured over 154 BerlinMOD trips of 216,075 instants, each in one tile whose
unit is that of the zoom level, against the trip at the same time:

| Zoom | `syncdist` | Vertices | Worst error | Mean error |
|---|---|---|---|---|
| 11 | true | 91,032 | 36.2 m | 5.0 m |
| 11 | false | 16,868 | 329.4 m | 17.3 m |
| 13 | true | 158,506 | 33.9 m | 3.8 m |
| 13 | false | 29,510 | 219.9 m | 11.4 m |

The whole seconds of the times alone give 33.3 m at worst and 3.4 m on average
to these trips, whose top speed is 33.4 m/s.

The two distances apply to linear interpolation. A discrete or step point is not
simplified by either, and its consecutive instants on one position keep the
first alone, whose time is the one at which the point reaches the position.

## 5. The stops

The specification of the tiles forbids a vertex that repeats the previous one:
for a line, "for any pair of (dX, dY) the dX and dY MUST NOT both be 0". A line
therefore cannot say that a point stays where it is.

**Decision: with `syncdist` true, a stop separates two lines.** The first ends
at the position at the first instant of the stop, the second begins at the same
position at the last instant, and the geometry is a multiline. A viewer that
draws each line on its own times shows the point still between them.

```sql
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00,
  Point(50 50)@2001-01-01 00:00:10+00, Point(50 50)@2001-01-01 00:01:10+00,
  Point(100 0)@2001-01-01 00:01:20+00]', stbox 'STBOX X((0,0),(100,100))') AS mvt) AS t;
-- MULTILINESTRING((0 4096,2048 2048),(2048 2048,4096 4096)) |
-- {978307200,978307210,978307270,978307280}
```

- A stop at the start of a sequence leaves its last instant, one at the end its
  first instant: the sequence covers the time during which the point moves.
- Positions are compared in *x* and *y*, a tile having no *z*, so a point that
  moves in *z* alone is a stop.
- A stop whose first and last instants fall in one second separates nothing,
  since the times of the tile could not tell them apart.
- A sequence that is one stop is a point, dated as section 7 states.

Repeating the vertex is rejected although `ST_AsMVT` encodes it: the tile would
break the specification, and a decoder may drop the vertex and shift every time
after it.

## 6. The geometry

- Coordinates are snapped to integers, as `ST_AsMVTGeom` does, and the *y* axis
  points down.
- A position on the border of the tile with its buffer is kept.
- A tile encodes no geometry collection, so the result keeps the parts of the
  highest dimension: sequences reduced to one point are left out with their
  times when other sequences give lines.
- Discrete and step interpolation give a multipoint of the instants kept, or a
  point when one is kept.
- The *z* of an instant that is not kept is lost with it.
- The result is NULL when no part of the point is in the tile, or when section 7
  leaves no point.

## 7. The times

A time is a whole number of seconds from the Unix epoch, rounded towards the
past, so a vertex is drawn up to one second early: an error of one second of
travel that no simplification removes.

A sequence whose instants all snap to one position is one point, at the first
microsecond its period holds, so the time is one at which the point is defined. A
period that holds none, open at both ends and one microsecond long, leaves no
point.

The
number of times is the number of vertices, through all the lines of a multiline
in their order. A viewer gives each line its own share of the times.

## 8. Versioning and stability

The order of the arguments and their defaults, the correspondence of times and
vertices, and the statement of a stop are stable. The vertices kept can change
when the simplification keeps fewer of them within the same tolerance.

## 9. Out of scope

- The encoding of the tile, which `ST_AsMVT` does.
- The cutting of a tile by time, which `atTime` or `spaceTimeSplit` do before
  the function is called.

## 10. References

- Mapbox Vector Tile Specification 2.1, section 4.3.
- PostGIS `ST_AsMVTGeom` and `ST_AsMVT`.
- `douglasPeuckerSimplify` in the manual, chapter on the analytics of temporal
  types.

## 11. Consumers

A tile server such as pg_tileserv publishes a function that calls `asMVTGeom`
and `ST_AsMVT`; MobilityDeck draws its tiles with the `TripsLayer` of deck.gl.

## 12. References to the implementation

The code named above is authoritative; a difference between it and this document
is a defect of one of them, to be reported in the repository.
