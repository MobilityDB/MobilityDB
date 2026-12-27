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
 * @brief Tests of plain values, such as a pointer or a number, that raise an
 * error when the value is not valid
 */

/* MEOS */
#include "base/meos_ensure.h"

/**
 * @brief Ensure that the pointer is not null
 */
bool
ensure_not_null(const void *ptr)
{
  if (ptr)
    return true;
  meos_error(MEOS_ERROR, MEOS_ERR_INVALID_ARG, "Null pointer not allowed");
  return false;
}

/**
 * @brief Ensure that at least one of the pointers is not null
 */
bool
ensure_one_not_null(const void *ptr1, const void *ptr2)
{
  if (ptr1 || ptr2)
    return true;
  meos_error(MEOS_ERROR, MEOS_ERR_INVALID_ARG,
    "At least one pointer must be not null");
  return false;
}

/**
 * @brief Ensure that a number is positive or zero
 */
bool
ensure_not_negative(int i)
{
  if (i >= 0)
    return true;
  meos_error(MEOS_ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The value cannot be negative: %d", i);
  return false;
}

/**
 * @brief Ensure that a number is positive
 */
bool
ensure_positive(int i)
{
  if (i > 0)
    return true;
  meos_error(MEOS_ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The value must be strictly positive: %d", i);
  return false;
}

/**
 * @brief Ensure that an array of values has elements
 * @details The test of #ensure_positive over the length of an array, with the
 * message the constructors of MobilityDB raise for an empty array
 * @param[in] count Number of elements in the array
 * @note Used for the constructor functions
 */
bool
ensure_not_empty_array(int count)
{
  if (count > 0)
    return true;
  meos_error(MEOS_ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The input array cannot be empty");
  return false;
}

/*****************************************************************************/
