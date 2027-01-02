<!--
  MobilityDB — Query statistics in MEOS: insights
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Query statistics in MEOS: the insights

[Back to the index](00-INDEX.md) | [The implementation plan](IMPLEMENTATION-PLAN.md)

The decisions on the statistics, the reason of each one, and the measurements behind them. Each task
adds its own before its pull request closes. The last pull request of the plan turns this document
into the specification `doc/specs/meos-statistics.md`, and the plan closes with it.

## 1. The decisions

| Decision | Reason | Date | Task |
|---|---|---|---|
| The statistics are opaque types, read through accessors | A caller depends on no field, so the structures can change | 2026-12-02/03 | ST3 to ST9 |
| The names are `<family>_stats_<role>`, and an estimator takes the operator as a `MeosOper` | One rule for the four families `span`, `temporal`, `tspatial` and `geo` | 2026-12-02/03 | ST3 to ST9 |
| The bytes of the statistics of every type start with one header, which states the type of the values | One solution for all types, and the type is known also for statistics without histograms | 2026-12-29 | ST3, ST6, ST8 |
| A tag of the catalog, `@csqlrows`, relates a function returning rows to the function counting them | The generators read the catalog alone, so the relation is stated there and not in a generator | 2026-12-31 | ST11 |
| In SQL the statistics are a `bytea` holding the portable bytes, whose kind is checked when they are read | No new SQL type, and the same bytes in every engine | 2027-01-01 | ST13 |
| An estimator of SQL takes the operator as text, `spanStatsSel(stats, '&&', period)` | The user writes the operator as in a query; `meosoper_from_string` reads it | 2027-01-01 | ST13 |
| The state of the aggregates is in MEOS, one opaque type `StatsState` for the four families, with a transition and a final function per family and one combine, serialize and deserialize function | The aggregate model is the same in every binding and is read from the catalog. A state kept in the PostgreSQL extension leaves DuckDB and Spark without the aggregate | 2027-01-01 | ST13 |
| The state of the aggregates keeps the box of each value, not the value, in a single block of memory | The statistics are computed from the boxes alone, so long trajectories take little memory; a single block is freed as any other value, without a function of its own | 2027-01-01 | ST13 |
| The histogram of the bounds is read by one SQL function per type of span, `tstzspanStatsBounds(stats)`, `intspanStatsBounds(stats)`, and so on; statistics of another type are an error | The statistics are a `bytea`, from which PostgreSQL cannot tell the type of the result; the functions reading a `bytea` are named so, as `tstzspanFromBinary` | 2027-01-01 | ST13 |
| The state takes at most the values whose boxes fit in 1 GB, and one value more is an error | PostgreSQL limits a block of memory to 1 GB. The limit is 44.7 million spans, 22.4 million temporal numbers, or 13.4 million spatial values; a larger table is read through a sample, as `ANALYZE` does | 2027-01-01 | ST13 |
| A spatial value that is not finite counts as a value without a box | The histogram leaves such a box out, and the bytes of a state hold finite numbers only, so one process and parallel workers give the same statistics | 2027-01-01 | ST13 |
| The histogram of the statistics of geometries and geographies is read by `geo_stats_histogram` in MEOS and `geoStatsHistogram(stats)` in SQL | The other functions of these statistics have names of their own, and `tspatialStatsHistogram` refuses them | 2027-01-01 | ST13 |
| The check that the bytes a function reads are of the type it returns comes from the catalog, for `tstzspanStatsBounds` and `intspanFromBinary` alike | The catalog records the type each SQL function returns, so the generators write the same check in every engine, and MEOS needs no other function; PostgreSQL checks in its wrapper | 2027-01-01 | ST13 |
| In PostgreSQL the type a function returns is read from the expression calling it, and from its declaration when there is none | A call through the fast-path interface of libpq has no expression. A search of the catalog at every call makes `tint(value, time)` 20% slower; with the expression read first the difference is 2% | 2027-01-01 | #4500 and after it |
| MobilitySpark estimates a filter with a rule of its optimizer, and the statistics of a table are kept in its table properties | The prototype of section 3 changes the plan, where a data source reporting statistics does not. The properties stay with the table and need no other file | 2027-01-01 | ST12 |

## 2. The alternatives left out

| Alternative | Why not |
|---|---|
| A text form of the statistics | None is needed |
| Reading `pg_statistic` by table and column from SQL | Its slots belong to the version of PostgreSQL, and `pg_stats` shows them |
| `spanStatsBounds(stats)` returning an array of text | The user casts every result, and the type is not checked |
| A MobilitySpark data source reporting its statistics | `ANALYZE TABLE` already gives the exact number of rows of a table, and a filter calling a function is still planned with every row |
| Files beside the data for the statistics of Spark | They cover data outside the catalog of Spark, and can be lost or out of date |
| A row count in the bindings without a planner (PyMEOS, GoMEOS, MEOS.js, MEOS.NET) | They answer the rows with their number |

## 3. The measurements

**The rule of Spark (ST12).** A prototype on Spark 4.0.1 with its cost-based optimizer on, which is
off by default, joins 2,000,000 rows with 100,000 rows filtered by a function that keeps one in
ten. The fraction is a constant of the prototype, standing for the estimate of MEOS.

| | Without the rule | With the rule |
|---|---|---|
| Rows planned for the filter, 10,000 kept | 100,000 | 10,000 |
| Rows planned for the join, 200,000 returned | 2,093,233 | 209,324 |
| Join | sort-merge | broadcast |
| Time, adaptive execution off | 684 ms | 199 ms |
| Time, adaptive execution on | 500 ms | 176 ms |

Times are the least of five runs of one session on a shared machine; the plans do not depend on it.
Three facts about Spark decide how the rule is written:
- The estimate is carried by a subclass of the `Filter` of Catalyst, put in the plan by
  `injectPreCBORule`.
- The subclass states its own `equals` and `canEqual`. Without them the filter under a join equals
  the one it replaces, Spark keeps the old one, and the join is planned without the estimate.
- The subclass is written in Scala, since the Java compiler refuses to extend that `Filter`.

**The estimates read in SQL (ST13).** They are compared with the number of rows the operators keep.

| Values | Operators | Rows kept | Estimate |
|---|---|---|---|
| 365 periods of one day, against one month | `&&` | 0.079 of them | 0.080 |
| 20,000 periods of 1 to 720 hours, against two weeks | the seven of time | 189 to 15,069 | within a quarter |
| 10,000 temporal numbers, against boxes of value, time, or both | `&&`, `<<`, `<<#` | 709 to 3,359 | within a quarter |
| 10,000 temporal points, against boxes of space, time, or both | `&&`, `<<`, `<<#` | 621 to 3,359 | 0.7 to 1.4 times |
| Two halves of 5,000 temporal numbers | the join on `&&` | 213 pairs | within a factor of two |

Parallel workers build the same bytes as one process for spans and temporal numbers.

**The count of `occurrences` in DuckDB (ST11).** With constant arguments the callback states the
exact number of rows, where DuckDB by itself plans 1 row for 2. With a column as argument DuckDB hands the
callback no value and no statistic, so its own estimate stays.

## 4. The defects

Each fix is a pull request of its own, before the move of the code it concerns, so that a move
changes no estimate.

| Defect | Fix |
|---|---|
| The estimates of `@>` and `<@` on spans read the bounds as lengths | #4023 |
| The lengths of the value spans of a `tbigint` are not stored | #4350 |
| The estimate of `<@` leaves out the bin of the upper bound | #4362 |
| Joins by directional operators are estimated in the other direction | #4370 |
| A span longer than the largest double has no finite length | #4373 |
| The spatial histogram does not count every value | #4391 |
| The average width of the values is not stored | #4402 |
| A box expands into bounds its type refuses | #4403 |
| The box of a geodetic pose is not geodetic | #4422 |
| A join of a column with Z and one without is estimated on dimensions only one has | #4433 |
| A position operator does not count the part of a cell that satisfies it | #4438 |
| A join on a position operator is not estimated on the dimension it compares | #4439 |
| A function reading the binary form of a span, set, span set or temporal value does not check its type: `intspanFromBinary` of the bytes of a `tstzspan` returns an `intspan` holding timestamps | #4500 |
| The functions reading a text, the constructors of sets, spans and temporal values, and those returning the bounds of the statistics read the type they return from the calling expression alone, which a call through the fast-path interface does not have | #4509 |
| The default number of bins of the aggregates is read by a helper of the extension, where the catalog cannot see it | #4514 |

## 5. What stays limited

- DuckDB applies a fixed selectivity to a filter calling a function, and has no hook for another.
- The rule of Spark has an effect only when the cost-based optimizer is on.
- A column whose values give no spatial histogram keeps no other statistic from
  `tspatial_compute_stats` and `spatialset_compute_stats`.
