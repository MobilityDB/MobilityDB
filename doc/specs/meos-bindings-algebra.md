<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — The MEOS Algebra in a Binding
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# The MEOS Algebra in a Binding — Behaviour Specification

| | |
|---|---|
| Version | v0.9.0 |
| Scope | The values a binding of MEOS holds, the functions it calls on them, and the casts that connect them to the types of its host language |
| Reference | `meos/include/meos.h` (`timestamptz_to_unix_us`, `timestamptz_to_unix_ms`, `timestamp_to_unix_us`, `date_to_unix_days`, `interval_to_parts` and their inverses), `pgtypes/pg_time.h` (`time_to_parts`, `timetz_to_parts` and their inverses), `meos/src/temporal/span.c`, `meos/test/unix_epoch_test.c`, `meos/include/meos_geo.h` (`geo_from_ewkb`, `geog_from_ewkb`, `geo_as_wkb`, `geo_as_ewkb`, `geo_srid`); the MEOS-API catalog (`typeEncodings`, `bindingScope`) |

## 1. Scope and intent

MEOS is a closed type algebra: the argument and the result of every MEOS
function is a MEOS value. A temporal value is a function from time to a base
type; its projections to time and to its base values are sets, spans and span
sets; a box is a product of spans. This document states what that closure
requires of a binding of MEOS, in any host language and any engine: the
values its object layer holds, how it writes them, and how it connects them to
the types of its host. It is prescriptive: a binding follows it, and a
difference between a binding and this document is a defect of the binding.

The bindings it governs are those generated from the MEOS-API catalog:
PyMEOS and PyMEOS-CFFI, JMEOS and the Spark, Flink and Kafka layers generated
from it, GoMEOS, MEOS.NET, MEOS.js, MEOS.jl, meos-rs, MobilityDuck and
MobilityNebula.

## 2. Notation

A *MEOS value* is a value of a type MEOS declares: a temporal value, a set, a
span, a span set, a box, a base value of a temporal type (a geometry, a
circular buffer, a network point, a pose, a grid cell, ...) and a time value
(`timestamptz`, `timestamp`, `date`, `time`, `timetz`, `interval`). A *host
type* is a type of the host language or of a library of it: Python's
`datetime`, Java's `OffsetDateTime`, Go's `time.Time`, a shapely geometry.
A *cast* is a function of a binding converting a value of one type to a value
of the other, named as the conversion it performs.

## 3. The closed algebra

A binding's object layer holds MEOS values. Each MEOS type it carries is a
class of the object layer (a type of its own where the language has no
classes), and a method of a class takes and answers values of such classes:
the method answers what the MEOS function it calls answers, a MEOS value.

No method of the object layer takes or answers a host type in place of a MEOS
value, except a cast (section 5). A method answering the start timestamp of a
temporal value answers a `timestamptz` of the binding, and a method shifting a
temporal value by a duration takes an `interval` of the binding; the host's
own time values reach either only through a cast.

The low-level layer every binding generates from the catalog, the one that
calls the C functions of MEOS under their C names, is not the object layer:
it wraps every public MEOS function, those of the types out of binding scope
(section 6) included.

### 3.1 A NULL value

A NULL is the absence of a value, and where it stands decides what a call
answers. The rule is one, the same in every binding:

| Where the NULL stands | What the call answers |
|---|---|
| an argument of a SQL function | NULL |
| a row an aggregate reads | what it answers over the other rows; over NULL rows alone, NULL |
| an element of an array, or of the list of a host | the error "null array element not allowed in this context" |

1. **An argument.** An engine answers NULL without calling MEOS.
2. **A row.** An aggregate skips a NULL row, as the aggregates of SQL do.
   Rows are combined by the aggregates of MEOS, which every engine registers
   from the catalog, so one query answers the same in all of them. A function
   taking an array and having no aggregate form, such as `minDistance` or the
   pairs of two arrays, takes the rows an `IS NOT NULL` condition selects.
3. **An element.** The call raises the error of PostgreSQL, in the idiom of
   the language (section 5.9). The binding neither skips the element, which
   would answer another question than the one asked, nor passes MEOS a value
   in its place.

A NULL is read where it has a meaning, and only there. The catalog marks each
such parameter: `shape.nullable` for an argument, from the tag `@nullable`, and
`nullableElements` for the elements of an array, from the tag
`@nullable_elements`. A binding reads the marks and lists no function itself.
The arrays read with their NULL elements are these:

| Array | Meaning of a NULL element |
|---|---|
| the path of a `jsonb`, `jsonbset` or `tjsonb` function extracting a value | no value: the answer is NULL |
| the path of a `jsonb`, `jsonbset` or `tjsonb` function changing or deleting a value | an error naming the position of the element where the path reaches it, as in PostgreSQL |
| the keys of `jsonbExistsAny`, `jsonbExistsAll`, `jsonbDeleteArray` and their `jsonbset` and `tjsonb` forms | no key: the element is skipped, as in PostgreSQL |
| the values, never the keys, of `json_make`, `jsonb_make`, `json_make_two_arg` and `jsonb_make_two_arg` | the JSON `null`, as in the `json_object` of PostgreSQL; a NULL key is an error |
| the creation options of `asGDALRaster`, `asTIFF`, `asPNG` and `asJPEG` | no option |
| the values of `setValues` | a pixel without data |
| the flags `noset` of `setValues` | false: the value is set |

MobilityDB records the rules:

| Statement | Answer |
|---|---|
| `set(ARRAY[1, NULL])` | `null array element not allowed in this context` |
| `spanset(ARRAY[intspan '[1,2]', NULL])` | `null array element not allowed in this context` |
| `collect(ARRAY[geometry 'Point(1 1)', NULL])` | `null array element not allowed in this context` |
| `merge(ARRAY[tint '1@2000-01-01', NULL])` | `null array element not allowed in this context` |
| `SELECT setUnion(x) FROM (VALUES (1), (NULL)) t(x)` | `{1}` |
| `jsonb '{"a":1}' #> ARRAY['a', NULL]` | NULL |
| `jsonb '{"a":1,"b":2}' - ARRAY['a', NULL]` | `{"b": 2}` |
| `jsonbSet(jsonb '{"a":1}', ARRAY['a', NULL], '2')` | `path element at position 2 is null` |

The functions of PostGIS keep their own rule: `ST_Collect` and `ST_Union` over
an array skip a NULL element, and `collect` and `geoUnion` refuse it.

A language whose arrays hold no NULL needs no test: a Go slice of values and a
Rust slice of references state rule 1 in their type. The pixels and flags of
`setValues` are read from the `inputShape` of its signature in the catalog,
whose `nulls` names the C array flagging the NULL elements and whose
`nullElement` states the value one passes.

## 4. The text of a value

The text a binding writes for a value, the string its language writes for any
value (`str()` in Python, `toString()` in Java and JavaScript, `String()` in
Go, `ToString()` in C#, `Display` in Rust), is the value's portable text: the
text the SQL function `asText` writes for it, read in the catalog as the text
writer `typeEncodings` states for the value's class (WKT for a spatial type).
It is never the hexadecimal WKB a type's own `*_out` writes where that differs
from its text.

## 5. Host types by cast only

A host type reaches a MEOS value, and a MEOS value reaches a host type, only
through a cast, and a cast obeys three rules:

1. **Explicit.** A cast is a function or method the user calls, named as the
   conversion; no other method converts in its arguments or its result.
2. **Through MEOS.** A cast converts through a MEOS function stating the
   conversion, never through arithmetic of the binding's own, so that every
   binding answers the same host value for the same MEOS value.
3. **Exact or an error.** A cast answers the host value equal to the MEOS
   value, or raises the MEOS error of the function it calls, as a cast of
   PostgreSQL does: a value the host type cannot state is refused, never
   rounded to a value of it.

### 5.1 `timestamptz`

MEOS holds a `timestamptz` as the microseconds from 2000-01-01 00:00:00 UTC.
A binding casts it to and from the timestamp of its host through
`timestamptz_to_unix_us` and `unix_us_to_timestamptz`, which convert it to and
from the microseconds from the Unix epoch, 1970-01-01 00:00:00 UTC, the count
from which every host builds its timestamp. `meos/test/unix_epoch_test.c`
records the counts:

| `timestamptz` | `timestamptz_to_unix_us` |
|---|---|
| `2001-01-01 00:00:00+00` | `978307200000000` |
| `1970-01-01 00:00:00+00` | `0` |
| `1969-12-31 23:59:59.999999+00` | `-1` |
| `2025-03-01 08:00:00.123456+00` | `1740816000123456` |
| `2025-03-01 09:00:00.123456+01` | `1740816000123456` |

Both functions raise `MEOS_ERR_DATETIME_OUT_OF_RANGE` for a value the other
side cannot state:

| Call | Result |
|---|---|
| `timestamptz_to_unix_us` of `infinity` or `-infinity` | `MEOS_ERR_DATETIME_OUT_OF_RANGE` |
| `unix_us_to_timestamptz(INT64_MIN)` | `MEOS_ERR_DATETIME_OUT_OF_RANGE` |
| `timestamptz_to_unix_us` of `294276-12-31 23:59:59.999999+00` | `MEOS_ERR_DATETIME_OUT_OF_RANGE` |
| `unix_us_to_timestamptz(INT64_MAX)` | a `timestamptz`, whose count is `INT64_MAX` again |

`timestamptz_to_unix_us` answers `INT64_MAX` on an error, and `INT64_MAX` is
also the count of a valid `timestamptz`, so a binding reads the error from
`meos_errno`, never from the count.

A host timestamp counting milliseconds casts through `timestamptz_to_unix_ms`
and `unix_ms_to_timestamptz`: MobilityNebula carries a `timestamptz` as
NebulaStream's milliseconds from the Unix epoch, and JavaScript as a `Date`.
`timestamptz_to_unix_ms` drops the microseconds below a millisecond toward the
past, and the count it answers gives back that timestamptz:

| `timestamptz` | `timestamptz_to_unix_ms` | `unix_ms_to_timestamptz` of it |
|---|---|---|
| `1970-01-01 00:00:00+00` | `0` | `1970-01-01 00:00:00+00` |
| `1969-12-31 23:59:59.999999+00` | `-1` | `1969-12-31 23:59:59.999+00` |
| `2025-03-01 08:00:00.123456+00` | `1740816000123` | `2025-03-01 08:00:00.123+00` |
| `4714-11-24 00:00:00+00 BC` | `-210866803200000` | `4714-11-24 00:00:00+00 BC` |
| `294276-12-31 23:59:59.999999+00` | `9224318015999999` | `294276-12-31 23:59:59.999+00` |

Every `timestamptz` has a count of milliseconds, the last ones of the range
included, whose count of microseconds exceeds a 64-bit integer. A count outside
the range raises `MEOS_ERR_DATETIME_OUT_OF_RANGE`, `INT64_MAX` included, so a
host whose count is wider than the 64-bit integer (NebulaStream's unsigned
milliseconds) passes every count above `INT64_MAX` as `INT64_MAX` and MEOS
refuses it:

| Call | Result |
|---|---|
| `timestamptz_to_unix_ms` of `infinity` or `-infinity` | `MEOS_ERR_DATETIME_OUT_OF_RANGE` |
| `unix_ms_to_timestamptz(-210866803200001)` | `MEOS_ERR_DATETIME_OUT_OF_RANGE` |
| `unix_ms_to_timestamptz(9224318016000000)` | `MEOS_ERR_DATETIME_OUT_OF_RANGE` |
| `unix_ms_to_timestamptz(INT64_MAX)` | `MEOS_ERR_DATETIME_OUT_OF_RANGE` |

A host whose number does not hold every 64-bit integer
exactly (JavaScript's `number`, exact up to 2^53) carries the count, and every
other integer of 64 bits, as its integer of 64 bits (JavaScript's `bigint`).

### 5.2 `timestamp`

MEOS holds a `timestamp` as the microseconds from 2000-01-01 00:00:00, with no
time zone. A binding casts it to and from the timestamp of its host that has no
time zone (Python's naive `datetime`, Java's `LocalDateTime`) through
`timestamp_to_unix_us` and `unix_us_to_timestamp`, which count the
microseconds from 1970-01-01 00:00:00:

| `timestamp` | `timestamp_to_unix_us` |
|---|---|
| `2001-01-01 00:00:00` | `978307200000000` |
| `1970-01-01 00:00:00` | `0` |
| `1969-12-31 23:59:59.999999` | `-1` |
| `2025-03-01 08:00:00.123456` | `1740816000123456` |

`timestamp_to_unix_us` of `infinity` and `unix_us_to_timestamp(INT64_MIN)`
raise `MEOS_ERR_DATETIME_OUT_OF_RANGE`; as for a `timestamptz`, the error is
read from `meos_errno`.

### 5.3 `date`

MEOS holds a `date` as the days from 2000-01-01. A binding casts it to and
from the date of its host through `date_to_unix_days` and `unix_days_to_date`,
which count the days from 1970-01-01:

| `date` | `date_to_unix_days` |
|---|---|
| `2001-01-01` | `11323` |
| `1970-01-01` | `0` |
| `1969-12-31` | `-1` |
| `2025-03-01` | `20148` |

`date_to_unix_days` of `infinity` or `-infinity`, and `unix_days_to_date` of a
count outside the dates (`INT32_MIN`, `INT32_MAX`), raise
`MEOS_ERR_DATETIME_OUT_OF_RANGE`. `date_to_unix_days` answers `INT32_MAX` on
an error, which no valid date answers.

A date is discrete, as an integer is, and the width of a date span runs from
its first date to its last, as the width of an integer span runs from its
first value to its last: one day less than the duration of the span. A width
of 4 days holds 5 days, as `intspan '[1, 3)'` scaled to a width of 4 holds the
values 1 to 5. A span of a single value has a width of zero, and scaling it
gives the span itself. A timestamp is continuous, and the width of a `tstzspan`
is its duration. A binding passes the days of its host's width unchanged.
`mobilitydb/test/temporal/sql/003_span.sql` records:

| Statement | Result |
|---|---|
| `scale(intspan '[1,2)', 4)` | `[1, 2)` |
| `scale(intspan '[1,3)', 4)` | `[1, 6)` |
| `scale(datespan '[2001-01-01,2001-01-02)', 4)` | `[2001-01-01, 2001-01-02)` |
| `scale(datespan '[2001-01-01,2001-01-03)', 4)` | `[2001-01-01, 2001-01-06)` |
| `scale(tstzspan '[2001-01-01,2001-01-02]', '1 hour')` | `[2001-01-01 00:00:00, 2001-01-01 01:00:00]` |

### 5.4 `interval`

MEOS holds an `interval` as three parts: months, days and microseconds, a
month not being a number of days nor a day 24 hours across a change of the
offset of a time zone. A binding reads and builds it through
`interval_to_parts` and `interval_from_parts`:

| `interval` | months | days | microseconds |
|---|---|---|---|
| `1 mon 2 days 03:00:00.5` | `1` | `2` | `10800500000` |
| `-1 year` | `-12` | `0` | `0` |
| `36 hours` | `0` | `0` | `129600000000` |
| `1 day` | `0` | `1` | `0` |
| `00:00:00.000001` | `0` | `0` | `1` |

A host duration counting time alone (Python's `timedelta`, Java's `Duration`,
Go's `time.Duration`, .NET's `TimeSpan`) states an `interval` whose months are
zero; a cast to it of an `interval` with months is an error of the binding,
raised before any conversion. A host type with a calendar part (Java's
`Period`) takes the months and days. A host without a duration type
(JavaScript) casts the parts. `interval_to_parts` of an infinite `interval`, and
`interval_from_parts` of the parts of one (`INT32_MAX, INT32_MAX, INT64_MAX`,
`INT32_MIN, INT32_MIN, INT64_MIN`), raise `MEOS_ERR_DATETIME_OUT_OF_RANGE`.

### 5.5 `time`

MEOS holds a `time` as the microseconds from midnight. A binding casts it to
and from the time of its host through `time_to_parts` and `time_from_parts`:

| `time` | microseconds |
|---|---|
| `00:00:00` | `0` |
| `00:00:00.000001` | `1` |
| `12:34:56.789012` | `45296789012` |
| `23:59:59.999999` | `86399999999` |
| `24:00:00` | `86400000000` |

A count outside a day (`-1`, `86400000001`) raises
`MEOS_ERR_DATETIME_OUT_OF_RANGE`; `time_from_parts` answers `INT64_MAX` on an
error, which no valid time holds. A host time ending a day before `24:00:00`
(Python's `time`, Java's `LocalTime`, .NET's `TimeOnly`, and Go's `time.Time` on
0000-01-01, the clock `time.Parse` answers) cannot state `24:00:00`, and a cast
of it is an error of the binding. A host without a time type (JavaScript)
holds the microseconds, `24:00:00` among them.

### 5.6 `timetz`

MEOS holds a `timetz` as the microseconds from midnight and its offset. A
binding reads and builds it through `timetz_to_parts` and `timetz_from_parts`,
whose offset is in seconds east of UTC, as ISO 8601 and the hosts state it:

| `timetz` | microseconds | offset |
|---|---|---|
| `12:00:00+01` | `43200000000` | `3600` |
| `12:00:00-05` | `43200000000` | `-18000` |
| `23:59:59.999999+15:59` | `86399999999` | `57540` |
| `24:00:00+00` | `86400000000` | `0` |

`timetz_from_parts` of a time outside a day (`-1`, `86400000001`) or an offset
beyond 16:00:00 (`57601`) raises `MEOS_ERR_DATETIME_OUT_OF_RANGE`. Java's
`OffsetTime` and Go's `time.Time` on 0000-01-01 in a zone of a fixed offset
hold a time with an offset; a host without one casts the parts: .NET as the
pair of a `TimeOnly` and its offset, JavaScript as its microseconds and its
offset in seconds.

### 5.7 The time zone of a thread

A `timestamptz` is read and written in a time zone, which MEOS holds per
thread. `meos_initialize_timezone` of a named zone makes it the zone of the
calling thread and the zone of the program, the last naming winning, on
whichever thread. A thread that names no zone reads and writes in the zone of
the program, and follows each later naming; a thread that names its own zone
keeps it; the zone of the machine answers while the program names none. A
host runs its work on threads it does not choose (a goroutine moves between
threads, a JVM executor or a test host hands work to a pool), so a binding
names the zone once, on any thread, and every thread reads it.
`meos/test/zone_thread_test.c` records, for `timestamptz_out` of
`timestamptz_in('2001-12-06 00:00:00')`:

| Thread | Zone named | Answer |
|---|---|---|
| main | `Asia/Kathmandu` | |
| worker, naming none | | `2001-12-06 00:00:00+05:45` |
| main | `America/New_York` | |
| worker, naming none | | `2001-12-06 00:00:00-05` |
| worker | `Europe/Moscow` | `2001-12-06 00:00:00+03` |
| main, its own zone | | `2001-12-06 00:00:00-05` |
| a later thread, naming none | | `2001-12-06 00:00:00+03` |

### 5.8 The infinities of a host

A host whose timestamp or date holds `infinity` and `-infinity` (PostgreSQL,
DuckDB) casts them to the infinities of MEOS's bare `timestamptz`, `timestamp`
and `date`, read with `timestamp_is_finite` and `date_is_finite` and written as
MEOS reads `'infinity'`, never through a count: the conversions of the counts
refuse an infinity (sections 5.1 to 5.3). A bare value keeps its infinities, as
PostgreSQL keeps them, and MEOS refuses them where they enter a value, as
`doc/specs/meos-finite-values.md` states for every number: a set, a span, a
span set, a temporal value and the time span of a box hold finite timestamps
and dates only. `003_span.sql`, `001_set.sql` and `022_temporal.sql` record:

| Input | Answer |
|---|---|
| `tstzspan '[-infinity, 2001-01-01]'` | `The timestamp must be finite` |
| `datespan '[2001-01-01, infinity)'` | `The date must be finite` |
| `tstzset '{2001-01-01, infinity}'` | `The timestamp must be finite` |
| `tfloat '1@infinity'` | `The timestamp must be finite` |
| `tstzspan '[2001-01-01, 2001-01-02]' @> timestamptz 'infinity'` | `false` |

A predicate over an infinite timestamp answers, since it builds no value. A
host without infinities (Python's `datetime`, Java's `Instant`, Go's
`time.Time`) has none to cast.

### 5.9 The error of a cast

A cast that MEOS refuses reports the error through the binding's own idiom
(rule 3): Go answers it as the `error` of `(value, error)`, Python, Java, .NET
and JavaScript raise it, DuckDB raises its `InvalidInputException`, and
MobilityDB raises PostgreSQL's `ERROR`. A binding whose handler returns learns
of the error from `meos_errno`, which MEOS sets before it calls the handler,
whichever handler the binding installs, so each refused call reports exactly
its one error. `meos/test/handler_errno_test.c` records it under a handler
that records no error number: `tbool_in('xyz@2001-01-01')` and
`floatspan_in('[1, xyz]')` answer no value and one error, whose number
`meos_errno` reads.

### 5.10 A value built from a host time

A program building a temporal value from the times of its host builds it with
a constructor of MEOS taking the time the cast of 5.1 answers (an instant from
`tpointinst_make` or `tfloatinst_make`, a sequence from `tsequence_make` over
them), never by writing the time as text for a reader of MEOS to parse. A
host's text of a time holds what its format states and no more: a format of
whole seconds, `yyyy-MM-dd HH:mm:ss`, writes the event at
`2024-08-01 13:52:28.123+00` as `2024-08-01 13:52:28+00`, so MEOS holds a
time 123 milliseconds from the event's. Two events within one second then
write the same time, and the sequence of the two is refused, as
`mobilitydb/test/temporal/expected/022_temporal.out` records for two instants
at one time: `tbool '[true@2001-01-01 08:00:00, true@2001-01-01 08:00:00)'`
raises "Timestamps for temporal value must be increasing". The cast carries
every microsecond the host holds, or refuses the time (rule 3).

### 5.11 `geometry` and `geography`

A geometry and a geography are MEOS values in every binding, and MEOS computes
their operations. Hosts differ in one thing, whether they have a type of the
same kind, and five rules give one answer over all of them. "The type" below is
either of the two, each decided on its own, so a host can have one and receive
the other:

1. **One name.** The types are `geometry` and `geography` in the SQL of every
   engine, and `Geometry` and `Geography` in every object layer. No binding adds
   a prefix to either.
2. **MEOS computes.** A function of MobilityDB over the type calls MEOS. A
   function of the host never answers in its place: Google S2, which several
   hosts use, measures on the sphere, and MEOS on the spheroid unless the
   query asks for the sphere.
3. **A host that has the type keeps it.** Where the engine has the type itself,
   that type is the one a column, an argument and a result have. The binding
   registers none, converts the value to its MEOS value before the call, and
   converts the result back.
4. **A host that has none receives it.** Where the engine does not have the
   type, the binding registers the type under that name. Its bytes are the EWKB
   `geo_as_ewkb` writes, never the serialization of MEOS. When a later version
   of the engine brings the type, rule 3 applies and the text of a query stays
   the same. DuckDB is no such host. Its `geometry` is under rule 3, and its
   `geography` is the one its main branch has, so MobilityDuck registers
   neither. Until it is built for a version that has the type, a `GEOMETRY`
   stands for a geography beside an operand that is geodetic, such as a
   `tgeogpoint`, and as the result of a function answering a geography. A
   function whose operands do not state it, as the area of a geography, is
   absent, and MobilityDuck lists it among its gaps, since its geometry form
   answers on the plane.
5. **The type of another library is reached by a cast.** A type of an
   extension or a library beside the engine is a host type, and the user casts
   it. Where that type has the same name too, the engine cannot tell the
   two apart, and the binding raises an error naming both instead of reading
   the bytes of one as the other.

The hosts, by the version a binding is built for and the version that brings the
type:

| Host | Built for | Its own `geometry` | Its own `geography` | Rule |
|---|---|---|---|---|
| PostgreSQL (MobilityDB) | 16 to 19 | PostGIS's, whose value is the one MEOS holds | the same | 3 for both |
| DuckDB (MobilityDuck) | 1.5.6 | yes | none; its main branch has one, for 2.1 | 3 for both; a `GEOMETRY` beside a geodetic operand until then |
| Spark (MobilitySpark) | 4.0.1 | none; 4.1 has one, off by default, and 4.2 has it on | the same | 4, then 3 |
| Flink (MobilityFlink) | 2.1.3 | none | none | 4 |
| NebulaStream (MobilityNebula) | its main branch | none | none | 4 |
| Python, Java, Go, .NET, JavaScript, Rust, Julia | | none in the language | none in the language | the classes of the object layer |

Two libraries have a geography beside the engine, both over S2, and rule 5
applies to each: the community extension `geography` of DuckDB, whose type is
named `GEOGRAPHY`, and Apache Sedona on Spark, whose type is `GeographyUDT`.
Sedona also has a geometry, to which rule 5 applies in the same way.

A conversion passes the standard WKB and the SRID:

| Direction | MEOS function |
|---|---|
| host to MEOS | `geo_from_ewkb` for a geometry, which takes the SRID of the host, and `geog_from_ewkb` for a geography |
| MEOS to host | `geo_as_wkb` with `geo_srid`, or `geo_as_ewkb` where the host reads the SRID from the bytes |

The bytes do not state that a value is geodetic: a geography and the geometry of
the same coordinates and SRID have the same EWKB. The type of the column states
it, so a binding reads the bytes of a `geography` with `geog_from_ewkb`, never
with `geo_from_ewkb`. A geography stating no SRID has the SRID 4326, and one
whose SRID is not a longitude and latitude system is refused. A host that keeps
the reference system on the type of a column, as DuckDB does, states the SRID
there, as `doc/portable_sql.xml` describes for the other spatial types.

A cast to a type of another library follows rule 3 of section 5 as far as that
library keeps the coordinates. S2 holds a position as a unit vector, so a
geography cast to it and back can differ in the last digit. DuckDB 1.5.6 with
its extension `geography` answers:

| Statement | Result |
|---|---|
| `s2_astext(s2_geogfromwkb(` WKB of `LINESTRING(0 0,10 10)` `))` | `LINESTRING (0 0, 10 10.000000000000002)` |

A binding therefore never stores a geography in the form of such a library.

## 6. Types out of binding scope

`numeric`, `box2d` and `box3d` are no class of any object layer.
`numeric` serves the `jsonb` inputs of PostgreSQL alone. A box of a binding is
an `STBox`, which states every box the two PostGIS types state:
`box2d 'BOX(1 1,2 2)'` is `stbox 'STBOX X((1,1),(2,2))'` and
`box3d 'BOX3D(1 1 1,2 2 2)'` is `stbox 'STBOX Z((1,1,1),(2,2,2))'`. MEOS keeps
their functions and MobilityDB the casts between `stbox` and the PostGIS
boxes. The catalog states it on their classes of `typeEncodings`,
`bindingScope: none` on `NumericData`, `GBOX` and `BOX3D`, and
`bindingScope: host` on the six time types, which a binding casts to the time
types of its host.

## 7. The layer a binding writes beside the catalog

A binding's generator projects the catalog. What no MEOS function states, a
binding writes in a thin layer beside the generated code, and that layer
follows the same rules in every binding.

1. **Every error of MEOS reaches the caller in the idiom of its language.**
   A call MEOS refuses, a reader of text, WKB or MF-JSON given input it cannot
   read included, reports the error of MEOS and its message as section 5.9
   states for a cast: Rust answers the `Err` of the error type section 12.3 of
   the [naming specification](meos-naming.md) names, Go the `error` of
   `(value, error)`, and the other languages raise it. No call ends the
   process and no method panics in place of an error. An operator of a
   language that cannot answer an error (Rust's `a - b`) panics, beside the
   checked method that answers the error, as section 12.2 of the naming
   specification states.
2. **The binding initializes MEOS.** A program calls no function of MEOS to
   use a binding. The binding installs its error handler and calls
   `meos_initialize` once for the process before its first call into MEOS.
   A thread needs no call of its own: MEOS builds the collation and takes
   the time zone of a thread on its first call that reads them, as section 3
   of the [caches specification](meos-caches.md) states. A program that
   calls `meos_initialize` itself keeps the handler of the binding, since
   `meos_initialize` keeps the handler a program installs.
3. **A value read from its text is the value written.** The reading of a
   value from a string the language offers (Rust's `FromStr`, a constructor
   from a string in the other languages) reads it through the `<type>_in`
   of its type, so the text section 4 states reads back as the value.
4. **A value moves between threads.** A MEOS value is memory the allocator
   served, tied to no thread, so a binding lets it move to another thread
   (Rust's `Send`). MEOS states no guarantee for two threads calling it on
   one value at once, so no binding declares a value shared between threads
   (Rust's `Sync`).
5. **The object layer answers no pointer.** No method takes or answers a
   pointer the caller frees or reads. A property of a class that a pointer
   would carry is a member of the class: whether a spatial class is
   geodetic is Rust's associated constant `GEODETIC`.
6. **Every method calls MEOS.** A method of the object layer calls the MEOS
   function it projects. No method answers a not-implemented error of the
   binding's own, panics in its place, or computes in the binding; an
   operation MEOS does not state for a type is no method of its class.
7. **A method takes its operand of any subtype.** A method whose MEOS
   function takes a temporal value takes an instant, a sequence or a
   sequence set of the type alike, and Rust takes it by reference
   (`&impl Temporal`), never by value nor through a conversion the caller
   writes.
8. **A class is present where MEOS builds its family.** The classes of a
   family MEOS builds optionally (H3, QUADBIN, S2CELL) are present when the
   MEOS the binding is built against carries the family, and the
   documentation of the binding names, for each such family, the build
   option of MEOS that carries it.
9. **The documentation of a method states its prefix.** The documentation of
   a method whose SQL name carries the letter `e`, `a` or `t` of section 6.3
   of the naming specification states in one line what the letter answers:
   `e` whether the comparison ever holds, `a` whether it always holds, `t`
   the comparison at each instant, as a temporal Boolean. The documentation
   of the binding has a table giving, for each such method, its chapter 18
   SQL name, its readable name and its C name.

## 8. Versioning and stability

| Version | Content |
|---|---|
| v0.1.0 | The closed algebra, the text of a value, the three rules of a cast, the cast of `timestamptz`, the types out of binding scope |
| v0.2.0 | The casts of `timestamp`, `date`, `interval`, `time` and `timetz` |
| v0.3.0 | The width of a discrete span, Go's host types of `time` and `timetz`, the time zone of a thread |
| v0.4.0 | The host types of .NET and JavaScript, the integers of 64 bits of a host whose number holds 2^53 |
| v0.5.0 | The infinities of a host, refused where they enter a value; the error of a cast under any handler |
| v0.6.0 | A value built from a host time by a constructor over the cast, never through the host's text of the time |
| v0.7.0 | A host timestamp counting milliseconds cast through `timestamptz_to_unix_ms` and `unix_ms_to_timestamptz`; the layer a binding writes beside the catalog: errors, initialization, text read back, values moved between threads, no pointer, every method calling MEOS, operands of any subtype, optional families, the documentation of a prefix; `geometry` and `geography` over a host with types of its own and one without |
| v0.8.0 | An array holding a NULL element: refused, except where the element has a meaning |
| v0.9.0 | One rule for a NULL value: an argument answers NULL, a row is skipped, an element of an array is refused; the marks of the catalog where a NULL has a meaning |

A minor version adds what MEOS and the catalog newly guarantee; a major
version changes a rule a binding follows.

## 9. Out of scope

Future: the casts between a geometry and the geometry types of a host's
libraries beyond the rule of section 5.11: which class of which library each
binding offers.

## 10. References

- `doc/specs/meos-finite-values.md`: the numbers a MEOS value holds, which a
  cast to a host number keeps.
- `doc/specs/meos-geodetic-ops.md`: what the operations of a geography answer.
- `doc/specs/meos-srid.md`: the SRID of a value, and values of different SRIDs.
- `doc/specs/meos-wkb-0.9.md`: the binary form a binding reads and writes.

## 11. References to the implementation

The source of truth is the C of MEOS (`meos/src/temporal/span.c` for the
casts of the time types) and the MEOS-API catalog it is parsed into, whose
`typeEncodings` and `bindingScope` every binding generator reads. A
difference between this document and them is filed as an issue of MobilityDB.
