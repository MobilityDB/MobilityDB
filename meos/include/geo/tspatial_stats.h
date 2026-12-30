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
 * @brief Statistics of spatial values from which the selectivity of their
 * operators is estimated
 */

#ifndef __TSPATIAL_STATS_H__
#define __TSPATIAL_STATS_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include "temporal/meos_catalog.h"
#include "geo/nd_stats.h"

/*****************************************************************************/

/**
 * @brief Structure to represent the statistics of an array of spatial or
 * spatiotemporal values
 */
struct NDStats
{
  uint8 type;           /**< Type of the values */
  int32_t srid;         /**< SRID of the values */
  bool geodetic;        /**< True when the boxes of the values are geodetic */
  ND_STATS *histogram;  /**< Histogram of the boxes, NULL when no value has a box @nullable */
};

/*****************************************************************************/

extern bool tspatial_sel_dimensions(const STBox *bbox, MeosOper oper,
  bool *space, bool *time);
extern void tspatial_joinsel_dimensions(MeosOper oper, MeosType type1,
  MeosType type2, bool *space, bool *time);

/*****************************************************************************/

#endif /* __TSPATIAL_STATS_H__ */
