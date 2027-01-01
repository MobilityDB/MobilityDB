<!--
  MobilityDB — Query statistics in MEOS
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Query statistics in MEOS

[The implementation plan](IMPLEMENTATION-PLAN.md) | [The insights](STATISTICS-INSIGHTS.md): the decisions, their reasons and the measurements

The statistics that estimate how many rows a query keeps are computed in MEOS, from values any
host hands it, and every host reads them through the bindings generated from the MEOS catalog.
The PostgreSQL extension keeps what only PostgreSQL has: the sampling of `ANALYZE`, the slots of
`pg_statistic`, the selectivity and join-selectivity callbacks of its operators, and the support
requests of its planner. Each of these calls MEOS for the computation.

## Where the statistics are

Seven files of the extension hold them, some 6,700 lines, and MEOS holds none:

| File | Role | Computation, no PostgreSQL structure | PostgreSQL glue |
|---|---|---|---|
| `mobilitydb/src/temporal/span_analyze.c` | `ANALYZE` of spans and sets | 1 function | 3 functions, which also build the bound and length histograms |
| `mobilitydb/src/temporal/temporal_analyze.c` | `ANALYZE` of temporal values | — | 4 functions |
| `mobilitydb/src/geo/tspatial_analyze.c` | `ANALYZE` of spatial and spatiotemporal values | 15 functions (multidimensional histogram) | 5 functions |
| `mobilitydb/src/temporal/span_selfuncs.c` | selectivity of the span operators | 15 functions | 13 functions |
| `mobilitydb/src/temporal/temporal_selfuncs.c` | selectivity of the temporal operators | 16 functions | 18 functions |
| `mobilitydb/src/geo/tspatial_selfuncs.c` | selectivity of the spatial operators | 27 functions | 4 functions |
| `mobilitydb/src/temporal/temporal_supportfn.c` | planner support requests | 3 functions | 13 functions |

The SQL attaches them to every type and operator: 43 types name a function of `ANALYZE`
(`span_analyze` 14, `tspatial_analyze` 14, `geoset_analyze` 7, `temporal_analyze` 6,
`spatialset_analyze` 2); the operators name `tspatial_sel` 1,378 times, `span_sel` 498,
`tnumber_sel` 448 and `temporal_sel` 171, with the join counterparts as often; and 2,081
functions name a support function.

The multidimensional histogram of the spatial types derives from `gserialized_estimate.c` of
PostGIS, whose attribution its files carry and keep wherever the code lives.

## Why MEOS

- **One implementation, tested alone.** The estimates are reachable today only through the
  planner of PostgreSQL. Statistics computed by MEOS from values are unit-testable against the
  fraction of values an operator keeps, without a database: an estimate that reads the bounds of
  spans as their lengths fails such a test, the defect of the estimates of `@>` and `<@` on spans
  that task ST1 of the plan fixes.
- **Every host that can use them.** A host offering a hook for row counts reads them: the
  cardinality callback of a DuckDB table function (`table_function_cardinality_t`), the reported
  statistics of a Spark data source (`SupportsReportStatistics`) or a custom plan node
  (`computeStats`), the metadata providers of engines built on Apache Calcite.
- **Beyond the planner.** The histograms of a span or box column state where the data
  concentrates in time and space, which is what choosing partitions and tiles needs, and let a
  client such as MobilityAPI estimate the size of an answer before computing it.

What MEOS cannot give a host is a hook the host lacks: DuckDB applies a fixed selectivity
(`DEFAULT_SELECTIVITY = 0.2`) to a filter it cannot read from its own column statistics, and
Spark's cost-based optimizer builds histograms for numeric, date and timestamp columns only. For
these hosts the statistics serve row counts, layout and estimation, not the selectivity of
spatiotemporal filters.

## The blueprint

| Element | Statement |
|---|---|
| Statistics | A value of MEOS per column and dimension: for spans and the time or value dimension of temporal values, the histogram of span bounds and the histogram of span lengths; for the spatial dimension, the multidimensional histogram of boxes |
| Construction | From an array of values a host has sampled, with the bins the builders of the extension use, so that the statistics PostgreSQL stores are the same bytes |
| Storage | The host stores them: PostgreSQL in the slots of `pg_statistic`, the slots its statistics occupy; any other host as bytes, written and read by MEOS |
| Estimation | The selectivity of an operator from the statistics of one side and a constant, and the join selectivity from the statistics of both sides; the row count of `occurrences` from the statistics of its origins and the period |
| PostgreSQL glue | `ANALYZE` samples and calls the builders; the selectivity, join-selectivity and support functions read `pg_statistic` and call the estimators |
| Other hosts | The functions are generated into every binding from the MEOS catalog; a binding wires them where its host has a hook |

## Where each part lives

| Part | Home |
|---|---|
| Statistics, builders and estimators | `meos/src/temporal/` and `meos/src/geo/`, declared in the MEOS headers and the MEOS catalog |
| PostgreSQL glue | the seven files above, reduced to sampling, storage and the planner callbacks |
| Bindings | generated from the catalog; the wiring of a host hook (DuckDB cardinality, Spark statistics) in the binding |
| Tests | `meos/test/` for the computation, the regression suites of the extension for the glue |

## The rulings

**THE RULINGS (the owner, 2026-12-02 and 2026-12-03).**

1. **Opaque statistics.** The builders, estimators and accessors are public in `meos.h`; the
   statistics are opaque types declared there without their fields, as `SkipList` is
   (`typedef struct SkipList SkipList;` with `taggstate_serialize`, `taggstate_deserialize` and
   `skiplist_free`). A caller needing the content of a histogram reads it through an accessor.
2. **The names.** The types `SpanStats`, `TemporalStats` (a time `SpanStats`, and a value
   `SpanStats` for temporal numbers) and `NDStats` (the multidimensional histogram, named as
   PostGIS names it). Per family `<family>_stats_make`, `<family>_stats_sel`,
   `<family>_stats_joinsel`, `<family>_stats_serialize`, `<family>_stats_deserialize`,
   `<family>_stats_free`, with the families `span`, `temporal`, `tspatial` and `geo`; the accessors
   `span_stats_bounds`, `span_stats_lengths`, `temporal_stats_time`,
   `temporal_stats_value`, `tspatial_stats_histogram`; and `temporal_occurrences_rows` for the row
   count of `occurrences`. An estimator takes the operator as a `MeosOper`
   (`span_stats_sel(stats, CONTAINS_OP, s)`), so the enumeration `MeosOper` of
   `meos/include/temporal/meos_catalog.h` becomes public, and the extension maps an operator to it
   with `oid_meosoper`.
3. **The bytes.** A portable, versioned binary form: a magic `MS`, a version byte, a kind byte
   (span, temporal, spatial) and a byte-order flag as the first byte of WKB carries, then
   fixed-width fields (`uint32` counts, `float64` lengths) and the bounds as span
   WKB. **The type of the values, one solution for every type** (the owner, 2026-12-29: "please use
   a UNIFORM solution across ALL types"): the statistics of sets, spans, span sets, temporal and
   spatial values start with one header, the magic, the version, the kind, the byte order and the
   `uint16` type of the values, the last two written by `type_header_to_wkb_buf` as the WKB of
   the values has them. The type is read from the header alone, also for statistics
   without histograms. A reader refuses an unknown magic or a newer version. No text form: none is needed, and
   `<family>_stats_out` is its name when one is.
4. **SQL access.** MobilityDB offers the statistics computed over any query, as every binding
   does: an aggregate building them (`spanStats`), the accessors (`tstzspanStatsBounds`, one per type of span) and the
   estimators (`spanStatsSel`), with their temporal and spatial siblings, under the names of
   ruling 2 in the dialect of the SQL surface. The statistics are a `bytea` holding the bytes of
   ruling 3, and an operator is named by its text, as in `spanStatsSel(stats, '&&', period)`
   (the owner, 2027-01-01). It does not read `pg_statistic` by table and
   column, whose slots belong to the version of PostgreSQL and which `pg_stats` already shows.
