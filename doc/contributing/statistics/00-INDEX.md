<!--
  MobilityDB — Query statistics in MEOS
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Query statistics in MEOS

[The implementation plan](IMPLEMENTATION-PLAN.md)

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
  spans as their lengths, as the estimates of `@>` and `<@` on spans do on master, fails such a
  test (task ST1 of the plan).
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
| Statistics | A value of MEOS per column and dimension: for spans and the time or value dimension of temporal values, the histogram of span bounds, the histogram of span lengths and the fraction of empty values; for the spatial dimension, the multidimensional histogram of boxes |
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

## The decisions this plan asks for

1. **Public or internal.** The builders and estimators are public, since bindings call them, and
   the statistics are opaque to a caller, as `SkipList` is; their structures are internal.
2. **The names**, which the first pull request of each part proposes and the owner rules.
3. **The bytes** in which a host without a statistics catalog stores them.
4. **SQL access.** Whether MobilityDB also offers functions returning the statistics of a column,
   for the layout and estimation uses above, as the bindings would.
