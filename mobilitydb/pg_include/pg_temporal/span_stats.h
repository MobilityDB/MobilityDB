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
 * @brief Statistics of values as SQL values: the aggregates that build them
 * and the functions that read them
 */

#ifndef __PG_SPAN_STATS_H__
#define __PG_SPAN_STATS_H__

/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
/* MEOS */
#include <meos.h>

/* Number of bins when the query states none, the one of ANALYZE in the default
 * configuration of PostgreSQL */
#define STATS_DEFAULT_NBINS 100

/* Statistics stored in the argument of a function */
#define PG_GETARG_STATS(result, i, deserialize) \
  do { \
    bytea *bytes_ = PG_GETARG_BYTEA_PP(i); \
    result = deserialize((const uint8 *) VARDATA_ANY(bytes_), \
      VARSIZE_ANY_EXHDR(bytes_)); \
    PG_FREE_IF_COPY(bytes_, i); \
  } while (0)

/*****************************************************************************/

extern MeosOper input_meosoper(FunctionCallInfo fcinfo, int argno);
extern int stats_nbins(FunctionCallInfo fcinfo, int argno);

/*****************************************************************************/

#endif /* __PG_SPAN_STATS_H__ */
