<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — A New Binding
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# A New Binding — Method Specification

| | |
|---|---|
| Version | v1.1.0 |
| Scope | How a binding of MEOS for a programming language is built: what the language needs, what the generator reads, the steps and the test that ends each of them |
| Reference | The MEOS catalog `meos-idl.json` of [MEOS-API](https://github.com/MobilityDB/MEOS-API) (`run.py`, `provision-meos.sh`, `refresh-binding.sh`), `meos/include/meos.h` (`meos_initialize`, `meos_initialize_error_handler`, `meos_initialize_allocator`, `meos_errno`, `meos_errno_reset`, `meos_set_spatial_ref_sys_csv`) |

## 1. Scope and intent

A binding is a program generated from the MEOS catalog, and a few lines written
by hand that the catalog cannot state. This document gives the method: what to
check before starting, the rules of the generator, the steps in their order, and
for each step the test that says it is done. It is prescriptive.

Two other documents state what the result answers, and this one does not repeat
them: [the algebra of a binding](meos-bindings-algebra.md), for the values, the
conversions and the errors, and [the naming specification](meos-naming.md), for
the names. The manual presents the same method in its chapter on portable
queries.

## 2. Notation

The *catalog* is the file `meos-idl.json`. A name in code font, as
`shape.outParams`, is a field of it, read on the entry of a function unless the
text names another place. The *function layer* has one function per function of
MEOS, and the *object layer* has one class per type. The *gap list* is the file
of the binding that names every function it leaves out, with the reason.

## 3. What the language needs

| Need | Why | Without it |
|---|---|---|
| A call to a C library | Every result is computed by MEOS | A module in C, generated as the rest, makes the calls |
| An integer of 64 bits | A `bigint`, a `timestamptz` in microseconds and a cell of H3, QUADBIN or S2 fill 64 bits | The binding cannot be exact: a floating-point number holds the integers up to 2^53 alone |
| A release hook: a destructor, a finalizer or a scope | A value of MEOS is memory outside the language | The program would free each value, which section 7 of the algebra rules out |
| A function C can call | MEOS reports an error through a handler | `meos_initialize_noexit_error_handler` installs a handler of MEOS that returns, and the binding reads `meos_errno` after each call |

A language that reaches one of the existing bindings needs none of its own:
Kotlin and Scala call JMEOS, F# and Visual Basic call MEOS.NET, and TypeScript
calls MEOS.js.

## 4. The rules of the generator

1. **The catalog is the one source.** The generator reads no header and no
   symbol of the library, and holds no list of functions, types, headers or
   families. What the catalog lacks is added to MEOS or to the catalog, where
   every binding reads it.
2. **Every public function of a family is bound.** `api` is `public` for the
   functions a user calls. An entry with `vendored` true stays out. The function
   layer can bind the functions whose `api` is `internal`; the object layer
   never does.
3. **The library and the catalog come from one commit.** `sourceCommit` states
   it. A signature read at one commit and called in the library of another
   passes the wrong arguments, without an error.
4. **No name is chosen.** A name is the one of the catalog, in the casing of the
   language.
5. **What is left out is written down.** The generator stops when a function is
   neither bound nor in the gap list, and when the gap list names a function it
   binds.

## 5. What the generator reads

| Part of the binding | Fields of the catalog |
|---|---|
| The call | `name`, `params`, `returnType`, each type in its `canonical` spelling; `structs`, `enums` and `typedefs` for the types they name |
| The families of a build | `families`, and `family` on each entry |
| The memory of a result | `ownership` (`caller` or `borrowed`) and `release`; `releasedBy` where a call frees an argument |
| The arguments MEOS fills | `shape.outParams`, `shape.outputArrays` |
| The arrays | `shape.arrayReturn` and `shape.inputArrays`, each with its `element` and its `lengthFrom` |
| No answer | `shape.noAnswerTest`, the comparison that tells an answer from its absence |
| NULL | `shape.nullable` and `nullableElements` |
| The SQL signatures | `sqlfn`, and `sqlSignatures` with `args`, `ret`, `argDefaults`, `boundArgs` and `columns` |
| The composed functions | `compositions`, a SQL function made of others: the `casts` of each of its `operands`, the function it is a `call` of, and the argument it may `restore` |
| NULL in an array | `arrayShape` of a signature, whose `nullElement` is the value an element holds for NULL |
| The operators | `sqlop`, and `operators` of a class |
| The classes | `objectModel.classes`, `objectModel.lattice` for their ancestors, `objectModel.companions` for the sets, the spans and the boxes |
| The methods | the `methods` of a class: `function`, `ooName`, `readableName`; one with `ooExclude` true is no method |
| The aggregates | `aggregates`, with the function of each step and `altSqlName` |
| The enumerations | `enums`, whose `text` names the functions from and to the SQL word |
| The errors | `objectModel.errors`, the exception of each code |
| Text and binary | `typeEncodings`, the readers and the writers of each type |
| The types of the language | `bindingScope` of `typeEncodings`: `host` for a type converted to one of the language, `none` for a type without a class |

The C type of an argument does not tell its class: a `Temporal` is a value of any
temporal type. The `args` of the signatures do, so they type every argument of a
method, and tell which of them is the value of the class. `tpose(tgeompoint,
tfloat)` constructs a `tpose` and takes none.

A function is called on the types its signatures state, and on no other.
`eIntersects(tpose, geometry)` is no signature of `eintersects_tgeo_geo`, which
refuses a `tpose`, but a composition that casts the pose to its point first. One
function reads the bytes of every set, span or temporal value, so the reader of
a class compares the class of the value it reads with its own.

Every SQL function of MobilityDB a user calls is in the catalog. The ones it
leaves out serve PostgreSQL alone, as the procedure of an operator, a trigger or
an estimate of the planner. [The naming specification](meos-naming.md) gives
their classes in section 5.6. A binding neither binds them nor lists them as
gaps.

## 6. The steps

Each step rests on the one before it, and its test passes before the next begins.

| Step | Work | It is done when |
|---|---|---|
| 1. Library and catalog | `provision-meos.sh --mdb-src <checkout> --build-libmeos` of MEOS-API builds both from one checkout of MobilityDB | a program of the language loads the library, calls `meos_initialize` and reads `meos_version` |
| 2. Function layer | The generator maps each C type the catalog names to a type of the language and writes one function per function of MEOS | every public function is bound or is in the gap list, and the types without a mapping are listed |
| 3. Runtime | The lines of section 7: the start of MEOS, the error handler, the error number, the reference systems | a text MEOS cannot read raises the error of the language and the process goes on; an error on one thread is not seen on another |
| 4. Memory and answers | The release of a result, the arguments MEOS fills, the arrays, no answer and NULL | a million calls of a function leave the memory of the process where it was, without a request to collect; a function without an answer gives the absence of the language, never a number |
| 5. Object layer | The classes, their methods, the overloads, the operators, the aggregates, the enumerations and the errors, by the naming specification | every method of `objectModel.classes` without `ooExclude` is generated or is in the gap list |
| 6. Values of the language | The conversions of the time types, by the functions section 5 of the algebra gives | each table of that section gives its answers in the language, its errors included |
| 7. Tests | The tests of section 8 | they pass over every family, and none is skipped |
| 8. Continuous integration | The workflows of section 9 | a change of the generated files by hand fails the build |
| 9. Package and documents | The files of section 10 | a program on a machine without MEOS installs the package, reads a trip and transforms it to another SRID |
| 10. Examples | The repository `<binding>-Examples`, of section 10.1 | each program prints what the C program it ports prints, on every pull request and every day |
| 11. The lists of the bindings | The places of section 10.2 | a reader of each of them finds the binding and its examples |

Step 5 covers the composed functions too: every entry of `compositions` is
generated or is in the gap list.

Steps 1 to 4 carry the risk of a new language, and a small set of functions shows
it early: `tgeompoint_in`, `tspatial_as_text`, `tpoint_speed` and
`temporal_num_instants` use a text, a class, a temporal answer and a number. Once they pass,
steps 2 and 5 are the same work for ten functions and for all of them.

## 7. The lines written by hand

Section 7 of [the algebra](meos-bindings-algebra.md) gives the rules. Six
points fail silently when they are missed:

- **The handler.** The default handler ends the process. The binding installs
  its own, with `meos_initialize_error_handler`, before its first call. It
  receives the warnings too: a level below `MEOS_ERROR` accompanies an answer
  and raises nothing.
- **The error number.** It belongs to the thread and keeps its value. The
  binding clears it with `meos_errno_reset`, calls, and reads `meos_errno` on
  the same thread. A language that moves its tasks between threads holds the
  task on its thread for these three calls.
- **An exception never crosses C.** The handler records the message and returns;
  the error is raised once the call of MEOS has returned.
- **The reference systems.** MEOS reads an SRID from `spatial_ref_sys.csv`. A
  package that carries the library carries the file, and gives its path with
  `meos_set_spatial_ref_sys_csv`.
- **The memory the collector does not see.** A garbage collector counts its own
  objects. A value of MEOS is a few bytes to it, whatever its size, so it waits
  while the memory of the process grows. The binding gives MEOS the counted
  allocator of the language, with `meos_initialize_allocator` before
  `meos_initialize`, or tells the collector the size of what it holds.
- **The block a call frees.** An argument the catalog states as `freed` or
  `replaced` (`params[].ownership`) is a block of MEOS, and never a copy of the
  binding. The binding gives it up once the call has returned, and refuses to
  use it again.

[The memory specification](meos-memory.md) states which function frees each
result. A release hook that runs on another thread is allowed, since a value
belongs to none.

## 8. The tests

The answers of MobilityDB are the reference, never those of the binding.

| Test | What it reads |
|---|---|
| The text of each type | A value read from its text and written again, for every class |
| The examples of the manual | The statement of an example called in the language, with the answer the manual prints |
| The type of a value read | The bytes of a value of one class, refused by the reader of another |
| The errors | One refused call per class of error, its exception and its message |
| The absence of an answer | A restriction to a time the value does not have |
| The 64-bit integers | `9223372036854775806`, the largest value of a `tbigint`, read back without a change, and `9223372036854775807` refused |
| The threads | Calls from several threads, some of them refused |
| The memory | A loop of calls, for a value, an array and a text, without a request to collect |

## 9. Continuous integration

- Each run derives the catalog and the library with the action `provision-meos`
  of MEOS-API. The binding commits neither, and records the commit of MobilityDB
  its generated files come from.
- A step generates the files again and compares them with the committed ones.
- A scheduled run does the same over the latest MobilityDB, with the action
  `refresh-binding` of MEOS-API, and proposes the difference.
- The actions `check-tree-hygiene` and `check-test-outcome` of MEOS-API refuse a
  committed library or catalog, and a run that skips a test or runs fewer of them.
- The binding carries `refresh.conf`, which names its generator and its
  build, so that one command refreshes it on the machine of a developer.

## 10. The files of a binding

| File | Content |
|---|---|
| The generator | The one program that writes both layers |
| The generated files | Marked as generated, never edited |
| The runtime | The lines of section 7 |
| `refresh.conf` | The commands that generate, build and test |
| The gap list | Each function left out, with its reason |
| `GENERATION.md` | How the binding meets each rule of section 4 |
| `README.md` | How to install the package, a first program, and the options of MEOS its families need |

### 10.1. The examples

The examples of a binding are a repository of their own, named after it:
`PyMEOS-Examples`, `GoMEOS-Examples`, `MEOS.jl-Examples`. The repository of the
binding holds none. It has:

- One program for each C program of the tutorial in `meos/examples`, under the
  same name, with the same input and the same output.
- A tool that runs each program beside its C program and compares what they
  print, those that write to a database included.
- A workflow that runs the tool over the latest MobilityDB and the latest
  binding, on every pull request and every day.
- Notebooks that read, compute and show trips, where the language has a kernel
  of Jupyter.

### 10.2. The lists of the bindings

A binding is found where the others are listed:

| Place | What names the binding |
|---|---|
| The page of the organization, `profile/README.md` of `MobilityDB/.github` | The list of the language bindings with their examples, the bindings generated from the catalog, and the table of where to start |
| The figure of that page, `profile/images/mobilitydb_ecosystem.svg` | A box, and the description of the figure |
| The count of the lines of code, `tools/count_loc.sh` of the same repository | The group of the language bindings |
| [libmeos.org](https://libmeos.org), the repository `libmeos-website` | A page in `content/bindings`, the tables and the diagrams of the bindings, and the menu |
| `README.md` and `GENERATION.md` of MEOS-API | The list of the language bindings and the chain of the generation |
| Section 14 of this document | The bindings generated by this method |

## 11. Versioning and stability

The rules of section 4 and the order of section 6 are stable. A field the catalog
gains extends section 5. The document keeps its version between releases of MEOS
and takes the version of the MEOS release it is published with.

## 12. Out of scope

- The SQL engines: an engine registers the SQL signatures of the catalog, and the
  manual states what each one adds.
- The publication of a package in the registry of its language.

## 13. References

- [The algebra of a binding](meos-bindings-algebra.md): the values, the
  conversions, NULL and the errors.
- [The naming specification](meos-naming.md): the names of the two layers.
- [The memory specification](meos-memory.md): who frees a result.
- [The caches specification](meos-caches.md): what MEOS keeps for each thread.
- `GENERATION.md` of MEOS-API: how the catalog is produced.

## 14. Consumers

PyMEOS with PyMEOS-CFFI, JMEOS, GoMEOS, MEOS.NET and MEOS.js are generated by this
method, and meos-rs follows its names. Each describes its generator in its
`GENERATION.md`. The closest one to start from depends on the language: JMEOS and
MEOS.NET where a method is chosen from the types of its arguments, PyMEOS and
MEOS.js where it is chosen when the program runs, and GoMEOS where an error is an
answer.

MEOS.jl is built by the steps of section 6, one pull request for each. It is the one to
start from where a function is chosen from the types of all its arguments.

## 15. References to the implementation

The source of truth is the catalog and the C of MEOS it is parsed from. A
difference between this document and them is filed as an issue of MobilityDB.
