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
 * @brief Structure of the expandable arrays, and functions for callers that
 * have validated their arguments
 */

#ifndef __MEOS_ARRAY_INTERNAL_H__
#define __MEOS_ARRAY_INTERNAL_H__

/* C */
#include <stdbool.h>
#include <stddef.h>
/* MEOS */
#include "meos_array.h"

#define MEOS_ARRAY_INITIAL_SIZE 16

/**
 * @brief Structure of an expandable array
 */
typedef struct MeosArray
{
  size_t capacity;  /**< Total capacity in number of elements */
  size_t count;     /**< Number of elements currently in use */
  size_t elem_size; /**< Size of a single element in bytes */
  bool varlength;   /**< True if elements are pointers; the array does not own
                         the memory they point to */
  void *elems;      /**< Pointer to the array elements */
} MeosArray;

/* MobilityDB exports the functions declared below, as those of
 * meos_internal.h */
#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility push(default)
#endif

extern void meos_array_add_intl(MeosArray *array, void *value);
extern void *meos_array_get_intl(const MeosArray *array, int n);
extern int meos_array_count_intl(const MeosArray *array);

#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility pop
#endif

#endif /* __MEOS_ARRAY_INTERNAL_H__ */
