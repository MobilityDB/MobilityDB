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
 * @brief Functions for temporal network points
 */

#ifndef __TNPOINT_H__
#define __TNPOINT_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos_npoint.h>
#include "temporal/temporal.h"

/*****************************************************************************
 * fmgr macros
 *****************************************************************************/

/* Npoint */
#define DatumGetNpointP(X)         ((Npoint *) DatumGetPointer(X))
#define NpointPGetDatum(X)         PointerGetDatum(X)
#define PG_GETARG_NPOINT_P(X)      DatumGetNpointP(PG_GETARG_DATUM(X))
#define PG_RETURN_NPOINT_P(X)      PG_RETURN_POINTER(X)

/* Nsegment */
#define DatumGetNsegmentP(X)       ((Nsegment *) DatumGetPointer(X))
#define NsegmentPGetDatum(X)       PointerGetDatum(X)
#define PG_GETARG_NSEGMENT_P(X)    DatumGetNsegmentP(PG_GETARG_DATUM(X))
#define PG_RETURN_NSEGMENT_P(X)    PG_RETURN_POINTER(X)

/*****************************************************************************
 * Npoint functions
 *****************************************************************************/

/* Input functions */

extern TInstant *tnpointinst_in(const char *str);
extern TSequence *tnpointseq_in(const char *str, interpType interp);
extern TSequenceSet *tnpointseqset_in(const char *str);

/* Validity functions */

pg_nodiscard extern bool ensure_route_exists(int64 rid);
pg_nodiscard extern bool ensure_valid_route(const GSERIALIZED *line, int32_t srid);
pg_nodiscard extern bool ensure_valid_position(double pos);
pg_nodiscard extern bool ensure_valid_tnpoint_npoint(const Temporal *temp,
  const Npoint *np);
pg_nodiscard extern bool ensure_valid_tnpoint_npointset(const Temporal *temp, const Set *s);
pg_nodiscard extern bool ensure_valid_tnpoint_geo(const Temporal *temp,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_tnpoint_stbox(const Temporal *temp, const STBox *box);
pg_nodiscard extern bool ensure_valid_tnpoint_tnpoint(const Temporal *temp1,
  const Temporal *temp2);

extern int tnpointsegms_meet(const Datum values[4],
  const TimestampTz t[4], TimestampTz lower, TimestampTz upper, int *slower,
  int *supper, TimestampTz *at);
extern bool tnpointsegm_crossing(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper, TimestampTz *t);

extern bool common_rid_tnpoint_npoint(const Temporal *temp, const Npoint *np);
extern bool common_rid_tnpoint_npointset(const Temporal *temp, const Set *s);

/* Collinear functions */

extern bool srid_matches_ways(int32_t srid);
pg_nodiscard extern bool ensure_srid_ways(int32_t srid);
extern bool npoint_collinear(const Npoint *np1, const Npoint *np2,
  const Npoint *np3, TimestampTz t1, TimestampTz t2, TimestampTz t3);

/* Interpolation functions */

extern Npoint *npointsegm_interpolate(const Npoint *start, const Npoint *end,
  long double ratio);

/* General functions */

extern double route_construction_bound(const LWLINE *line);
extern bool route_constructs_point(const GSERIALIZED *line,
  const GSERIALIZED *gs);
extern void route_nearest_update(const GSERIALIZED *gs, int64 gid,
  const GSERIALIZED *line, double tolerance, bool constructed, int64 *min_gid,
  double *min_dist, double *min_pos);
extern Npoint *geompoint_route_npoint(const GSERIALIZED *gs, double tolerance,
  bool constructed);
extern GSERIALIZED *npointarr_geom(Npoint **points, int count);
extern GSERIALIZED *nsegmentarr_geom(Nsegment **segments, int count);
extern Nsegment **nsegmentarr_normalize(Nsegment **segments, int *count);

/* Input/output functions */

extern char *npoint_wkt_out(Datum value, int maxdd, size_t *size_out);

/* Constructor functions */

extern void npoint_set(int64 rid, double pos, Npoint *np);
extern size_t npoint_sortkey_size(void);
extern uint8_t *npoint_sortkey_put(const Npoint *np, uint8_t *out);
extern size_t nsegment_sortkey_size(void);
extern uint8_t *nsegment_sortkey_put(const Nsegment *ns, uint8_t *out);
extern uint8_t *nsegment_sortkey_intl(const Nsegment *ns, size_t *size);
extern void nsegment_set(int64 rid, double pos1, double pos2, Nsegment *ns);

/* Transformation functions */

extern Datum datum_npoint_round(Datum npoint, Datum size);

/*****************************************************************************
 * Temporal network point functions
 *****************************************************************************/

/* Input/output functions */

/* Conversion functions */

extern const LWLINE *route_line_bound(int64 rid, double *bound,
  const double **fracs);
extern void route_point_at(const POINTARRAY *pa, double length,
  const double *fracs, double fraction, POINT4D *pt);
extern double *route_segment_fractions(const POINTARRAY *pa);
extern double *route_vertex_positions(const POINTARRAY *pa, int *count);
extern TInstant *tnpointinst_tgeompointinst(const TInstant *inst,
  double *bound);
extern TSequence *tnpointseq_tgeompointseq_disc(const TSequence *seq,
  double *bound);
extern TSequence *tnpointseq_tgeompointseq_cont(const TSequence *seq,
  double *bound);
extern TSequenceSet *tnpointseqset_tgeompointseqset(const TSequenceSet *ss,
  double *bound);
extern Temporal *tnpoint_tgeompoint_bound(const Temporal *temp,
  double *bound);

extern TInstant *tgeompointinst_tnpointinst(const TInstant *inst);
extern TSequence *tgeompointseq_tnpointseq(const TSequence *seq);
extern TSequenceSet *tgeompointseqset_tnpointseqset(const TSequenceSet *ss);

/* Accessor functions */

extern Nsegment **tnpointinst_positions(const TInstant *inst);
extern Nsegment **tnpointseq_positions(const TSequence *seq, int *count);
extern Nsegment **tnpointseqset_positions(const TSequenceSet *ss, int *count);
extern int64 tnpointinst_route(const TInstant *inst);
extern Set *tnpointinst_routes(const TInstant *inst);
extern Set *tnpointseq_disc_routes(const TSequence *is);
extern Set *tnpointseq_cont_routes(const TSequence *seq);
extern Set *tnpointseqset_routes(const TSequenceSet *ss);

extern Nsegment *tnpointseq_linear_positions(const TSequence *seq);

extern Temporal *tnpoint_restrict_stbox(const Temporal *temp, const STBox *box,
  bool border_inc, bool atfunc);
extern Temporal *tnpoint_restrict_npoint(const Temporal *temp, const Npoint
  *np, bool atfunc);
extern Temporal *tnpoint_restrict_npointset(const Temporal *temp, const Set *s,
  bool atfunc);

/*****************************************************************************/

#endif /* __TNPOINT_H__ */
