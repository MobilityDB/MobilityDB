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
 * @brief Handlers through which MEOS uses the PostgreSQL server
 * @details The base library of MEOS (meos/src/base) does not depend on the
 * server. It takes the memory from an allocator, and calls handlers to choose
 * the memory context (see meos_alloc.c). It gives every message to an error
 * handler, and calls an interrupt handler between two steps of a long
 * computation (see meos_error.c). MobilityDB installs these when it is loaded.
 */

/* PostgreSQL */
#include <postgres.h>
#include <miscadmin.h> /* For CHECK_FOR_INTERRUPTS */
#include <utils/memutils.h> /* For CacheMemoryContext */
/* MEOS */
#include <meos.h>
#include "base/meos_alloc_internal.h"
/* MobilityDB */
#include "pg_temporal/skiplist.h"
#include "pg_temporal/temporal.h"

/* The code of MEOS names the level of a message as PostgreSQL does, such as
 * ERROR, and meos_error() reads it as MEOS_ERROR. Here ERROR is the one of the
 * server, whose value must be the same. */
StaticAssertDecl(MEOS_INFO == INFO && MEOS_NOTICE == NOTICE &&
  MEOS_WARNING == WARNING && MEOS_ERROR == ERROR,
  "the message levels of MEOS must have the values of those of PostgreSQL");

/**
 * @brief Return the SQLSTATE PostgreSQL raises for an error of the class of a
 * MEOS error code
 * @details A code with no class of its own, such as
 * @p MEOS_ERR_INTERNAL_ERROR, answers the internal error XX000, the state
 * PostgreSQL gives an error raised without one
 */
static int
meos_errcode_sqlstate(int code)
{
  switch (code)
  {
    case MEOS_ERR_VALUE_OUT_OF_RANGE:
      return ERRCODE_NUMERIC_VALUE_OUT_OF_RANGE;
    case MEOS_ERR_DATETIME_OUT_OF_RANGE:
      return ERRCODE_DATETIME_VALUE_OUT_OF_RANGE;
    case MEOS_ERR_DIVISION_BY_ZERO:
      return ERRCODE_DIVISION_BY_ZERO;
    case MEOS_ERR_INVALID_ARG_VALUE:
      return ERRCODE_INVALID_PARAMETER_VALUE;
    case MEOS_ERR_FEATURE_NOT_SUPPORTED:
      return ERRCODE_FEATURE_NOT_SUPPORTED;
    case MEOS_ERR_INDETERMINATE_COLLATION:
      return ERRCODE_INDETERMINATE_COLLATION;
    case MEOS_ERR_INVALID_REGULAR_EXPRESSION:
      return ERRCODE_INVALID_REGULAR_EXPRESSION;
    case MEOS_ERR_SYNTAX_ERROR:
      return ERRCODE_SYNTAX_ERROR;
    case MEOS_ERR_TEXT_INPUT:
    case MEOS_ERR_MFJSON_INPUT:
    case MEOS_ERR_GEOJSON_INPUT:
      return ERRCODE_INVALID_TEXT_REPRESENTATION;
    case MEOS_ERR_WKB_INPUT:
      return ERRCODE_INVALID_BINARY_REPRESENTATION;
    case MEOS_ERR_NON_NUMERIC_SQL_JSON_ITEM:
      return ERRCODE_NON_NUMERIC_SQL_JSON_ITEM;
    case MEOS_ERR_INVALID_ARGUMENT_FOR_SQL_JSON_DATETIME_FUNCTION:
      return ERRCODE_INVALID_ARGUMENT_FOR_SQL_JSON_DATETIME_FUNCTION;
    case MEOS_ERR_MORE_THAN_ONE_SQL_JSON_ITEM:
      return ERRCODE_MORE_THAN_ONE_SQL_JSON_ITEM;
    case MEOS_ERR_SINGLETON_SQL_JSON_ITEM_REQUIRED:
      return ERRCODE_SINGLETON_SQL_JSON_ITEM_REQUIRED;
    case MEOS_ERR_SQL_JSON_ARRAY_NOT_FOUND:
      return ERRCODE_SQL_JSON_ARRAY_NOT_FOUND;
    case MEOS_ERR_INVALID_SQL_JSON_SUBSCRIPT:
      return ERRCODE_INVALID_SQL_JSON_SUBSCRIPT;
    case MEOS_ERR_SQL_JSON_OBJECT_NOT_FOUND:
      return ERRCODE_SQL_JSON_OBJECT_NOT_FOUND;
    case MEOS_ERR_SQL_JSON_MEMBER_NOT_FOUND:
      return ERRCODE_SQL_JSON_MEMBER_NOT_FOUND;
    case MEOS_ERR_SQL_JSON_NUMBER_NOT_FOUND:
      return ERRCODE_SQL_JSON_NUMBER_NOT_FOUND;
    case MEOS_ERR_DUPLICATE_JSON_OBJECT_KEY_VALUE:
      return ERRCODE_DUPLICATE_JSON_OBJECT_KEY_VALUE;
    case MEOS_ERR_UNDEFINED_OBJECT:
      return ERRCODE_UNDEFINED_OBJECT;
    case MEOS_ERR_MEMORY_ALLOC_ERROR:
    case MEOS_ERR_OUT_OF_MEMORY:
      return ERRCODE_OUT_OF_MEMORY;
    default:
      return ERRCODE_INTERNAL_ERROR;
  }
}

/**
 * @brief Error handler that gives a message of MEOS to PostgreSQL
 * @details An error carries the SQLSTATE of the class of its MEOS code, so
 * that a client tells the error from its state as it does for the errors of
 * PostgreSQL. A message of a lower level accompanies an answer and keeps the
 * state PostgreSQL gives its level.
 */
static void
mobilitydb_error_handler(int errlevel, int code, const char *errmsg)
{
  if (errlevel >= ERROR)
    ereport(errlevel, (errcode(meos_errcode_sqlstate(code)),
      errmsg_internal("%s", errmsg)));
  else
    ereport(errlevel, (errmsg_internal("%s", errmsg)));
  return;
}

/**
 * @brief Interrupt handler that answers a request to cancel the query
 */
static void
mobilitydb_interrupt_handler(void)
{
  CHECK_FOR_INTERRUPTS();
  return;
}

/* A MeosMemory is a memory context of the server */

/**
 * @brief Memory handler that creates a memory context for a cache of MEOS
 * @details The view pg_backend_memory_contexts shows the name in column ident
 */
static MeosMemory *
mobilitydb_memory_create(const char *name)
{
  MemoryContext context = AllocSetContextCreate(CacheMemoryContext,
    "MEOS cache", ALLOCSET_DEFAULT_SIZES);
  MemoryContextSetIdentifier(context, name);
  return (MeosMemory *) context;
}

/**
 * @brief Memory handler that returns the memory context of the aggregate
 */
static MeosMemory *
mobilitydb_memory_aggregate(void)
{
  return (MeosMemory *) get_aggregation_context(fetch_fcinfo());
}

/**
 * @brief Memory handler that switches to a memory context
 */
static MeosMemory *
mobilitydb_memory_switch(MeosMemory *memory)
{
  return (MeosMemory *) MemoryContextSwitchTo((MemoryContext) memory);
}

/**
 * @brief Install the handlers of MEOS
 */
void
mobilitydb_init_handlers(void)
{
  meos_initialize_allocator(&palloc, &repalloc, &pfree);
  meos_initialize_memory(&mobilitydb_memory_create,
    &mobilitydb_memory_aggregate, &mobilitydb_memory_switch);
  meos_initialize_error_handler(&mobilitydb_error_handler);
  meos_initialize_interrupt_handler(&mobilitydb_interrupt_handler);
  return;
}

/*****************************************************************************/
