<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — MobilityAPI and the OGC API Standards
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# MobilityAPI and the OGC API Standards — Conformance Specification

| | |
|---|---|
| Version | v2.1.0 |
| Scope | The OGC API conformance classes MobilityAPI declares, what it answers and refuses under each, the points the standards leave open and the resolution it applies, and the routes it serves beyond them |
| Reference | [MobilityAPI](https://github.com/MobilityDB/MobilityAPI) at commit [`68b2b62`](https://github.com/MobilityDB/MobilityAPI/tree/68b2b62): `main.go` (`routeTable`, `conformsTo`, `landing`, `featureCollectionDescription`, `itemFilters`), `feature_type.go` (`geographic`, `lonLatBoxTest`), `coverage.go`, `edr.go`, `edr_features.go`, `stream_engine_meos.go`, `stream_geometry.go` (`geometryAggregations`), `stream_geometry_meos.go`, `stream_websocket.go`, `stream_kafka.go`, `CONFORMANCE.md`, `api/surface.json`; for the watermark of section 5 at commit [`b10ba03`](https://github.com/MobilityDB/MobilityAPI/tree/b10ba03): `stream_watermark.go`, `stream_engine_bridge.go`, `api/streaming-asyncapi.yaml`; for the stream engines of section 5 at commit [`54531a0`](https://github.com/MobilityDB/MobilityAPI/tree/54531a0): `stream.go` (`engineFor`), `stream_positions.go`, `tutorial-stream/`; for section 9 at commit [`9b7f132`](https://github.com/MobilityDB/MobilityAPI/tree/9b7f132): `sensorthings.go`, `sensorthings_metadata.go`, `sensorthings_options.go`, `sensorthings_rows.go`, `sensorthings_order.go`, `sensorthings_filter.go`, `sensorthings_filter_sql.go`, `sensorthings_window.go`, `sensorthings_gen.go`, `sensorthings_mqtt.go`, `sensorthings_notify.go` |

## 1. Scope and intent

MobilityAPI is the web service of MobilityDB: it publishes MobilityDB
collections through the OGC API standards, and every value it answers is
computed in the database by a function MobilityDB declares. This document states
which conformance classes it declares, what a client receives under each, what
it refuses and with which status, and how it resolves each point where a
standard is ambiguous, silent or contradicts itself. It is descriptive of the
service and prescriptive for a client: a client relying on what is stated here
interoperates with MobilityAPI.

A point a standard leaves open is resolved by a standing rule. A normative
requirement outranks descriptive prose and the documents generated beside it;
where a standard is silent, the answer of OGC Moving Features to the same
question is taken; where neither speaks, the answer best for what the data
means. Each resolution below is one MobilityAPI applies and a test of its suite
measures.

## 2. Notation

A *class* is a conformance class, named by its identifier, the URI its
standard publishes. An *operation* is a method and a path, written as the
standard writes it (`GET /collections/{collectionId}/items`). An *extension* is
an operation no declared class requires. *The suite* is MobilityAPI's test
suite, run in continuous integration against MobilityDB built from master.

## 3. The declared classes

`GET /conformance` lists the classes below. A class is listed as its standard
publishes it; a class whose standard publishes its identifier under `https://`
is also listed under `http://` (section 3.1).

| standard | class | identifier |
|---|---|---|
| OGC API – Moving Features – Part 1: Core (OGC 22-003r3) | common, mf-collection, movingfeatures | `http://www.opengis.net/spec/ogcapi-movingfeatures-1/1.0/conf/<class>` |
| OGC API – Common – Part 1: Core (OGC 19-072) | core, landing-page | `http://www.opengis.net/spec/ogcapi-common-1/1.0/conf/<class>` |
| OGC API – Common – Part 2: Geospatial Data (OGC 20-024) | collections | `https://` and `http://www.opengis.net/spec/ogcapi-common-2/1.0/conf/collections` |
| OGC API – Coverages – Part 1: Core (OGC 19-087, 1.0.0rc4 draft) | core, subsetting-spatial, subsetting-temporal, field-selection, geotiff, coveragejson, netcdf | `https://` and `http://www.opengis.net/spec/ogcapi-coverages-1/1.0/conf/<class>` |
| OGC API – Environmental Data Retrieval 1.1 (OGC 19-086r6) | core, collections, queries, covjson | `http://www.opengis.net/spec/ogcapi-edr-1/1.1/conf/<class>` |
| OGC SensorThings API 2.0 (OGC 23-019) | datamodel/core, api/abstract, api/read, binding/http | `http://www.opengis.net/spec/sensorthings/2.0/conf-class/<class>` |

The service serves 57 operations at commit `68b2b62`, beside those of section 9.
The API definition at `GET /api` marks each
with the class it is a requirement of (`x-conformance-class`), 38 of them, or
as an extension (`x-mobilityapi-extension`), 19 of them (section 10). The suite
fails if a route is served and not described, described and not served, or
marked with a class the conformance declaration does not list.

### 3.1 Class identifiers under two schemes

OGC's naming policy (OGC 10-103r1) roots every specification element at
`http://www.opengis.net/spec`. Common Part 2 and the Coverages draft publish
their identifiers under `https://` in their text, while their OpenAPI documents
and OGC's executable Coverages suite (`ets-ogcapi-coverages10`, which compares
identifiers as strings) write `http://`; Moving Features Part 1 inherits
Common Part 2's class as `http://`. A client comparing strings finds such a
class under either spelling. A class whose standard publishes `http://` alone
is listed under that one.

## 4. Moving Features Part 1

### 4.1 What backs the claim

OGC publishes no executable test suite for Moving Features. The suite keys a
test to each of the 45 abstract tests of Annex A, and fails when an identifier
is claimed by none. Every document the service writes is validated against
OGC's own OpenAPI document, vendored byte for byte, with `format` asserted.

### 4.2 The documents written

| member | written as |
|---|---|
| a collection's spatial extent | a bbox in CRS84 (`http://www.opengis.net/def/crs/OGC/1.3/CRS84`), whatever the stored CRS; a collection whose SRID is unknown states no spatial extent |
| a TemporalGeometrySequence | `type: "TemporalGeometrySequence"` and `geometrySequence`, as `temporalGeometrySequence.yaml` requires |
| the values of a temporal primitive value | `values` an array, one value per instant |
| a unit of measure | the OGC register URI of its UCUM code, `http://www.opengis.net/def/uom/UCUM/0/<code>` |
| an instant | RFC 3339, section 5.6: a `T` separator and an offset of hours and minutes |
| an interpolation | `Discrete`, `Step` or `Linear` |

On input, a unit is accepted when absent, an absolute URI or three characters,
what the schema admits for `form`. An interpolation the standard names that
MobilityDB does not carry (`Quadratic`, `Cubic`, `Regression`) is refused with
501; a token the standard does not name, with 400.

### 4.3 The geometry queries

`GET .../tgsequence/{tGeometryId}/{queryType}` answers `distance`
(`cumulativeLength`), `velocity` (`speed`) and `acceleration`, each at its own
resource. MobilityDB interpolates a position as Discrete, Step or Linear, and
under none of them is acceleration a curve: under Linear the speed is
piecewise constant, so its derivative is zero within each segment and
undefined at each vertex. `acceleration` therefore answers 501 with the reason
for the geometry's interpolation, and 404 for a geometry that does not exist.

### 4.4 Points Part 1 leaves open

| point | resolution applied |
|---|---|
| A.20 asks for `MovingGeometryCollection` and `prism`; the schema its Table A.7 cites requires `TemporalGeometrySequence` and `geometrySequence` | the schema's members |
| A.26 and A.27 request `/distance` | velocity and acceleration at their own resources |
| A.27 asks for an acceleration under Linear motion | 501 with the reason (section 4.3) |
| six `oneOf` constructs whose URI branch overlaps the named values when `format` is an annotation | only named values or URIs written; documents validated with `format` asserted |
| `temporalPrimitiveValue.values` typed as one scalar | one value per instant |
| `form` admits any three characters | units written as register URIs, which only the URI branch matches |
| interpolation spelled with two vocabularies | both read through one mapping (section 4.2) |
| the instants of a temporal geometry unconstrained | RFC 3339 instants |
| a `bbox` over a collection of geographies, and one whose minLon exceeds its maxLon | the region between two meridians and two parallels, which `eOverlaps` decides exactly against a geodetic box, a moving point along its geodesics; a box crossing the antimeridian read as the two boxes either side of it, as OGC API – Features reads it; a minLat above the maxLat refused with 400 |
| 10 of the 16 published examples fail the schema they are attached to, 13 under JSON Schema's default reading of `format` | the count measured in the suite |

The candidate resolutions of these points, as text a working group can adopt,
are on the wiki page [Implementing OGC API — Moving Features in
MobilityDB](https://github.com/MobilityDB/MobilityDB/wiki/Implementing-OGC-API-Moving-Features-in-MobilityDB).
Applied to the schema, every document MobilityAPI writes is valid under both
readings of `format`, and 5 of the 16 published examples fail, the five whose
example is wrong.

## 5. Continuous queries

The continuous queries follow the Stream proposal for OGC API – Moving Features,
titled "Part 4: Stream Extension". OGC holds no draft of a Stream part, so the
service claims no conformance class for them: every route of a continuous query
is a MobilityAPI extension (section 10), and the conformance declaration lists no
class of a Moving Features Part 4. The requirements of the proposal's Continuous
Query, keyed by the numbers it gives them, are met as follows, each by code and a
test `CONFORMANCE.md` names.

| requirement | answer |
|---|---|
| 1, `cquery_link` | the `cquery` link carries `rel`, `queryId`, `href`, `channel`, `status`, `type` |
| 2, `window` | a result carries `windowStart` and `windowEnd`, the bounds of its window: `[start, end)` for a time window, `[start, end]` for a count window |
| 3, `window_tumbling` | fixed-duration windows that do not overlap |
| 4, `window_hopping` | fixed-duration windows that overlap |
| 5, `window_count` | windows over a count of records |

The aggregations of a temporal property are `COUNT`, `SUM`, `AVG`, `MIN`,
`MAX` over `TReal` and `TInt`; `COUNT`, `COUNT_DISTINCT` over `TText`; `COUNT`,
`ANY`, `ALL`, `COUNT_TRUE`, `COUNT_FALSE` over `TBoolean`, each computed by
MEOS. Results are delivered over Server-Sent Events, and, as MobilityAPI
extensions, over a WebSocket and to a Kafka topic (section 10). A query's status is
`running`, `stopped` or `failed`; a query enters `running` when it is
submitted.

Beyond the requirements, a continuous query over a temporal float may apply a
pointwise lifted operation (`ln`, `exp`, a product, a sum and the rest of the
pointwise operations the catalog states) instead of a window aggregate. A
query submitted with `"live": true` reads records pushed to it: over HTTP
(`.../tproperties/{tPropertyName}/ingest`), over MQTT when `MFAPI_MQTT_BROKER`
names a broker (topic `mfapi/<collectionId>/<mFeatureId>/<tPropertyName>`), or
from Kafka.

A query runs on a stream engine, which its member `engine` names, or else
`MFAPI_STREAM_ENGINE` for the service:

| `engine` | a transform of a temporal property | the positions of a feature or of a collection |
|---|---|---|
| `meos-local`, the default | MEOS in the service | the service, without MEOS |
| `flink` | a job of Flink, calling MEOS | the same job |
| `kafka` | a job of Kafka Streams, calling MEOS | the same job |
| `nebula` | a query of MobilityNebula, calling MEOS | the same job |

The results are the same on each engine, so a client reads one stream and needs
no change when the engine changes. The `cquery` link names the engine that runs the
query. A query is refused with 501 when it names an engine the service has no job for.

The service hands a job one line a record, its value and its event time in
microseconds since 1970, and reads one line back, the answer and the watermark
of the job. For a query over positions the lines are these:

| line | content |
|---|---|
| to the job | the feature, the longitude, the latitude, the height if any, the event time |
| from the job | the feature, the position as the MF-JSON of a temporal point MEOS builds, the watermark |

The time and the sequence of a result come from the record the service sent, since
Nebula counts time in unsigned milliseconds, which hold neither a time before 1970 nor
a microsecond.

The alternatives are rejected for these reasons:

- **Another address or another kind of event for the positions of an engine.** Each
  viewer then holds code for an engine, where one stream serves them all.
- **A quantity computed by the job beside each position, such as its speed.** It is a
  new member that every client has to learn; a query over a temporal property
  streams it.
- **Positions kept from the engines, as the service streams them itself.** The
  watermark then states what the service has sent and not what the job has read.

Each result has a member `watermark`, a MobilityAPI extension: the greatest time
among the records the query reads before it makes the result.

| records | `watermark` |
|---|---|
| in time order | the time of the record the result is made from; for a window, that of the record that closes it, or the last record of a replay |
| one that arrives late | the greatest time read before it |
| one whose time cannot be read | the greatest time read before it; absent when none is |
| the first of a replay that starts again | the time of that record |

A client that draws a stream needs the watermark to tell a time without results
from a time whose results have not come: no record of an earlier time is
left to read, save one that arrives late. A Flink job answers the watermark of its
stream, a Kafka Streams job its stream time and a Nebula job the greatest event time
read, so every engine answers the same.
The watermark of a runtime never moves back, so the service gives a job the times
of each pass of a replay after those of the passes before, and takes the
difference off the answer.

The alternatives are rejected for these reasons:

- **The client takes the greatest `datetime` it receives.** A window has no
  `datetime`, and a subscriber that joins late or skips results reads less than
  the query has.
- **The watermark in the control plane alone, from the times it sends.** It
  answers what the service has sent and not what the job has read, which is the
  question a client asks of a job that falls behind.
- **The watermark in events of its own.** Each client then reads a second kind of
  event, and a client that does not know it draws it as a result; a member is
  ignored by a client that does not read it.
- **One bound for lateness, as a delay taken off the watermark.** The instants of
  a temporal value are in time order, so a delay holds back every result for a
  case that a stored value does not have.

## 6. Common

`GET /`, `GET /api` and `GET /conformance` are the operations of `landing-page`.
The landing page links the conformance declaration under both relation types
the standards require: `conformance` (Features Part 1, `/req/core/root-success`)
and `http://www.opengis.net/def/rel/ogc/1.0/conformance` (Common Part 1,
`/req/landing-page/root-success`). The API definition is an OpenAPI 3.0
document, validated against the OpenAPI 3.0 schema, every operation stating
its responses. An unknown query parameter is ignored, as Common Part 1's
`/per/core/query-param-name-tolerance` permits.

## 7. Coverages

A raster collection is registered over an existing table holding a period
column (`tstzspan`) and a raster column; the service only reads it. The rows of
one period are the tiles of one raster.

| request | answer |
|---|---|
| no `datetime` | the latest period, named by `Content-Datetime` |
| a `datetime` selecting one period | that period |
| a `datetime` meeting several periods | 400, naming them: GeoTIFF has no time axis and a CoverageJSON coverage is written from one raster |
| `bbox`, `subset` | the coverage clipped, its bounds stated by `Content-Bbox` |
| `properties` | the bands named |
| `Accept` | `image/tiff; application=geotiff` (also when no preference is stated), or CoverageJSON as `application/vnd.cov+json` or `application/prs.coverage+json`, in the spelling named, or netCDF as `application/x-netcdf`; 406 when none is admitted |

The tiles are joined by `rasterUnion` and written by `asTIFF`,
`asCoverageJSON` or `asGDALRaster(c, 'netCDF')`. A request needing a function
MobilityDB does not state over the collection's raster type is refused naming
the function, and a netCDF coverage from a database whose GDAL has no netCDF
driver is refused with MobilityDB's error naming the format.

## 8. Environmental Data Retrieval

Over a raster collection the service answers six queries, each by `GET`, in
CoverageJSON:

| query | geometry read | domain written |
|---|---|---|
| `position` | `POINT` | `Point`, or `PointSeries` over a span |
| `radius` | `POINT`, `within` and `within-units` in `m` or `km` | `Grid`, the raster of one period clipped to the circle |
| `area` | `POLYGON` | `Grid` |
| `cube` | `bbox` in CRS84 and `z` | `Grid`; `z` is required and read, and not applied, as a raster has no vertical axis |
| `trajectory` | `LINESTRINGM`, M the seconds since the Unix epoch | `Trajectory` |
| `corridor` | `LINESTRING` and a width in `m` or `km` | `Grid`; `corridor-height` is read and not applied, as a raster has no vertical axis |

The circle of `radius` and the buffer of `corridor` are taken on the sphere. A
clipped coverage keeps the pixels whose centre the region covers, on a grid the
extent of the region rounds outward to whole pixels, as PostGIS's `ST_Clip`
answers. A collection's description carries `data_queries`, one link per query
with its variables, and `distanceunits`, as `/req/edr/rc-collection-info` I
requires of a description linking a radius. The format is selected by `f`, and
the spelling of CoverageJSON by `Accept`.

Each period of a raster collection is an instance:
`/collections/{collectionId}/instances` lists them in time order and
`/collections/{collectionId}/instances/{instanceId}` describes one, its id the
start of the period in RFC 3339. An instance is described as a collection is,
with the extent of its period alone and its data links under its own path, and
`/instances/{instanceId}` writes the description `/instances` lists for it. The
six queries are answered under an instance from the rasters of its period
alone. `/req/instances/src-md-success` B holds one instance to `instances.yaml`,
the schema of the list, and C holds its `extent` to the collection's; the
service writes one instance in the form of `collection.yaml` and with the
extent of its period, the reading that lets instances differ.

The description of a raster collection carries what
`/req/edr/rc-collection-info` and the schema `collection.yaml` of EDR 1.1 ask of
it, and `/collections` lists it with the description `/collections/{collectionId}`
writes, as `/req/collections/src-md-success` C requires:

| member | content |
|---|---|
| `links` | every link with its `rel` and `type`: the description, the coverage in each encoding, the schema, and one `data` link per query |
| `extent` | the bounds of the rasters in CRS84 and the span of the periods |
| `output_formats` | `CoverageJSON` |
| `parameter_names` | one `Parameter` per band, keyed `band1`, `band2`, ... as `parameter-name` reads them, its `data-type` `integer` or `float` by the band's pixel type, its `observedProperty` labelled as `asCoverageJSON` labels the band |
| `keywords` | `coverage` and the raster type of the collection |

An `observedProperty` carries a `label` and no `id`: `/req/edr/rc-parameters` F
requires the two, the schema `observedPropertyCollection.yaml` requires the
`label` alone, and the schema is followed.

Over a collection of moving features the service answers four queries, each by
`GET`, with the moving features the query's geometry meets, computed by
MobilityDB:

| query | geometry read | a feature is answered when |
|---|---|---|
| `area` | `POLYGON` | its temporal geometry ever intersects the polygon (`eIntersects`) |
| `cube` | `bbox` in CRS84 and `z` | it ever intersects the rectangle of the bbox; `z` is required and read, and not applied, as the features are tested in two dimensions |
| `trajectory` | `LINESTRING`, without an M ordinate | it ever intersects the line |
| `radius` | `POINT`, `within` and `within-units` in `m` or `km` | it ever comes within the distance of the point, on the spheroid (`eDwithin` over the moving point read as a `tgeogpoint`) |

The geometry is read in CRS84 and carried into the collection's system, or read
as a geography over a collection of geographies (`tgeogpoint`, `tgeography`),
which MobilityDB does not relate to a planar geometry; the bbox of a `cube` over
such a collection is the region between two meridians and two parallels, read
as `/items` reads its `bbox` (section 4.4). A
`datetime`, an instant or an interval, restricts each feature to it before the
test; an open end of an interval is the bound of the collection's time extent on
that side. The answer is a FeatureCollection of whole features, paged as
`/items` pages it, in MF-JSON (`application/json`), or, with `f=GeoJSON`, in
GeoJSON (`application/geo+json`), each feature the path it traverses in WGS 84.
`radius` is answered over a collection of moving points, `tgeompoint` or
`tgeogpoint`, the types a distance in metres on the spheroid is defined for;
`parameter-name` is refused, as the collection states no parameter.

The description of a collection of moving features carries, beside what Moving
Features states of it, a `type` on every link, one `data` link per query it
answers, `data_queries`, `output_formats` (`MF-JSON`, `GeoJSON`), `keywords`,
`distanceunits`, and `parameter_names`, empty: its answers are features, whose
temporal properties are resources of their own. `/collections` lists it with
the description `/collections/{collectionId}` writes.

The functions over a type are read from the MEOS catalog, its compositions
among them: `eIntersects(tnpoint, geometry)` is the relationship of the temporal
point a `tnpoint` casts to, and a collection of `tnpoint`, `tpcpatch`,
`tpcpoint`, `tpose` or `tquadbin` answers `area`, `cube` and `trajectory` by
it. The box test on the index applies where the type's box is an `stbox`; a
point cloud's `tpcbox` is tested exactly alone.

The classes `collections` and `queries` of EDR 1.1 are declared. A collection
of `th3index` or `ts2cell` answers `area` and `trajectory`, its region read as
a geography, the argument of `eIntersects(th3index, geography)` and
`eIntersects(ts2cell, geography)`: the region a query reads is the static type
the catalog states for the type's `eIntersects`, a geography where it is the
only one. `cube` and the `bbox` of `/items` are refused with 400 over such a
collection: a longitude and latitude box needs `eOverlaps`, which MobilityDB
states over no cell.

CoverageJSON is written in the spelling the client's `Accept` names:
`application/prs.coverage+json`, the spelling EDR 1.1 as published writes
(`/req/covjson/content`), or `application/vnd.cov+json`, the type OGC
CoverageJSON (OGC 21-069r2) states and the EDR working group adopts for the
editions after 1.1, which also answers a client naming neither. The two are the
same document. The class `covjson` of EDR 1.1 is declared.

## 9. SensorThings

The moving features are also read as the entities of OGC SensorThings API 2.0,
under `/v2.0/`. The service is read-only. It declares the classes Data Model
(A.4), Read (A.6), Abstract API (A.5), which it meets through its reads, and HTTP
(A.1). Its suite runs each abstract test of A.1 and A.6 as Annex A writes it, over
every entity set the store states entities of.

| operation | what it answers |
|---|---|
| `GET /v2.0/{EntitySet}` | the entities of a set |
| `GET /v2.0/{EntitySet}('{id}')` | one entity; 404 when there is none |
| `GET /v2.0/{EntitySet}('{id}')/{Relation}` | the entities a relation leads to; 204 when it leads to at most one and there is none |
| `.../{Relation}('{id}')`, `.../{Relation}/{Relation}` | one of those entities by its key, and the entities a further relation leads to, to any depth |
| `.../{Relation}/$ref` | the references of the entities a relation leads to |
| `.../{attribute}`, `.../{attribute}/$value` | an attribute of an entity, and its raw value; 204 when it has none |
| `GET /v2.0` | the service document: the entity sets, the requirements the service meets, and the links of a landing page of OGC API – Common |
| `GET /v2.0/$metadata` | the data model in the JSON representation of the OData Common Schema Definition Language 4.01 |

A path that leaves the relations of the entities it names is answered with 404.
Each document names its context, the part of `$metadata` that describes it.

| query option | what it asks for |
|---|---|
| `$select` | the attributes, their members and the relations named; `distinct:` before them answers each set of values once |
| `$expand` | the related entities inline, to any depth, each relation with options of its own in parentheses |
| `$filter` | the entities an expression is true of |
| `$orderby` | an order by expressions, `asc` or `desc`; a null comes first when ascending and last when descending |
| `$top`, `$skip` | a part of the set |
| `$count` | the number of entities of the whole set, as `@count` |
| `$format` | JSON, with the metadata `full`, `minimal` or `none` |

- A set is served in pages of 100 entities (`MFAPI_DEFAULT_LIMIT`), and
  `@nextLink` leads to the next page. `$top` states the size of a page, whose
  `@nextLink` leads to the entities it leaves out, as Listing 40 and abstract test
  A.37 have it; one over 10000 (`MFAPI_MAX_LIMIT`) is served in pages of that size.
- An option is evaluated in the order of clause 9.9.3.2: the filter before the
  count, the order, the page and the distinct values.
- Identifiers order as text. The results of a set that mixes types order text
  first, then truth values, then numbers.
- An option on a path it does not apply to, such as `$top` on one entity, is
  answered with 400, and so is `$expand` beside `$select=distinct:`.

An expression reads the attributes of an entity, their members and those of the
single entities it leads to; `any` reads those of the entities a relation to
several leads to. The service answers every operator of Table 28 and every
function of Table 29, which the service document lists. Where the standard
leaves a choice:

- A value of JSON is read as one of the type the operator takes, and is null when
  it is of another: `result gt 5` is false for an Observation whose result is a
  text. `cast` reads a text as a number, a truth value or a time.
- As in OData, a null equals a null alone, and `gt`, `ge`, `lt` and `le` are false
  over one. A division by zero is null.
- A time is before an interval when it is before its start, and after it when it
  is after its end.
- A function of a time without a zone answers in the zone the service writes its
  times in.
- A geometry that states no reference system is in WGS 84, as the Locations are.
  `geo.distance` and `geo.length` answer in degrees for a `geometry` and in metres
  for a `geography`. The spatial relationships but `st_intersects` and
  `st_disjoint` take geometries alone.
- A Datastream leads to several entities by `ObservedProperties`, so `any` reads
  them, though Listing 64 reads the name of one without it.
- The `phenomenonTime` of a Datastream is a period that includes its end, so it is
  before a time when its last Observation is.
- An expression whose types do not fit, or whose constant is no value, is answered
  with 400.

| entity | what it is in the store |
|---|---|
| Thing | a moving feature |
| HistoricalLocation | an instant of its temporal geometry |
| Location | the place of an instant; a Thing links to that of its last instant |
| Datastream | a stored temporal property of a feature |
| Observation | an instant of that property |
| ObservedProperty | the name of a property in a collection |
| Sensor | a collection, one for all its Datastreams |
| Feature, FeatureType | none: the store states no feature of interest, and the sets are empty |

The entity types, their attributes and their relations are generated from the
normative tables of the standard, which `$metadata` states as well, and the
suite holds every entity it reads to them. The CSDL of Annex C is informative and
differs from the tables. Two relations have the plural name the rest of the
standard gives them, and not that of their table: the `Locations` of a Thing and the
`ObservedProperties` of a Datastream.

The `phenomenonTime` of a Datastream is the period from its first to its last
Observation, both included, `{"start": …, "end": …}`. The standard types it as a
`TM_Period`, with a start and an end, and does not say whether the end is part of it,
as it says that the end of a `TM_Interval` is not. `$metadata` states both types, and
types the `validTime` of an Observation as the `TM_Interval` clause 9 calls it.

The service adds an optional attribute to them, `interpolation`, on a Thing and on
a Datastream, since the standard does not say what holds between two
HistoricalLocations or two Observations. It is `Discrete`, `Step` or `Linear`, the
names of OGC Moving Features, and `Discrete` for a value that states none, such as
one of a single instant. `$metadata` describes it.

It adds another, `interruptedAfter`, to a HistoricalLocation and to an Observation.
It is `true` for the last instant of each sequence of a temporal value but the last
sequence: nothing is interpolated from that instant to the next one. It is absent
elsewhere, and from a `Discrete` value, which interpolates nothing. Values written as
a sequence of their own interrupt those before them, so a subscriber is notified of
the last instant before them too.

An identifier joins by colons what identifies the entity in the store, so a client
that knows the collection, the feature and the property can write it:

| entity | identifier |
|---|---|
| Sensor | `ships`, the collection |
| Thing | `ships:1`, the collection and the feature |
| HistoricalLocation, Location | `ships:1:20260101T081000Z`, the Thing and the instant in UTC |
| Datastream | `ships:1:speed`, the Thing and the property |
| Observation | `ships:1:speed:20260101T081000Z`, the Datastream and the instant |
| ObservedProperty | `ships:speed`, the collection and the property, shared by its features |

The `resultType` of a Datastream follows from the type of the stored property:

| stored type | `resultType` |
|---|---|
| `tfloat` | `Quantity`, whose `uom` leads to the unit the property states: a URI, or the entry of a code of three letters in the vocabulary of UN/CEFACT. A property that states none has the nil value `unknown` |
| `tint`, `tbigint` | `Count` |
| `tbool` | `Boolean` |
| `ttext` | `Text` |

A `resultType` other than `Quantity` has no place for a unit. The one the property
states is the member `unitOfMeasure` of the `properties` of the Datastream.

- An instant is one at which the value is stated: a bound a sequence excludes
  is none, and two sequences meeting at an instant state one. A request at any
  other time is answered with 404, never with an interpolated value.
- A Location is GeoJSON in WGS 84, WKT when its geometry has an arc, which
  GeoJSON does not hold, and a GeoPose for a geodetic pose. The place of a
  rigid geometry is its geometry where its pose moves it. The features of a
  type MobilityDB casts to no geometry are Things without a Location.

The suite reads the entities over MobilityDB. It does not read them over
MobilityDuck or MobilitySpark, where the service declares the class as well.

### 9.1 MQTT

With an address in `MFAPI_MQTT_LISTEN`, such as `:1883`, the service runs an MQTT 5
broker that serves the reads above. No broker runs by default. The service documents
over HTTP and over MQTT state its address and the requirements of the MQTT binding it
meets: advertisement, request/response, and publish/subscribe with `$select`,
`$expand` and `$filter`. The conformance class of the binding (A.3) also requires
simple create, a write, so the service does not declare it.

- A read published to `v2.0/$request` is answered as over HTTP, on the response
  topic the broker gives the client. Its URLs start with `v2.0`, and it has metadata
  when the request asks for it. The answer has its status in the User Property
  `status`. A request to create, update, replace or delete is answered with 405.
- A client subscribes to an entity set, an entity or an attribute, over any path of
  relations. It is notified, with the whole representation, of what a write of the
  Moving Features API creates, updates or deletes there. On the topic of an attribute
  it is sent the attribute alone, as a read of the same path answers it.
- A subscription is refused as an invalid filter when its topic addresses nothing of
  the data model, holds a wildcard, or states a filter HTTP refuses.
- A client publishes requests alone and reads its own answers alone. The broker
  admits every client, as the service does over HTTP.
- What another program writes to the database is not notified, and a client that
  reads too slowly loses notifications.

The suite runs the abstract tests A.11 to A.16 through an MQTT 5 client.

### 9.2 Points SensorThings leaves open

Each is resolved by the rule of section 1. The page [Implementing OGC SensorThings API
in MobilityDB](https://github.com/MobilityDB/MobilityDB/wiki/Implementing-OGC-SensorThings-API-in-MobilityDB)
quotes the standard on each, and states the text proposed to its working group.

| point | what the service does |
|---|---|
| What holds between two HistoricalLocations of a Thing, or two Observations of a Datastream | states `interpolation`, and nothing holds where it is `Discrete` |
| Where a path or a series of results is interrupted | states `interruptedAfter` |
| Whether a read-only service conforms to the class Abstract API (A.5), whose tests include those of writes | declares it: Requirements 22 to 32 bind a service that supports modification, and this one advertises none |
| Two names for one relation, in the tables and in the listings | follows the tables, but for `Locations` and `ObservedProperties` |
| Whether the end of a `TM_Period` belongs to it | includes it: a Datastream ends at its last Observation |
| Whether the `definition` of a `resultType` is the identifier of its ObservedProperty or the `definition` of that | writes the URL of the ObservedProperty as both, a property of Moving Features naming no external definition |
| A path through a relation to several entities in a filter (Listing 64) | reads it with `any` |
| What the topic of an attribute sends: the entity (clause 11.4) or the attribute (abstract test A.13) | the attribute |

### 9.3 Reading a part of a long series

A Thing and a Datastream are each stored as one temporal value, however many instants
it has. A page of HistoricalLocations or Observations reads that value once. A
condition of `$filter` that bounds the instants restricts the value in the database
before its instants are read, so it costs less than reading them all:

- a comparison of the `phenomenonTime` of an Observation, or of the `time` of a
  HistoricalLocation, with a constant, by `eq`, `lt`, `le`, `gt` or `ge`;
- over the positions of moving points, `geo.intersects`, or a spatial relationship that
  holds only of geometries that intersect, between the `location` and a constant geometry.

It does so alone or joined to others by `and`. Under `or` or `not` it restricts
nothing, and the filter is evaluated over every instant.

Notifying a subscriber reads what a write may change before it and after it. A write
that appends values reads those between the first and the last it states and those just
before them. A write that replaces or deletes reads every instant of what it names, so
on a long series it takes longest while a client is subscribed.

## 10. Extensions

| operation | what it answers |
|---|---|
| `GET /health` | that the service is up |
| `GET /collections/{collectionId}/trajectories` | the trajectory of each feature |
| `GET /collections/{collectionId}/timeseries` | the temporal properties as time series |
| `PUT /collections/{collectionId}/items/{mFeatureId}` | a moving feature replaced |
| `GET /collections/{collectionId}/export` | the collection as NDJSON, or GeoParquet with a bbox and time sidecar |
| `POST /collections/{collectionId}/bulk` | a batch of observations appended |
| `POST`, `GET`, `DELETE .../tproperties/{tPropertyName}/queries[/{queryId}]`, `GET .../queries/{queryId}/stream` | continuous queries over a temporal property (section 5), streamed as Server-Sent Events |
| `POST .../tproperties/{tPropertyName}/ingest` | records pushed to a live continuous query |
| `POST`, `GET`, `DELETE .../tgsequence/queries[/{queryId}]`, `GET .../queries/{queryId}/stream` | continuous queries over a temporal geometry, streamed as Server-Sent Events |
| `GET .../tproperties/{tPropertyName}/queries/{queryId}/ws`, `GET .../tgsequence/queries/{queryId}/ws` | the results of a continuous query over a WebSocket |

The results of a continuous query, over a temporal property or a temporal
geometry, are delivered over a WebSocket beside Server-Sent Events: each result
is one text message, the JSON object an SSE event carries, and the connection
closes with a normal closure when the query stops; the `cquery` link carries the
channel as an `alternate` link under `ws://` or `wss://`. A query registered with
a `topic` publishes its results to that Kafka topic of the brokers
`MFAPI_KAFKA_BROKERS` names, one record per result keyed by the query's id, its
value the same JSON object; a topic name Kafka does not accept, and a topic
without brokers, are refused with 400. `api/streaming-asyncapi.yaml` states the
three channels.

A continuous query over a temporal geometry given an `aggregation` and a
`window` answers one aggregate per window of the feature's temporal geometry,
following Table 7 of the Stream proposal. The windows are those of section 5,
and each aggregate is computed by MEOS on the value restricted to its window:

| aggregation | collection | answer |
|---|---|---|
| `COUNT` | every type | the instants of the window |
| `LENGTH` | a moving point (`tgeompoint`, `tgeogpoint`) | the distance travelled, on the spheroid for a point in longitude and latitude |
| `LENGTH` | lines or polygons (`tgeometry`, `trgeometry`, `tcbuffer`) | the length the feature covers during the window, the union of its values or the region its motion sweeps, each overlap counted once |
| `AREA` | lines or polygons | the area the feature covers during the window, each overlap counted once |
| `VOLUME` | lines or polygons (`tgeometry`, `tgeography`, `trgeometry`, `tcbuffer`) | the space-time volume of the window, the integral of the feature's area over the window's time, in the square units of the collection times seconds |
| `TO_TRAJ` | a moving point | the path of the window, in GeoJSON (WGS 84) |
| `INTERSECT` | a moving point, lines or polygons | whether the window ever meets the query's `region`, WKT in CRS84, on the spheroid for a collection of geographies |

`LENGTH` and `AREA` over a collection in longitude and latitude, `tgeography`
among them, are refused with 400: MEOS unites the values on the plane alone.
`VOLUME` is computed with no union, values at two instants never meeting, so a
collection of geographies is measured on the spheroid; it is refused with 400
over a moving point, which has no area, over a geometry in longitude and
latitude, whose area MEOS measures on the plane alone, and over a value with Z.
Aggregations run on MEOS in the service; the Flink, Kafka Streams and Nebula engines
serve no windowed aggregation.

An extension changes no answer a declared class defines.

## 11. The functions each operation applies

`api/surface.json` lists, per operation, its class or extension and the
MobilityDB functions its handler applies, read from the service's source. The
suite holds the file to the code, and holds every function to a type the
operation serves: a Coverages or EDR operation the raster types, a
collection-level operation and the EDR queries `area`, `cube`, `trajectory` and
`radius` both, every other operation the temporal types, each
also the box and span types.

## 12. Versioning and stability

The document keeps its version between releases, however much it changes, and
takes the version of the MEOS release it is published with, as every part of the
ecosystem does.

## 13. Out of scope

- The LAS and LAZ encodings of the Coverages draft, which encode point clouds,
  not the coverage of a raster collection.

## 14. References

- OGC API – Moving Features – Part 1: Core, OGC 22-003r3: <https://docs.ogc.org/is/22-003r3/22-003r3.html>
- OGC API – Common – Part 1, OGC 19-072: <https://docs.ogc.org/is/19-072/19-072.html>; Part 2, OGC 20-024: <https://docs.ogc.org/is/20-024/20-024.html>
- OGC API – Coverages – Part 1 draft, OGC 19-087: <https://docs.ogc.org/DRAFTS/19-087.html>
- OGC API – EDR 1.1, OGC 19-086r6: <https://docs.ogc.org/is/19-086r6/19-086r6.html>
- OGC SensorThings API 2.0, OGC 23-019: <https://docs.ogc.org/is/23-019/23-019.html>
- OGC CoverageJSON, OGC 21-069r2: <https://docs.ogc.org/cs/21-069r2/21-069r2.html>
- OGC naming policy, OGC 10-103r1: <https://docs.ogc.org/pol/10-103r1.html>
- [Standards conformance in MobilityDB](https://github.com/MobilityDB/MobilityDB/wiki/Standards-Conformance-in-MobilityDB): the stance and the ledger, with a page per standard
- [Implementing OGC SensorThings API in MobilityDB](https://github.com/MobilityDB/MobilityDB/wiki/Implementing-OGC-SensorThings-API-in-MobilityDB): the evidence for each class of section 9 and the points of section 9.2
- Sister specifications: [Rasters](meos-rasters.md), [Input and output](meos-io.md)

## 15. Consumers

Clients of OGC API – Moving Features, Common, Coverages and EDR, and of OGC
SensorThings API: generic OGC
API clients reading the conformance declaration and the API definition, map
clients reading coverages and CoverageJSON, and stream consumers of continuous
queries over Server-Sent Events.

## 16. References to the implementation

The authoritative statement is the service's source and its suite at the
commit named in the header: the conformance declaration (`conformsTo`), the
route table (`routeTable`), the requirements of the Stream proposal
(`CONFORMANCE.md`) and the
surface (`api/surface.json`). A correction to this document is a change to
MobilityAPI's behaviour or to the suite that measures it, stated here with its
version raised.
