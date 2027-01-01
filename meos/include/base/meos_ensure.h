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
 * @details The tests that read a type of MEOS are with the functions of that
 * type.
 */

#ifndef __MEOS_ENSURE_H__
#define __MEOS_ENSURE_H__

/* C */
#include <math.h>
#include <stdbool.h>
/* MEOS */
#include "meos_error.h"

/* The compiler warns when a caller ignores the result of a function marked with
 * this macro. The error handler of a MEOS program may return, so the caller
 * must stop by itself when a test fails. PostgreSQL has pg_nodiscard for this,
 * but the base library does not read the headers of PostgreSQL. */
#if defined(__GNUC__)
#define MEOS_NODISCARD __attribute__((warn_unused_result))
#else
#define MEOS_NODISCARD
#endif

MEOS_NODISCARD extern bool ensure_not_null(const void *ptr);
MEOS_NODISCARD extern bool ensure_one_not_null(const void *ptr1,
  const void *ptr2);
MEOS_NODISCARD extern bool ensure_not_negative(int i);
MEOS_NODISCARD extern bool ensure_positive(int i);
MEOS_NODISCARD extern bool ensure_not_empty_array(int count);

/* A function usually calls the tests above once, for its arguments. It calls
 * the two tests below for every value it reads or computes, so they are
 * inline. */

/**
 * @brief Ensure that a number is finite
 * @details A NaN has no position among the numbers, and an infinity no
 * position a coordinate, a bound or a value of MEOS can hold: neither is the
 * rational every finite double is, so neither can be compared exactly,
 * bounded or indexed, and MEOS refuses both where a number enters it. Every
 * temporal float instant is tested, so the test is expanded where it is
 * called
 */
MEOS_NODISCARD static inline bool
ensure_finite(double d)
{
  if (isfinite(d))
    return true;
  meos_error(MEOS_ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The value must be finite");
  return false;
}

/**
 * @brief Ensure that the result of an operation is finite
 * @details Every MEOS value is finite (#ensure_finite), and an operation on
 * finite operands can leave the doubles, as a sum or a product beyond
 * DBL_MAX, so the operation raises an error, as PostgreSQL does for a result
 * out of the range of its type
 */
MEOS_NODISCARD static inline bool
ensure_finite_result(double d)
{
  if (isfinite(d))
    return true;
  meos_error(MEOS_ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
    "value out of range: overflow");
  return false;
}

/**
 * @brief Return a finite number as a MEOS value stores it, -0.0 as 0.0
 * @details The two are equal and differ in their sign bit, so a reader of
 * the stored bytes (a hash, a sort key, a comparison of memory) would tell
 * apart two values that are equal. Every function that stores a number a
 * value holds writes it through this one, as every function that receives
 * one tests it (#ensure_finite)
 */
static inline double
double_zero_canon(double d)
{
  /* Adding 0.0 writes -0.0 as 0.0 and leaves every other number as it is */
  return d + 0.0;
}

#endif /* __MEOS_ENSURE_H__ */
