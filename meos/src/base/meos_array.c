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
 * @brief Functions for expandable arrays
 */

/* C */
#include <assert.h>
#include <string.h>
/* MEOS */
#include "meos_array.h"
#include "meos_error.h"
#include "base/meos_alloc_internal.h"
#include "base/meos_array_internal.h"
#include "base/meos_ensure.h"

/*****************************************************************************
 * Helper functions
 *****************************************************************************/

/**
 * @brief Get the address of the n-th slot of the array
 */
static inline void *
array_slot(const MeosArray *array, int n)
{
  return (char *) array->elems + ((size_t)n * array->elem_size);
}

/*****************************************************************************
 * Public functions
 *****************************************************************************/

/**
 * @ingroup meos_misc
 * @brief Create an expandable array
 * @details The array is initialized with a fixed number of elements but
 * expands automatically when full. Use a positive @p elem_size for
 * fixed-size elements (e.g., `sizeof(int)`), or a negative value to store
 * variable-length pointers (the array stores the pointers, not the data
 * they point to).
 * @param[in] elem_size Size of a single element in bytes, or negative for
 * variable-length pointer storage
 * @return New array
 * @errval NULL
 */
MeosArray *
meos_array_create(int elem_size)
{
  MeosArray *array = meos_alloc0(sizeof(MeosArray));
  array->capacity = MEOS_ARRAY_INITIAL_SIZE;
  array->count = 0;
  if (elem_size < 0)
  {
    array->varlength = true;
    array->elem_size = sizeof(void *);
  }
  else
  {
    array->varlength = false;
    /* Use the requested element size directly as the slot stride. sizeof(T) is
     * always a multiple of the type's alignment and the base buffer is
     * MAXALIGN'd, so every slot stays properly aligned. Rounding the element
     * size up with MAXALIGN instead would inflate a sub-MAXALIGN element (e.g.
     * sizeof(int) 4 -> 8); meos_array_add would then memcpy that many bytes
     * from a caller value only elem_size bytes wide -- an out-of-bounds read
     * (e.g. the int ids collected in temporal_rtree.c node_search). */
    array->elem_size = (size_t) elem_size;
  }
  /* The slots are not zeroed: #meos_array_add writes a slot in full before
   * it raises the count, #meos_array_get refuses an index at or above the
   * count, and the growth path reallocates without zeroing, so a slot beyond
   * the count is already uninitialised once the array has grown once. Zeroing
   * the initial buffer writes bytes no reader ever observes, and the buffer is
   * MEOS_ARRAY_INITIAL_SIZE slots wide whatever the caller goes on to store */
  array->elems = meos_alloc(array->elem_size * array->capacity);
  return array;
}

/**
 * @ingroup meos_misc
 * @brief Destroy the array, freeing its internal storage
 * @details For varlength arrays, the caller is responsible for freeing the
 * stored pointers before calling this function. Use #meos_array_destroy_free
 * to have the array free the stored pointers automatically.
 * @param[in] array Array @nullable @freed
 */
void
meos_array_destroy(MeosArray *array)
{
  if (! array)
    return;
  meos_free(array->elems);
  meos_free(array);
}

/**
 * @ingroup meos_misc
 * @brief Destroy a varlength array, freeing both the stored pointers and the
 * internal storage
 * @details This is equivalent to calling #meos_array_reset_free followed by
 * #meos_array_destroy. For fixed-size arrays, this is identical to
 * #meos_array_destroy.
 * @param[in] array Array @nullable @freed
 */
void
meos_array_destroy_free(MeosArray *array)
{
  if (! array)
    return;
  meos_array_reset_free(array);
  meos_free(array->elems);
  meos_free(array);
}

/**
 * @ingroup meos_internal_misc
 * @brief Add a value to the array, for a caller that has made the array and,
 * for a fixed-size array, holds the value
 * @details The write #meos_array_add makes once it has tested its arguments,
 * for the callers inside MEOS that fill an array they created
 * @param[in] array Array
 * @param[in] value Pointer to the value to add, not null for a fixed-size
 * array. For fixed-size arrays, the value is copied. For varlength arrays, the
 * pointer itself is stored.
 */
void
meos_array_add_intl(MeosArray *array, void *value)
{
  assert(array); assert(array->varlength || value);
  /* Enlarge the values array if necessary */
  if (array->count >= array->capacity)
  {
    array->capacity *= 2;
    array->elems = meos_realloc(array->elems,
      array->capacity * array->elem_size);
  }
  /* Store the value */
  char *dest = array_slot(array, array->count);
  if (array->varlength)
  {
    /* Store the pointer itself */
    *(void **) dest = value;
  }
  else
  {
    /* Copy the value */
    memcpy(dest, value, array->elem_size);
  }
  array->count++;
}

/**
 * @ingroup meos_misc
 * @brief Add a value to the array
 * @details Tests its arguments and delegates to #meos_array_add_intl, as
 * #meos_array_get does to #meos_array_get_intl. A fixed-size array copies the
 * value, so it refuses a null value; a varlength array stores the pointer it
 * is given, a null one included.
 * @param[in] array Array
 * @param[in] value Pointer to the value to add. For fixed-size arrays, the
 * value is copied. For varlength arrays, the pointer itself is stored.
 */
void
meos_array_add(MeosArray *array, void *value)
{
  /* Ensure the validity of the arguments */
  if (! ensure_not_null(array))
    return;
  if (! array->varlength && ! ensure_not_null(value))
    return;
  meos_array_add_intl(array, value);
}

/**
 * @ingroup meos_internal_misc
 * @brief Get the n-th element of the array (0-based), for a caller that has
 * validated the index
 * @details The read #meos_array_get makes once it has checked the index
 * against the count, for the callers inside MEOS that walk an array by
 * indices they bound by its own count
 * @param[in] array Array
 * @param[in] n Index, below the count of the array
 * @return For fixed-size arrays, a pointer to the element in the internal
 * buffer. For varlength arrays, the stored pointer
 */
void *
meos_array_get_intl(const MeosArray *array, int n)
{
  assert(array); assert(n >= 0 && (size_t) n < array->count);
  void *slot = array_slot(array, n);
  if (array->varlength)
    return *(void **) slot;
  return slot;
}

/**
 * @ingroup meos_misc
 * @brief Get the n-th element of the array (0-based)
 * @param[in] array Array
 * @param[in] n Index
 * @return For fixed-size arrays, a pointer to the element in the internal
 * buffer. For varlength arrays, the stored pointer @borrowed
 * @errval NULL
 */
void *
meos_array_get(const MeosArray *array, int n)
{
  /* Ensure the validity of the arguments */
  if (! ensure_not_null(array))
    return NULL;
  if (n < 0 || (size_t) n >= array->count)
  {
    meos_error(MEOS_ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Invalid array index %d", n);
    return NULL;
  }
  return meos_array_get_intl(array, n);
}

/**
 * @ingroup meos_internal_misc
 * @brief Return the number of elements in the array, for a caller holding the
 * array
 * @details The read #meos_array_count makes once it has tested the array, as
 * #meos_array_get_intl is the read of #meos_array_get
 * @param[in] array Array
 * @return Number of elements
 */
int
meos_array_count_intl(const MeosArray *array)
{
  assert(array);
  return (int) array->count;
}

/**
 * @ingroup meos_misc
 * @brief Return the number of elements in the array
 * @details Tests the array and delegates to #meos_array_count_intl, as
 * #meos_array_get does to #meos_array_get_intl
 * @param[in] array Array
 * @return Number of elements
 * @errval -1
 */
int
meos_array_count(const MeosArray *array)
{
  /* Ensure the validity of the arguments */
  if (! ensure_not_null(array))
    return -1;
  return meos_array_count_intl(array);
}

/**
 * @brief Reset the array
 * @param[in] array Array
 * @param[in] free_elems If true and the array is varlength, free each stored
 * pointer before resetting
 */
static void
meos_array_reset_intl(MeosArray *array, bool free_elems)
{
  if (! array)
    return;
  if (free_elems && array->varlength)
  {
    for (size_t i = 0; i < array->count; i++)
      meos_free(meos_array_get_intl(array, (int) i));
  }
  array->count = 0;
}

/**
 * @ingroup meos_misc
 * @brief Reset the array, keeping the allocated memory for reuse
 * @details For varlength arrays, the caller is responsible for freeing the
 * stored pointers before calling this function. Use #meos_array_reset_free
 * to have the array free the stored pointers automatically.
 * @param[in] array Array
 */
void
meos_array_reset(MeosArray *array)
{
  meos_array_reset_intl(array, false);
}

/**
 * @ingroup meos_misc
 * @brief Reset a varlength array, freeing the stored pointers and keeping
 * the allocated memory for reuse
 * @details For fixed-size arrays, this is identical to #meos_array_reset.
 * @param[in] array Array
 */
void
meos_array_reset_free(MeosArray *array)
{
  meos_array_reset_intl(array, true);
}

/*****************************************************************************/
