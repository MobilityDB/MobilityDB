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
 * @brief Relationships of temporal rigid geometries in linear motion
 */

#ifndef __TRGEO_SWEPT_H__
#define __TRGEO_SWEPT_H__

/* MEOS */
#include "temporal/temporal.h"
#include "geo/tgeo_tempspatialrels.h"

/*****************************************************************************/

extern const LWGEOM *swept_unread(const LWGEOM *geom);
extern bool swept_reads(const GSERIALIZED *gs);
extern bool swept_dwithin_meets(const Temporal *temp1, const Temporal *temp2,
  const GSERIALIZED *gs, double dist);
extern int ea_sweptrel_trgeometry_geo(const Temporal *temp,
  const GSERIALIZED *gs, tgeoRel rel, bool invert, bool ever);
extern int ea_sweptrel_trgeometry_trgeometry(const Temporal *temp1,
  const Temporal *temp2, tgeoRel rel, bool ever);
extern Temporal *tsweptrel_trgeometry_geo(const Temporal *temp,
  const GSERIALIZED *gs, tgeoRel rel, bool invert);
extern Temporal *tsweptrel_trgeometry_trgeometry(const Temporal *temp1,
  const Temporal *temp2, tgeoRel rel);

/*****************************************************************************/

#endif /* __TRGEO_SWEPT_H__ */
