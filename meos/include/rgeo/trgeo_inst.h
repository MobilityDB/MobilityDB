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
 * @brief Functions for temporal rigid instant geometries
 */

#ifndef __TRGEO_INST_H__
#define __TRGEO_INST_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include "temporal/temporal.h"
#include "pose/pose.h"

/*****************************************************************************
 * General functions
 *****************************************************************************/

extern const GSERIALIZED *trgeoinst_geom_p(const TInstant *inst);
extern size_t trgeoinst_pose_varsize(const TInstant *inst);
extern void trgeoinst_set_pose(TInstant *inst);
extern TInstant *trgeoinst_tposeinst(const TInstant *inst);

/* Constructor functions */

extern bool trgeoinst_make_valid(const GSERIALIZED *gs, const Pose *pose);
extern TInstant *trgeoinst_make1(const GSERIALIZED *geom, const Pose *pose,
  TimestampTz t);

/* Transformation functions */

extern TInstant *trgeoseq_as_tinstant(const TSequence *seq);
extern TInstant *trgeoseqset_as_tinstant(const TSequenceSet *ts);

/*****************************************************************************/

#endif /* __TRGEO_INST_H__ */
