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
 * @brief Memory allocation of MEOS and of the libraries vendored in it
 */

#ifndef __MEOS_ALLOC_INTERNAL_H__
#define __MEOS_ALLOC_INTERNAL_H__

/* C */
#include <stddef.h>
/* MEOS */
#include "meos_alloc.h"

extern void *meos_alloc(size_t size);
extern void *meos_alloc0(size_t size);
extern void *meos_alloc_noexit(size_t size);
extern void *meos_realloc(void *ptr, size_t size);

/**
 * @brief Place that memory is allocated in, which decides how long it lives
 * @details In MobilityDB this is a memory context of the server. The MEOS
 * library has none and uses `NULL`
 */
typedef struct MeosMemory MeosMemory;

/* Definition of the functions that manage these places */
typedef MeosMemory *(*meos_memory_create_fn)(const char *name);
typedef MeosMemory *(*meos_memory_aggregate_fn)(void);
typedef MeosMemory *(*meos_memory_switch_fn)(MeosMemory *memory);

extern void meos_initialize_memory(meos_memory_create_fn create_fn,
  meos_memory_aggregate_fn aggregate_fn, meos_memory_switch_fn switch_fn);
extern MeosMemory *meos_memory_create(const char *name);
extern MeosMemory *meos_memory_aggregate(void);
extern MeosMemory *meos_memory_switch(MeosMemory *memory);

#endif /* __MEOS_ALLOC_INTERNAL_H__ */
