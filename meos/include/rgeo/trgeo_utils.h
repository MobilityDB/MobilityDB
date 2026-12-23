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
 * @brief Utility functions for temporal rigid geometries
 */

#ifndef __TRGEO_UTILS_H__
#define __TRGEO_UTILS_H__

/* Postgres */
#include <postgres.h>
/* MEOS */
#include "temporal/temporal.h"
#include "geo/geo_dyadic.h"
#include "pose/pose.h"

/*****************************************************************************/

/**
 * @brief How the bodies of two temporal rigid geometries are related, which
 * tells where their placed bodies are one (#trgeo_bodies_motion)
 */
typedef enum
{
  TRGEO_BODIES_SAME,        /**< One body, placed alike where the poses are */
  TRGEO_BODIES_APART,       /**< No rigid motion maps one onto the other */
  TRGEO_BODIES_CONGRUENT,   /**< One rigid motion, not the identity, does */
  TRGEO_BODIES_DEGENERATE,  /**< The vertices fix no rigid motion */
} TrgeoBodies;

/**
 * @brief The rigid motion `b = R a + c` mapping the body of a temporal rigid
 * geometry onto another, every term over the positive denominator @p den,
 * held exactly: in 2D `R` is the rotation by `phi`, in 3D the rotation of a
 * quaternion `k`, whose scale does not matter
 */
typedef struct
{
  const DyadicWide *den;    /**< The denominator, |u|^2 of an edge u in 2D,
                                 |u x u2|^2 of two edges in 3D */
  const DyadicWide *cos;    /**< den cos(phi), in 2D */
  const DyadicWide *sin;    /**< den sin(phi), in 2D */
  DyadicWide *k[4];         /**< The quaternion (W, X, Y, Z), in 3D */
  DyadicWide *c[3];         /**< den c */
} TrgeoMotion;

extern TrgeoBodies trgeo_bodies_motion(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2, DyadicWideArena *ar, TrgeoMotion *m);
pg_nodiscard extern bool ensure_same_geom(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2);
extern double geom_radius(const GSERIALIZED *gs);

/*****************************************************************************/

#endif /* __TRGEO_UTILS_H__ */
