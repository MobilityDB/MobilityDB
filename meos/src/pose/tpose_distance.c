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
 * @brief Temporal distance for temporal poses
 */

/* C */
#include <float.h>
/* MEOS */
#include <meos.h>
#include <meos_pose.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/lifting.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_spatialfuncs.h"
#include "pose/pose.h"
#include "pose/tpose.h"

/*****************************************************************************
 * Temporal distance
 *****************************************************************************/

/**
 * @ingroup meos_pose_dist
 * @brief Return the temporal distance between a geometry and a temporal pose
 * @param[in] temp Temporal pose
 * @param[in] gs Geometry
 * @csqlfn #Tdistance_tpose_geo() #Tdistance_point_tpose()
 */
Temporal *
tdistance_tpose_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_geo(temp, gs) || gserialized_is_empty(gs))
    return NULL;

  Temporal *tpoint = tpose_to_tpoint(temp);
  Temporal *result = tdistance_tgeo_geo((const Temporal *) tpoint, gs, true);
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the temporal distance between a temporal pose and a pose
 * @param[in] temp Temporal pose
 * @param[in] pose Pose
 * @csqlfn #Tdistance_tpose_pose() #Tdistance_pose_tpose()
 */
Temporal *
tdistance_tpose_pose(const Temporal *temp, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_pose(temp, pose))
    return NULL;

  GSERIALIZED *geom = DatumGetGserializedP(
    datum_pose_geopoint(PointerGetDatum(pose)));
  Temporal *tpoint = tpose_to_tpoint(temp);
  Temporal *result = tdistance_tgeo_geo(tpoint, geom, true);
  pfree(geom); pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the temporal distance between two temporal poses
 * @param[in] temp1,temp2 Temporal poses
 * @csqlfn #Tdistance_tpose_tpose()
 */
Temporal *
tdistance_tpose_tpose(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_tpose(temp1, temp2))
    return NULL;

  Temporal *tpoint1 = tpose_to_tpoint(temp1);
  Temporal *tpoint2 = tpose_to_tpoint(temp2);
  Temporal *result = tdistance_tgeo_tgeo(tpoint1, tpoint2, true);
  pfree(tpoint1); pfree(tpoint2);
  return result;
}

/*****************************************************************************
 * Nearest approach instant (NAI)
 *****************************************************************************/

/**
 * @ingroup meos_pose_dist
 * @brief Return the nearest approach instant of the temporal pose and a
 * geometry
 * @param[in] temp Temporal pose
 * @param[in] gs Geometry
 * @csqlfn #NAI_tpose_geo() #NAI_geo_tpose()
 */
TInstant *
nai_tpose_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_geo(temp, gs) || gserialized_is_empty(gs))
    return NULL;

  Temporal *tpoint = tpose_to_tpoint(temp);
  TInstant *resultgeom = nai_tgeo_geo(tpoint, gs, true);
  /* We do not call the function tgeompointinst_tposeinst to avoid
   * roundoff errors. The closest point may be at an exclusive bound. */
  TInstant *result = nai_value_of(temp, resultgeom);
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the nearest approach instant of a pose and a temporal pose
 * @param[in] temp Temporal pose
 * @param[in] pose Pose
 * @csqlfn #NAI_tpose_pose() #NAI_pose_tpose()
 */
TInstant *
nai_tpose_pose(const Temporal *temp, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_pose(temp, pose))
    return NULL;

  GSERIALIZED *geom = DatumGetGserializedP(
    datum_pose_geopoint(PointerGetDatum(pose)));
  Temporal *tpoint = tpose_to_tpoint(temp);
  TInstant *res = nai_tgeo_geo(tpoint, geom, true);
  /* We do not call the function tgeompointinst_tposeinst to avoid
   * roundoff errors. The closest point may be at an exclusive bound. */
  TInstant *result = nai_value_of(temp, res);
  pfree(geom); pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the nearest approach instant of two temporal poses
 * @param[in] temp1,temp2 Temporal poses
 * @csqlfn #NAI_tpose_tpose()
 */
TInstant *
nai_tpose_tpose(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_tpose(temp1, temp2))
    return NULL;

  Temporal *dist = tdistance_tpose_tpose(temp1, temp2);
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
 * @ingroup meos_pose_dist
 * @brief Return the nearest approach distance of two temporal pose
 * and a geometry
 * @param[in] temp Temporal pose
 * @param[in] gs Geometry
 * @csqlfn #NAD_tpose_geo() #NAD_geo_tpose()
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tpose_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_geo(temp, gs))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs))
    return -1.0;

  GSERIALIZED *traj = tpose_trajectory(temp);
  double result = pose_geo_distance(traj, gs);
  pfree(traj);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the nearest approach distance of a temporal pose and a
 * spatiotemporal box
 * @param[in] temp Temporal pose
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #NAD_tpose_stbox() #NAD_stbox_tpose()
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tpose_stbox(const Temporal *temp, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_stbox(temp, bbox))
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

  GSERIALIZED *traj = tpose_trajectory(temp1);
  GSERIALIZED *geo = stbox_geo(bbox);
  double result = pose_geo_distance(traj, geo);
  pfree(traj); pfree(geo);
  if (hast)
    pfree(temp1);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the nearest approach distance of a temporal pose
 * and a pose
 * @param[in] temp Temporal pose
 * @param[in] pose Pose
 * @csqlfn #NAD_tpose_pose() #NAD_pose_tpose()
 * @errval -1.0
 */
double
nad_tpose_pose(const Temporal *temp, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_pose(temp, pose))
    return -1.0;

  GSERIALIZED *geom = DatumGetGserializedP(
    datum_pose_geopoint(PointerGetDatum(pose)));
  GSERIALIZED *traj = tpose_trajectory(temp);
  double result = pose_geo_distance(traj, geom);
  pfree(traj); pfree(geom);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the nearest approach distance of two temporal poses
 * @param[in] temp1,temp2 Temporal poses
 * @csqlfn #NAD_tpose_tpose()
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tpose_tpose(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_tpose(temp1, temp2))
    return -1.0;

  int last_errno = meos_errno_reset();
  Temporal *dist = tdistance_tpose_tpose(temp1, temp2);
  /* The temporal distance is NULL where the operands share no time, which
   * is an answer, and where it raises an error */
  double result = -1.0;
  if (dist)
  {
    result = DatumGetFloat8(temporal_min_value(dist));
    pfree(dist);
  }
  return distance_result(result, last_errno);
}

/*****************************************************************************
 * ShortestLine
 *****************************************************************************/

/**
 * @ingroup meos_pose_dist
 * @brief Return the line connecting the nearest approach point between a
 * geometry and a temporal pose
 * @param[in] temp Temporal pose
 * @param[in] gs Geometry
 * @csqlfn #Shortestline_tpose_geo() #Shortestline_geo_tpose()
 */
GSERIALIZED *
shortestline_tpose_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_geo(temp, gs) || gserialized_is_empty(gs))
    return NULL;

  Temporal *tpoint = tpose_to_tpoint(temp);
  GSERIALIZED *result = shortestline_tgeo_geo(tpoint, gs, true);
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the line connecting the nearest approach point between a
 * pose and a temporal pose
 * @param[in] temp Temporal pose
 * @param[in] pose Pose
 * @csqlfn #Shortestline_tpose_pose() #Shortestline_pose_tpose()
 */
GSERIALIZED *
shortestline_tpose_pose(const Temporal *temp, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_pose(temp, pose))
    return NULL;

  GSERIALIZED *geom = DatumGetGserializedP(
    datum_pose_geopoint(PointerGetDatum(pose)));
  Temporal *tpoint = tpose_to_tpoint(temp);
  GSERIALIZED *result = shortestline_tgeo_geo(tpoint, geom, true);
  pfree(geom); pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_dist
 * @brief Return the line connecting the nearest approach point between two
 * temporal networks
 * @param[in] temp1,temp2 Temporal poses
 * @csqlfn #Shortestline_tpose_tpose()
 */
GSERIALIZED *
shortestline_tpose_tpose(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_tpose(temp1, temp2))
    return NULL;

  Temporal *tpoint1 = tpose_to_tpoint(temp1);
  Temporal *tpoint2 = tpose_to_tpoint(temp2);
  GSERIALIZED *result = shortestline_tgeo_tgeo(tpoint1, tpoint2, true);
  pfree(tpoint1); pfree(tpoint2);
  return result;
}

/*****************************************************************************/
