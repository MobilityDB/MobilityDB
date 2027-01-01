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
 * @brief Aggregate functions for temporal geos
 * @details The only functions currently provided are extent and temporal
 * centroid for temporal points
 */

#include "geo/tgeo_aggfuncs.h"

/* C */
#include <assert.h>
/* MEOS */
#include <meos.h>
#include "temporal/skiplist.h"
#include "temporal/temporal_aggfuncs.h"
#include "geo/stbox.h"
/* MobilityDB */
#include "pg_temporal/skiplist.h"
#include "pg_temporal/temporal.h"

/*****************************************************************************
 * Extent
 *****************************************************************************/

PGDLLEXPORT Datum Tspatial_extent_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_extent_transfn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Transition function for temporal extent aggregation of temporal 
 * spatial values
 * @sqlfn extentTransition()
 * @sqlaggfn extent()
 */
Datum
Tspatial_extent_transfn(PG_FUNCTION_ARGS)
{
  STBox *box = PG_ARGISNULL(0) ? NULL : PG_GETARG_STBOX_P(0);
  /* Outside an aggregate the state is a value of the caller, which is
   * expanded in a copy */
  if (box && ! AggCheckCallContext(fcinfo, NULL))
    box = stbox_copy(box);
  Temporal *temp = PG_ARGISNULL(1) ? NULL :
    temporal_slice(PG_GETARG_DATUM(1));
  STBox *result = tspatial_extent_transfn(box, temp);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_STBOX_P(result);
}

/*****************************************************************************
 * Centroid
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_tcentroid_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_tcentroid_transfn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Transition function for temporal centroid aggregation of temporal
 * points
 * @sqlfn tCentroidTransition()
 * @sqlaggfn tCentroid()
 */
Datum
Tpoint_tcentroid_transfn(PG_FUNCTION_ARGS)
{
  SkipList *state;
  MemoryContext ctx;
  INPUT_AGG_TRANS_STATE(fcinfo, state, ctx);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  store_fcinfo(fcinfo);
  state = tpoint_tcentroid_transfn(state, temp);
  PG_FREE_IF_COPY(temp, 1);
  unset_aggregation_context(ctx);
  PG_RETURN_TEMPORAL_P(state);
}

/*****************************************************************************/

PGDLLEXPORT Datum Tpoint_tcentroid_combinefn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_tcentroid_combinefn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Combine function for temporal centroid aggregation of temporal points
 * @sqlfn tCentroidCombine()
 * @sqlaggfn tCentroid()
 */
Datum
Tpoint_tcentroid_combinefn(PG_FUNCTION_ARGS)
{
  SkipList *state1 = PG_ARGISNULL(0) ? NULL :
    (SkipList *) PG_GETARG_POINTER(0);
  SkipList *state2 = PG_ARGISNULL(1) ? NULL :
    (SkipList *) PG_GETARG_POINTER(1);

  store_fcinfo(fcinfo);
  SkipList *result = tpoint_tcentroid_combinefn(state1, state2);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SKIPLIST_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Tpoint_tcentroid_finalfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_tcentroid_finalfn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Final function for temporal centroid aggregation of temporal points
 * @sqlfn tCentroidFinal()
 * @sqlaggfn tCentroid()
 */
Datum
Tpoint_tcentroid_finalfn(PG_FUNCTION_ARGS)
{
  /* See the note in Temporal_tagg_finalfn */
  SkipList *state = PG_ARGISNULL(0) ? NULL : (SkipList *) PG_GETARG_POINTER(0);
  if (! state)
    PG_RETURN_NULL();

  /* #skiplist_values takes the aggregation context from #fetch_fcinfo, and
   * another function may have stored its own since the last transition */
  store_fcinfo(fcinfo);
  /* See the note in Temporal_tagg_finalfn on the copy of the state */
  Temporal *result = tpoint_tcentroid_finalfn(skiplist_copy(state));
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************/
