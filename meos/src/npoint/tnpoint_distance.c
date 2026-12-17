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
 * @brief Temporal distance for temporal network points
 */

#include "npoint/tnpoint_distance.h"

/* MEOS */
#include <float.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include <meos_npoint.h>
#include "temporal/lifting.h"
#include "npoint/tnpoint.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_spatialfuncs.h"

/*****************************************************************************
 * Distance function
 *****************************************************************************/

/**
 * @ingroup meos_internal_npoint_dist
 * @brief Return the distance between two network points
 */
Datum
datum_npoint_distance(Datum np1, Datum np2)
{
  GSERIALIZED *gs1 = npoint_to_geompoint(DatumGetNpointP(np1));
  GSERIALIZED *gs2 = npoint_to_geompoint(DatumGetNpointP(np2));
  if (! gs1 || ! gs2)
  {
    if (gs1)
      pfree(gs1);
    if (gs2)
      pfree(gs2);
    return Float8GetDatum(DBL_MAX);
  }
  Datum geom1 = PointerGetDatum(gs1);
  Datum geom2 = PointerGetDatum(gs2);
  Datum result = datum_pt_distance2d(geom1, geom2);
  pfree(DatumGetPointer(geom1)); pfree(DatumGetPointer(geom2));
  return result;
}

/*****************************************************************************
 * Temporal distance
 *****************************************************************************/

/**
 * @ingroup meos_npoint_dist
 * @brief Return the temporal distance between a geometry point and a temporal
 * network point
 * @csqlfn #Tdistance_tnpoint_geo() #Tdistance_point_tnpoint()
 */
Temporal *
tdistance_tnpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_geo(temp, gs) || gserialized_is_empty(gs) || 
      ! ensure_point_type(gs))
    return NULL;

  Temporal *tpoint = tnpoint_to_tgeompoint(temp);
  Temporal *result = tdistance_tgeo_geo((const Temporal *) tpoint, gs, true);
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the temporal distance between a temporal network point and
 * a network point
 * @param[in] temp Temporal point
 * @param[in] np Network point
 * @csqlfn #Tdistance_tnpoint_npoint() #Tdistance_npoint_tnpoint()
 */
Temporal *
tdistance_tnpoint_npoint(const Temporal *temp, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_npoint(temp, np))
    return NULL;

  GSERIALIZED *geom = npoint_to_geompoint(np);
  if (! geom)
    return NULL;
  Temporal *tpoint = tnpoint_to_tgeompoint(temp);
  Temporal *result = tdistance_tgeo_geo(tpoint, geom, true);
  pfree(geom); pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the temporal distance between two temporal network points
 * @details Operands sharing no time have no temporal distance, which
 * #temporal_time_overlaps answers before either is located on its routes
 * @param[in] temp1,temp2 Temporal points
 * @csqlfn #Tdistance_tnpoint_tnpoint()
 */
Temporal *
tdistance_tnpoint_tnpoint(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_tnpoint(temp1, temp2))
    return NULL;

  if (! temporal_time_overlaps(temp1, temp2))
    return NULL;

  Temporal *tpoint1 = tnpoint_to_tgeompoint(temp1);
  Temporal *tpoint2 = tnpoint_to_tgeompoint(temp2);
  Temporal *result = tdistance_tgeo_tgeo(tpoint1, tpoint2, true);
  pfree(tpoint1); pfree(tpoint2);
  return result;
}

/*****************************************************************************
 * Nearest approach instant (NAI)
 *****************************************************************************/

/**
 * @ingroup meos_npoint_dist
 * @brief Return the nearest approach instant of the temporal network point
 * and a geometry
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @csqlfn #NAI_tnpoint_geo() #NAI_geo_tnpoint()
 */
TInstant *
nai_tnpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_geo(temp, gs) || gserialized_is_empty(gs))
    return NULL;

  Temporal *tpoint = tnpoint_to_tgeompoint(temp);
  TInstant *resultgeom = nai_tgeo_geo(tpoint, gs, true);
  /* We do not call the function tgeompointinst_tnpointinst to avoid
   * roundoff errors. The closest point may be at an exclusive bound. */
  TInstant *result = nai_value_of(temp, resultgeom);
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the nearest approach instant of the network point and a
 * temporal network point
 * @param[in] temp Temporal point
 * @param[in] np Network point
 * @csqlfn #NAI_tnpoint_npoint() #NAI_npoint_tnpoint()
 */
TInstant *
nai_tnpoint_npoint(const Temporal *temp, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_npoint(temp, np))
    return NULL;

  GSERIALIZED *geom = npoint_to_geompoint(np);
  if (! geom)
    return NULL;
  Temporal *tpoint = tnpoint_to_tgeompoint(temp);
  TInstant *resultgeom = nai_tgeo_geo(tpoint, geom, true);
  /* We do not call the function tgeompointinst_tnpointinst to avoid
   * roundoff errors. The closest point may be at an exclusive bound. */
  TInstant *result = nai_value_of(temp, resultgeom);
  pfree(tpoint); pfree(geom);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the nearest approach instant of two temporal network points
 * @param[in] temp1,temp2 Temporal points
 * @csqlfn #NAI_tnpoint_tnpoint()
 */
TInstant *
nai_tnpoint_tnpoint(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_tnpoint(temp1, temp2))
    return NULL;

  Temporal *dist = tdistance_tnpoint_tnpoint(temp1, temp2);
  if (dist == NULL)
    return NULL;

  const TInstant *min = temporal_min_inst_p((const Temporal *) dist);
  TimestampTz t = min->t;
  pfree(dist);
  /* The closest point may be at an exclusive bound. */
  return nai_value_at(temp1, t);
}

/*****************************************************************************
 * Nearest approach distance (NAD)
 *****************************************************************************/

/**
 * @ingroup meos_npoint_dist
 * @brief Return the nearest approach distance of a temporal network point
 * and a geometry
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @csqlfn #NAD_tnpoint_geo() #NAD_geo_tnpoint()
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tnpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_geo(temp, gs))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs))
    return -1.0;

  GSERIALIZED *traj = tnpoint_trajectory(temp);
  double result = geom_distance2d(traj, gs);
  pfree(traj);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the nearest approach distance of a temporal network point
 * and a spatiotemporal box
 * @param[in] temp Temporal point
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #NAD_tnpoint_stbox() #NAD_stbox_tnpoint()
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tnpoint_stbox(const Temporal *temp, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_stbox(temp, bbox) ||
      ! ensure_has_X(T_STBOX, bbox->flags))
    return -1.0;

  /* Project the temporal value to the timespan of the box */
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);
  Span p, inter;
  Temporal *temp1 = (Temporal *) temp;
  if (hast)
  {
    temporal_set_tstzspan(temp, &p);
    if (! inter_span_span(&p, &bbox->period, &inter))
      return -1.0;
    temp1 = temporal_restrict_tstzspan(temp, &inter, REST_AT);
    /* The two spans meet while no value lies inside the intersection, which a
     * discrete or a step value can do */
    if (! temp1)
      return -1.0;
  }

  GSERIALIZED *gs = stbox_geo(bbox);
  GSERIALIZED *traj = tnpoint_trajectory(temp1);
  double result = geom_distance2d(traj, gs);
  pfree(traj); pfree(gs);
  if (hast)
    pfree(temp1);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the nearest approach distance of a temporal network point
 * and a network point
 * @param[in] temp Temporal point
 * @param[in] np Network point
 * @csqlfn #NAD_tnpoint_npoint() #NAD_npoint_tnpoint()
 * @errval -1.0
 */
double
nad_tnpoint_npoint(const Temporal *temp, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_npoint(temp, np))
    return -1.0;

  GSERIALIZED *geom = npoint_to_geompoint(np);
  if (! geom)
    return -1.0;
  GSERIALIZED *traj = tnpoint_trajectory(temp);
  double result = geom_distance2d(traj, geom);
  pfree(traj); pfree(geom);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the nearest approach distance of two temporal network points
 * @details Operands sharing no time have no nearest approach, which
 * #temporal_time_overlaps answers before either is located on its routes.
 * The others answer the nearest approach #nad_tgeo_tgeo measures for the
 * temporal geometry points they travel.
 * @param[in] temp1,temp2 Temporal points
 * @csqlfn #NAD_tnpoint_tnpoint()
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tnpoint_tnpoint(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_tnpoint(temp1, temp2))
    return -1.0;

  if (! temporal_time_overlaps(temp1, temp2))
    return -1.0;

  Temporal *tpoint1 = tnpoint_to_tgeompoint(temp1);
  Temporal *tpoint2 = tpoint1 ? tnpoint_to_tgeompoint(temp2) : NULL;
  double result = -1.0;
  if (tpoint2)
    result = nad_tgeo_tgeo(tpoint1, tpoint2, true);
  if (tpoint1)
    pfree(tpoint1);
  if (tpoint2)
    pfree(tpoint2);
  return result;
}

/*****************************************************************************
 * ShortestLine
 *****************************************************************************/

/**
 * @ingroup meos_npoint_dist
 * @brief Return the line connecting the nearest approach point between a
 * geometry and a temporal network point
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @csqlfn #Shortestline_tnpoint_geo() #Shortestline_geo_tnpoint()
 */
GSERIALIZED *
shortestline_tnpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_geo(temp, gs) || gserialized_is_empty(gs))
    return NULL;

  GSERIALIZED *traj = tnpoint_trajectory(temp);
  GSERIALIZED *result = geom_shortestline2d(traj, gs);
  pfree(traj);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the line connecting the nearest approach point between a
 * network point and a temporal network point
 * @param[in] temp Temporal point
 * @param[in] np Network point
 * @csqlfn #Shortestline_tnpoint_npoint() #Shortestline_npoint_tnpoint()
 */
GSERIALIZED *
shortestline_tnpoint_npoint(const Temporal *temp, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_npoint(temp, np))
    return NULL;

  GSERIALIZED *geom = npoint_to_geompoint(np);
  GSERIALIZED *traj = tnpoint_trajectory(temp);
  GSERIALIZED *result = geom_shortestline2d(traj, geom);
  pfree(geom); pfree(traj);
  return result;
}

/**
 * @ingroup meos_npoint_dist
 * @brief Return the line connecting the nearest approach point between two
 * temporal networks
 * @details Operands sharing no time have no nearest approach, which
 * #temporal_time_overlaps answers before either is located on its routes
 * @param[in] temp1,temp2 Temporal points
 * @csqlfn #Shortestline_tnpoint_tnpoint()
 */
GSERIALIZED *
shortestline_tnpoint_tnpoint(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnpoint_tnpoint(temp1, temp2))
    return NULL;

  if (! temporal_time_overlaps(temp1, temp2))
    return NULL;

  Temporal *tpoint1 = tnpoint_to_tgeompoint(temp1);
  Temporal *tpoint2 = tnpoint_to_tgeompoint(temp2);
  GSERIALIZED *result = shortestline_tgeo_tgeo(tpoint1, tpoint2, true);
  pfree(tpoint1); pfree(tpoint2);
  return result;
}

/*****************************************************************************/
