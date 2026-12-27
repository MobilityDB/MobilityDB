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
 * @brief Setting the functions MEOS allocates its memory with
 */

#ifndef __MEOS_ALLOC_H__
#define __MEOS_ALLOC_H__

/* C */
#include <stddef.h>

/* Definition of the optional allocator hook functions. When installed, MEOS
 * routes its working-memory allocations through these hooks so that an
 * embedder can account for and bound them with its own memory manager. They
 * are plain C function pointers so that JNR/cffi/cgo closures can implement
 * them, exactly like error_handler_fn. */
typedef void *(*meos_malloc_fn)(size_t size);
typedef void *(*meos_realloc_fn)(void *ptr, size_t size);
typedef void  (*meos_free_fn)(void *ptr);

extern void meos_initialize_allocator(meos_malloc_fn malloc_fn,
  meos_realloc_fn realloc_fn, meos_free_fn free_fn);
extern void meos_free(void *ptr);

#endif /* __MEOS_ALLOC_H__ */
