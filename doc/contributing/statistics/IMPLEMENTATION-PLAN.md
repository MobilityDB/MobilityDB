<!--
  MobilityDB — Query statistics in MEOS: implementation plan
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Query statistics in MEOS: the implementation plan

[Back to the index](00-INDEX.md)

Each task is one pull request. A task that moves code changes no estimate: the statistics
PostgreSQL stores and the estimates its planner reads are the same before and after, which the
regression suites holding estimates state, and a defect found on the way is its own pull request,
before the move, so that a move never changes an answer.

**TAKEN.** The session "PR 4022 statistics plan" takes the tasks ST3 to ST15 since 2026-12-28, one
pull request at a time, ST15 after ST9 and the others in order.

**THE NAMES.** Each MEOS function takes its name as its siblings do: the operand type first, then
the role, as `span_union_transfn` and `set_extent_transfn` are named. The names, the opaque types,
the bytes and the SQL access are the rulings of [the index](00-INDEX.md#the-rulings).

## Part I: the defects and the planner of the occurrences

| Task | Content | Pull request or branch |
|---|---|---|
| ST1 | The estimates of `@>` and `<@` on spans read the histogram of span lengths. `span_sel_hist` selects the histogram of span bounds for both slots, so `span_sel_contains` and `span_sel_contained` read pointers to spans as lengths: over 20,000 spans of an hour to thirty days, `@>` estimates 1 row where the filter keeps 482 to 802. The fix selects the length histogram by its own kind, and a test of `017_span_selfuncs_tbl` checks each estimate against the rows the filter keeps | MobilityDB #4023 (`3455dab384`) |
| ST2 | The row count of `occurrences`. A MEOS function, `temporal_occurrences_rows`, estimating the origins of a recurring value that meet a period, from the mean number of origins, the mean length of their span and the mean duration of the template; the support function `occurrences_supportfn` answers the planner's `SupportRequestRows` with it, exactly when the arguments are constant | MobilityDB #4035 |

## Part II: spans and sets

| Task | Content | Pull request or branch |
|---|---|---|
| ST3 | The statistics of spans in MEOS: the structure (bound histogram, length histogram), its builder from an array of spans (the histograms `span_compute_stats_generic` builds), and its bytes. `Span_analyze` samples, calls the builder and writes the same slots of `pg_statistic`. Before the move, the lengths of the value spans of a `tbigint` are stored. The header of the bytes, which states the type of the values, is the one of every kind of statistics (ruling 3): ST6 and ST8 write and read it with the functions of this task | MobilityDB #4387; the defect is #4350, and the spans longer than the largest double are left out by #4373 |
| ST4 | The selectivity of the span operators in MEOS: the estimators of `span_sel_hist1` and the functions it calls (`span_sel_scalar`, `span_sel_overlaps`, `span_sel_contains`, `span_sel_contained`, the bound and length searches), over the statistics of ST3 and a constant span. `span_sel` reads the slots and calls them. Before the move, the estimate of `<@` counts the bin of the upper bound | MobilityDB #4411; the defect is #4362 |
| ST5 | The join selectivity of the span operators in MEOS (`span_joinsel_scalar`, `span_joinsel_oper` and their callers). Before the move, the joins by `@>`, `<@`, `>>`, `&>`, `#>>` and `#&>` are estimated in the direction of the operator | MobilityDB #4424; the defect is #4370 |

## Part III: temporal values

| Task | Content | Pull request or branch |
|---|---|---|
| ST6 | The statistics of temporal values in MEOS: the time dimension, and the value dimension of temporal numbers, as statistics of spans (ST3); `Temporal_analyze` calls the builders | MobilityDB #4428 |
| ST7 | The selectivity and join selectivity of the temporal and temporal number operators in MEOS (`tnumber_joinsel_components` and the default estimates). `temporal_oper_sel` and `temporal_oper_sel_family` read the SQL types of the operands and stay in the extension | MobilityDB #4430 |

## Part IV: spatial values

| Task | Content | Pull request or branch |
|---|---|---|
| ST8 | The multidimensional histogram in MEOS (`meos/src/geo/`): the boxes of `tspatial_analyze.c` (`nd_box_*`, `nd_stats_value_index`, `nd_box_array_distribution`), keeping the attribution of PostGIS's `gserialized_estimate.c`; `Tspatial_analyze`, `Spatialset_analyze` and the geometry sets call the builder. Before the move, ANALYZE stores the average width of the values, the histogram counts every spatial value, and the box of a geodetic pose is geodetic | MobilityDB #4440; the defects are #4402 (average width), #4391 (histogram), #4403 (expansion into bounds the type refuses), and #4422 (box of a geodetic pose) |
| ST9 | The selectivity and join selectivity of the spatial and spatiotemporal operators in MEOS (the ratios and positions of `tspatial_selfuncs.c`, `tspatial_joinsel_components`). `sel_dim_product` combines what the planner functions read from `pg_statistic` and stays in the extension. Before the move, a column without Z joined with one with Z is estimated on the dimensions both have, an over position operator counts the part of a cell that satisfies it, and a join on a position operator is estimated on the dimension it compares | MobilityDB #4442; the defects are #4433 (dimensions), #4438 (part of a cell) and #4439 (join on a position operator) |
| ST15 | The statistics of the columns of boxes. The types `tbox`, `stbox` and `tpcbox` name no function of `ANALYZE`, so that the estimate of a bounding box operator over such a column is the default one. Each type names one, as the span and the temporal types do: it samples the boxes and calls the builders of ST3 for the periods and the value spans and the builder of ST8 for the space. The most common boxes, from which the equality is estimated, stay among the statistics. The join on `&&` is estimated from the widths of the boxes | MobilityDB #4450 and #4454 |
| ST16 | The selectivity of the bounding box operators of the sets of spatial values. The operators `@>`, `<@` and `&&` of `geomset`, `geogset`, `cbufferset`, `npointset`, `poseset` and `posechainset`, 30 of them, declare no estimator, so that the planner takes its default, although `Spatialset_analyze` stores the statistics of their boxes (ST8). Each names the estimators of ST9, a value operand taking the box of the value | free |

## Part V: the hosts

| Task | Content | Pull request or branch |
|---|---|---|
| ST10 | The MEOS catalog classifies the builders, estimators and bytes, and the generators carry them into every binding | The classes of the statistics are MEOS-API #359 and #364, and the function that releases the statistics of a space is stated by MEOS-API #365. GoMEOS #153, PyMEOS-CFFI #144, PyMEOS #209 and #210 carry them, as MEOS.NET and MEOS.js do; the arrays a histogram fills are results of the method |
| ST11 | MobilityDuck: the cardinality callback of its table function `occurrences`. DuckDB v1.5.6 hands the bind of a table function the values of its arguments when all are constant, as its `range` reads them, and nothing when one is a column, neither a value nor a statistic. With constant arguments the callback states the exact number, the number of values of `temporal_occurrence_origins`; otherwise it states none, and DuckDB keeps its own estimate, so the estimate of ST2 has no input there. The catalog relates the two functions, since a generator reads nothing else: the tag `@csqlrows` on `temporal_occurrences`, read by MEOS-API into `rowsFunction`. The other bindings need no count: PyMEOS, GoMEOS, MEOS.js and MEOS.NET answer the rows with their number | MobilityDB #4485, MEOS-API #370, MobilityDuck #719 |
| ST12 | MobilitySpark: an optimizer rule of `MobilitySparkExtensions` estimating with the statistics of MEOS the rows a filter calling an operator of MobilityDB keeps (the owner, 2027-01-01). A data source reporting the statistics changes no plan: measured on Spark 4.0.1 with its cost-based optimizer on, `ANALYZE TABLE` gives the exact number of rows of a table, a filter calling a function is planned with every row (100000 where 10000 remain, against 10237 for a filter on a number), and a binary column has neither bounds nor a histogram. A prototype changes the join Spark chooses ([insights](STATISTICS-INSIGHTS.md#3-the-measurements)). The rule comes after ST13, whose aggregates compute the statistics, and these are kept in the properties of the table (the owner, 2027-01-01) | TAKEN: session "PR 4022 statistics plan" |
| ST13 | SQL access (ruling 4): the aggregates, accessors and estimators of each family in MobilityDB, as the bindings have them; the regression test of ST1 reads its estimates through them. The aggregates keep the bare name (`spanStats`, with `spanStatsTransition` and `spanStatsFinal`), since no function holds it; a function of that name makes DuckDB, Spark and Flink take `spanStatsAgg` by `@altsqlfn` on the transition wrapper, as the aggregates `tMin` and `merge` do. The statistics are a `bytea` in SQL, the portable bytes of ruling 3, whose kind a reader checks, and an estimator takes the operator as text, `spanStatsSel(stats, '&&', period)`, read by `meosoper_from_string`. The state of the aggregates is the opaque type `StatsState` of MEOS, one for the four families: `<family>_stats_transfn` and `<family>_stats_finalfn` per family, and `stats_combinefn`, `statsstate_serialize` and `statsstate_deserialize` for all (the owner, 2027-01-01) | MobilityDB #4496, #4500, #4501, #4509 and #4514, the last stating the default number of bins where the catalog reads it; MEOS-API #372 and #373; on the default branches of PyMEOS-CFFI, PyMEOS, GoMEOS (#163), MEOS.NET (#165), MEOS.js and JMEOS (#322), whose generator writes the SQL of Spark and Flink. Left: MobilityNebula, whose coverage ledger leaves the aggregates out for their number of arguments and their `bytea` result; MobilityDuck, after its #721 |
| ST14 | The documentation: the developer notes of the statistics, and a section of the manual on the estimates the planner reads. The [insights](STATISTICS-INSIGHTS.md) become the specification `doc/specs/meos-statistics.md`, and the plan closes | queued, session "PR 4022 statistics plan" |

## Receipts

A task moving code earns the receipts of an engine change: the full regression suite with the
expected outputs holding estimates unchanged (`017_span_selfuncs_tbl`,
`033_temporal_selfuncs_tbl` and the spatial suites), the MEOS tests with a unit test of each
estimator against the fraction of values its operator keeps, valgrind over the MEOS tests, the
smoke suites for the new declarations, cppcheck and Windows. Estimation runs at planning time;
its speed is measured as the ratio of the planning time of the regression queries before and
after, interleaved.
