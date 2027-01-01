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
 * @brief State of the aggregates building the statistics of values
 */

#ifndef __STATS_STATE_H__
#define __STATS_STATE_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include "temporal/meos_catalog.h"

/*****************************************************************************/

/* Number of bins when the query states none, the one of ANALYZE in the default
 * configuration of PostgreSQL */
#define STATS_DEFAULT_NBINS 100

/**
 * @brief Structure to represent the state of the aggregates building the
 * statistics of values, the same for every type of statistics
 * @details The state keeps the boxes the statistics are computed from and not
 * the values: a span, the period and the value span of a temporal value, or
 * the spatial box of a spatial one. It is a single block of memory, which the
 * boxes follow, so that it is freed as any other value.
 */
struct StatsState
{
  uint8 kind;           /**< Kind of the statistics, as their bytes state it */
  uint8 type;           /**< Type of the values */
  bool geodetic;        /**< True when the boxes of the values are geodetic */
  int32_t srid;         /**< SRID of the values, 0 for values that are not spatial */
  int nbins;            /**< Number of bins of the statistics */
  int count;            /**< Number of values */
  int nboxes;           /**< Number of values that have a box */
  int maxboxes;         /**< Number of boxes the block has space for */
  /* The boxes follow */
};

/* Boxes of the state */
#define STATS_STATE_BOXES(state) \
  ((void *) ((char *) (state) + MAXALIGN(sizeof(StatsState))))

extern StatsState *stats_state_make(uint8 kind, MeosType type, int32_t srid,
  bool geodetic, int nbins, int maxboxes);
extern void *stats_state_add(StatsState **state);
pg_nodiscard extern bool ensure_stats_state_kind(const StatsState *state,
  uint8 kind);
pg_nodiscard extern bool ensure_stats_state(const StatsState *state,
  uint8 kind, MeosType type);

/*****************************************************************************/

#endif /* __STATS_STATE_H__ */
