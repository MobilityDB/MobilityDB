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

#ifndef __TCBUFFER_H__
#define __TCBUFFER_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include "temporal/temporal.h"
#include "cbuffer/cbuffer.h"

/*****************************************************************************/

/* Input functions */

extern TInstant *tcbufferinst_in(const char *str);
extern TSequence *tcbufferseq_in(const char *str, interpType interp);
extern TSequenceSet *tcbufferseqset_in(const char *str);

/* Validity functions */

pg_nodiscard extern bool ensure_valid_tcbuffer_cbuffer(const Temporal *temp,
  const Cbuffer *cb);
pg_nodiscard extern bool ensure_valid_tcbuffer_geo(const Temporal *temp,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_tcbuffer_stbox(const Temporal *temp,
  const STBox *box);
pg_nodiscard extern bool ensure_valid_tcbuffer_tcbuffer(const Temporal *temp1,
  const Temporal *temp2);

/* Interpolation functions */

extern int tcbuffersegm_intersection_value(Datum start, Datum end,
  Datum value, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2);
extern bool tcbuffersegm_meet(Datum start, Datum end, Datum value);
extern int tcbuffersegms_meet(const Datum values[4],
  const TimestampTz t[4], TimestampTz lower, TimestampTz upper, int *slower,
  int *supper, TimestampTz *at);
extern bool tcbuffersegm_crossing(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper, TimestampTz *t);

extern void tcbufferinst_disc(const TInstant *inst, double *x, double *y,
  double *r);
extern void tcbuffersegm_discs(const Cbuffer *s1, const Cbuffer *e1,
  const Cbuffer *s2, const Cbuffer *e2, double seg[4][2], double rad[4]);
extern int tcbuffersegm_length_roots_xy(double dx0, double dy0, double dx,
  double dy, double l0, double l1, long double roots[2]);
extern int tcbuffersegm_dwithin_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum dist, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values, int cap);
extern int tcbuffersegm_contains_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum strict, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values, int cap);
extern bool tcbuffersegm_contains_inside(Datum start1, Datum end1,
  Datum start2, Datum end2, Datum strict, bool ever);
extern int tcbuffersegm_tdwithin_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum dist, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values, int cap);
extern bool tcbuffersegm_tdwithin_at(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum dist, TimestampTz lower, TimestampTz upper,
  TimestampTz t);
extern int tcbuffersegm_distance_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum dist UNUSED, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values, int cap);

/* Native temporal within relationship helpers */

extern Temporal *tcbuffer_expand_intl(const Temporal *temp, double dist);
extern Temporal *tcbuffer_scale_pow2(const Temporal *temp, double scale);
extern void *tcbuffer_geo_ctx_make(const GSERIALIZED *gs, bool boundary);
extern void tcbuffer_geo_ctx_free(void *ctx);
extern void *tcbuffer_disc_ctx_make(const Cbuffer *cb,
  bool container_is_temporal);
extern void tcbuffer_disc_ctx_free(void *ctx);
extern int tcbuffer_geo_ctx_nsegs(const void *ctx);
extern int tcbufferseg_roots_max(const void *ctx);
extern bool tcbuffer_disc_within_ctx(const Cbuffer *cb, double dist,
  const void *ctx);
extern int tcbufferseg_within_exact_ctx(const Cbuffer *cb1,
  const Cbuffer *cb2, double dist, const void *ctxv, int64 D, int64 *lo,
  int64 *hi);
extern bool tcbufferseg_ever_within_ctx(const Cbuffer *cb1,
  const Cbuffer *cb2, double dist, const void *ctxv, bool lower_inc,
  bool upper_inc);
extern int tcbufferseg_contacts_ctx(const Cbuffer *cb1, const Cbuffer *cb2,
  const void *ctxv, int64 D, TimestampTz lower, bool first, int64 *out);
extern bool tcbuffer_disc_touch_ctx(const Cbuffer *cb, const void *ctx);
extern bool tcbuffer_disc_contains_ctx(const Cbuffer *cb, const void *ctx,
  bool strict);
extern int tcbuffer_disc_seg_period(const Cbuffer *cb1, const Cbuffer *cb2,
  const void *ctxv, bool strict, int64 D, int64 *n1, int64 *n2);
extern bool tcbuffer_disc_seg_inside(const Cbuffer *cb1, const Cbuffer *cb2,
  const void *ctxv, bool strict, bool ever);
extern int tcbufferseg_boundary_roots(const Cbuffer *cb1, const Cbuffer *cb2,
  const void *ctx, double *outt, int maxout);
extern bool tcbufferseg_clear_of_box_ctx(const Cbuffer *cb1,
  const Cbuffer *cb2, const void *ctx);

/*****************************************************************************/

#endif /* __TCBUFFER_H__ */
