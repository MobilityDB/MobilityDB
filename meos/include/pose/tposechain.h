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
 * @brief General functions for temporal pose chains
 */

#ifndef __TPOSECHAIN_H__
#define __TPOSECHAIN_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_pose.h>
#include "temporal/temporal.h"

/*****************************************************************************/

/* Input functions */

extern TInstant *tposechaininst_in(const char *str);
extern TSequence *tposechainseq_in(const char *str, interpType interp);
extern TSequenceSet *tposechainseqset_in(const char *str);

/* Validity functions */

pg_nodiscard extern bool ensure_valid_tposechain_geo(const Temporal *temp,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_tposechain_posechain(const Temporal *temp,
  const PoseChain *pc);
pg_nodiscard extern bool ensure_valid_tposechain_stbox(const Temporal *temp,
  const STBox *box);
pg_nodiscard extern bool ensure_valid_tposechain_tposechain(const Temporal *temp1,
  const Temporal *temp2);
pg_nodiscard extern bool ensure_same_count_tposechaininst(const TInstant *inst1,
  const TInstant *inst2);

/* Restriction functions */

extern Temporal *tposechain_restrict_stbox(const Temporal *temp,
  const STBox *box, bool border_inc, bool atfunc);

/* Intersection functions */

extern int tposechainsegm_intersection_value(Datum start, Datum end,
  Datum value, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2);
extern int tposechainsegm_intersection(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2);

/*****************************************************************************/

#endif /* __TPOSECHAIN_H__ */
