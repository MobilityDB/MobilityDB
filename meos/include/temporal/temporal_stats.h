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
 * @brief Statistics of temporal values from which the selectivity of their
 * operators is estimated
 */

#ifndef __TEMPORAL_STATS_H__
#define __TEMPORAL_STATS_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include "temporal/span_stats.h"

/*****************************************************************************/

/**
 * @brief Structure to represent the statistics of an array of temporal values
 */
struct TemporalStats
{
  uint8 temptype;       /**< Type of the temporal values */
  SpanStats *value;     /**< Statistics of the value spans, NULL for a type that is not a temporal number @nullable */
  SpanStats *time;      /**< Statistics of the bounding periods */
};

/*****************************************************************************/

extern TemporalStats *temporal_stats_make_spans(const Span *boxes, int count,
  int nbins, MeosType temptype);
extern double temporal_sel_default(MeosOper oper);
extern bool temporal_sel_dimensions(bool tnumber, MeosOper oper, bool *value,
  bool *time);
pg_nodiscard extern bool ensure_same_stats_type(MeosType type1,
  MeosType type2);
extern void tnumber_joinsel_dimensions(MeosOper oper, MeosType type1,
  MeosType type2, bool *value, bool *time);

/*****************************************************************************/

#endif /* __TEMPORAL_STATS_H__ */
