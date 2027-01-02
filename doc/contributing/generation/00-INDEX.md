<!--
  MobilityDB — Generation of the bindings: index
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Every binding generated from the catalog

The MEOS-API catalog `meos-idl.json` is the one place a MEOS header is parsed, and every binding
is a projection of it. A binding is generated when no per-function, per-type or per-cast code of
it is written by hand: every public function of the catalog is generated or left out by a reason
its generator states. A cast, a type registration or an object-layer class written by hand counts
as left, not as exempt. Code that serves every function alike stays written by hand and is listed
as such: the lifecycle of the library, the runtime that calls a generated function, the
executors and the index modules of an engine. These notes measure each binding against that end state, state the
rule by which a binding chooses what it binds, and hold the pull requests that close the rest.

The names a binding registers are specified in `doc/specs/meos-naming.md` and presented in the
chapter "Portable Queries and Bindings" of the manual; the plan that decides them, MobilityDB #2861,
is closed, and a new decision on a name, an engine or a binding is a row of these notes; the input and output of every type in every engine is the
plan of MobilityDB #3788 (`doc/contributing/io/`).

## The notes

| Note | What it states |
|---|---|
| [Implementation plan](IMPLEMENTATION-PLAN.md) | One part per binding: what is measured, the tasks that generate the rest, and the acceptance of the whole |
| [The MEOS functions every binding binds](BINDINGS.md) | The one rule by which every binding chooses the MEOS functions it binds and the declarations it calls them through, where each binding stands against it, and its pull requests |
| [Lines of code](https://github.com/MobilityDB/.github/blob/main/profile/lines-of-code.md) | The lines of code of MobilityDB, MEOS and every binding, on the organization's page, written by `tools/count_loc.sh` of `MobilityDB/.github`, which each pull request of this plan runs again |

## How much of each binding is generated

The lines of each binding on its default branch on 2027-01-02, by `census.py` of the binding census:
what a generator writes, what is written by hand though the catalog can state it, and the generic code
that serves every function alike or joins the binding to its host. JMEOS, MobilitySpark, MobilityFlink
and MobilityKafka commit no generated file and write their surface in the build. The census does not count
MobilityAPI, a server whose type, operation and box tables its generator writes (Part V).

| Binding | Commit | Generated | By hand | Generic |
|---|---|---|---|---|
| PyMEOS | `fe1f96a8` | 42688 | 0 | 1789 |
| PyMEOS-CFFI | `2f9b8202` | 58522 | 0 | 227 |
| JMEOS | `b68107a9` | written at build | 0 | 261 |
| MEOS.js | `8966ba20` | 92724 | 0 | 1140 |
| MEOS.NET | `7c26aa77` | 114905 | 0 | 56 |
| GoMEOS | `2457133f` | 144220 | 0 | 0 |
| MobilityDuck | `827514e5` | 149045 | 0 | 6604 |
| MobilitySpark | `868a425e` | written at build | 0 | 379 |
| MobilityFlink | `21aedd8c` | written at build | 0 | 1757 |
| MobilityKafka | `224f3684` | written at build | 0 | 496 |
| MobilityNebula | `ba2c66ad` | 414754 | 0 | 2895 |
| meos-rs | `862b69ce` | 30803 | 14164 | 0 |

MobilityDB itself, at `828a30a918` and with its comments: 55,642 lines of SQL of 107,777 and 16,378 lines of C
of 86,731 are written by `tools/codegen/inherited` (Part VIII). MEOS.jl, in progress (Part IX):

| Binding | Measured | Generated | Left out, by the generator's reasons | Written by hand | Refresh from MobilityDB master |
|---|---|---|---|---|---|
| MEOS.jl | MEOS.jl #1, 2027-01-02, MobilityDB `467571cc44` | 5583 functions of 25 headers, 94 structs, 15 enums, 51 constants | none of the function layer | the lifecycle and the messages, generic; no object layer yet (Part IX) | the daily `meos-surface-refresh.yml`, opening a pull request on drift |
