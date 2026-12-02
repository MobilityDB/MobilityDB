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

**THE NAMES.** Each MEOS function takes its name as its siblings do: the operand type first, then
the role (`span_stats_make`, `span_stats_sel`), as `span_union_transfn` and `set_union_finalfn`
are named. The names below are proposals; the first pull request of each part states them for the
owner's ruling, and no binding sees a name before that ruling.

## Part I: the defects and the planner of the occurrences

| Task | Content | Branch |
|---|---|---|
| ST1 | The estimates of `@>` and `<@` on spans read the histogram of span lengths. `span_sel_hist` selects the histogram of span bounds for both slots, so `span_sel_contains` and `span_sel_contained` read pointers to spans as lengths: over 20,000 spans of an hour to thirty days, `@>` estimates 1 row where the filter keeps 482 to 802. The fix selects the length histogram by its own kind, and a test of `017_span_selfuncs_tbl` checks each estimate against the rows the filter keeps | `fix/span-contains-length-histogram` |
| ST2 | The row count of `occurrences`. A MEOS function estimating the origins of a recurring value that meet a period, from the mean number of origins, the mean length of their span and the mean duration of the template; the support function `occurrences_supportfn` answers the planner's `SupportRequestRows` with it, exactly when the arguments are constant | `feat/occurrences-supportfn` |

## Part II: spans and sets

| Task | Content |
|---|---|
| ST3 | The statistics of spans in MEOS: the structure (bound histogram, length histogram, empty fraction), its builder from an array of spans (the histograms `span_compute_stats_generic` builds), and its bytes. `Span_analyze` samples, calls the builder and writes the same slots of `pg_statistic` |
| ST4 | The selectivity of the span operators in MEOS: the estimators of `span_sel_hist1` and the functions it calls (`span_sel_scalar`, `span_sel_overlaps`, `span_sel_contains`, `span_sel_contained`, the bound and length searches), over the statistics of ST3 and a constant span. `span_sel` reads the slots and calls them |
| ST5 | The join selectivity of the span operators in MEOS (`span_joinsel_scalar`, `span_joinsel_oper` and their callers) |

## Part III: temporal values

| Task | Content |
|---|---|
| ST6 | The statistics of temporal values in MEOS: the time dimension, and the value dimension of temporal numbers, as statistics of spans (ST3); `Temporal_analyze` calls the builders |
| ST7 | The selectivity and join selectivity of the temporal and temporal number operators in MEOS (`temporal_oper_sel`, `temporal_oper_sel_family`, `sel_dim_product`, `tnumber_joinsel_components` and the default estimates) |

## Part IV: spatial values

| Task | Content |
|---|---|
| ST8 | The multidimensional histogram in MEOS (`meos/src/geo/`): the boxes of `tspatial_analyze.c` (`nd_box_*`, `nd_stats_value_index`, `nd_box_array_distribution`), keeping the attribution of PostGIS's `gserialized_estimate.c`; `Tspatial_analyze`, `Spatialset_analyze` and the geometry sets call the builder |
| ST9 | The selectivity and join selectivity of the spatial and spatiotemporal operators in MEOS (the ratios and positions of `tspatial_selfuncs.c`, `tspatial_joinsel_components`) |

## Part V: the hosts

| Task | Content |
|---|---|
| ST10 | The MEOS catalog classifies the builders, estimators and bytes, and the generators carry them into every binding |
| ST11 | MobilityDuck: the cardinality callback of its table function `occurrences` calls the estimate of ST2 |
| ST12 | MobilitySpark: a data source reporting the row count and statistics of a spatiotemporal column computed by MEOS |
| ST13 | SQL access, if the owner rules it: functions returning the statistics of a column for layout and estimation, in MobilityDB and the bindings alike |
| ST14 | The documentation: the developer notes of the statistics, and a section of the manual on the estimates the planner reads |

## Receipts

A task moving code earns the receipts of an engine change: the full regression suite with the
expected outputs holding estimates unchanged (`017_span_selfuncs_tbl`,
`033_temporal_selfuncs_tbl` and the spatial suites), the MEOS tests with a unit test of each
estimator against the fraction of values its operator keeps, valgrind over the MEOS tests, the
smoke suites for the new declarations, cppcheck and Windows. Estimation runs at planning time;
its speed is measured as the ratio of the planning time of the regression queries before and
after, interleaved.
