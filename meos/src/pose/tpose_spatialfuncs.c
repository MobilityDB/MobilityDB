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
 * @brief Spatial functions for temporal pose objects
 */

/* C */
#include <stdio.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include <meos_pose.h>
#include "pose/pose.h"
#include "pose/tpose.h"
#include "geo/tgeo_spatialfuncs.h"
#include "rgeo/trgeo_utils.h"

/*****************************************************************************
 * Trajectory function
 *****************************************************************************/

/**
 * @ingroup meos_pose_accessor
 * @brief Return the trajectory of a temporal pose
 * @param[in] temp Temporal pose
 * @csqlfn #Tpose_trajectory()
 */
GSERIALIZED *
tpose_trajectory(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  Temporal *tpoint = tpose_to_tpoint(temp);
  GSERIALIZED *result = tpoint_trajectory(tpoint, UNARY_UNION_NO);
  pfree(tpoint);
  return result;
}

/*****************************************************************************
 * Restriction functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_pose_restrict
 * @brief Return a temporal pose restricted to (the complement of) a geometry
 */
Temporal *
tpose_restrict_geom(const Temporal *temp, const GSERIALIZED *gs, bool atfunc)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_geo(temp, gs) || ! ensure_has_not_Z_geo(gs))
    return NULL;

  /* Empty geometry */
  if (gserialized_is_empty(gs))
    return atfunc ? NULL : temporal_copy(temp);

  Temporal *tpoint = tpose_to_tpoint(temp);
  Temporal *res = tgeo_restrict_geom(tpoint, gs, atfunc);
  Temporal *result = NULL;
  if (res)
  {
    /* We do not call the function tgeompoint_tpose to avoid roundoff errors */
    SpanSet *ss = temporal_time(res);
    result = temporal_restrict_tstzspanset(temp, ss, REST_AT);
    pfree(res); pfree(ss);
  }
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal pose restricted to a geometry
 * @param[in] temp Temporal pose
 * @param[in] gs Geometry
 * @csqlfn #Tpose_at_geom()
 */
Temporal *
tpose_at_geom(const Temporal *temp, const GSERIALIZED *gs)
{
  return tpose_restrict_geom(temp, gs, REST_AT);
}

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal point restricted to (the complement of) a geometry
 * @param[in] temp Temporal pose
 * @param[in] gs Geometry
 * @csqlfn #Tpose_minus_geom()
 */
Temporal *
tpose_minus_geom(const Temporal *temp, const GSERIALIZED *gs)
{
  return tpose_restrict_geom(temp, gs, REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_pose_restrict
 * @brief Return a temporal pose restricted to (the complement of) a
 * spatiotemporal box
 * @param[in] temp Temporal pose
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tpose_restrict_stbox(const Temporal *temp, const STBox *box, bool border_inc,
  bool atfunc)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpose_stbox(temp, box))
    return NULL;

  Temporal *tgeom = tpose_to_tpoint(temp);
  Temporal *tgeomres = tgeo_restrict_stbox(tgeom, box, border_inc, atfunc);
  Temporal *result = NULL;
  if (tgeomres)
  {
    /* We do not call the function tgeompoint_tpose to avoid
     * roundoff errors */
    SpanSet *ss = temporal_time(tgeomres);
    result = temporal_restrict_tstzspanset(temp, ss, REST_AT);
    pfree(tgeomres);
    pfree(ss);
  }
  pfree(tgeom);
  return result;
}

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal pose restricted to a geometry
 * @param[in] temp Temporal pose
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @csqlfn #Tpose_at_stbox()
 */
Temporal *
tpose_at_stbox(const Temporal *temp, const STBox *bbox, bool border_inc)
{
  return tpose_restrict_stbox(temp, bbox, border_inc, REST_AT);
}

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal point restricted to (the complement of) a geometry
 * @param[in] temp Temporal pose
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @csqlfn #Tpose_minus_stbox()
 */
Temporal *
tpose_minus_stbox(const Temporal *temp, const STBox *bbox, bool border_inc)
{
  return tpose_restrict_stbox(temp, bbox, border_inc, REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_pose_restrict
 * @brief Return a temporal pose restricted to (the complement of) an elevation
 * span
 * @details The elevation of a pose is the elevation of its position, so the
 * restriction is taken on the temporal point of the positions and the result
 * is the temporal pose restricted to the times it keeps
 * @param[in] temp Temporal pose
 * @param[in] s Elevation span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tpose_restrict_elevation(const Temporal *temp, const Span *s, bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL); VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_has_Z(temp->temptype, temp->flags))
    return NULL;

  Temporal *tpoint = tpose_to_tpoint(temp);
  Temporal *res = tgeo_restrict_elevation_intl(tpoint, s, atfunc);
  Temporal *result = NULL;
  if (res)
  {
    /* We do not call the function tgeompoint_tpose to avoid roundoff errors */
    SpanSet *ss = temporal_time(res);
    result = temporal_restrict_tstzspanset(temp, ss, REST_AT);
    pfree(res); pfree(ss);
  }
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal pose restricted to an elevation span
 * @param[in] temp Temporal pose
 * @param[in] s Elevation span
 * @csqlfn #Tpose_at_elevation()
 */
Temporal *
tpose_at_elevation(const Temporal *temp, const Span *s)
{
  return tpose_restrict_elevation(temp, s, REST_AT);
}

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal pose restricted to the complement of an elevation
 * span
 * @param[in] temp Temporal pose
 * @param[in] s Elevation span
 * @csqlfn #Tpose_minus_elevation()
 */
Temporal *
tpose_minus_elevation(const Temporal *temp, const Span *s)
{
  return tpose_restrict_elevation(temp, s, REST_MINUS);
}

/*****************************************************************************/
