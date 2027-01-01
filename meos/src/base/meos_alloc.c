/*****************************************************************************
 *
 * This MobilityDB code is provided under The PostgreSQL License.
 * Copyright (c) 2016-2026, Université libre de Bruxelles and MobilityDB
 * contributors
 *
 * MobilityDB includes portions of PostGIS version 3 source code released
 * under the GNU General Public License (GPLv2 or later).
 * Copyright (c) 2001-2026, PostGIS contributors
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose, without fee, and without a written
 * agreement is hereby granted, provided that the above copyright notice and
 * this paragraph and the following two paragraphs appear in all copies.
 *
 * IN NO EVENT SHALL UNIVERSITE LIBRE DE BRUXELLES BE LIABLE TO ANY PARTY FOR
 * DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES, INCLUDING
 * LOST PROFITS, ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION,
 * EVEN IF UNIVERSITE LIBRE DE BRUXELLES HAS BEEN ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 *
 * UNIVERSITE LIBRE DE BRUXELLES SPECIFICALLY DISCLAIMS ANY WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY
 * AND FITNESS FOR A PARTICULAR PURPOSE. THE SOFTWARE PROVIDED HEREUNDER IS ON
 * AN "AS IS" BASIS, AND UNIVERSITE LIBRE DE BRUXELLES HAS NO OBLIGATIONS TO
 * PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
 *
 *****************************************************************************/

/**
 * @file
 * @brief Memory allocation of the MEOS library
 * @details MEOS allocates its working memory with three functions, which
 * #meos_initialize_allocator() sets.
 * - By default they are those of the C library. A program may set its own, to
 *   account for the memory or to limit it.
 * - MobilityDB sets palloc(), repalloc(), and pfree() of the server
 *   (mobilitydb/src/temporal/meos_handlers.c), so the memory belongs to the
 *   current memory context.
 *
 * Most of the code calls palloc() and pfree(). In the MEOS library these call
 * the functions of this file (pgtypes/common/fe_memutils.c), and in MobilityDB
 * the functions of this file call them. So in both, memory allocated with one
 * can be freed with the other.
 *
 * In the MEOS library, memory lives until it is freed. In MobilityDB the server
 * frees it with its memory context, often at the end of a row. Code that keeps
 * memory for longer switches to the place where it must live, and back:
 *
 *   MeosMemory *previous = meos_memory_switch(memory);
 *   ... allocate ...
 *   meos_memory_switch(previous);
 *
 * A cache creates its own place with #meos_memory_create(). The state of an
 * aggregate function lives in #meos_memory_aggregate().
 *
 * In the MEOS library, liblwgeom allocates with palloc(), repalloc() and pfree()
 * (#meos_initialize), so the geometries it builds come from the same allocator.
 * A string MEOS frees with pfree() or returns to its caller is copied with
 * pstrdup(), never strdup(). The settings that last as long as the program, the
 * paths of the data files, come from malloc() and go back with free(), as the
 * tables of the C library's locale that PostgreSQL keeps do.
 */

/* C */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* MEOS */
#include "meos_alloc.h"
#include "base/meos_alloc_internal.h"

/*****************************************************************************
 * Setting the allocator
 *****************************************************************************/

/** @brief Global variables that keep the functions of the allocator */
static meos_malloc_fn MEOS_MALLOC = &malloc;
static meos_realloc_fn MEOS_REALLOC = &realloc;
static meos_free_fn MEOS_FREE = &free;

/**
 * @ingroup meos_setup
 * @brief Install the memory allocator hooks used by MEOS
 * @details A program installs its allocator before #meos_initialize and keeps
 * it until after #meos_finalize, so that every block MEOS holds, its caches
 * included, comes from that allocator and goes back to it, and every value MEOS
 * returns is freed by #meos_free. A null function is the one of the C library.
 * @param[in] malloc_fn Function allocating memory
 * @param[in] realloc_fn Function resizing memory, which allocates for a null
 * pointer
 * @param[in] free_fn Function freeing memory, which does nothing for a null
 * pointer
 */
void
meos_initialize_allocator(meos_malloc_fn malloc_fn, meos_realloc_fn realloc_fn,
  meos_free_fn free_fn)
{
  /* Publish with release semantics so a thread that acquire-loads a hook on
   * the allocation path sees a fully-published value; a NULL argument resets
   * that hook to the libc default. Mirror of meos_initialize_error_handler. */
  __atomic_store_n(&MEOS_MALLOC, malloc_fn ? malloc_fn : &malloc,
    __ATOMIC_RELEASE);
  __atomic_store_n(&MEOS_REALLOC, realloc_fn ? realloc_fn : &realloc,
    __ATOMIC_RELEASE);
  __atomic_store_n(&MEOS_FREE, free_fn ? free_fn : &free, __ATOMIC_RELEASE);
  return;
}

/*****************************************************************************
 * Allocating memory
 *****************************************************************************/

/**
 * @brief Return the memory, or end the program when there is none
 * @details The caller cannot go on without the memory, and an error handler
 * may return. The functions of the server never return a null pointer: they
 * raise the error themselves.
 */
static void *
alloc_result(void *ptr)
{
  if (! ptr)
  {
    fprintf(stderr, "out of memory\n");
    exit(EXIT_FAILURE);
  }
  return ptr;
}

/**
 * @brief Allocate memory, or return NULL when there is none
 * @param[in] size Number of bytes. A size of 0 allocates one byte, since
 * malloc(0) may return NULL
 */
void *
meos_alloc_noexit(size_t size)
{
  meos_malloc_fn malloc_fn = __atomic_load_n(&MEOS_MALLOC, __ATOMIC_ACQUIRE);
  return malloc_fn(size ? size : 1);
}

/**
 * @brief Allocate memory
 * @param[in] size Number of bytes, which may be 0
 */
void *
meos_alloc(size_t size)
{
  return alloc_result(meos_alloc_noexit(size));
}

/**
 * @brief Allocate memory and set it to 0
 * @param[in] size Number of bytes, which may be 0
 */
void *
meos_alloc0(size_t size)
{
  void *result = meos_alloc(size);
  memset(result, 0, size);
  return result;
}

/**
 * @brief Change the size of allocated memory, which may move
 * @param[in] ptr Memory to enlarge or to shrink. NULL allocates new memory
 * @param[in] size New number of bytes
 */
void *
meos_realloc(void *ptr, size_t size)
{
  /* repalloc() of the server does not take a null pointer */
  if (! ptr)
    return meos_alloc(size);
  meos_realloc_fn realloc_fn = __atomic_load_n(&MEOS_REALLOC, __ATOMIC_ACQUIRE);
  return alloc_result(realloc_fn(ptr, size));
}

/**
 * @ingroup meos_setup
 * @brief Free memory that MEOS allocated
 * @details A value, string or array that a MEOS function returns to its
 * caller is freed with this function, which calls the free function of the
 * allocator installed by #meos_initialize_allocator
 * @param[in] ptr Memory to free, where NULL does nothing @nullable @freed
 */
void
meos_free(void *ptr)
{
  /* pfree() of the server does not take a null pointer */
  if (! ptr)
    return;
  meos_free_fn free_fn = __atomic_load_n(&MEOS_FREE, __ATOMIC_ACQUIRE);
  free_fn(ptr);
  return;
}

/*****************************************************************************
 * Where the memory lives
 *****************************************************************************/

/** @brief Global variables that keep the functions, NULL in the MEOS library */
static meos_memory_create_fn MEOS_MEMORY_CREATE = NULL;
static meos_memory_aggregate_fn MEOS_MEMORY_AGGREGATE = NULL;
static meos_memory_switch_fn MEOS_MEMORY_SWITCH = NULL;

/**
 * @brief Install the functions that manage where the memory lives
 */
void
meos_initialize_memory(meos_memory_create_fn create_fn,
  meos_memory_aggregate_fn aggregate_fn, meos_memory_switch_fn switch_fn)
{
  __atomic_store_n(&MEOS_MEMORY_CREATE, create_fn, __ATOMIC_RELEASE);
  __atomic_store_n(&MEOS_MEMORY_AGGREGATE, aggregate_fn, __ATOMIC_RELEASE);
  __atomic_store_n(&MEOS_MEMORY_SWITCH, switch_fn, __ATOMIC_RELEASE);
  return;
}

/**
 * @brief Create a place for memory that lives as long as the session
 * @param[in] name Name that the server shows for it, a constant string
 * @return `NULL` in the MEOS library
 */
MeosMemory *
meos_memory_create(const char *name)
{
  meos_memory_create_fn create_fn =
    __atomic_load_n(&MEOS_MEMORY_CREATE, __ATOMIC_ACQUIRE);
  return create_fn ? create_fn(name) : NULL;
}

/**
 * @brief Return the place for the state of the aggregate function that runs
 * @return `NULL` in the MEOS library
 */
MeosMemory *
meos_memory_aggregate(void)
{
  meos_memory_aggregate_fn aggregate_fn =
    __atomic_load_n(&MEOS_MEMORY_AGGREGATE, __ATOMIC_ACQUIRE);
  return aggregate_fn ? aggregate_fn() : NULL;
}

/**
 * @brief Allocate the memory in another place from now on
 * @details Every way out of the calling function must switch back, or all that
 * is allocated later lives as long
 * @param[in] memory Place to allocate in. `NULL` changes nothing @nullable
 * @return Place used before, to switch back to. `NULL` in the MEOS library
 */
MeosMemory *
meos_memory_switch(MeosMemory *memory)
{
  meos_memory_switch_fn switch_fn =
    __atomic_load_n(&MEOS_MEMORY_SWITCH, __ATOMIC_ACQUIRE);
  return memory && switch_fn ? switch_fn(memory) : NULL;
}

/*****************************************************************************/
