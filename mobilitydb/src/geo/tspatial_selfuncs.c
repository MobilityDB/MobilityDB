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
 * @brief Functions for selectivity estimation of operators on spatiotemporal
 * values
 */

#include "pg_geo/tspatial_selfuncs.h"

/* C */
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/lsyscache.h>
#include <utils/syscache.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/meos_catalog.h"
/* MobilityDB */
#include "pg_geo/tspatial_analyze.h"

/*****************************************************************************
 * Restriction selectivity
 *****************************************************************************/

/**
 * @brief Return an estimate of the selectivity of a spatiotemporal search box
 * from the histogram of the column, -1 when the column has none
 */
Selectivity
geo_sel(VariableStatData *vardata, const STBox *box, MeosOper oper)
{
  ND_STATS *nd_stats = HeapTupleIsValid(vardata->statsTuple) ?
    pg_nd_stats_from_tuple(vardata->statsTuple, 0) : NULL;
  if (! nd_stats)
    return -1;
  Selectivity result = nd_stats_sel(nd_stats, box, oper);
  pfree(nd_stats);
  return result;
}

/*****************************************************************************
 * Statistics of a column
 *****************************************************************************/

/**
 * @brief Get the statistics from a tuple
 */
ND_STATS *
pg_nd_stats_from_tuple(HeapTuple stats_tuple, int mode)
{
  int stats_kind = STATISTIC_KIND_ND;
  int rv;
  ND_STATS *nd_stats;

  /* If we're in 2D mode, set the kind appropriately */
  if ( mode == 2 )
    stats_kind = STATISTIC_KIND_2D;

  /* Then read the geom status histogram from that */
  AttStatsSlot sslot;
  rv = get_attstatsslot(&sslot, stats_tuple, stats_kind, InvalidOid,
             ATTSTATSSLOT_NUMBERS);
  if ( ! rv )
    return NULL;

  /* Clone the stats here so we can release the attstatsslot immediately */
  size_t size = sizeof(float4) * sslot.nnumbers;
  size_t full_size =
    ND_STATS_SIZE(((ND_STATS *) sslot.numbers)->histogram_cells);
  nd_stats = palloc(Max(size, full_size));
  memcpy(nd_stats, sslot.numbers, size);
  /* The statistics of an earlier version do not have the widths of the boxes */
  if (size < full_size)
  {
    float4 *widths = nd_stats_widths(nd_stats);
    for (int d = 0; d < ND_DIMS; d++)
    {
      widths[d] = -1.0;
      widths[ND_DIMS + d] = 0.0;
    }
  }

  free_attstatsslot(&sslot);

  return nd_stats;
}

/**
 * @brief Pull the stats object from the PgSQL system catalogs
 * @details Used by the selectivity functions and the debugging functions.
 */
ND_STATS *
pg_get_nd_stats(const Oid tableid, AttrNumber att_num, int mode, bool only_parent)
{
  HeapTuple stats_tuple = NULL;
  ND_STATS *nd_stats = NULL;

  /* First pull the stats tuple for the whole tree */
  if ( ! only_parent )
    stats_tuple = SearchSysCache3(STATRELATTINH, ObjectIdGetDatum(tableid), Int16GetDatum(att_num), BoolGetDatum(true));
  /* Fall-back to main table stats only, if not found for whole tree or explicitly ignored */
  if ( only_parent || ! stats_tuple )
    stats_tuple = SearchSysCache3(STATRELATTINH, ObjectIdGetDatum(tableid), Int16GetDatum(att_num), BoolGetDatum(false));
  if ( stats_tuple )
  {
    nd_stats = pg_nd_stats_from_tuple(stats_tuple, mode);
    ReleaseSysCache(stats_tuple);
  }

  return nd_stats;
}

/*****************************************************************************/
