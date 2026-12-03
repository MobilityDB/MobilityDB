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
 * @brief Analytics function for temporal types
 */

#include "temporal/temporal_analytics.h"

#define _float_t double
#define EKF_N 6 /* [x,vx,y,vy,z,vz] */
#define EKF_M 3 /* measure positions [x,y,t] */

/* C */
#include <assert.h>
#include <math.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/timestamp.h>
/* PostGIS */
#include <liblwgeom_internal.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/temporal_tile.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "temporal/tinyekf_meos.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_spatialfuncs.h"
#if CBUFFER
  #include <meos_cbuffer.h>
#endif
#if POSE
  #include <meos_pose.h>
  #include "pose/pose.h"
#endif
#if POINTCLOUD
  #include <meos_pointcloud.h>
#endif
#if RGEO
  #include <meos_rgeo.h>
  #include "rgeo/trgeo.h"
  #include "rgeo/trgeo_seq.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/*****************************************************************************
 * Extended Kalman Filter (EKF) outlier filtering, adapting tinyEKF to MEOS
 *****************************************************************************/

/**
 * @brief Build constant-velocity F matrix for given dt (seconds), Jacobian of
 * state-transition function
 */
static inline void
ekf_build_F(_float_t F[EKF_N*EKF_N], double dt, int dims)
{
  memset(F, 0, sizeof(_float_t) * EKF_N * EKF_N);
  for (int i = 0; i < EKF_N; i++) F[i*EKF_N + i] = 1.0;
  if (dims >= 1) F[0*EKF_N + 1] = (_float_t) dt; /* x += vx*dt */
  if (dims >= 2) F[2*EKF_N + 3] = (_float_t) dt; /* y += vy*dt */
  if (dims >= 3) F[4*EKF_N + 5] = (_float_t) dt; /* z += vz*dt */
}

/**
 * @brief Build process noise Q for each used axis, process noise matrix
 */
static inline void
ekf_build_Q(_float_t Q[EKF_N*EKF_N], double dt, double q, int dims)
{
  memset(Q, 0, sizeof(_float_t) * EKF_N * EKF_N);
  double dt2 = dt * dt, dt3 = dt2 * dt, dt4 = dt2 * dt2;
  for (int ax = 0; ax < dims; ax++) {
    int p = ax * 2;     /* pos index: 0,2,4 */
    int v = ax * 2 + 1; /* vel index: 1,3,5 */
    Q[p*EKF_N + p] = (_float_t) (q * dt4 / 4.0);
    Q[p*EKF_N + v] = (_float_t) (q * dt3 / 2.0);
    Q[v*EKF_N + p] = (_float_t) (q * dt3 / 2.0);
    Q[v*EKF_N + v] = (_float_t) (q * dt2);
  }
}

/**
 * @brief Build H and hx given predicted state fx; only first dims are
 * measured, sensor-function Jacobian matrix
 */
static inline void
ekf_build_H_hx(_float_t H[EKF_M*EKF_N], _float_t hx[EKF_M], const _float_t fx[EKF_N], int dims)
{
  memset(H, 0, sizeof(_float_t) * EKF_M * EKF_N);
  for (int i = 0; i < EKF_M; i++) hx[i] = 0.0;
  for (int ax = 0; ax < dims; ax++) {
    int row = ax; /* 0..dims-1 */
    int pos = ax * 2;
    H[row*EKF_N + pos] = 1.0; /* measure position */
    hx[row] = fx[pos];
  }
}

/**
 * @brief Build R, measurement covariance
 */
static inline void
ekf_build_R(_float_t R[EKF_M*EKF_M], double variance, int dims)
{
  memset(R, 0, sizeof(_float_t) * EKF_M * EKF_M);
  for (int i = 0; i < dims; i++) R[i*EKF_M + i] = (_float_t) variance;
  /* Unused measurement rows get identity to keep inversion stable */
  for (int i = dims; i < EKF_M; i++) R[i*EKF_M + i] = 1.0;
}

/**
 * @brief  Compute sqrt(Mahalanobis^2) for innovation v and S^{-1}
 */
static inline double
innovation_distance(const _float_t v[EKF_M], const _float_t Sinv[EKF_M*EKF_M])
{
  double d2 = 0.0;
  for (int i = 0; i < EKF_M; i++) {
    double s = 0.0;
    for (int j = 0; j < EKF_M; j++) s += v[j] * Sinv[j*EKF_M + i];
    d2 += v[i] * s;
  }
  return sqrt(d2);
}

/**
 * @brief Return the instant of a value the filter computes at a timestamp,
 * or NULL when the value leaves the doubles
 * @details The value is computed by the filter, so it is tested as every
 * computed result is (#ensure_finite_result), and a point is made from its
 * coordinates by #tpointinst_make_coords without testing them again
 * @param[in] point True for a temporal geometry point, false for a temporal
 * float
 * @param[in] x,y,z Value or coordinates, @p y and @p z read for a point and
 * @p z only when @p hasz is true
 * @param[in] hasz True when the point has a Z
 * @param[in] srid SRID of the point
 * @param[in] t Timestamp
 */
static TInstant *
ekf_tinstant(bool point, double x, double y, double z, bool hasz,
  int32_t srid, TimestampTz t)
{
  if (! ensure_finite_result(x))
    return NULL;
  if (! point)
    return tinstant_make(Float8GetDatum(x), T_TFLOAT, t);
  if (! ensure_finite_result(y) || (hasz && ! ensure_finite_result(z)))
    return NULL;
  return tpointinst_make_coords(x, y, z, hasz, false, srid, t);
}

/**
 * @brief Filter a TSequence
 * @return NULL when a value the filter computes leaves the doubles
 */
static TSequence *
tsequence_extended_kalman_filter(const TSequence *seq,
  MeosType temptype, double gate, double q, double variance, bool to_drop)
{
  if (seq->count < 2)
    return tsequence_copy(seq);

  const TInstant *inst0 = TSEQUENCE_INST_N(seq, 0);

  /* Determine dimensionality */
  int dims = 1;
  bool hasz = false;
  int srid = 0;

  double x0 = 0.0, y0 = 0.0, z0 = 0.0;

  /* The only dispatch on the type: every later step reads the flag it sets */
  bool point;
  if (temptype == T_TFLOAT)
  {
    point = false;
    dims = 1;
    x0 = DatumGetFloat8(tinstant_value_p(inst0));
  }
  else if (temptype == T_TGEOMPOINT)
  {
    point = true;
    MeosType basetype = temptype_basetype(seq->temptype);
    int16 flags = spatial_flags(tinstant_value_p(inst0), basetype);
    hasz = FLAGS_GET_Z(flags);
    bool geodetic = FLAGS_GET_GEODETIC(flags);
    if (geodetic)
      return tsequence_copy(seq); /* v1: not supported on geodetic */

    dims = hasz ? 3 : 2;

    if (hasz)
    {
      const POINT3DZ *p0 = DATUM_POINT3DZ_P(tinstant_value_p(inst0));
      x0 = p0->x;
      y0 = p0->y;
      z0 = p0->z;
    }
    else
    {
      const POINT2D *p0 = DATUM_POINT2D_P(tinstant_value_p(inst0));
      x0 = p0->x;
      y0 = p0->y;
    }
    srid = spatial_srid(tinstant_value_p(inst0), basetype);
  }
  else
  {
    /* Not a supported type, just copy */
    return tsequence_copy(seq);
  }

  /* Initialize EKF - state vector + covariance */
  ekf_t ekf = {0};
  _float_t pdiag[EKF_N] = {0};
  for (int i = 0; i < EKF_N; i++) pdiag[i] = 1e3; /* broad initial covariance */
  ekf_initialize(&ekf, pdiag);

  /* Initial state: position in used dimensions, zero velocity, x is state vector */
  ekf.x[0] = (_float_t) x0; ekf.x[1] = 0;
  ekf.x[2] = (_float_t) (dims >= 2 ? y0 : 0.0); ekf.x[3] = 0;
  ekf.x[4] = (_float_t) (dims == 3 ? z0 : 0.0); ekf.x[5] = 0;

  TInstant **outinsts = palloc(sizeof(TInstant *) * seq->count);
  int outcount = 0;

  /* First output instant is the initial observation */
  TInstant *out = ekf_tinstant(point, x0, y0, z0, hasz, srid, inst0->t);
  if (! out)
  {
    pfree(outinsts);
    return NULL;
  }
  outinsts[outcount++] = out;

  TimestampTz prev_t = inst0->t;

  /* Loop for each subsequent instant */
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);

    double dt = (double) (inst->t - prev_t) / 1000000.0; /* seconds */
    if (dt < 0) dt = 0;

    /* Build F transition matrix*/
    _float_t F[EKF_N*EKF_N];
    /* Build Q process noise matrix */
    _float_t Q[EKF_N*EKF_N];
    ekf_build_F(F, dt, dims);
    ekf_build_Q(Q, dt, q, dims);

    /* Predict state: fx = F * x */
    _float_t fx[EKF_N] = {0};
    _mulvec(F, ekf.x, fx, EKF_N, EKF_N);
    ekf_predict(&ekf, fx, F, Q);

    _float_t H[EKF_M*EKF_N];
    _float_t hx[EKF_M];
    ekf_build_H_hx(H, hx, fx, dims);

    _float_t z[EKF_M] = {0};
    if (! point)
    {
      double zval = DatumGetFloat8(tinstant_value_p(inst));
      z[0] = (_float_t) zval;
    }
    else
    {
      if (hasz)
      {
        const POINT3DZ *p = DATUM_POINT3DZ_P(tinstant_value_p(inst));
        z[0] = (_float_t) p->x;
        if (dims >= 2) z[1] = (_float_t) p->y;
        if (dims == 3) z[2] = (_float_t) p->z;
      }
      else
      {
        const POINT2D *p = DATUM_POINT2D_P(tinstant_value_p(inst));
        z[0] = (_float_t) p->x;
        if (dims >= 2) z[1] = (_float_t) p->y;
      }
    }

    _float_t Rm[EKF_M*EKF_M];
    ekf_build_R(Rm, variance, dims);

    /* Gating: compute innovation and S^{-1} */
    _float_t Ht[EKF_N*EKF_M]; _transpose(H, Ht, EKF_M, EKF_N);
    _float_t PHt[EKF_N*EKF_M]; _mulmat(ekf.P, Ht, PHt, EKF_N, EKF_N, EKF_M);
    _float_t HP[EKF_M*EKF_N]; _mulmat(H, ekf.P, HP, EKF_M, EKF_N, EKF_N);
    _float_t HpHt[EKF_M*EKF_M]; _mulmat(HP, Ht, HpHt, EKF_M, EKF_N, EKF_M);
    _float_t S[EKF_M*EKF_M]; _addmat(HpHt, Rm, S, EKF_M, EKF_M);
    _float_t Sinv[EKF_M*EKF_M]; bool ok = invert(S, Sinv);
    _float_t v[EKF_M]; _sub(z, hx, v, EKF_M);
    double mdist = ok ? innovation_distance(v, Sinv) : 0.0;

    if (ok && mdist > gate)
    {
      if (!to_drop)
      {
        /* Keep predicted value without updating the state */
        out = ekf_tinstant(point, fx[0], fx[2], fx[4], hasz, srid, inst->t);
        if (! out)
        {
          pfree_array((void **) outinsts, outcount);
          return NULL;
        }
        outinsts[outcount++] = out;
      }
      /* Skip update to avoid contaminating state */
      prev_t = inst->t;
      continue;
    }

    /* Inlier: update and emit filtered value */
    (void) ekf_update(&ekf, z, hx, H, Rm);

    out = ekf_tinstant(point, ekf.x[0], ekf.x[2], ekf.x[4], hasz, srid,
      inst->t);
    if (! out)
    {
      pfree_array((void **) outinsts, outcount);
      return NULL;
    }
    outinsts[outcount++] = out;
    prev_t = inst->t;
  }

  return tsequence_make_free(outinsts, outcount, seq->period.lower_inc,
    seq->period.upper_inc, MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE_NO);
}

/**
 * @ingroup meos_temporal_analytics_simplify
 * @brief EKF-based outlier filtering for temporal floats/points
 * @csqlfn #Temporal_extended_kalman_filter()
 */
Temporal *
temporal_extended_kalman_filter(const Temporal *temp, double gate, double q,
  double variance, bool to_drop)
{
  /* Validate input */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_finite(gate) || ! ensure_finite(q) ||
      ! ensure_finite(variance))
    return NULL;
  if (! ensure_positive_datum(Float8GetDatum(gate), T_FLOAT8) ||
      ! ensure_positive_datum(Float8GetDatum(variance), T_FLOAT8) ||
      q < 0)
    return NULL;
  if (! (tnumber_type(temp->temptype) || temp->temptype == T_TGEOMPOINT))
    return temporal_copy(temp);

  switch (temp->subtype) {
    case TINSTANT:
      return temporal_copy(temp);
    case TSEQUENCE:
    {
      const TSequence *seq = (const TSequence *) temp;
      return (Temporal *) tsequence_extended_kalman_filter(seq, temp->temptype,
        gate, q, variance, to_drop);
    }
    default: /* TSEQUENCESET */
    {
      const TSequenceSet *ss = (const TSequenceSet *) temp;
      TSequence **seqs = palloc(sizeof(TSequence *) * ss->count);
      for (int i = 0; i < ss->count; i++) {
        const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
        seqs[i] = tsequence_extended_kalman_filter(seq, temp->temptype,
          gate, q, variance, to_drop);
        /* A value the filter computes left the doubles */
        if (! seqs[i])
        {
          pfree_array((void **) seqs, i);
          return NULL;
        }
      }
      return (Temporal *) tsequenceset_make_free(seqs, ss->count, NORMALIZE_NO);
    }
  }
}

/*****************************************************************************
 * Reachability filter
 *****************************************************************************/

/** Number of the first reports among which the seed of the walk is chosen */
#define REACH_HEAD 11

/**
 * @brief State of the reachability filter of a stream of reports
 * @details The reports are walked in the order of their times: a report is
 * kept when the last kept report could reach it at the maximum speed. The
 * walk trusts its first report, so its seed is chosen among the first
 * #REACH_HEAD reports, which the state holds until they have arrived, and
 * the reports before the seed are walked backwards from it. The state counts
 * the reports, those unreachable from the report before, and the kept ones,
 * and holds the kept reports not yet handed back by
 * #reachabilitystate_instants.
 */
struct ReachabilityState
{
  MeosType temptype;      /**< Temporal type of the reports */
  int16 flags;            /**< Flags of the first report */
  int32_t srid;           /**< SRID of the reports, 0 for a temporal float */
  double maxspeed;        /**< Maximum speed, in units per second */
  bool seeded;            /**< True when the seed has been chosen */
  int reports;            /**< Number of reports */
  int unreachable;        /**< Number of reports unreachable from the one before */
  int kept;               /**< Number of kept reports */
  TInstant *previous;     /**< Last report */
  TInstant *anchor;       /**< Last kept report, once the seed is chosen */
  int nhead;              /**< Number of reports held until the seed is chosen */
  TInstant *head[REACH_HEAD]; /**< Reports held until the seed is chosen */
  int npending;           /**< Number of kept reports not yet handed back */
  int maxpending;         /**< Room for kept reports not yet handed back */
  TInstant **pending;     /**< Kept reports not yet handed back */
};

/**
 * @brief Ensure that the reports of a temporal type can be walked: a
 * temporal float, whose distance is the difference of its values, or a
 * temporal point, whose distance is the planar or the geodetic one
 * @details The types are those of #temporal_extended_kalman_filter and the
 * temporal geography point
 */
static bool
ensure_reachability_type(MeosType temptype)
{
  if (temptype == T_TFLOAT || temptype == T_TGEOMPOINT ||
      temptype == T_TGEOGPOINT)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The reachability filter applies to temporal floats and temporal points, not to %s",
    meostype_name(temptype));
  return false;
}

/**
 * @brief Return the distance between the values of two reports: the
 * difference of two floats, the planar distance of two geometry points, the
 * distance on the spheroid of two geography points, as PostGIS computes it
 * for two geographies
 * @details The point distances are those #pt_distance_fn selects
 */
static double
reach_distance(const ReachabilityState *state, const TInstant *inst1,
  const TInstant *inst2)
{
  Datum value1 = tinstant_value_p(inst1);
  Datum value2 = tinstant_value_p(inst2);
  switch (state->temptype)
  {
    case T_TFLOAT:
      return fabs(DatumGetFloat8(value1) - DatumGetFloat8(value2));
    case T_TGEOMPOINT:
      return DatumGetFloat8(MEOS_FLAGS_GET_Z(state->flags) ?
        datum_pt_distance3d(value1, value2) :
        datum_pt_distance2d(value1, value2));
    case T_TGEOGPOINT:
      return geog_distance(DatumGetGserializedP(value1),
        DatumGetGserializedP(value2), true);
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown type for the reachability filter: %s",
        meostype_name(state->temptype));
      return -1.0;
  }
}

/**
 * @brief Return true when the second report can be reached from the first
 * one at the maximum speed of the state, whatever their order in time
 */
static bool
reach(const ReachabilityState *state, const TInstant *inst1,
  const TInstant *inst2)
{
  TimestampTz dt = inst2->t > inst1->t ? inst2->t - inst1->t :
    inst1->t - inst2->t;
  return reach_distance(state, inst1, inst2) <=
    state->maxspeed * ((double) dt / USECS_PER_SEC);
}

/**
 * @brief Append a kept report to the reports of a state not yet handed back,
 * which take the ownership of the report
 */
static void
reachabilitystate_keep(ReachabilityState *state, TInstant *inst)
{
  if (state->npending == state->maxpending)
  {
    state->maxpending = state->maxpending ? state->maxpending * 2 : 16;
    state->pending = state->pending ?
      repalloc(state->pending, sizeof(TInstant *) * state->maxpending) :
      palloc(sizeof(TInstant *) * state->maxpending);
  }
  state->pending[state->npending++] = inst;
  state->kept++;
}

/**
 * @brief Choose the seed among the reports held by a state, the earliest one
 * that a majority of the others can reach, walk the reports before it
 * backwards and those after it forwards, and keep the last kept one as the
 * anchor of the walk
 */
static void
reachabilitystate_seed(ReachabilityState *state)
{
  int n = state->nhead;
  TInstant **head = state->head;
  int seed = 0;
  for (int i = 0; i < n; i++)
  {
    int ok = 0;
    for (int j = 0; j < n; j++)
      if (j != i && head[j]->t != head[i]->t && reach(state, head[i], head[j]))
        ok++;
    if (ok * 2 >= n - 1)
    {
      seed = i;
      break;
    }
  }
  bool kept[REACH_HEAD] = {false};
  kept[seed] = true;
  int anchor = seed;
  for (int i = seed - 1; i >= 0; i--)
  {
    if (reach(state, head[anchor], head[i]))
    {
      kept[i] = true;
      anchor = i;
    }
  }
  anchor = seed;
  for (int i = seed + 1; i < n; i++)
  {
    if (head[i]->t > head[anchor]->t && reach(state, head[anchor], head[i]))
    {
      kept[i] = true;
      anchor = i;
    }
  }
  state->anchor = tinstant_copy(head[anchor]);
  for (int i = 0; i < n; i++)
  {
    if (kept[i])
      reachabilitystate_keep(state, head[i]);
    else
      pfree(head[i]);
    head[i] = NULL;
  }
  state->nhead = 0;
  state->seeded = true;
}

/**
 * @ingroup meos_temporal_agg
 * @brief Release a reachability state and every report it holds
 * @details A stream releases the state of a walk with this function after
 * #reachabilitystate_close, having read its counts
 * @param[in] state State @nullable @freed
 */
void
reachabilitystate_free(ReachabilityState *state)
{
  if (! state)
    return;
  if (state->previous)
    pfree(state->previous);
  if (state->anchor)
    pfree(state->anchor);
  for (int i = 0; i < state->nhead; i++)
    pfree(state->head[i]);
  for (int i = 0; i < state->npending; i++)
    pfree(state->pending[i]);
  if (state->pending)
    pfree(state->pending);
  pfree(state);
}

/**
 * @brief Close the walk of a value and release its state: return the kept
 * reports not yet handed back, whose ownership passes to the caller, or NULL
 * when the reports are dropped whole, because more than half of them are
 * unreachable from the report before
 * @details The close of a value, which has handed back no report before, is
 * the close of a stream, #reachabilitystate_close, followed by the drop rule
 * and #reachabilitystate_free
 * @param[in] state State, which is released
 * @param[out] count Number of reports returned
 */
static TInstant **
reachabilitystate_finish(ReachabilityState *state, int *count)
{
  TInstant **result = reachabilitystate_close(state, count);
  if (state->unreachable * 2 > state->reports)
  {
    for (int i = 0; i < *count; i++)
      pfree(result[i]);
    pfree(result);
    *count = 0;
    result = NULL;
  }
  reachabilitystate_free(state);
  return result;
}

/**
 * @ingroup meos_temporal_agg
 * @brief Transition function of the reachability filter: walk a report
 * @details The reports arrive in the order of their times, and a report at
 * the time of the report before is the same report, which is walked once:
 * it is neither counted nor decided again. A report is kept
 * when the last kept report could reach it at the maximum speed. The first
 * #REACH_HEAD reports are held until the seed of the walk is chosen among
 * them; every later report is decided when it arrives.
 * @param[in,out] state State, NULL for the first report @nullable
 * @param[in] inst Report
 * @param[in] maxspeed Maximum speed, in units of the values per second
 * @return The state
 * @errval NULL
 * @csqlfn #Temporal_reachability_filter_transfn()
 */
ReachabilityState *
temporal_reachability_filter_transfn(ReachabilityState *state,
  const TInstant *inst, double maxspeed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(inst, NULL);
  if (! ensure_temporal_isof_subtype((const Temporal *) inst, TINSTANT))
    return NULL;
  if (! state)
  {
    if (! ensure_finite(maxspeed) ||
        ! ensure_positive_datum(Float8GetDatum(maxspeed), T_FLOAT8) ||
        ! ensure_reachability_type(inst->temptype))
      return NULL;
    state = palloc0(sizeof(ReachabilityState));
    state->temptype = inst->temptype;
    state->flags = inst->flags;
    state->srid = tpoint_type(inst->temptype) ?
      tspatial_srid((const Temporal *) inst) : 0;
    state->maxspeed = maxspeed;
  }
  else
  {
    if (maxspeed != state->maxspeed)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The maximum speed of a reachability filter cannot change");
      return NULL;
    }
    if (inst->temptype != state->temptype)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "The reports of a reachability filter must be of the same type");
      return NULL;
    }
    if (tpoint_type(inst->temptype) &&
        (! ensure_same_srid(state->srid, tspatial_srid((const Temporal *) inst)) ||
         ! ensure_same_spatial_dimensionality(state->flags, inst->flags)))
      return NULL;
    if (inst->t < state->previous->t)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The reports of a reachability filter must arrive in increasing time");
      return NULL;
    }
    /* A report at the time of the report before is the same report, which
     * is walked once, as temporal_reachability_filter walks it */
    if (inst->t == state->previous->t)
      return state;
  }

  /* Count the reports unreachable from the report before */
  state->reports++;
  if (state->previous)
  {
    if (! reach(state, state->previous, inst))
      state->unreachable++;
    pfree(state->previous);
  }
  state->previous = tinstant_copy(inst);

  /* Hold the report until the seed is chosen, or decide it */
  if (! state->seeded)
  {
    state->head[state->nhead++] = tinstant_copy(inst);
    if (state->nhead == REACH_HEAD)
      reachabilitystate_seed(state);
  }
  else if (reach(state, state->anchor, inst))
  {
    pfree(state->anchor);
    state->anchor = tinstant_copy(inst);
    reachabilitystate_keep(state, tinstant_copy(inst));
  }
  return state;
}

/**
 * @ingroup meos_temporal_agg
 * @brief Final function of the reachability filter: close the walk and
 * return the kept reports not yet handed back by #reachabilitystate_instants
 * @details The reports are dropped whole when more than half of them are
 * unreachable from the report before. The state is released.
 * @param[in] state State
 * @return A temporal sequence with the default interpolation of the type,
 * NULL when no report is left or the reports are dropped whole
 * @csqlfn #Temporal_reachability_filter_finalfn()
 */
Temporal *
temporal_reachability_filter_finalfn(ReachabilityState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL);
  interpType interp = temptype_supports_linear(state->temptype) ?
    LINEAR : STEP;
  int count;
  TInstant **instants = reachabilitystate_finish(state, &count);
  if (count == 0)
  {
    if (instants)
      pfree(instants);
    return NULL;
  }
  return (Temporal *) tsequence_make_free(instants, count, true, true,
    interp, NORMALIZE_NO);
}

/**
 * @ingroup meos_temporal_agg
 * @brief Return the kept reports of a reachability filter not yet handed
 * back, and hand them back
 * @details A stream emits these reports after each call of
 * #temporal_reachability_filter_transfn, and the reports still held when the
 * stream closes are those that #reachabilitystate_close hands back
 * @param[in,out] state State
 * @param[out] count Number of elements in the array
 * @return Array of the reports, empty when no report has been decided since
 * the last call
 * @errval NULL
 */
TInstant **
reachabilitystate_instants(ReachabilityState *state, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL);
  TInstant **result = state->pending ? state->pending :
    palloc(sizeof(TInstant *));
  *count = state->npending;
  state->pending = NULL;
  state->npending = state->maxpending = 0;
  return result;
}

/**
 * @ingroup meos_temporal_agg
 * @brief Close the walk of a stream: choose the seed if fewer reports than
 * the head arrived, and hand back the kept reports not yet handed back
 * @details A stream has emitted every report decided before it closes, so
 * the reports are handed back whatever their share of unreachable reports,
 * as #reachabilitystate_instants hands them back: the caller states that the
 * reports are dropped whole from #reachabilitystate_unreachable and
 * #reachabilitystate_reports, when more than half of them are unreachable
 * from the report before. The state keeps its counts until
 * #reachabilitystate_free releases it.
 * @param[in,out] state State
 * @param[out] count Number of elements in the array
 * @return Array of the reports, whose ownership passes to the caller, empty
 * when no kept report is left
 * @errval NULL
 */
TInstant **
reachabilitystate_close(ReachabilityState *state, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL);
  if (! state->seeded && state->nhead > 0)
    reachabilitystate_seed(state);
  return reachabilitystate_instants(state, count);
}

/**
 * @ingroup meos_temporal_agg
 * @brief Return the number of reports a reachability filter has read
 * @param[in] state State
 * @return The number of reports
 * @errval -1
 */
int
reachabilitystate_reports(const ReachabilityState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, -1);
  return state->reports;
}

/**
 * @ingroup meos_temporal_agg
 * @brief Return the number of reports of a reachability filter unreachable
 * from the report before
 * @param[in] state State
 * @return The number of reports
 * @errval -1
 */
int
reachabilitystate_unreachable(const ReachabilityState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, -1);
  return state->unreachable;
}

/**
 * @ingroup meos_temporal_agg
 * @brief Return the number of reports a reachability filter has kept
 * @param[in] state State
 * @return The number of reports
 * @errval -1
 */
int
reachabilitystate_kept(const ReachabilityState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, -1);
  return state->kept;
}

/** Number of the integers that open the bytes of a reachability state */
#define REACH_HEADER 9

/**
 * @ingroup meos_temporal_agg
 * @brief Return the bytes of a reachability state, read back by
 * #reachabilitystate_deserialize
 * @details The bytes hold the type, flags, SRID, counts and maximum speed of
 * the state, whether it holds a last report and an anchor, the number of its
 * held and of its pending reports, and each report as its size followed by
 * its extended Well-Known Binary in little endian. The numbers and sizes are
 * written in the byte order of the machine, as #taggstate_serialize writes
 * them, so that the state moves between the workers of one engine.
 * @param[in] state State
 * @param[out] size_out Size of the result in bytes
 * @return The bytes
 * @errval NULL
 */
uint8_t *
reachabilitystate_serialize(const ReachabilityState *state, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL); VALIDATE_NOT_NULL(size_out, NULL);

  int count = state->nhead + state->npending + (state->previous ? 1 : 0) +
    (state->anchor ? 1 : 0);
  const TInstant **insts = palloc(sizeof(TInstant *) * Max(count, 1));
  int k = 0;
  if (state->previous)
    insts[k++] = state->previous;
  if (state->anchor)
    insts[k++] = state->anchor;
  for (int i = 0; i < state->nhead; i++)
    insts[k++] = state->head[i];
  for (int i = 0; i < state->npending; i++)
    insts[k++] = state->pending[i];
  int32 header[REACH_HEADER] = {state->temptype, state->flags, state->srid,
    state->seeded ? 1 : 0, state->reports, state->unreachable, state->kept,
    (state->previous ? 1 : 0) | (state->anchor ? 2 : 0), state->nhead};
  int32 npending = state->npending;
  uint8_t **wkbs = palloc(sizeof(uint8_t *) * Max(count, 1));
  size_t *sizes = palloc(sizeof(size_t) * Max(count, 1));
  size_t size = sizeof(header) + sizeof(double) + sizeof(int32) +
    sizeof(size_t) * count;
  for (int i = 0; i < count; i++)
  {
    wkbs[i] = temporal_as_wkb((const Temporal *) insts[i],
      WKB_EXTENDED | WKB_NDR, &sizes[i]);
    size += sizes[i];
  }
  uint8_t *result = palloc(size);
  uint8_t *pos = result;
  memcpy(pos, header, sizeof(header));
  pos += sizeof(header);
  memcpy(pos, &state->maxspeed, sizeof(double));
  pos += sizeof(double);
  memcpy(pos, &npending, sizeof(int32));
  pos += sizeof(int32);
  for (int i = 0; i < count; i++)
  {
    memcpy(pos, &sizes[i], sizeof(size_t));
    pos += sizeof(size_t);
    memcpy(pos, wkbs[i], sizes[i]);
    pos += sizes[i];
  }
  pfree_array((void **) wkbs, count);
  pfree(sizes); pfree(insts);
  *size_out = size;
  return result;
}

/**
 * @brief Read a report of a reachability state from its bytes, advancing the
 * position, or return NULL when the bytes are not those of a report
 */
static TInstant *
reachabilitystate_read_inst(const uint8_t **pos, const uint8_t *end)
{
  size_t vsize;
  if ((size_t) (end - *pos) < sizeof(size_t))
    return NULL;
  memcpy(&vsize, *pos, sizeof(size_t));
  *pos += sizeof(size_t);
  if ((size_t) (end - *pos) < vsize)
    return NULL;
  Temporal *temp = temporal_from_wkb(*pos, vsize);
  *pos += vsize;
  if (! temp || temp->subtype != TINSTANT)
  {
    if (temp)
      pfree(temp);
    return NULL;
  }
  return (TInstant *) temp;
}

/**
 * @ingroup meos_temporal_agg
 * @brief Return a reachability state from its bytes, written by
 * #reachabilitystate_serialize
 * @param[in] bytes Bytes
 * @param[in] size Size of the bytes
 * @return The state
 * @errval NULL
 */
ReachabilityState *
reachabilitystate_deserialize(const uint8_t *bytes, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bytes, NULL);
  int32 header[REACH_HEADER];
  int32 npending;
  if (size < sizeof(header) + sizeof(double) + sizeof(int32))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The bytes are not those of a reachability state");
    return NULL;
  }
  const uint8_t *pos = bytes, *end = bytes + size;
  memcpy(header, pos, sizeof(header));
  pos += sizeof(header);
  ReachabilityState *state = palloc0(sizeof(ReachabilityState));
  memcpy(&state->maxspeed, pos, sizeof(double));
  pos += sizeof(double);
  memcpy(&npending, pos, sizeof(int32));
  pos += sizeof(int32);
  state->temptype = (MeosType) header[0];
  state->flags = (int16) header[1];
  state->srid = header[2];
  state->seeded = header[3] != 0;
  state->reports = header[4];
  state->unreachable = header[5];
  state->kept = header[6];
  int nhead = header[8];
  bool ok = (state->temptype == T_TFLOAT || state->temptype == T_TGEOMPOINT ||
    state->temptype == T_TGEOGPOINT) && nhead >= 0 && nhead < REACH_HEAD &&
    npending >= 0;
  if (ok && (header[7] & 1))
    ok = (state->previous = reachabilitystate_read_inst(&pos, end)) != NULL;
  if (ok && (header[7] & 2))
    ok = (state->anchor = reachabilitystate_read_inst(&pos, end)) != NULL;
  for (int i = 0; ok && i < nhead; i++)
  {
    ok = (state->head[i] = reachabilitystate_read_inst(&pos, end)) != NULL;
    if (ok)
      state->nhead++;
  }
  if (ok && npending > 0)
  {
    state->maxpending = npending;
    state->pending = palloc(sizeof(TInstant *) * npending);
  }
  for (int i = 0; ok && i < npending; i++)
  {
    ok = (state->pending[i] = reachabilitystate_read_inst(&pos, end)) != NULL;
    if (ok)
      state->npending++;
  }
  if (! ok || pos != end)
  {
    reachabilitystate_free(state);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The bytes are not those of a reachability state");
    return NULL;
  }
  return state;
}

/**
 * @brief Return a temporal sequence of the kept reports of a sequence, with
 * its interpolation, a bound of the sequence kept when its report is kept
 * @param[in] seq Sequence
 * @param[in] insts Kept reports of the sequence, whose ownership passes to
 * the result
 * @param[in] count Number of elements in the array
 */
static TSequence *
tsequence_reachability_rebuild(const TSequence *seq, TInstant **insts,
  int count)
{
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  bool lower_inc = true, upper_inc = true;
  if (interp != DISCRETE && count > 1)
  {
    if (insts[0]->t == TSEQUENCE_INST_N(seq, 0)->t)
      lower_inc = seq->period.lower_inc;
    /* With step interpolation an exclusive upper bound needs the last two
     * values of the sequence, so it is kept only when both are kept */
    if (insts[count - 1]->t == TSEQUENCE_INST_N(seq, seq->count - 1)->t &&
        (interp != STEP ||
         insts[count - 2]->t == TSEQUENCE_INST_N(seq, seq->count - 2)->t))
      upper_inc = seq->period.upper_inc;
  }
  return tsequence_make_free(insts, count, lower_inc, upper_inc, interp,
    NORMALIZE_NO);
}

/**
 * @ingroup meos_temporal_analytics_simplify
 * @brief Return a temporal value with the instants a reachability walk keeps
 * @details The instants of the value are walked in the order of their times:
 * an instant is kept when the last kept instant could reach it at the
 * maximum speed, the distance being the difference of two floats, the planar
 * distance of two geometry points, or the distance on the spheroid of two
 * geography points. The walk trusts its first instant, so its seed is the
 * earliest of the first #REACH_HEAD instants that a majority of them can
 * reach, and the instants before the seed are walked backwards from it. The
 * value is dropped whole when more than half of its instants are unreachable
 * from the instant before. The kept instants keep their sequences and the
 * interpolation of the value, as #temporal_extended_kalman_filter keeps them.
 * @param[in] temp Temporal value
 * @param[in] maxspeed Maximum speed, in units of the values per second
 * @return The kept instants, NULL when the value is dropped whole
 * @errval NULL
 * @csqlfn #Temporal_reachability_filter()
 */
Temporal *
temporal_reachability_filter(const Temporal *temp, double maxspeed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_finite(maxspeed) ||
      ! ensure_positive_datum(Float8GetDatum(maxspeed), T_FLOAT8) ||
      ! ensure_reachability_type(temp->temptype))
    return NULL;

  /* Walk the instants, an instant at the time of the one before, which ends
   * a sequence at an exclusive bound, being the same report */
  int count;
  const TInstant **insts = temporal_insts_p(temp, &count);
  ReachabilityState *state = NULL;
  for (int i = 0; i < count; i++)
  {
    if (i > 0 && insts[i]->t == insts[i - 1]->t)
      continue;
    state = temporal_reachability_filter_transfn(state, insts[i], maxspeed);
    if (! state)
    {
      pfree(insts);
      return NULL;
    }
  }
  pfree(insts);
  /* A temporal value has at least one instant, so the walk has a state */
  if (! state)
    return NULL;
  int nkept;
  TInstant **kept = reachabilitystate_finish(state, &nkept);
  if (nkept == 0)
  {
    if (kept)
      pfree(kept);
    return NULL;
  }

  switch (temp->subtype)
  {
    case TINSTANT:
    {
      Temporal *result = (Temporal *) kept[0];
      pfree(kept);
      return result;
    }
    case TSEQUENCE:
      return (Temporal *) tsequence_reachability_rebuild(
        (const TSequence *) temp, kept, nkept);
    default: /* TSEQUENCESET */
    {
      /* Give each sequence the kept instants of its period, an instant at a
       * bound two sequences share going to both */
      const TSequenceSet *ss = (const TSequenceSet *) temp;
      TSequence **seqs = palloc(sizeof(TSequence *) * ss->count);
      int nseqs = 0, k = 0;
      for (int i = 0; i < ss->count; i++)
      {
        const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
        TimestampTz lower = DatumGetTimestampTz(seq->period.lower);
        TimestampTz upper = DatumGetTimestampTz(seq->period.upper);
        while (k < nkept && kept[k]->t < lower)
          k++;
        int j = k;
        while (j < nkept && kept[j]->t <= upper)
          j++;
        int n = j - k;
        if (n > 0)
        {
          /* The sequence takes the ownership of its copies of the instants */
          TInstant **seqinsts = palloc(sizeof(TInstant *) * n);
          for (int l = 0; l < n; l++)
            seqinsts[l] = tinstant_copy(kept[k + l]);
          seqs[nseqs++] = tsequence_reachability_rebuild(seq, seqinsts, n);
        }
        k = (n > 0 && kept[j - 1]->t == upper) ? j - 1 : j;
      }
      pfree_array((void **) kept, nkept);
      if (nseqs == 0)
      {
        pfree(seqs);
        return NULL;
      }
      return (Temporal *) tsequenceset_make_free(seqs, nseqs, NORMALIZE_NO);
    }
  }
}

/*****************************************************************************
 * Time precision functions for time values
 *****************************************************************************/

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz with the precision set to a time bin
 * @param[in] t Time value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @csqlfn #Timestamptz_tprecision()
 * @errval DT_NOEND
 */
TimestampTz
timestamptz_tprecision(TimestampTz t, const Interval *duration,
  TimestampTz torigin)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(duration, DT_NOEND);
  if (! ensure_positive_duration(duration))
    return DT_NOEND;
  return timestamptz_get_bin(t, duration, torigin);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz set with the precision set to a time bin
 * @param[in] s Timestamptz set
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @csqlfn #Tstzset_tprecision()
 */
Set *
tstzset_tprecision(const Set *s, const Interval *duration, TimestampTz torigin)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;

  Datum *values = palloc(sizeof(Datum) * s->count);
  /* Loop for each value */
  for (int i = 0; i < s->count; i++)
    values[i] = timestamptz_get_bin(SET_VAL_N(s, i), duration, torigin);
  return set_make_free(values, s->count, T_TIMESTAMPTZ, ORDER);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz span with the precision set to a time bin
 * @param[in] s Time value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @csqlfn #Tstzspan_tprecision()
 */
Span *
tstzspan_tprecision(const Span *s, const Interval *duration,
  TimestampTz torigin)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;

  int64 tunits = interval_units(duration);
  TimestampTz lower = DatumGetTimestampTz(s->lower);
  TimestampTz upper = DatumGetTimestampTz(s->upper);
  TimestampTz lower_bin = timestamptz_get_bin(lower, duration, torigin);
  /* We need to add tunits to obtain the end timestamptz of the last bin */
  TimestampTz upper_bin = timestamptz_get_bin(upper, duration, torigin) +
    tunits;
  return span_make(TimestampTzGetDatum(lower_bin),
    TimestampTzGetDatum(upper_bin), true, false, T_TIMESTAMPTZ);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz span set with the precision set to a time bin
 * @param[in] ss Time value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @csqlfn #Tstzspanset_tprecision()
 */
SpanSet *
tstzspanset_tprecision(const SpanSet *ss, const Interval *duration,
  TimestampTz torigin)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;

  int64 tunits = interval_units(duration);
  TimestampTz lower = DatumGetTimestampTz(ss->span.lower);
  TimestampTz upper = DatumGetTimestampTz(ss->span.upper);
  TimestampTz lower_bin = timestamptz_get_bin(lower, duration, torigin);
  /* We need to add tunits to obtain the end timestamptz of the last bin */
  TimestampTz upper_bin = timestamptz_get_bin(upper, duration, torigin) +
    tunits;
  /* Number of bins */
  int count = (int) (((int64) upper_bin - (int64) lower_bin) / tunits);
  Span *spans = palloc(sizeof(Span) * count);
  lower = lower_bin;
  upper = lower_bin + tunits;
  int nspans = 0;
  /* Loop for each bin */
  for (int i = 0; i < count; i++)
  {
    Span s;
    span_set(TimestampTzGetDatum(lower),TimestampTzGetDatum(upper),
      true, false, T_TIMESTAMPTZ, T_TSTZSPAN, &s);
    if (overlaps_spanset_span(ss, &s))
      spans[nspans++] = s;
    lower += tunits;
    upper += tunits;
  }
  return spanset_make_free(spans, nspans, NORMALIZE, ORDER_NO);
}

/*****************************************************************************
 * Time precision functions for temporal values
 *****************************************************************************/

/**
 * @brief Return a temporal instant with the precision set to a time bin
 * @details The value of the bin is the time-weighted average of the values it
 * holds, as #tsequence_tprecision states it, so a temporal integer answers it
 * as a temporal float
 * @param[in] inst Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 */
TInstant *
tinstant_tprecision(const TInstant *inst, const Interval *duration,
  TimestampTz torigin)
{
  assert(inst); assert(duration); assert(positive_duration(duration));
  TimestampTz lower = timestamptz_get_bin(inst->t, duration, torigin);
  if (inst->temptype == T_TINT || inst->temptype == T_TBIGINT)
    return tinstant_make(Float8GetDatum(datum_double(tinstant_value_p(inst),
      temptype_basetype(inst->temptype))), T_TFLOAT, lower);
  return tinstant_make(tinstant_value_p(inst), inst->temptype, lower);
}

#if CBUFFER
/**
 * @brief Return the time-weighted average circular buffer of a tcbuffer
 * temporal, over a sequence or a sequence set
 * @details The center is the time-weighted centroid of the center trajectory
 * and the radius is the time-weighted average of the radius; both reuse the
 * number/point machinery on the decomposed parts.
 */
static Datum
tcbuffer_tprecision_value(const Temporal *temp)
{
  assert(temp->temptype == T_TCBUFFER);
  Temporal *tpoint = tcbuffer_to_tgeompoint(temp);
  Temporal *tfloat = tcbuffer_to_tfloat(temp);
  GSERIALIZED *center = tpoint_twcentroid(tpoint);
  double radius = tnumber_twavg(tfloat);
  Cbuffer *result = cbuffer_make(center, radius);
  pfree(tpoint); pfree(tfloat); pfree(center);
  return PointerGetDatum(result);
}
#endif /* CBUFFER */

#if POSE
/**
 * @brief Accumulate the duration-weighted position and circular-angle sums of
 * a 2D pose-valued sequence into the running totals
 */
static void
poseseq_tprecision_accum(const TSequence *seq, double *sum_x, double *sum_y,
  double *sum_sin, double *sum_cos, double *total_dur)
{
  for (int i = 0; i < seq->count - 1; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    const TInstant *next = TSEQUENCE_INST_N(seq, i + 1);
    const Pose *p = DatumGetPoseP(tinstant_value_p(inst));
    double dur = (double) (next->t - inst->t);
    *sum_x += p->data[0] * dur;
    *sum_y += p->data[1] * dur;
    *sum_sin += sin(p->data[2]) * dur;
    *sum_cos += cos(p->data[2]) * dur;
    *total_dur += dur;
  }
}

/**
 * @brief Return the time-weighted average pose of a pose-valued temporal
 * (tpose or trgeometry), over a sequence or a sequence set
 * @details For a LINEAR (or any 3D) sequence the time-weighted average of both
 * position and orientation equals the pose at the midpoint timestamp. For a 2D
 * STEP sequence the position is the step-weighted average and the angle is a
 * circular mean. A sequence set combines the step-weighted sums over its
 * component sequences. 3D orientation averaging (quaternions) is deferred to
 * the midpoint strategy.
 */
static Datum
pose_tprecision_value(const Temporal *temp)
{
  assert(temp->temptype == T_TPOSE
#if RGEO
    || temp->temptype == T_TRGEOMETRY
#endif
    );
  if (temp->subtype == TSEQUENCE)
  {
    const TSequence *seq = (const TSequence *) temp;
    if (seq->count == 1)
      return datum_copy(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)), T_POSE);
    const Pose *p0 = DatumGetPoseP(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)));
    if (MEOS_FLAGS_GET_INTERP(seq->flags) == LINEAR ||
        MEOS_FLAGS_GET_Z(p0->flags))
    {
      TimestampTz lower = DatumGetTimestampTz(seq->period.lower);
      TimestampTz upper = DatumGetTimestampTz(seq->period.upper);
      /* The midpoint is strictly interior to the sequence period, so the value
       * is always defined; fall back to the first instant otherwise to avoid
       * reading an uninitialized value */
      Datum value;
      if (! tsequence_value_at_timestamptz(seq, lower + (upper - lower) / 2,
          false, &value))
        return datum_copy(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)), T_POSE);
      Datum result = datum_copy(value, T_POSE);
      pfree(DatumGetPointer(value));
      return result;
    }
    int32_t srid = pose_srid(p0);
    double sx = 0, sy = 0, ssin = 0, scos = 0, td = 0;
    poseseq_tprecision_accum(seq, &sx, &sy, &ssin, &scos, &td);
    if (td <= 0)
      return datum_copy(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)), T_POSE);
    return PointerGetDatum(pose_make_2d(sx / td, sy / td,
      atan2(ssin / td, scos / td), MEOS_FLAGS_GET_GEODETIC(p0->flags), srid));
  }
  /* TSEQUENCESET: combine the step-weighted sums over component sequences */
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  const TInstant *first = TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, 0), 0);
  const Pose *pfirst = DatumGetPoseP(tinstant_value_p(first));
  int32_t srid = pose_srid(pfirst);
  double sx = 0, sy = 0, ssin = 0, scos = 0, td = 0;
  for (int i = 0; i < ss->count; i++)
    poseseq_tprecision_accum(TSEQUENCESET_SEQ_N(ss, i), &sx, &sy, &ssin, &scos,
      &td);
  if (td <= 0)
    return datum_copy(tinstant_value_p(first), T_POSE);
  return PointerGetDatum(pose_make_2d(sx / td, sy / td,
    atan2(ssin / td, scos / td), MEOS_FLAGS_GET_GEODETIC(pfirst->flags), srid));
}
#endif /* POSE */

/**
 * @brief Ensure that the temporal type carries a time-weighted value
 * @details A bin is summarized by the time-weighted average of the values it
 * holds: a number averages, a point takes its centroid, and a circular buffer,
 * a pose and a rigid geometry each summarize their own parameters. An arbitrary
 * geometry has no such summary -- the average of a set of polygons is not a
 * polygon -- so the temporal geometry and geography types state that rather
 * than reaching a point kernel that cannot read them.
 */
static bool
ensure_has_twavg_temptype(MeosType temptype)
{
  if (tnumber_type(temptype) || tpoint_type(temptype)
#if CBUFFER
    || temptype == T_TCBUFFER
#endif
#if POSE
    || temptype == T_TPOSE
#endif
#if RGEO
    || temptype == T_TRGEOMETRY
#endif
    )
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The values of a %s have no time-weighted average",
    meostype_name(temptype));
  return false;
}

/**
 * @brief Compute the family-specific time-weighted precision value of a bin
 * @details Dispatch to the per-type precision function and return true; return
 * false when the temporal type has no specific implementation so that the
 * caller applies the generic twAvg/twCentroid. Each optional family registers
 * its own case in its own #if block (disjoint), so no family edits the shared
 * dispatch body in the tprecision functions.
 * @param[in] temptype Temporal type of the input
 * @param[in] temp Temporal value of the bin
 * @param[out] result Resulting precision value when handled
 */
static bool
tprecision_value(MeosType temptype, const Temporal *temp, Datum *result)
{
  (void) temptype; (void) temp; (void) result;
#if CBUFFER
  if (temptype == T_TCBUFFER)
  {
    *result = tcbuffer_tprecision_value(temp);
    return true;
  }
#endif /* CBUFFER */
#if POSE
  if (temptype == T_TPOSE)
  {
    *result = pose_tprecision_value(temp);
    return true;
  }
#endif /* POSE */
  return false;
}

/**
 * @brief Return a temporal sequence with the precision set to a time bin
 * @param[in] seq Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 */
TSequence *
tsequence_tprecision(const TSequence *seq, const Interval *duration,
  TimestampTz torigin)
{
  assert(seq); assert(duration); assert(positive_duration(duration));
  assert(seq->temptype == T_TINT || seq->temptype == T_TBIGINT ||
    seq->temptype == T_TFLOAT ||
    seq->temptype == T_TGEOMPOINT || seq->temptype == T_TGEOGPOINT
#if CBUFFER
    || seq->temptype == T_TCBUFFER
#endif
#if POSE
    || seq->temptype == T_TPOSE
#endif
#if RGEO
    || seq->temptype == T_TRGEOMETRY
#endif
    );

  int64 tunits = interval_units(duration);
  TimestampTz lower = DatumGetTimestampTz(seq->period.lower);
  TimestampTz upper = DatumGetTimestampTz(seq->period.upper);
  TimestampTz lower_bin = timestamptz_get_bin(lower, duration, torigin);
  /* We need to add tunits to obtain the end timestamp of the last bin */
  TimestampTz upper_bin = timestamptz_get_bin(upper, duration, torigin) +
    tunits;
  /* Number of bins */
  int count = (int) (((int64) upper_bin - (int64) lower_bin) / tunits);
  TInstant **ininsts = palloc(sizeof(TInstant *) * seq->count);
  TInstant **outinsts = palloc(sizeof(TInstant *) * count);
  lower = lower_bin;
  upper = lower_bin + tunits;
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  /* The value of a bin is a time-weighted average, which an integer type does
   * not carry, so both of them answer it as the float it is */
  MeosType temptype_out = (seq->temptype == T_TINT ||
    seq->temptype == T_TBIGINT) ? T_TFLOAT : seq->temptype;
  /* Determine whether we are computing the twAvg or the twCentroid */
  bool twavg = tnumber_type(seq->temptype);
#if RGEO
  /* For trgeometry, cache the reference geometry once -- it is shared across
   * all output instants and the result sequence */
  const GSERIALIZED *trgeo_ref_geom = (seq->temptype == T_TRGEOMETRY) ?
    trgeoseq_geom_p(seq) : NULL;
#endif
  /* New instants computing the value at the beginning/end of the bin */
  TInstant *start = NULL, *end = NULL;
  /* Sequence for computing the twAvg/twCentroid of each bin */
  TSequence *seq1;
  Datum value;
  int i = 0;   /* Instant of the input sequence being processed */
  int k = 0;   /* Number of instants for computing the twAvg/twCentroid */
  int l = 0;   /* Number of instants of the output sequence */
  /* Loop for each instant of the sequence */
  while (i < seq->count)
  {
    /* Get the next instant */
    TInstant *inst = (TInstant *) TSEQUENCE_INST_N(seq, i);
    int cmp = timestamptz_cmp_internal(inst->t, upper);
    if (cmp < 0)
    {
      /* ACCUMULATE the instant since it is WITHIN the current bin */
      ininsts[k++] = inst;
      i++;
    }
    else
    {
      /* We have reached the end of the bin or beyond: Add or compute the value
       * the end of the bin ONLY for continuous interpolation */
      if (k > 0)
      {
        if (interp == STEP)
        {
          /* For STEP interpolation ALWAYS generate the end of bin instant */
          value = tinstant_value_p(ininsts[k - 1]);
          ininsts[k++] = end = tinstant_make(value, seq->temptype, upper);
        }
        else if (interp == LINEAR)
        {
          /* For LINEAR interpolation generate the end of bin instant ONLY if 
           * the last instant read is beyond the end of the bin */
          if (cmp == 0)
            ininsts[k++] = inst;
          else
          {
            tsequence_value_at_timestamptz(seq, upper, false, &value);
            ininsts[k++] = end = tinstant_make_free(value, seq->temptype, upper);
          }
        }
        /* Construct the sequence with the accumulated values */
        seq1 = tsequence_make(ininsts, k, true, (k == 1) ? true : false,
          interp, NORMALIZE);
        /* Compute the twAvg/twCentroid for the bin */
#if RGEO
        if (seq->temptype == T_TRGEOMETRY)
        {
          value = pose_tprecision_value((const Temporal *) seq1);
          outinsts[l++] = trgeometryinst_make(trgeo_ref_geom,
            DatumGetPoseP(value), lower);
          pfree(seq1);
          pfree(DatumGetPointer(value));
        }
        else
#endif /* RGEO */
        if (tprecision_value(seq->temptype, (const Temporal *) seq1, &value))
        {
          outinsts[l++] = tinstant_make(value, seq->temptype, lower);
          pfree(seq1);
          pfree(DatumGetPointer(value));
        }
        else
        {
          value = twavg ? Float8GetDatum(tnumberseq_twavg(seq1)) :
            PointerGetDatum(tpointseq_twcentroid(seq1));
          outinsts[l++] = tinstant_make(value, temptype_out, lower);
          pfree(seq1);
          if (! twavg)
            pfree(DatumGetPointer(value));
        }
      }
      /* Free the instant at the beginning of the bin if it was generated */
      if (start)
      {
        pfree(start); start = NULL;
      }
      if (end)
      {
        /* For STEP interpolation, remove the instant generated for the end of
           the bin when the last instant READ is equal to the end of the bin */
        if (interp == STEP && cmp == 0)
          pfree(end);
        else 
          start = end;
        end = NULL;
      }
      /* Reinitilize the accumulation by default */
      k = 0;
      /* If the last instant READ is the start of the bin */
      if (cmp == 0)
      {
        ininsts[0] = inst; i++; k = 1;
      }
      /* If the last instant READ is the after the bin and the interpolation
       * is continuous and thus the start of the bin has been generated */
      else if (start)
      {
        k = 0;
        ininsts[k++] = start;
        /* If the next instant is within the next time bin */
        if (timestamptz_cmp_internal(inst->t, upper) <= 0)
        {
          ininsts[k++] = inst; 
          i++;
        }
      }
      lower = upper;
      upper += tunits;
    }
  }
  /* Compute the twAvg/twCentroid of the last bin. A sequence whose upper bound
   * is exclusive ends exactly where the bin after its last one starts, and that
   * bin holds only the instant the bound excludes, so the result leaves it out
   * and covers no time the argument does not */
  if (k > 0 && ! (! seq->period.upper_inc &&
      lower == DatumGetTimestampTz(seq->period.upper)))
  {
    seq1 = tsequence_make(ininsts, k, true,
      (k == 1) ? true : seq->period.upper_inc, interp, NORMALIZE);
#if RGEO
    if (seq->temptype == T_TRGEOMETRY)
    {
      value = pose_tprecision_value((const Temporal *) seq1);
      outinsts[l++] = trgeometryinst_make(trgeo_ref_geom,
        DatumGetPoseP(value), lower);
      pfree(DatumGetPointer(value));
    }
    else
#endif /* RGEO */
    if (tprecision_value(seq->temptype, (const Temporal *) seq1, &value))
    {
      outinsts[l++] = tinstant_make(value, seq->temptype, lower);
      pfree(DatumGetPointer(value));
    }
    else
    {
      value = twavg ? Float8GetDatum(tnumberseq_twavg(seq1)) :
        PointerGetDatum(tpointseq_twcentroid(seq1));
      outinsts[l++] = tinstant_make(value, temptype_out, lower);
      if (! twavg)
        pfree(DatumGetPointer(value));
    }
    pfree(seq1);
  }
  /* The lower and upper bounds of the result are both true since the
   * tprecision operation amounts to a granularity change */
#if RGEO
  TSequence *result = (seq->temptype == T_TRGEOMETRY) ?
    trgeoseq_make_free(trgeo_ref_geom, outinsts, l, true, true, interp, NORMALIZE) :
    tsequence_make_free(outinsts, l, true, true, interp, NORMALIZE);
#else
  TSequence *result = tsequence_make_free(outinsts, l, true, true, interp,
    NORMALIZE);
#endif /* RGEO */
  pfree(ininsts);
  if (start)
    pfree(start);
  return result;
}

/**
 * @brief Return a temporal sequence set with the precision set to a time bin
 * @param[in] ss Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 */
TSequenceSet *
tsequenceset_tprecision(const TSequenceSet *ss, const Interval *duration,
  TimestampTz torigin)
{
  assert(ss); assert(duration); assert(positive_duration(duration));
  assert(ss->temptype == T_TINT || ss->temptype == T_TBIGINT ||
    ss->temptype == T_TFLOAT ||
    ss->temptype == T_TGEOMPOINT || ss->temptype == T_TGEOGPOINT ||
    ss->temptype == T_TGEOMETRY || ss->temptype == T_TGEOGRAPHY
#if CBUFFER
    || ss->temptype == T_TCBUFFER
#endif
#if POSE
    || ss->temptype == T_TPOSE
#endif
    );

  int64 tunits = interval_units(duration);
  TimestampTz lower = DatumGetTimestampTz(ss->period.lower);
  TimestampTz upper = DatumGetTimestampTz(ss->period.upper);
  TimestampTz lower_bin = timestamptz_get_bin(lower, duration, torigin);
  /* We need to add tunits to obtain the end timestamp of the last bin */
  TimestampTz upper_bin = timestamptz_get_bin(upper, duration, torigin) +
    tunits;
  /* Number of bins */
  int count = (int) (((int64) upper_bin - (int64) lower_bin) / tunits);
  TInstant **instants = palloc(sizeof(TInstant *) * count);
  TSequence **sequences = palloc(sizeof(TSequence *) * count);
  lower = lower_bin;
  upper = lower_bin + tunits;
  interpType interp = MEOS_FLAGS_GET_INTERP(ss->flags);
  /* The value of a bin is a time-weighted average, which an integer type does
   * not carry, so both of them answer it as the float it is */
  MeosType temptype_out = (ss->temptype == T_TINT ||
    ss->temptype == T_TBIGINT) ? T_TFLOAT : ss->temptype;
  MeosType basetype_res = temptype_basetype(temptype_out);
  /* Determine whether we are computing the twAvg or the twCentroid */
  bool twavg = tnumber_type(ss->temptype);
  int ninsts = 0;
  int nseqs = 0;
  /* Loop for each bin */
  for (int i = 0; i < count; i++)
  {
    Span p;
    span_set(TimestampTzGetDatum(lower), TimestampTzGetDatum(upper),
      true, false, T_TIMESTAMPTZ, T_TSTZSPAN, &p);
    TSequenceSet *proj = tsequenceset_restrict_tstzspan(ss, &p, REST_AT);
    if (proj)
    {
      Datum value;
      if (! tprecision_value(ss->temptype, (const Temporal *) proj, &value))
        value = twavg ? Float8GetDatum(tnumber_twavg((Temporal *) proj)) :
          PointerGetDatum(tpoint_twcentroid((Temporal *) proj));
      /* We keep only the first instant since the tprecision operation amounts
       * to a granularity change */
      instants[ninsts++] = tinstant_make(value, temptype_out, lower);
      DATUM_FREE(value, basetype_res);
      pfree(proj);
    }
    else
    {
      /* Close the previous sequence if any and start a new one */
      if (ninsts > 0)
      {
        /* The lower and upper bounds are both true since the tprecision
         * operation amounts to a granularity change */
        sequences[nseqs++] = tsequence_make(instants, ninsts, true, true,
          interp, NORMALIZE);
        for (int j = 0; j < ninsts; j++)
          pfree(instants[j]);
        ninsts = 0;
      }
    }
    lower += tunits;
    upper += tunits;
  }
  /* Close the last sequence if any */
  if (ninsts > 0)
  {
    /* The lower and upper bounds are both true since the tprecision
     * operation amounts to a granularity change */
    sequences[nseqs++] = tsequence_make(instants, ninsts, true, true, interp,
      NORMALIZE);
    for (int j = 0; j < ninsts; j++)
      pfree(instants[j]);
  }
  pfree(instants);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_temporal_analytics_reduction
 * @brief Return a temporal value with the precision set to time bins
 * @details The value of a bin is the time-weighted average of the values it
 * holds, which an integer need not be, so a temporal integer yields a temporal
 * float, as #tnumber_twavg yields a float
 * @param[in] temp Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @csqlfn #Temporal_tprecision()
 */
Temporal *
temporal_tprecision(const Temporal *temp, const Interval *duration,
  TimestampTz torigin)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;
  if (! ensure_has_twavg_temptype(temp->temptype))
    return NULL;

  assert(temptype_subtype(temp->subtype));
#if RGEO
  /* A trgeometry sequence set cannot reuse the sequence-set path directly (the
   * result would lose the reference geometry); strip to the tpose, set the
   * precision, then re-attach the geometry -- the same idiom used throughout
   * trgeo.c. */
  if (temp->temptype == T_TRGEOMETRY && temp->subtype == TSEQUENCESET)
  {
    Temporal *tpose = trgeometry_to_tpose(temp);
    Temporal *res = temporal_tprecision(tpose, duration, torigin);
    res->temptype = T_TPOSE;
    Temporal *result = geometry_tpose_to_trgeometry(trgeometry_geom_p(temp), res);
    pfree(res); pfree(tpose);
    return result;
  }
#endif /* RGEO */
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tinstant_tprecision((TInstant *) temp, duration,
        torigin);
    case TSEQUENCE:
      return (Temporal *) tsequence_tprecision((TSequence *) temp, duration,
        torigin);
    default: /* TSEQUENCESET */
      return (Temporal *) tsequenceset_tprecision((TSequenceSet *) temp,
        duration, torigin);
  }
}

/*****************************************************************************
 * Temporal sample
 *****************************************************************************/

/**
 * @brief Return a temporal value sampled at time bins
 * @param[in] inst Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 */
TInstant *
tinstant_tsample(const TInstant *inst, const Interval *duration,
  TimestampTz torigin)
{
  assert(inst); assert(duration); assert(positive_duration(duration));
  TimestampTz lower = timestamptz_get_bin(inst->t, duration, torigin);
  if (timestamp_cmp_internal(lower, inst->t) == 0)
    return tinstant_copy(inst);
  return NULL;
}


/**
 * @brief Return a temporal value sampled according to time bins
 * @param[in] seq Temporal value
 * @param[in] lower_bin,upper_bin First and last bins
 * @param[in] tunits Time size of the tiles in PostgreSQL time units
 * @param[out] result Output array of temporal instants
 * @note The result is an temporal sequence with discrete interpolation
 */
int
tsequence_tsample_iter(const TSequence *seq, TimestampTz lower_bin,
  TimestampTz upper_bin, int64 tunits, TInstant **result)
{
  MeosType basetype = temptype_basetype(seq->temptype);
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  const TInstant *start = TSEQUENCE_INST_N(seq, 0);
  TimestampTz lower = lower_bin;
  int i; /* Current segment of the sequence */
  int ninsts = 0; /* Number of instants of the result */
  int cmp1;
  if (interp == DISCRETE)
  {
    i = 0; /* Current instant of the sequence */
    while (i < seq->count && lower < upper_bin)
    {
      cmp1 = timestamptz_cmp_internal(start->t, lower);
      /* If the instant is equal to the lower bound of the bin */
      if (cmp1 == 0)
      {
        result[ninsts++] = tinstant_copy(start);
        lower += tunits;
      }
      /* Advance the bin if it is after the instant */
      else if (cmp1 > 0)
      {
        int times = ceil((double) (start->t - lower) / tunits);
        lower +=  times * tunits;
        continue;
      }
      if (cmp1 <= 0)
      {
        /* If there are no more segments */
        if (i == seq->count - 1)
          break;
        start = TSEQUENCE_INST_N(seq, ++i);
      }
      /* If there are no more segments */
    }
  }
  else
  {
    /* Loop for each segment */
    const TInstant *end = TSEQUENCE_INST_N(seq, 1);
    bool lower_inc = seq->period.lower_inc;
    i = 1; /* Current segment of the sequence */
    while (i < seq->count && lower < upper_bin)
    {
      bool upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
      cmp1 = timestamptz_cmp_internal(start->t, lower);
      int cmp2 = timestamptz_cmp_internal(lower, end->t);
      /* If the segment contains the lower bound of the bin */
      if ((cmp1 < 0 || (cmp1 == 0 && lower_inc)) &&
          (cmp2 < 0 || (cmp2 == 0 && upper_inc)))
      {
        Datum startvalue = tinstant_value_p(start);
        Datum endvalue = (interp == LINEAR || cmp2 == 0) ?
          tinstant_value_p(end) : startvalue;
        Datum value = tsegment_value_at_timestamptz(startvalue, endvalue,
          start->temptype, start->t, end->t, lower);
        result[ninsts++] = tinstant_make_intl(value, seq->temptype, lower);
        DATUM_FREE(value, basetype);
        /* Advance the bin */
        lower += tunits;
      }
      /* Advance the bin if it is after the start of the segment */
      else if (cmp1 >= 0)
        lower += tunits;
      /* Advance the segment if it is after the lower bound of the bin */
      else if (cmp2 >= 0)
      {
        /* If there are no more segments */
        if (i == seq->count - 1)
          break;
        start = end;
        end = TSEQUENCE_INST_N(seq, ++i);
      }
    }
  }
  return ninsts;
}

/**
 * @brief Return a temporal value sampled according to time bins
 * @param[in] seq Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @param[in] interp Interpolation
 */
TSequence *
tsequence_tsample(const TSequence *seq, const Interval *duration,
  TimestampTz torigin, interpType interp)
{
  assert(seq); assert(duration); assert(positive_duration(duration));

  int64 tunits = interval_units(duration);
  TimestampTz lower = DatumGetTimestampTz(seq->period.lower);
  TimestampTz upper = DatumGetTimestampTz(seq->period.upper);
  TimestampTz lower_bin = timestamptz_get_bin(lower, duration, torigin);
  /* We need to add tunits to obtain the end timestamp of the last bin */
  TimestampTz upper_bin = timestamptz_get_bin(upper, duration, torigin) +
    tunits;
  /* Number of bins */
  int count = (int) (((int64) upper_bin - (int64) lower_bin) / tunits) + 1;
  TInstant **instants = palloc(sizeof(TInstant *) * count);
  int ninsts = tsequence_tsample_iter(seq, lower_bin, upper_bin, tunits,
    &instants[0]);
  return tsequence_make_free(instants, ninsts, true, true, interp, NORMALIZE);
}

/**
 * @brief Return a temporal value sampled according to time bins
 * @param[in] ss Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 */
TSequence *
tsequenceset_disc_tsample(const TSequenceSet *ss, const Interval *duration,
  TimestampTz torigin)
{
  assert(ss); assert(duration); assert(positive_duration(duration));

  int64 tunits = interval_units(duration);
  TimestampTz lower = tsequenceset_start_timestamptz(ss);
  TimestampTz upper = tsequenceset_end_timestamptz(ss);
  TimestampTz lower_bin = timestamptz_get_bin(lower, duration, torigin);
  /* We need to add tunits to obtain the end timestamp of the last bin */
  TimestampTz upper_bin = timestamptz_get_bin(upper, duration, torigin) +
    tunits;
  /* Number of bins */
  int count = (int) (((int64) upper_bin - (int64) lower_bin) / tunits) + 1;
  TInstant **instants = palloc(sizeof(TInstant *) * count);
  /* Loop for each segment */
  int ninsts = 0;
  for (int i = 0; i < ss->count; i++)
  {
    ninsts += tsequence_tsample_iter(TSEQUENCESET_SEQ_N(ss, i), lower_bin,
      upper_bin, tunits, &instants[ninsts]);
  }
  return tsequence_make_free(instants, ninsts, true, true, DISCRETE,
    NORMALIZE);
}

/**
 * @brief Return a temporal value sampled according to time bins
 * @param[in] ss Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @param[in] interp Interpolation
 */
TSequenceSet *
tsequenceset_cont_tsample(const TSequenceSet *ss, const Interval *duration,
  TimestampTz torigin, interpType interp)
{
  assert(ss); assert(duration); assert(positive_duration(duration));
  assert(interp != DISCRETE);

  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    TSequence *seq = tsequence_tsample(TSEQUENCESET_SEQ_N(ss, i), duration,
      torigin, interp);
    if (seq)
      sequences[nseqs++] = seq;
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @brief Return a temporal value sampled according to time bins
 * @param[in] ss Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @param[in] interp Interpolation
 */
Temporal *
tsequenceset_tsample(const TSequenceSet *ss, const Interval *duration,
  TimestampTz torigin, interpType interp)
{
  return (interp == DISCRETE) ?
    (Temporal *) tsequenceset_disc_tsample(ss, duration, torigin) :
    (Temporal *) tsequenceset_cont_tsample(ss, duration, torigin, interp);
}

/**
 * @ingroup meos_temporal_analytics_reduction
 * @brief Return a temporal value sampled according to time bins
 * @param[in] temp Temporal value
 * @param[in] duration Size of the time bins
 * @param[in] torigin Time origin of the bins
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_tsample()
 */
Temporal *
temporal_tsample(const Temporal *temp, const Interval *duration,
  TimestampTz torigin, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_tsample((TInstant *) work, duration,
        torigin);
      break;
    case TSEQUENCE:
      result = (Temporal *) tsequence_tsample((TSequence *) work, duration,
        torigin, interp);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_tsample((TSequenceSet *) work,
        duration, torigin, interp);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************
 * Linear space computation of the similarity distance
 *****************************************************************************/

/**
 * @brief Return the flags selecting the distance of two temporal values, which
 * reads only the dimensions both have, since a 2D point holds no Z to read: a
 * value with no Z has any Z, so the distance is the 2D one, as in
 * #geom_distance3d
 * @param[in] inst1,inst2 Temporal instants, one of each value
 */
static int16
similarity_flags(const TInstant *inst1, const TInstant *inst2)
{
  int16 flags = inst1->flags;
  if (! MEOS_FLAGS_GET_Z(inst2->flags))
    MEOS_FLAGS_SET_Z(flags, false);
  return flags;
}

/**
 * @brief Return the distance between two temporal instants
 * @param[in] inst1,inst2 Temporal instants
 * @param[in] lfinfo Distance function of the spatial values and its
 * parameters, unread for temporal numbers
 */
double
tinstant_distance(const TInstant *inst1, const TInstant *inst2,
  LiftedFunctionInfo *lfinfo)
{
  assert(tnumber_type(inst1->temptype) || tgeo_type_all(inst1->temptype));
  if (tnumber_type(inst1->temptype))
    return tnumberinst_distance(inst1, inst2);
  else if (tgeo_type_all(inst1->temptype))
    return DatumGetFloat8(tfunc_base_base(tinstant_value_p(inst1),
      tinstant_value_p(inst2), lfinfo));
  else
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown distance function for type: %s", 
      meostype_name(inst1->temptype));
    return -1.0;
  }
}

/**
 * @brief Linear space computation of the similarity distance between two
 * temporal values
 * @param[in] instants1,instants2 Arrays of temporal instants
 * @param[in] count1,count2 Number of instants in the arrays
 * @param[in] simfunc Similarity function, i.e., Frechet or DTW
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @param[out] dist Array keeping the distances
 * @note Only two rows of the full matrix are used
 */
static double
tinstarr_similarity1(double *dist, TInstant **instants1, int count1,
  TInstant **instants2, int count2, SimFunc simfunc, bool spheroid)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  pt_distance_lfinfo(similarity_flags(instants1[0], instants2[0]),
    spheroid, &lfinfo);
  for (int i = 0; i < count1; i++)
  {
    for (int j = 0; j < count2; j++)
    {
      const TInstant *inst1 = instants1[i];
      const TInstant *inst2 = instants2[j];
      double d = tinstant_distance(inst1, inst2, &lfinfo);
      if (i > 0 && j > 0)
      {
        if (simfunc == FRECHET)
        {
          dist[i%2 * count2 + j] = Max(d,
            Min(dist[(i - 1)%2 * count2 + j - 1],
              Min(dist[(i - 1)%2 * count2 + j], dist[i%2 * count2 + j - 1])));
        }
        else /* simfunc == DYNTIMEWARP */
        {
          dist[i%2 * count2 + j] = d +
            Min(dist[(i - 1)%2 * count2 + j - 1],
              Min(dist[(i - 1)%2 * count2 + j], dist[i%2 * count2 + j - 1]));
        }
      }
      else if (i > 0 && j == 0)
      {
        if (simfunc == FRECHET)
        {
          dist[i%2 * count2] = Max(d, dist[(i - 1)%2 * count2]);
        }
        else /* simfunc == DYNTIMEWARP */
        {
          dist[i%2 * count2] = d + dist[(i - 1)%2 * count2];
        }
      }
      else if (i == 0 && j > 0)
      {
        if (simfunc == FRECHET)
        {
          dist[j] = Max(d, dist[j - 1]);
        }
        else /* simfunc == DYNTIMEWARP */
        {
          dist[j] = d + dist[j - 1];
        }
      }
      else /* i == 0 && j == 0 */
      {
        dist[0] = d;
      }
    }
  }
  return dist[(count1 - 1)%2 * count2 + count2 - 1];
}

/**
 * @brief Linear space computation of the similarity distance between two
 * temporal values
 * @param[in] instants1,instants2 Arrays of temporal instants
 * @param[in] count1,count2 Number of instants in the arrays
 * @param[in] simfunc Similarity function, i.e., Frechet or DTW
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @note Only two rows of the full matrix are used
 */
static double
tinstarr_similarity(TInstant **instants1, int count1, TInstant **instants2,
  int count2, SimFunc simfunc, bool spheroid)
{
  /* Allocate memory for two rows of the distance matrix */
  double *dist = palloc(sizeof(double) * 2 * count2);
  /* Initialise it with -1.0 */
  for (int i = 0; i < 2 * count2; i++)
    *(dist + i) = -1.0;
  /* Call the linear_space computation of the similarity distance */
  double result = tinstarr_similarity1(dist, instants1, count1, instants2,
    count2, simfunc, spheroid);
  /* Free memory */
  pfree(dist);
  return result;
}

/**
 * @brief Return the similarity distance between two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] simfunc Similarity function, i.e., Frechet or DTW
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 */
double
temporal_similarity(const Temporal *temp1, const Temporal *temp2,
  SimFunc simfunc, bool spheroid)
{
  assert(temp1); assert(temp2);
  assert(temp1->temptype == temp2->temptype);
  double result;
  int count1, count2;
  const TInstant **instants1 = temporal_insts_p(temp1, &count1);
  const TInstant **instants2 = temporal_insts_p(temp2, &count2);
  result = count1 > count2 ?
    tinstarr_similarity((TInstant **) instants1, count1,
      (TInstant **) instants2, count2, simfunc, spheroid) :
    tinstarr_similarity((TInstant **) instants2, count2,
      (TInstant **) instants1, count1, simfunc, spheroid);
  /* Free memory */
  pfree(instants1); pfree(instants2);
  return result;
}

/**
 * @ingroup meos_temporal_analytics_similarity
 * @brief Return the Frechet distance between two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @errval -1.0
 * @note A distance is never negative, so -1.0 states an error
 * @csqlfn #Temporal_frechet_distance()
 */
double
temporal_frechet_distance(const Temporal *temp1, const Temporal *temp2,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return -1.0;
  return temporal_similarity(temp1, temp2, FRECHET, spheroid);
}

/**
 * @ingroup meos_temporal_analytics_similarity
 * @brief Return the Dynamic Time Warp distance between two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @errval -1.0
 * @note A distance is never negative, so -1.0 states an error
 * @csqlfn #Temporal_dyn_time_warp_distance()
 */
double
temporal_dyn_time_warp_distance(const Temporal *temp1, const Temporal *temp2,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return -1.0;
  return temporal_similarity(temp1, temp2, DYNTIMEWARP, spheroid);
}

/*****************************************************************************
 * Iterative implementation of the similarity distance with a full matrix
 *****************************************************************************/

/* Maximum length of the typmod string */
#define MAX_MATRIX_LEN 65536

#if DEBUG_BUILD
/**
 * @brief Print a distance matrix in tabular form
 */
void
matrix_print(double *dist, int count1, int count2)
{
  char buf[MAX_MATRIX_LEN];
  int i, j;
  size_t len = snprintf(buf, MAX_MATRIX_LEN - 1, "\n      ");
  for (j = 0; j < count2; j++)
    len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "    %2d    ", j);
  len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "\n");
  for (j = 0; j < count2; j++)
    len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "------------");
  len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "\n");
  for (i = 0; i < count1; i++)
  {
    len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "%2d | ", i);
    for (j = 0; j < count2; j++)
      len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, " %9.3f",
        dist[i * count2 + j]);
    len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "\n");
  }
  for (j = 0; j < count2; j++)
    len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "------------");
  len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "\n      ");
  for (j = 0; j < count2; j++)
    len += snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "    %2d    ", j);
  /* make Codacy quiet by removing last assignment */
  snprintf(buf + len, MAX_MATRIX_LEN - len - 1, "\n"); 
  meos_error(WARNING, 0, "MATRIX:\n%s", buf);
  return;
}

/* Maximum length of the path string */
#define MAX_PATH_LEN 65536

/**
 * @brief Print a distant path found from the distance matrix
 */
void
path_print(Match *path, int count)
{
  size_t len = 0;
  char buf[MAX_PATH_LEN];
  int k = 0;
  for (int i = count - 1; i >= 0; i--)
    len += snprintf(buf + len, MAX_PATH_LEN - len - 1,
      "%d: (%2d,%2d)\n", k++, path[i].i, path[i].j);
  meos_error(WARNING, 0, "PATH:\n%s", buf);
  return;
}
#endif

/**
 * @brief Return the similarity path between two temporal values based on the
 * distance matrix
 * @param[in] dist Matrix keeping the distances
 * @param[in] count1,count2 Number of rows and columns of the matrix
 * @param[out] count Number of elements of the similarity path
 */
static Match *
tinstarr_similarity_path(double *dist, int count1, int count2, int *count)
{
  Match *result = palloc(sizeof(Match) * (count1 + count2));
  int i = count1 - 1;
  int j = count2 - 1;
  int k = 0;
  while (true)
  {
    result[k].i = i;
    result[k++].j = j;
    if (i == 0 && j == 0)
      break;
    if (i > 0 && j > 0)
    {
      /* Compute the minimum distance of the 3 neighboring cells */
      double d = Min(dist[(i - 1) * count2 + j - 1],
        Min(dist[(i - 1) * count2 + j], dist[i * count2 + j - 1]));
      /* We prioritize the diagonal in case of ties */
      if (dist[(i - 1) * count2 + j - 1] == d)
      {
        i--; j--;
      }
      else if (dist[(i - 1) * count2 + j] == d)
        i--;
      else /* (dist[(i) * count2 + j - 1] == d) */
        j--;
    }
    else if (i > 0)
      i--;
    else /* j > 0 */
      j--;
  }
  *count = k;
  return result;
}

/**
 * @brief Return the similarity distance between two temporal values using a
 * full matrix
 * @param[in] instants1,instants2 Instants of the temporal values
 * @param[in] count1,count2 Number of instants of the temporal values
 * @param[in] simfunc Similarity function, i.e., Frechet or DTW
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @param[out] dist Matrix keeping the distances
 */
static void
tinstarr_similarity_matrix1(TInstant **instants1, int count1,
  TInstant **instants2, int count2, SimFunc simfunc, bool spheroid,
  double *dist)
{
  /* The flags are needed to select the spatial distance function */
  MeosType temptype = instants1[0]->temptype;
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  if (tgeo_type(temptype))
    geo_distance_lfinfo(similarity_flags(instants1[0], instants2[0]),
      spheroid, &lfinfo);
  else if (tpoint_type(temptype))
    pt_distance_lfinfo(similarity_flags(instants1[0], instants2[0]),
      spheroid, &lfinfo);
  for (int i = 0; i < count1; i++)
  {
    for (int j = 0; j < count2; j++)
    {
      const TInstant *inst1 = instants1[i];
      const TInstant *inst2 = instants2[j];
      double d = tinstant_distance(inst1, inst2, &lfinfo);
      if (i > 0 && j > 0)
      {
        if (simfunc == FRECHET)
        {
          dist[i * count2 + j] = Max(d,
            Min(dist[(i - 1) * count2 + j - 1],
              Min(dist[(i - 1) * count2 + j], dist[i * count2 + j - 1])));
        }
        else /* simfunc == DYNTIMEWARP */
        {
          dist[i * count2 + j] = d +
            Min(dist[(i - 1) * count2 + j - 1],
              Min(dist[(i - 1) * count2 + j], dist[i * count2 + j - 1]));
        }
      }
      else if (i > 0 && j == 0)
      {
        if (simfunc == FRECHET)
        {
          dist[i * count2] = Max(d, dist[(i - 1) * count2]);
        }
        else /* simfunc == DYNTIMEWARP */
        {
          dist[i * count2] = d + dist[(i - 1) * count2];
        }
      }
      else if (i == 0 && j > 0)
      {
        if (simfunc == FRECHET)
        {
          dist[j] = Max(dist[j - 1], d);
        }
        else /* simfunc == DYNTIMEWARP */
        {
          dist[j] = d + dist[j - 1];
        }
      }
      else /* i == 0 && j == 0 */
      {
        dist[0] = d;
      }
    }
  }
  return;
}

/**
 * @brief Return the similarity distance between two temporal values
 * @param[in] instants1,instants2 Arrays of temporal instants
 * @param[in] count1,count2 Number of instants in the arrays
 * @param[in] simfunc Similarity function, i.e., Frechet or DTW
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @param[out] count Number of elements in the resulting array
 */
static Match *
tinstarr_similarity_matrix(TInstant **instants1, int count1,
  TInstant **instants2, int count2, SimFunc simfunc, bool spheroid,
  int *count)
{
  /* Allocate memory for dist */
  double *dist = palloc(sizeof(double) * count1 * count2);
  /* Initialise it with -1.0 */
  for (int i = 0; i < count1 * count2; i++)
    *(dist + i) = -1.0;
  /* Call the iterative computation of the similarity distance */
  tinstarr_similarity_matrix1(instants1, count1, instants2, count2, simfunc,
    spheroid, dist);
  /* Compute the path */
  Match *result = tinstarr_similarity_path(dist, count1, count2, count);
  /* Free memory */
  pfree(dist);
  return result;
}

/*****************************************************************************
 * Quadratic space computation of the similarity path
 *****************************************************************************/

/**
 * @brief Return the similarity path between two temporal values
 */
Match *
temporal_similarity_path(const Temporal *temp1, const Temporal *temp2,
  int *count, SimFunc simfunc, bool spheroid)
{
  assert(temp1); assert(temp2); assert(count);
  assert(temp1->temptype == temp2->temptype);
  int count1, count2;
  const TInstant **instants1 = temporal_insts_p(temp1, &count1);
  const TInstant **instants2 = temporal_insts_p(temp2, &count2);
  Match *result = count1 > count2 ?
    tinstarr_similarity_matrix((TInstant **) instants1, count1,
      (TInstant **) instants2, count2, simfunc, spheroid, count) :
    tinstarr_similarity_matrix((TInstant **) instants2, count2,
      (TInstant **) instants1, count1, simfunc, spheroid, count);
  /* Free memory */
  pfree(instants1); pfree(instants2);
  return result;
}

/**
 * @ingroup meos_temporal_analytics_similarity
 * @brief Return the Frechet distance between two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @param[out] count Number of elements of the output array
 * @csqlfn #Temporal_frechet_distance_path()
 */
Match *
temporal_frechet_distance_path(const Temporal *temp1, const Temporal *temp2,
  bool spheroid, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return NULL;
  return temporal_similarity_path(temp1, temp2, count, FRECHET, spheroid);
}

/**
 * @ingroup meos_temporal_analytics_similarity
 * @brief Return the Dynamic Time Warp distance between two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @param[out] count Number of elements of the output array
 * @csqlfn #Temporal_dyn_time_warp_path()
 */
Match *
temporal_dyn_time_warp_path(const Temporal *temp1, const Temporal *temp2,
  bool spheroid, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return NULL;
  return temporal_similarity_path(temp1, temp2, count, DYNTIMEWARP,
    spheroid);
}

/*****************************************************************************
 * Hausdorff distance
 *****************************************************************************/

/**
 * @brief Return the discrete Hausdorff distance between two temporal values
 * @param[in] instants1,instants2 Arrays of temporal instants
 * @param[in] count1,count2 Number of instants in the arrays
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 */
static double
tinstarr_hausdorff_distance(TInstant **instants1, int count1,
  TInstant **instants2, int count2, bool spheroid)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  pt_distance_lfinfo(similarity_flags(instants1[0], instants2[0]),
    spheroid, &lfinfo);
  const TInstant *inst1, *inst2;
  double cmax = 0.0, cmin;
  double d;
  int i, j;
  for (i = 0; i < count1; i++)
  {
    inst1 = instants1[i];
    cmin = DBL_MAX;
    for (j = 0; j < count2; j++)
    {
      inst2 = instants2[j];
      d = tinstant_distance(inst1, inst2, &lfinfo);
      if (d < cmin)
        cmin = d;
      if (cmin < cmax)
        break;
    }
    if (cmax < cmin && cmin < DBL_MAX)
      cmax = cmin;
  }
  for (j = 0; j < count2; j++)
  {
    cmin = DBL_MAX;
    inst2 = instants2[j];
    for (i = 0; i < count1; i++)
    {
      inst1 = instants1[i];
      d = tinstant_distance(inst1, inst2, &lfinfo);
      if (d < cmin)
        cmin = d;
      if (cmin < cmax)
        break;
    }
    if (cmax < cmin && cmin < DBL_MAX)
      cmax = cmin;
  }
  return cmax;
}

/**
 * @ingroup meos_temporal_analytics_similarity
 * @brief Return the Hausdorf distance between two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @errval -1.0
 * @note A distance is never negative, so -1.0 states an error
 * @csqlfn #Temporal_hausdorff_distance()
 */
double
temporal_hausdorff_distance(const Temporal *temp1, const Temporal *temp2,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return -1.0;

  double result;
  int count1, count2;
  const TInstant **instants1 = temporal_insts_p(temp1, &count1);
  const TInstant **instants2 = temporal_insts_p(temp2, &count2);
  result = tinstarr_hausdorff_distance((TInstant **) instants1, count1,
    (TInstant **) instants2, count2, spheroid);
  /* Free memory */
  pfree(instants1); pfree(instants2);
  return result;
}

/***********************************************************************
 * Minimum distance simplification for temporal floats and points.
 * Inspired from Moving Pandas function MinDistanceGeneralizer
 * https://github.com/movingpandas/movingpandas/blob/main/movingpandas/trajectory_generalizer.py
 ***********************************************************************/

/**
 * @brief Return a temporal float/point sequence simplified ensuring that
 * consecutive values are at least a given distance apart
 * @param[in] seq Temporal value
 * @param[in] dist Minimum distance
 */
TSequence *
tsequence_min_dist_simplify(const TSequence *seq, double dist)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  pt_distance_lfinfo(seq->flags, true, &lfinfo);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  /* Add first instant to the output sequence */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  instants[0] = (TInstant *) inst1;
  int ninsts = 1;
  bool last = false;
  /* Loop for every instant */
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    double d = tinstant_distance(inst1, inst2, &lfinfo);
    if (d > dist)
    {
      /* Add instant to output sequence */
      instants[ninsts++] = (TInstant *) inst2;
      inst1 = inst2;
      if (i == seq->count - 1)
        last = true;
    }
  }
  if (seq->count > 1 && ! last)
    instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq, seq->count - 1);
  TSequence *result = tsequence_make(instants, ninsts,
    (ninsts == 1) ? true : seq->period.lower_inc,
    (ninsts == 1) ? true : seq->period.upper_inc, LINEAR, NORMALIZE);
  pfree(instants);
  return result;
}

/**
 * @brief Return a temporal float/point sequence simplified ensuring that
 * consecutive values are at least a given distance apart
 * @param[in] ss Temporal value
 * @param[in] dist Distance
 */
TSequenceSet *
tsequenceset_min_dist_simplify(const TSequenceSet *ss, double dist)
{
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = tsequence_min_dist_simplify(TSEQUENCESET_SEQ_N(ss, i), dist);
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @brief Return the temporal point a temporal circular buffer or pose moves
 * along
 * @details The simplification of these types is the one of their point
 * projection: a circular buffer moves along its center and a pose along its
 * position. A geodetic pose raises an error, since the projection is
 * simplified in the plane.
 * @param[in] temp Temporal value
 * @errval NULL
 */
static Temporal *
temporal_simplify_projection(const Temporal *temp)
{
  switch (temp->temptype)
  {
#if CBUFFER
    case T_TCBUFFER:
      return tcbuffer_to_tgeompoint(temp);
#endif /* CBUFFER */
#if POSE
    case T_TPOSE:
      /* The trajectory of a pose is simplified in the plane */
      if (! ensure_not_geodetic(temp->flags))
        return NULL;
      return tpose_to_tpoint(temp);
#endif /* POSE */
#if POINTCLOUD
    case T_TPCPOINT:
      return tpcpoint_to_tgeompoint(temp);
#endif /* POINTCLOUD */
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown temporal type for simplification: %s",
        meostype_name(temp->temptype));
      return NULL;
  }
}

/**
 * @brief Return a temporal value keeping the instants at the timestamps of
 * its simplified point projection
 * @details The simplification of the projection keeps a subset of its
 * instants, so the value deletes its instants at the other timestamps,
 * connecting the instants on either side of each of them
 * @param[in] temp Temporal value
 * @param[in] simp Simplified point projection of the temporal value
 */
static Temporal *
temporal_simplify_restore(const Temporal *temp, const Temporal *simp)
{
  int count1, count2;
  TimestampTz *times1 = temporal_timestamps(temp, &count1);
  TimestampTz *times2 = temporal_timestamps(simp, &count2);
  Datum *deleted = palloc(sizeof(Datum) * count1);
  int ndeleted = 0, j = 0;
  for (int i = 0; i < count1; i++)
  {
    while (j < count2 && times2[j] < times1[i])
      j++;
    if (j < count2 && times2[j] == times1[i])
      j++;
    else
      deleted[ndeleted++] = TimestampTzGetDatum(times1[i]);
  }
  pfree(times1); pfree(times2);
  if (ndeleted == 0)
  {
    pfree(deleted);
    return temporal_copy(temp);
  }
  Set *s = set_make_free(deleted, ndeleted, T_TIMESTAMPTZ, ORDER_NO);
  Temporal *result = temporal_delete_tstzset(temp, s, true);
  pfree(s);
  return result ? result : temporal_copy(temp);
}

/**
 * @brief Ensure that a type is one the simplification functions accept: a
 * temporal number, a temporal geo, a temporal circular buffer or pose,
 * simplified through its point projection, or a temporal point cloud point,
 * whose step or discrete interpolation is returned as a copy
 */
static bool
ensure_tsimplify_type(MeosType type)
{
  if (tnumber_type(type) || tgeo_type_all(type))
    return true;
#if CBUFFER
  if (type == T_TCBUFFER)
    return true;
#endif /* CBUFFER */
#if POSE
  if (type == T_TPOSE)
    return true;
#endif /* POSE */
#if POINTCLOUD
  if (type == T_TPCPOINT)
    return true;
#endif /* POINTCLOUD */
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal number, a temporal geo, or a "
    "temporal circular buffer, pose or point cloud point");
  return false;
}

/**
 * @ingroup meos_temporal_analytics_simplify
 * @brief Return a temporal float/point sequence simplified ensuring that
 * consecutive values are at least a given distance apart
 * @details This function is inspired from the Moving Pandas function
 * MinDistanceGeneralizer
 * https://github.com/movingpandas/movingpandas/blob/main/movingpandas/trajectory_generalizer.py
 * @param[in] temp Temporal value
 * @param[in] dist Distance in the units of the values for temporal floats or
 * the units of the coordinate system for temporal points.
 * @note The funcion applies only for temporal sequences or sequence sets with
 * linear interpolation. In all other cases, it returns a copy of the temporal
 * value. A temporal circular buffer or pose keeps its instants at the
 * timestamps its simplified point projection keeps.
 * @csqlfn #Temporal_min_dist_simplify()
 */
Temporal *
temporal_min_dist_simplify(const Temporal *temp, double dist)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_finite(dist))
    return NULL;
  if (! ensure_tsimplify_type(temp->temptype) ||
      ! ensure_positive_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;

  /* Only a sequence or a sequence set with linear interpolation simplifies */
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return temporal_copy(temp);
  assert(temptype_subtype(temp->subtype));
  /* A circular buffer, a pose or a point cloud point simplifies through its
   * point projection */
  if (! tnumber_type(temp->temptype) && ! tgeo_type_all(temp->temptype))
  {
    Temporal *point = temporal_simplify_projection(temp);
    if (! point)
      return NULL;
    Temporal *simp = temporal_min_dist_simplify(point, dist);
    Temporal *result = temporal_simplify_restore(temp, simp);
    pfree(point); pfree(simp);
    return result;
  }
  if (temp->subtype == TSEQUENCE)
    return (Temporal *) tsequence_min_dist_simplify((TSequence *) temp, dist);
  return (Temporal *) tsequenceset_min_dist_simplify((TSequenceSet *) temp,
    dist);
}

/***********************************************************************
 * Minimum time delta simplification for temporal floats and points.
 * Inspired from Moving Pandas function MinTimeDeltaGeneralizer
 * https://github.com/movingpandas/movingpandas/blob/main/movingpandas/trajectory_generalizer.py
 ***********************************************************************/

/**
 * @brief Return a temporal float/point sequence simplified ensuring that
 * consecutive values are at least a certain time interval apart
 * @param[in] seq Temporal value
 * @param[in] mint Minimum time interval
 */
TSequence *
tsequence_min_time_delta_simplify(const TSequence *seq, const Interval *mint)
{
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  /* Add first instant to the output sequence */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  instants[0] = (TInstant *) inst1;
  int ninsts = 1;
  bool last = false;
  /* Loop for every instant */
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    Interval *duration = minus_timestamptz_timestamptz(inst2->t, inst1->t);
    if (pg_interval_cmp(duration, (Interval *) mint) > 0)
    {
      /* Add instant to output sequence */
      instants[ninsts++] = (TInstant *) inst2;
      inst1 = inst2;
      if (i == seq->count - 1)
        last = true;
    }
    pfree(duration);
  }
  if (seq->count > 1 && ! last)
    instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq, seq->count - 1);
  TSequence *result = tsequence_make(instants, ninsts,
    (ninsts == 1) ? true : seq->period.lower_inc,
    (ninsts == 1) ? true : seq->period.upper_inc, LINEAR, NORMALIZE);
  pfree(instants);
  return result;
}

/**
 * @brief Return a temporal float/point sequence simplified ensuring that
 * consecutive values are at least a certain time interval apart
 * @param[in] ss Temporal value
 * @param[in] mint Minimum time interval
 */
TSequenceSet *
tsequenceset_min_time_delta_simplify(const TSequenceSet *ss,
  const Interval *mint)
{
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = tsequence_min_time_delta_simplify(TSEQUENCESET_SEQ_N(ss, i),
      mint);
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @ingroup meos_temporal_analytics_simplify
 * @brief Return a temporal float/point sequence simplified ensuring that
 * consecutive values are at least a certain time interval apart
 * @details This function is inspired from the Moving Pandas function
 * MinTimeDeltaGeneralizer
 * https://github.com/movingpandas/movingpandas/blob/main/movingpandas/trajectory_generalizer.py
 * @param[in] temp Temporal value
 * @param[in] mint Minimum time interval
 * @note The funcion applies only for temporal sequences or sequence sets with
 * linear interpolation. In all other cases, it returns a copy of the temporal
 * value. A temporal circular buffer or pose keeps its instants at the
 * timestamps its simplified point projection keeps.
 * @csqlfn #Temporal_min_time_delta_simplify()
 */
Temporal *
temporal_min_time_delta_simplify(const Temporal *temp, const Interval *mint)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(mint, NULL);
  if (! ensure_tsimplify_type(temp->temptype) ||
      ! ensure_positive_duration(mint))
    return NULL;

  /* Only a sequence or a sequence set with linear interpolation simplifies */
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return temporal_copy(temp);
  assert(temptype_subtype(temp->subtype));
  /* A circular buffer, a pose or a point cloud point simplifies through its
   * point projection */
  if (! tnumber_type(temp->temptype) && ! tgeo_type_all(temp->temptype))
  {
    Temporal *point = temporal_simplify_projection(temp);
    if (! point)
      return NULL;
    Temporal *simp = temporal_min_time_delta_simplify(point, mint);
    Temporal *result = temporal_simplify_restore(temp, simp);
    pfree(point); pfree(simp);
    return result;
  }
  if (temp->subtype == TSEQUENCE)
    return (Temporal *) tsequence_min_time_delta_simplify((TSequence *) temp,
      mint);
  return (Temporal *) tsequenceset_min_time_delta_simplify(
    (TSequenceSet *) temp, mint);
}

/***********************************************************************
 * Simple Douglas-Peucker-like value simplification for temporal floats.
 ***********************************************************************/

/**
 * @brief Find a split when simplifying the temporal float sequence using the
 * Douglas-Peucker line simplification algorithm
 * @param[in] seq Temporal sequence
 * @param[in] i1,i2 Indexes of the reference instants
 * @param[out] split Location of the split
 * @param[out] dist Distance at the split
 * @note For temporal floats only the Synchronized Distance is used
 */
static void
tfloatseq_findsplit(const TSequence *seq, int i1, int i2, int *split,
  double *dist)
{
  *split = i1;
  *dist = -1;
  if (i1 + 1 >= i2)
    return;

  const TInstant *start = TSEQUENCE_INST_N(seq, i1);
  const TInstant *end = TSEQUENCE_INST_N(seq, i2);
  double startval = DatumGetFloat8(tinstant_value_p(start));
  double endval = DatumGetFloat8(tinstant_value_p(end));
  double duration2 = (double) (end->t - start->t);
  /* Loop for every instant between i1 and i2 */
  for (int idx = i1 + 1; idx < i2; idx++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, idx);
    double value = DatumGetFloat8(tinstant_value_p(inst));
    /*
     * The following is equivalent to
     * #tsegment_value_at_timestamptz(start, end, LINEAR, inst->t);
     */
    double duration1 = (double) (inst->t - start->t);
    double ratio = duration1 / duration2;
    double value_interp = startval + (endval - startval) * ratio;
    double d = fabs(value - value_interp);
    if (d > *dist)
    {
      /* Record the maximum */
      *split = idx;
      *dist = d;
    }
  }
  return;
}

/***********************************************************************
 * Simple spatio-temporal Douglas-Peucker line simplification.
 * No checks are done to avoid introduction of self-intersections.
 * No topology relations are considered.
 ***********************************************************************/

/**
 * @brief Return the 2D distance between the points
 */
static inline double
dist2d_pt_pt(const POINT2D *p1, const POINT2D *p2)
{
  return hypot(p2->x - p1->x, p2->y - p1->y);
}

/**
 * @brief Return the 3D distance between the points
 */
static inline double
dist3d_pt_pt(const POINT3DZ *p1, const POINT3DZ *p2)
{
  return hypot3d(p2->x - p1->x, p2->y - p1->y, p2->z - p1->z);
}

/**
 * @brief Return the 2D distance between the point the segment
 * @param[in] p Point
 * @param[in] A,B Points defining the segment
 * @see http://geomalgorithms.com/a02-_lines.html
 * @note Derived from the PostGIS function lw_dist2d_pt_seg in
 * file measures.c
 */
static double
dist2d_pt_seg(const POINT2D *p, const POINT2D *A, const POINT2D *B)
{
  POINT2D c;
  double r;
  /* If start==end, then use pt distance */
  if (A->x == B->x && A->y == B->y)
    return dist2d_pt_pt(p, A);

  r = ( (p->x-A->x) * (B->x-A->x) + (p->y-A->y) * (B->y-A->y) ) /
      ( (B->x-A->x) * (B->x-A->x) + (B->y-A->y) * (B->y-A->y) );

  if (r < 0) /* If the first vertex A is closest to the point p */
    return dist2d_pt_pt(p, A);
  if (r > 1)  /* If the second vertex B is closest to the point p */
    return dist2d_pt_pt(p, B);

  /* else if the point p is closer to some point between a and b
  then we find that point and send it to dist2d_pt_pt */
  c.x = A->x + r * (B->x - A->x);
  c.y = A->y + r * (B->y - A->y);

  return dist2d_pt_pt(p, &c);
}

/**
 * @brief Return the 3D distance between the point the segment
 * @param[in] p Point
 * @param[in] A,B Points defining the segment
 * @note Derived from the PostGIS function lw_dist3d_pt_seg in file
 * measures3d.c
 * @see http://geomalgorithms.com/a02-_lines.html
 */
static double
dist3d_pt_seg(const POINT3DZ *p, const POINT3DZ *A, const POINT3DZ *B)
{
  POINT3DZ c;
  double r;
  /* If start==end, then use pt distance */
  if (FP_EQUALS(A->x, B->x) && FP_EQUALS(A->y, B->y) && FP_EQUALS(A->z, B->z))
    return dist3d_pt_pt(p, A);

  r = ( (p->x-A->x) * (B->x-A->x) + (p->y-A->y) * (B->y-A->y) +
        (p->z-A->z) * (B->z-A->z) ) /
      ( (B->x-A->x) * (B->x-A->x) + (B->y-A->y) * (B->y-A->y) +
        (B->z-A->z) * (B->z-A->z) );

  if (r < 0) /* If the first vertex A is closest to the point p */
    return dist3d_pt_pt(p, A);
  if (r > 1) /* If the second vertex B is closest to the point p */
    return dist3d_pt_pt(p, B);

  /* If the point p is closer to some point between a and b, then we find that
     point and send it to dist3d_pt_pt */
  c.x = A->x + r * (B->x - A->x);
  c.y = A->y + r * (B->y - A->y);
  c.z = A->z + r * (B->z - A->z);

  return dist3d_pt_pt(p, &c);
}

/**
 * @brief Find a split when simplifying the temporal point sequence using the
 * Douglas-Peucker line simplification algorithm
 * @param[in] seq Temporal sequence
 * @param[in] i1,i2 Indexes of the reference instants
 * @param[in] syncdist True when using the Synchronized Euclidean Distance
 * @param[out] split Location of the split
 * @param[out] dist Distance at the split
 */
static void
tpointseq_findsplit(const TSequence *seq, int i1, int i2, bool syncdist,
  int *split, double *dist)
{
  const POINT2D *p2k, *p2_sync, *p2a, *p2b;
  const POINT3DZ *p3k, *p3_sync, *p3a, *p3b;
  Datum value;
  // interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  bool hasz = MEOS_FLAGS_GET_Z(seq->flags);
  double d = -1;
  *split = i1;
  *dist = -1;
  if (i1 + 1 >= i2)
    return;

  /* Initialization of values wrt instants i1 and i2 */
  const TInstant *start = TSEQUENCE_INST_N(seq, i1);
  const TInstant *end = TSEQUENCE_INST_N(seq, i2);
  Datum startvalue = tinstant_value_p(start);
  Datum endvalue = tinstant_value_p(end);
  if (hasz)
  {
    p3a = (const POINT3DZ *) DATUM_POINT3DZ_P(tinstant_value_p(start));
    p3b = (const POINT3DZ *) DATUM_POINT3DZ_P(tinstant_value_p(end));
  }
  else
  {
    p2a = (const POINT2D *) DATUM_POINT2D_P(tinstant_value_p(start));
    p2b = (const POINT2D *) DATUM_POINT2D_P(tinstant_value_p(end));
  }

  /* Loop for every instant between i1 and i2 */
  for (int idx = i1 + 1; idx < i2; idx++)
  {
    double d_tmp;
    const TInstant *inst = TSEQUENCE_INST_N(seq, idx);
    if (hasz)
    {
      p3k = (const POINT3DZ *) DATUM_POINT3DZ_P(tinstant_value_p(inst));
      if (syncdist)
      {
        // TODO Should we take into account the interpolation ?
        value = tsegment_value_at_timestamptz(startvalue, endvalue,
          start->temptype, start->t, end->t, inst->t);
        p3_sync = (const POINT3DZ *) DATUM_POINT3DZ_P(value);
        d_tmp = dist3d_pt_pt(p3k, p3_sync);
        pfree(DatumGetPointer(value));
      }
      else
        d_tmp = dist3d_pt_seg(p3k, p3a, p3b);
    }
    else
    {
      p2k = (const POINT2D *) DATUM_POINT2D_P(tinstant_value_p(inst));
      if (syncdist)
      {
        // TODO Should we take into account the interpolation ?
        value = tsegment_value_at_timestamptz(startvalue, endvalue,
          start->temptype, start->t, end->t, inst->t);
        p2_sync = (const POINT2D *) DATUM_POINT2D_P(value);
        d_tmp = dist2d_pt_pt(p2k, p2_sync);
        pfree(DatumGetPointer(value));
      }
      else
        d_tmp = dist2d_pt_seg(p2k, p2a, p2b);
    }
    if (d_tmp > d)
    {
      /* record the maximum */
      d = d_tmp;
      *split = idx;
    }
  }
  *dist = d;
  return;
}

/*****************************************************************************/

/**
 * @brief Return a temporal float/point sequence simplified using the
 * Douglas-Peucker line simplification algorithm
 * @details The implementation is single-pass and checks whether the provided
 * distance threshold is exceeded.
 * @param[in] seq Temporal value
 * @param[in] dist Minimum distance
 * @param[in] syncdist True when computing the Synchronized Euclidean
 * Distance (SED), false when computing the spatial only distance.
 * @param[in] minpts Minimum number of points
 */
TSequence *
tsequence_max_dist_simplify(const TSequence *seq, double dist, bool syncdist,
  uint32_t minpts)
{
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *prev = NULL;
  const TInstant *cur = NULL;
  uint32_t start = 0,   /* Lower index for finding the split */
           ninsts = 0;  /* Number of instants in the result */
  int split;            /* Index of the split */
  double d;             /* Distance */
  for (int i = 0; i < seq->count; i++)
  {
    cur = TSEQUENCE_INST_N(seq, i);
    if (prev == NULL)
    {
      instants[ninsts++] = (TInstant *) cur;
      prev = cur;
      continue;
    }
    /* For temporal floats only Synchronized Distance is used */
    if (seq->temptype == T_TFLOAT)
      tfloatseq_findsplit(seq, start, i, &split, &d);
    else /* tpoint_type(seq->temptype) */
      tpointseq_findsplit(seq, start, i, syncdist, &split, &d);
    bool dosplit = (d >= 0 && (d > dist || start + i + 1 < minpts));
    if (dosplit)
    {
      prev = cur;
      instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq, split);
      start = split;
      continue;
    }
  }
  if (ninsts > 0 && instants[ninsts - 1] != cur)
    instants[ninsts++] = (TInstant *) cur;
  TSequence *result = tsequence_make(instants, ninsts,
    (ninsts == 1) ? true : seq->period.lower_inc,
    (ninsts == 1) ? true : seq->period.upper_inc, LINEAR, NORMALIZE);
  pfree(instants);
  return result;
}

/**
 * @brief Return a temporal float sequence set/point simplified using a
 * single-pass Douglas-Peucker line simplification algorithm
 * @param[in] ss Temporal point
 * @param[in] dist Distance
 * @param[in] syncdist True when computing the Synchronized Euclidean
 * Distance (SED), false when computing the spatial only distance.
 * @param[in] minpts Minimum number of points
 */
static TSequenceSet *
tsequenceset_max_dist_simplify(const TSequenceSet *ss, double dist,
  bool syncdist, uint32_t minpts)
{
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = tsequence_max_dist_simplify(TSEQUENCESET_SEQ_N(ss, i), dist,
      syncdist, minpts);
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @ingroup meos_temporal_analytics_simplify
 * @brief Return a temporal float/point simplified using a single-pass
 * Douglas-Peucker line simplification algorithm
 * @param[in] temp Temporal value
 * @param[in] dist Distance in the units of the values for temporal floats or
 * the units of the coordinate system for temporal points.
 * @param[in] syncdist True when the Synchronized Distance is used, false when
 * the spatial-only distance is used. Only used for temporal points.
 * @note The funcion applies only for temporal sequences or sequence sets with
 * linear interpolation. In all other cases, it returns a copy of the temporal
 * value. A temporal circular buffer or pose keeps its instants at the
 * timestamps its simplified point projection keeps.
 * @csqlfn #Temporal_max_dist_simplify()
 */
Temporal *
temporal_max_dist_simplify(const Temporal *temp, double dist, bool syncdist)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_finite(dist))
    return NULL;
  if (! ensure_tsimplify_type(temp->temptype) ||
      ! ensure_positive_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;

  /* Only a sequence or a sequence set with linear interpolation simplifies */
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return temporal_copy(temp);
  assert(temptype_subtype(temp->subtype));
  /* A circular buffer, a pose or a point cloud point simplifies through its
   * point projection */
  if (! tnumber_type(temp->temptype) && ! tgeo_type_all(temp->temptype))
  {
    Temporal *point = temporal_simplify_projection(temp);
    if (! point)
      return NULL;
    Temporal *simp = temporal_max_dist_simplify(point, dist, syncdist);
    Temporal *result = temporal_simplify_restore(temp, simp);
    pfree(point); pfree(simp);
    return result;
  }
  if (temp->subtype == TSEQUENCE)
    return (Temporal *) tsequence_max_dist_simplify((TSequence *) temp, dist,
      syncdist, 2);
  return (Temporal *) tsequenceset_max_dist_simplify((TSequenceSet *) temp,
    dist, syncdist, 2);
}

/*****************************************************************************/

/**
 * @brief Return a negative or a positive value depending on whether the first
 * number is less than or greater than the second one
 */
static int
int_cmp(const void *a, const void *b)
{
  /* casting pointer types */
  const int *ia = (const int *) a;
  const int *ib = (const int *) b;
  /* returns negative if b > a and positive if a > b */
  return *ia - *ib;
}

#define DP_STACK_SIZE 256

/**
 * @brief Return a temporal float sequence set/point simplified using the
 * Douglas-Peucker line simplification algorithm
 */
static TSequence *
tsequence_douglas_peucker_simplify(const TSequence *seq, double dist,
  bool syncdist, uint32_t minpts)
{
  int *stack, *outlist; /* recursion stack */
  int stack_static[DP_STACK_SIZE];
  int outlist_static[DP_STACK_SIZE];
  int sp = -1; /* recursion stack pointer */
  int i1, split;
  uint32_t outn = 0;
  uint32_t i;
  double d;

  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  assert(seq->temptype == T_TFLOAT || tpoint_type(seq->temptype));
  /* Do not try to simplify really short things */
  if (seq->count < 3)
    return tsequence_copy(seq);

  /* Only heap allocate book-keeping arrays if necessary */
  if ((unsigned int) seq->count > DP_STACK_SIZE)
  {
    stack = palloc(sizeof(int) * seq->count);
    outlist = palloc(sizeof(int) * seq->count);
  }
  else
  {
    stack = stack_static;
    outlist = outlist_static;
  }

  i1 = 0;
  stack[++sp] = seq->count - 1;
  /* Add first point to output list */
  outlist[outn++] = 0;
  do
  {
    /* For temporal floats only Synchronized Distance is used */
    if (seq->temptype == T_TFLOAT)
      tfloatseq_findsplit(seq, i1, stack[sp], &split, &d);
    else /* tpoint_type(seq->temptype) */
      tpointseq_findsplit(seq, i1, stack[sp], syncdist, &split, &d);
    bool dosplit = (d >= 0 && (d > dist || outn + sp + 1 < minpts));
    if (dosplit)
      stack[++sp] = split;
    else
    {
      outlist[outn++] = stack[sp];
      i1 = stack[sp--];
    }
  }
  while (sp >= 0);

  /* Order the list of points kept */
  qsort(outlist, outn, sizeof(int), int_cmp);
  /* Create a new temporal sequence */
  TInstant **instants = palloc(sizeof(TInstant *) * outn);
  for (i = 0; i < outn; i++)
    instants[i] = (TInstant *) TSEQUENCE_INST_N(seq, outlist[i]);
  TSequence *result = tsequence_make(instants, outn, seq->period.lower_inc,
    seq->period.upper_inc, LINEAR, NORMALIZE);
  pfree(instants);

  /* Free memory only if arrays are on the heap */
  if (stack != stack_static)
    pfree(stack);
  if (outlist != outlist_static)
    pfree(outlist);

  return result;
}

/**
 * @brief Return a temporal float sequence set/point simplified using the
 * Douglas-Peucker line simplification algorithm
 * @param[in] ss Temporal point
 * @param[in] dist Distance
 * @param[in] syncdist True when computing the Synchronized Euclidean
 * Distance (SED), false when computing the spatial only distance.
 * @param[in] minpts Minimum number of points
 */
static TSequenceSet *
tsequenceset_douglas_peucker_simplify(const TSequenceSet *ss, double dist,
  bool syncdist, uint32_t minpts)
{
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = tsequence_douglas_peucker_simplify(TSEQUENCESET_SEQ_N(ss, i),
      dist, syncdist, minpts);
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @ingroup meos_temporal_analytics_simplify
 * @brief Return a temporal float/point simplified using the Douglas-Peucker
 * line simplification algorithm
 * @param[in] temp Temporal value
 * @param[in] dist Distance in the units of the values for temporal floats or
 * the units of the coordinate system for temporal points.
 * @param[in] syncdist True when the Synchronized Distance is used, false when
 * the spatial-only distance is used. Only used for temporal points.
 * @note The funcion applies only for temporal sequences or sequence sets with
 * linear interpolation. In all other cases, it returns a copy of the temporal
 * value. A temporal circular buffer or pose keeps its instants at the
 * timestamps its simplified point projection keeps.
 * @csqlfn #Temporal_douglas_peucker_simplify()
 */
Temporal *
temporal_douglas_peucker_simplify(const Temporal *temp, double dist,
  bool syncdist)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_finite(dist))
    return NULL;
  if (! ensure_tsimplify_type(temp->temptype) ||
      ! ensure_positive_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;

  /* Only a sequence or a sequence set with linear interpolation simplifies */
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return temporal_copy(temp);
  assert(temptype_subtype(temp->subtype));
  /* A circular buffer, a pose or a point cloud point simplifies through its
   * point projection */
  if (! tnumber_type(temp->temptype) && ! tgeo_type_all(temp->temptype))
  {
    Temporal *point = temporal_simplify_projection(temp);
    if (! point)
      return NULL;
    Temporal *simp = temporal_douglas_peucker_simplify(point, dist, syncdist);
    Temporal *result = temporal_simplify_restore(temp, simp);
    pfree(point); pfree(simp);
    return result;
  }
  if (temp->subtype == TSEQUENCE)
    return (Temporal *) tsequence_douglas_peucker_simplify((TSequence *) temp,
      dist, syncdist, 2);
  return (Temporal *) tsequenceset_douglas_peucker_simplify(
    (TSequenceSet *) temp, dist, syncdist, 2);
}


/*****************************************************************************
 * Average Hausdorff distance
 *****************************************************************************/

/**
 * @brief Return the average Hausdorff distance between two arrays of temporal
 * instants
 * @details The average Hausdorff distance averages, over both directions, the
 * mean distance from each instant of one array to its nearest instant in the
 * other array.
 * @param[in] instants1,instants2 Arrays of temporal instants
 * @param[in] count1,count2 Number of instants in the arrays
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 */
static double
tinstarr_average_hausdorff_distance(const TInstant **instants1, int count1,
  const TInstant **instants2, int count2, bool spheroid)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  pt_distance_lfinfo(similarity_flags(instants1[0], instants2[0]),
    spheroid, &lfinfo);
  const TInstant *inst1, *inst2;
  double sum1 = 0.0, sum2 = 0.0;
  double cmin, d;
  int i, j;
  for (i = 0; i < count1; i++)
  {
    inst1 = instants1[i];
    cmin = DBL_MAX;
    for (j = 0; j < count2; j++)
    {
      inst2 = instants2[j];
      d = tinstant_distance(inst1, inst2, &lfinfo);
      if (d < cmin)
        cmin = d;
    }
    sum1 += cmin;
  }
  for (j = 0; j < count2; j++)
  {
    inst2 = instants2[j];
    cmin = DBL_MAX;
    for (i = 0; i < count1; i++)
    {
      inst1 = instants1[i];
      d = tinstant_distance(inst1, inst2, &lfinfo);
      if (d < cmin)
        cmin = d;
    }
    sum2 += cmin;
  }
  return 0.5 * ((sum1 / (double) count1) + (sum2 / (double) count2));
}

/**
 * @ingroup meos_temporal_analytics_similarity
 * @brief Return the average Hausdorff distance between two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @errval -1.0
 * @note A distance is never negative, so -1.0 states an error
 * @csqlfn #Temporal_average_hausdorff_distance()
 */
double
temporal_average_hausdorff_distance(const Temporal *temp1,
  const Temporal *temp2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return -1.0;

  int count1, count2;
  const TInstant **instants1 = temporal_insts_p(temp1, &count1);
  const TInstant **instants2 = temporal_insts_p(temp2, &count2);
  double result = tinstarr_average_hausdorff_distance(instants1, count1,
    instants2, count2, spheroid);
  /* Free memory */
  pfree(instants1); pfree(instants2);
  return result;
}

/*****************************************************************************
 * Longest Common SubSequence (LCSS) distance
 *****************************************************************************/

/**
 * @brief Return the Longest Common SubSequence (LCSS) distance between two
 * arrays of temporal instants
 * @details Two instants match when the distance between them is at most
 * @p epsilon. The result is the length of the longest common subsequence,
 * computed with a rolling two-row dynamic programming table.
 * @param[in] instants1,instants2 Arrays of temporal instants
 * @param[in] count1,count2 Number of instants in the arrays
 * @param[in] epsilon Maximum distance for two instants to match
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 */
static double
tinstarr_lcss_distance(const TInstant **instants1, int count1,
  const TInstant **instants2, int count2, double epsilon, bool spheroid)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  pt_distance_lfinfo(similarity_flags(instants1[0], instants2[0]),
    spheroid, &lfinfo);
  int *prev = palloc0(sizeof(int) * (count2 + 1));
  int *curr = palloc0(sizeof(int) * (count2 + 1));
  for (int i = 1; i <= count1; i++)
  {
    for (int j = 1; j <= count2; j++)
    {
      double d = tinstant_distance(instants1[i - 1], instants2[j - 1], &lfinfo);
      if (d <= epsilon)
        curr[j] = prev[j - 1] + 1;
      else
        curr[j] = Max(prev[j], curr[j - 1]);
    }
    int *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  double result = prev[count2];
  pfree(prev); pfree(curr);
  return result;
}

/**
 * @ingroup meos_temporal_analytics_similarity
 * @brief Return the Longest Common SubSequence (LCSS) distance between two
 * temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] epsilon Maximum distance for two instants to match
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for temporal geographies only, as in #stbox_area
 * @errval -1.0
 * @note A distance is never negative, so -1.0 states an error
 * @csqlfn #Temporal_lcss_distance()
 */
double
temporal_lcss_distance(const Temporal *temp1, const Temporal *temp2,
  double epsilon, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(epsilon) ||
      ! ensure_valid_temporal_temporal(temp1, temp2))
    return -1.0;
  /* No two instants match within a negative distance, so the values have no
   * such distance, which is an answer */
  if (epsilon < 0)
    return DBL_MAX;

  int count1, count2;
  const TInstant **instants1 = temporal_insts_p(temp1, &count1);
  const TInstant **instants2 = temporal_insts_p(temp2, &count2);
  double result = count1 > count2 ?
    tinstarr_lcss_distance(instants1, count1, instants2, count2, epsilon,
      spheroid) :
    tinstarr_lcss_distance(instants2, count2, instants1, count1, epsilon,
      spheroid);
  /* Free memory */
  pfree(instants1); pfree(instants2);
  return result;
}
