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

#ifndef __MEOS_ERROR_H__
#define __MEOS_ERROR_H__

typedef enum
{
  MEOS_SUCCESS                        = 0,  // Successful operation

  MEOS_ERR_INTERNAL_ERROR             = 1,  // Unspecified internal error
  MEOS_ERR_INTERNAL_TYPE_ERROR        = 2,  // Internal type error
  MEOS_ERR_VALUE_OUT_OF_RANGE         = 3,  // Numeric value out of range
  MEOS_ERR_DIVISION_BY_ZERO           = 4,  // Internal division by zero error
  MEOS_ERR_MEMORY_ALLOC_ERROR         = 5,  // Internal malloc error
  MEOS_ERR_AGGREGATION_ERROR          = 6,  // Internal aggregation error
  MEOS_ERR_DIRECTORY_ERROR            = 7,  // Internal directory error
  MEOS_ERR_FILE_ERROR                 = 8,  // Internal file error
  MEOS_ERR_OUT_OF_MEMORY              = 9,  // Out of memory error

  MEOS_ERR_INVALID_ARG                = 10, // Invalid argument
  MEOS_ERR_INVALID_ARG_TYPE           = 11, // Invalid argument type
  MEOS_ERR_INVALID_ARG_VALUE          = 12, // Invalid argument value
  MEOS_ERR_FEATURE_NOT_SUPPORTED      = 13, // Feature not supported
  MEOS_ERR_INDETERMINATE_COLLATION    = 14, // Indeterminate collation
  MEOS_ERR_SYNTAX_ERROR               = 15, // Syntax error
  MEOS_ERR_NULL_RESULT                = 16, // Operation returned null

  MEOS_ERR_MFJSON_INPUT               = 20, // MFJSON input error
  MEOS_ERR_MFJSON_OUTPUT              = 21, // MFJSON output error
  MEOS_ERR_TEXT_INPUT                 = 22, // Text input error
  MEOS_ERR_TEXT_OUTPUT                = 23, // Text output error
  MEOS_ERR_WKB_INPUT                  = 24, // WKB input error
  MEOS_ERR_WKB_OUTPUT                 = 25, // WKB output error
  MEOS_ERR_GEOJSON_INPUT              = 26, // GEOJSON input error
  MEOS_ERR_GEOJSON_OUTPUT             = 27, // GEOJSON output error
  MEOS_ERR_INVALID_REGULAR_EXPRESSION = 29, // Regular expression error

  MEOS_ERR_DATETIME_OUT_OF_RANGE      = 30, // Date or time value out of range

  /* The classes of the SQL/JSON errors, each named after its PostgreSQL
   * errcode */
  MEOS_ERR_NON_NUMERIC_SQL_JSON_ITEM  = 31, // Non-numeric SQL/JSON item
  MEOS_ERR_INVALID_ARGUMENT_FOR_SQL_JSON_DATETIME_FUNCTION = 32,
    // Invalid argument for an SQL/JSON datetime function
  MEOS_ERR_MORE_THAN_ONE_SQL_JSON_ITEM = 33, // More than one SQL/JSON item
  MEOS_ERR_SINGLETON_SQL_JSON_ITEM_REQUIRED = 34,
    // Singleton SQL/JSON item required
  MEOS_ERR_SQL_JSON_ARRAY_NOT_FOUND   = 35, // SQL/JSON array not found
  MEOS_ERR_INVALID_SQL_JSON_SUBSCRIPT = 36, // Invalid SQL/JSON subscript
  MEOS_ERR_SQL_JSON_OBJECT_NOT_FOUND  = 37, // SQL/JSON object not found
  MEOS_ERR_SQL_JSON_MEMBER_NOT_FOUND  = 38, // SQL/JSON member not found
  MEOS_ERR_SQL_JSON_NUMBER_NOT_FOUND  = 39, // SQL/JSON number not found
  MEOS_ERR_DUPLICATE_JSON_OBJECT_KEY_VALUE = 40,
    // Duplicate JSON object key value
  MEOS_ERR_UNDEFINED_OBJECT           = 41, // Undefined object
} errorCode;

/**
 * Levels of the messages an error handler receives, with the values
 * PostgreSQL gives them, so that a handler installed with
 * `meos_initialize_error_handler` tells an error from a warning without the
 * PostgreSQL headers. They are named apart from PostgreSQL's `ERROR`, which
 * the Windows header `wingdi.h` also defines.
 *
 * A message of level `MEOS_ERROR` reports a failure: the function returns its
 * sentinel and the error number records the code. A message of a lower level
 * accompanies an answer and leaves the error number as it is.
 */
typedef enum
{
  MEOS_INFO                           = 17, // Information the caller asked for
  MEOS_NOTICE                         = 18, // Helpful message about the operation
  MEOS_WARNING                        = 19, // Unexpected input the operation took
  MEOS_ERROR                          = 21, // Failure of the operation
} errorLevel;

/**
 * Report an error at the given level/code with a printf-style message.
 *
 * The level is one of errorLevel. Every message reaches the installed error
 * handler; only a message of level MEOS_ERROR states a failure, whose code the
 * error number records, while a lower level accompanies an answer.
 *
 * @note Return-or-not contract is **undefined**: this function MAY
 * return control to the caller, depending on the installed error
 * handler. The default handler `exit(EXIT_FAILURE)`s on `ERROR` (safe
 * for one-shot CLI use), but any custom handler an embedder installs
 * via `meos_initialize_error_handler` may return. Code that assumes
 * `meos_error(ERROR, ...)` never returns dereferences freed or
 * uninitialized state on the fall-through path.
 *
 * **Convention** (enforced by a static-analysis CI check): every
 * `meos_error(ERROR, ...)` callsite MUST be immediately followed by a
 * `return` (with a sentinel value if the function has a non-void
 * return type), `goto cleanup_label`, `break`, or equivalent
 * control-transfer. NEVER let execution fall through and assume the
 * call did not return. This makes every callsite safe regardless of
 * which handler an embedder installs.
 */
extern void meos_error(int errlevel, int errcode, const char *format, ...)
/*
 * Give meos_error printf-style format checking. In the PostgreSQL-backed
 * build pg_attribute_printf is available and selects the gnu_printf
 * archetype (correct on MinGW, where the default printf archetype is MS
 * semantics). Clang is excluded from that path because it rejects the
 * gnu_printf archetype with -Wignored-attributes; it takes the plain
 * printf archetype below instead. This public header is also consumed
 * standalone, where the macro may not be in scope, so fall back to the
 * gnu_printf attribute directly under GCC, plain printf under Clang, and
 * to nothing on compilers that lack it.
 */
#if defined(pg_attribute_printf) && !defined(__clang__)
  pg_attribute_printf(3, 4);
#elif defined(__GNUC__) && !defined(__clang__)
  __attribute__((format(gnu_printf, 3, 4)));
#elif defined(__GNUC__)
  __attribute__((format(printf, 3, 4)));
#else
  ;
#endif

/*
 * Read, set, restore or clear the error number, which records the code of the
 * last message of level MEOS_ERROR: a set error number means that the answer
 * of the call is a sentinel. The error number is per thread.
 */

extern int meos_errno(void);
extern int meos_errno_set(int err);
extern int meos_errno_restore(int err);
extern int meos_errno_reset(void);

/* Definition of error handler function, which receives every message with its
 * level (errorLevel), its code (errorCode) and its text. A handler records the
 * code of a message of level MEOS_ERROR with meos_errno_set, which tells the
 * caller that the answer is a sentinel, and reports the lower levels, which
 * accompany an answer, without touching the error number */
typedef void (*error_handler_fn)(int, int, const char *);

extern void meos_initialize_error_handler(error_handler_fn err_handler);
extern void meos_initialize_noexit_error_handler(void);

/* Definition of interrupt handler function */
typedef void (*interrupt_handler_fn)(void);

extern void meos_initialize_interrupt_handler(interrupt_handler_fn handler);

#endif /* __MEOS_ERROR_H__ */
