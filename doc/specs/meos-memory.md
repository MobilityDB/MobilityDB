<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Memory
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Memory — Ownership Specification

| | |
|---|---|
| Version | v1.0.0 |
| Scope | The allocator that serves the memory MEOS allocates, the function that frees what MEOS returns, and the rules a program, a binding and the code of MEOS follow |
| Reference | `meos/include/meos_alloc.h` (`meos_initialize_allocator`, `meos_free`), `meos/src/base/meos_alloc.c`, `meos/src/temporal/meos.c` (`meos_initialize`), `meos/test/allocator_test.c` |

## 1. Scope and intent

MEOS allocates the values, strings, byte buffers and arrays it returns, the
geometries liblwgeom builds for it, and the caches it keeps between two calls.
A program may give MEOS its own allocator, to account for that memory or to
bound it. This document states which allocator serves each block, which
function frees it, and in which order a program installs its allocator. It is
prescriptive: a function added to MEOS, and a binding, follow the same rules.

## 2. Notation

*The allocator* is the three functions `meos_initialize_allocator` installs:
the function allocating memory, the function resizing it and the function
freeing it. A null function stands for the one of the C library, and a program
that installs none uses `malloc`, `realloc` and `free`.

*Served by the allocator* means allocated through its allocating or resizing
function. In the code of MEOS these are reached by `palloc`, `palloc0`,
`repalloc`, `pstrdup` and `pfree` (`pgtypes/common/fe_memutils.c`), and by
`meos_alloc` and `meos_realloc` (`meos/src/base/meos_alloc.c`).

*The C library* means `malloc`, `calloc`, `realloc`, `strdup` and `free`
called directly, which the allocator does not see.

## 3. The rules

1. **One allocator for the process, installed before `meos_initialize`.** A
   program installs its allocator with `meos_initialize_allocator` before it
   calls `meos_initialize`, and keeps it until after `meos_finalize`.
   `meos_initialize` keeps the allocator it finds. The caches
   `meos_initialize` and later calls build are then served by the allocator
   and freed by it in `meos_finalize`, which gives back every byte the
   allocator served for MEOS.
2. **Every result is served by the allocator and freed by `meos_free`.** A
   value, string, byte buffer or array a MEOS function returns to its caller
   is served by the allocator. The caller frees it with `meos_free`, which
   calls the freeing function of the allocator, or with the function that
   releases its type when MEOS states one (`rtree_free`, `skiplist_free`,
   `geomval_arr_free` with its count). A caller never frees a result with the
   `free` of the C library: under an installed allocator, that `free`
   receives a block it did not allocate.
3. **The libraries MEOS bundles allocate with the allocator, or behind a
   copy.** `meos_initialize` gives liblwgeom, and the point cloud library
   (`meos_initialize_pointcloud`), `palloc`, `repalloc` and `pfree` as their
   allocators, as the PostgreSQL extension does in `mobilitydb_init`. The
   geometries and patches they build, which MEOS returns or frees, are then
   served by the allocator. The raster core keeps its own allocator
   (`meos_initialize_raster`): MEOS frees what it allocates with `rtdealloc`
   or its destroy functions, and returns a copy the allocator serves.
4. **A block a program hands to MEOS comes from the allocator.** An argument
   a call frees (`@freed`, such as the state of an aggregate) or replaces
   (`@param[in,out]` with a result of the same type), and a value a skip list
   takes over, is a block the allocator served: a result of MEOS, or a block
   the program allocated with the allocating function it installed.
   `@freed{expand}` states an argument the call frees where its bool argument
   `expand` is true.
   `meos_alloc`, which `meos_internal.h` declares, allocates such a block
   with the allocating function installed, the one of the C library when
   the program installs none. The new value a merge function of a skip list
   returns is such a block, since the list frees it.
5. **The settings of the program come from the C library.** The paths of the
   data files (`meos_set_spatial_ref_sys_csv`, `meos_set_ways_csv`,
   `meos_set_pointcloud_schemas_xml`) and the tables PostgreSQL keeps of the
   locale of the C library are allocated with `malloc` or `strdup` and freed
   with `free`, so they do not depend on the allocator. No such block is
   returned to a caller or freed with `pfree`.
6. **The code of MEOS pairs each allocation with its free.** A block MEOS
   frees with `pfree`, or returns to its caller, is allocated with `palloc`,
   `palloc0`, `repalloc` or `pstrdup`, never with `malloc`, `calloc` or
   `strdup`. A block allocated with the C library is freed with `free`.

## 4. The order of the calls

A program giving MEOS its own allocator calls, in this order:

```c
meos_initialize_allocator(my_malloc, my_realloc, my_free);
meos_initialize();
/* ... calls of MEOS, each result freed with meos_free ... */
meos_finalize();
```

The PostgreSQL extension installs `palloc`, `repalloc` and `pfree` of the
server (`mobilitydb/src/temporal/meos_handlers.c`), so the memory of a call
belongs to the current memory context of the server.

## 5. Bindings

A binding frees every block MEOS returns by the release the catalog states for
the result (`release` in the catalog of MEOS-API, [the API draft](meos-api-0.1-draft.md)
§4 and §5): `meos_free`, or the function releasing its type. It copies a
string or a byte buffer into a value of its language and then frees the block
by that release. A block the binding allocates itself, such as a string it
passes as an argument, is freed by the function that allocated it.

## 6. The program holding the rules

`meos/test/allocator_test.c` installs, before `meos_initialize`, an allocator
that knows every block it serves. Each case frees its results with
`meos_free` and checks that the allocator served them, freed no block it did
not serve and got back every byte: a temporal value, the geometries
liblwgeom builds, the text of a 3D box, a named time zone and a
transformation. After `meos_finalize`, the allocator holds no byte it served
over the whole program.

## 7. Versioning and stability

A rule added or changed bumps the minor version; a rule removed bumps the
major version.

## 8. Out of scope

The memory a PostgreSQL server frees with its memory contexts, which the
server manages ([Caches](meos-caches.md) states the contexts that outlive a
call), and the memory the libraries MEOS calls allocate for themselves and
free themselves, such as the contexts of PROJ and GEOS.

## 9. References

- `meos/include/meos_alloc.h`: `meos_initialize_allocator` and `meos_free`.
- `meos/src/base/meos_alloc.c`: the allocator and the functions reaching it.
- `meos/include/base/meos_alloc_internal.h`: `meos_alloc`, `meos_alloc0` and
  `meos_realloc`, which the installed `meos_internal.h` carries.
- `meos/src/temporal/meos.c`: `meos_initialize`, which gives liblwgeom its
  allocators.
- `pgtypes/common/fe_memutils.c`: `palloc`, `pstrdup` and `pfree` in the MEOS
  library.
- [Caches](meos-caches.md): the caches `meos_finalize` frees.
- [API draft](meos-api-0.1-draft.md): the `ownership`, `releasedBy` and
  `release` fields of the catalog.

## 10. Consumers

Every program linking MEOS, the bindings that generate their release of a
result from the catalog (PyMEOS-CFFI, JMEOS, MEOS.NET, MEOS.js, GoMEOS,
meos-rs, MobilityDuck, MobilityNebula), and the PostgreSQL extension.

## 11. References to the implementation

The source files above are authoritative. A block served by one allocator and
freed by another is a defect of MEOS; report it with the program that shows
it.
