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
 * @brief Generic functions for lifting functions and operators on temporal
 * types
 */

#ifndef __LIFTING_H__
#define __LIFTING_H__

/* MEOS */
#include <meos.h>
#include "temporal/temporal.h"
#include "temporal/meos_catalog.h"

/**
 * Structure to represent the information about lifted functions
 *
 * The mandatory parameters are `func`, `numparam`, and `restype`. These
 * parameters are used by function `tfunc_temporal`, which applies the lifted
 * function to every instant of the temporal value. The remaining parameters
 * are used by functions `tfunc_temporal_base` and `tfunc_temporal_temporal`
 * that apply the lifted function to two base values.
 */

#define MAX_PARAMS 5
#define MAX_ARGS   2

typedef struct
{
  varfunc func;               /**< Variadic function that is lifted */
  int numparam;               /**< Number of parameters of the function */
  Datum param[MAX_PARAMS];    /**< Datum array for the parameters of the function */
  MeosType argtype[MAX_ARGS]; /**< Type of the arguments of the function */
  MeosType restype;           /**< Type of the result of the function */
  Datum reserror;             /**< Resulting value error (e.g., INT_MAX or NULL pointer) */
  int resnull;                /**< NULL handling if the resulting value may be
           * possible values are NULL_ERROR, NULL_JSON_NULL, NULL_DELETE, or NULL_RETURN */
  bool reportsabsent;         /**< True if the function states whether its
                                 result has a value in @p resabsent, as a
                                 function does whose every result value is an
                                 answer, a number for instance, so that no
                                 value of the result type can be @p reserror */
  bool resabsent;             /**< True if the result of the last call has no
                                 value, written at every call by a function
                                 that @p reportsabsent, through a pointer to it
                                 among its parameters */
  bool reslinear;             /**< True if the result has linear interpolation */
  bool invert;                /**< True if the arguments of the function must be inverted */
  bool discont;               /**< True if the function has instantaneous discontinuities */
  bool ever;                  /**< True/false when computing the ever/always semantics */
  bool compares;              /**< True if the function answers from the sign of
                                 the difference of its two arguments alone: a
                                 comparison of two floats, or the equality of
                                 two values and its negation */
  tpfunc_unary tpfn_unary;    /**< Turning point function for unary lifts, which
                                 returns the turning points of a segment located
                                 in closed form, however many there are (one for
                                 exp and ln, every extremum of sin and cos) */
  bool tpfn_adaptive;         /**< True if the result of a unary lift over a linear
                                 segment is densified by adaptive recursive bisection
                                 (#tfunc_tlinearseq_adaptive), the fallback for
                                 functions whose critical points are not known
                                 analytically. Used by tan, which is monotone within
                                 each branch but has poles, so the steep near-pole
                                 regions are refined. Functions whose turning points
                                 ARE analytic (the sin/cos extrema) use
                                 #tpfn_unary instead. */
  bool cross_type;            /**< True if the right-hand argument's type differs from
                                 the temporal value's basetype (e.g. trgeometry vs
                                 geometry where basetype is Pose). When set,
                                 segment-locate intersection finding is skipped, since
                                 the segment-locate dispatchers (datumsegm_locate)
                                 assume same-type comparisons and would reinterpret
                                 the right-hand bytes through the wrong type. */
  bool tpfn_many;             /**< True if the turning point function can
                                 count more than two instants in a segment,
                                 as for sin and cos; the readers call one
                                 that does not with an array of two instants,
                                 and assert that it counts no more */
  bool tpfn_value;            /**< True if the turning point function writes,
                                 beside each instant, the value of the lifted
                                 function at the exact time of which the
                                 instant is the nearest microsecond, which the
                                 readers take in place of evaluating the
                                 function on the values placed at the instant,
                                 and free as they free a value they compute */
  bool tpfn_ends;             /**< True if the turning point function, which
                                 writes values (tpfn_value), also writes the
                                 two ends of each segment of a linear sequence
                                 with the value there. The readers then call it
                                 on every segment, a constant one included,
                                 evaluate the function only at an instant that
                                 ends no segment, and merge with tpfn_merge an
                                 instant with the one added before it at the
                                 same timestamp */
  bool reskeep;               /**< True if the result keeps every instant and
                                 every sequence a lift adds, without the
                                 normalization that removes an instant on the
                                 line through its neighbors, as a result whose
                                 instants carry its extrema needs */
  bool ressegs;               /**< True if the result of a lift of a linear and
                                 a step sequence has one sequence for each
                                 segment of the two sequences synchronized,
                                 rather than one for each instant at which the
                                 step sequence changes value */
  tpfunc_base tpfn_base;      /**< Turning point function for temporal and base types*/
  tpfunc_temp tpfn_temp;      /**< Turning point function for two temporal types */
  datum_func2 tpfn_merge;     /**< Value of the result at a timestamp at which
                                 two instants fall, the one added before and
                                 the one a turning point function writes
                                 (tpfn_ends); it returns one of its two
                                 arguments, and the instant added before is
                                 kept when it returns a value equal to it */
  tpfunc_temp_at tpfn_temp_at; /**< Value of the predicate at a turning point
                                 strictly inside a segment, when the turning
                                 point function dates it at an instant at which
                                 the predicate need not hold; NULL where it
                                 holds at every turning point @nullable */
  tpfunc_temp_inside tpfn_inside; /**< Ever or always semantics of the
                                 predicate strictly inside a segment of two
                                 temporal types, decided over continuous time,
                                 which the ever and always walk reads in place
                                 of the turning point function; NULL where the
                                 turning point function decides it @nullable */
} LiftedFunctionInfo;

/*****************************************************************************/

extern TInstant *tfunc_tinstant(const TInstant *inst,
  LiftedFunctionInfo *lfinfo);
extern TSequence *tfunc_tsequence(const TSequence *seq,
  LiftedFunctionInfo *lfinfo);
extern TSequenceSet *tfunc_tsequenceset(const TSequenceSet *ss,
  LiftedFunctionInfo *lfinfo);
extern Temporal *tfunc_temporal(const Temporal *temp,
  LiftedFunctionInfo *lfinfo);

extern Datum tfunc_base_base(Datum value1, Datum value2,
  LiftedFunctionInfo *lfinfo);
extern TInstant *tfunc_tinstant_base(const TInstant *inst, Datum value,
  LiftedFunctionInfo *lfinfo);
extern TSequence *tfunc_tsequence_base(const TSequence *seq, Datum value,
  LiftedFunctionInfo *lfinfo);
extern TSequenceSet *tfunc_tsequenceset_base(const TSequenceSet *ss, Datum value,
  LiftedFunctionInfo *lfinfo);
extern Temporal *tfunc_temporal_base(const Temporal *temp, Datum value,
  LiftedFunctionInfo *lfinfo);

extern TInstant *tfunc_tinstant_tinstant(const TInstant *inst1,
  const TInstant *inst2, LiftedFunctionInfo *lfinfo);
extern TSequence *tfunc_tdiscseq_tdiscseq(const TSequence *seq1,
  const TSequence *seq2, LiftedFunctionInfo *lfinfo);
extern Temporal *tfunc_tcontseq_tcontseq(const TSequence *seq1,
  const TSequence *seq2, LiftedFunctionInfo *lfinfo);
extern TSequenceSet *tfunc_tsequenceset_tsequenceset(const TSequenceSet *ss1,
  const TSequenceSet *ss2, LiftedFunctionInfo *lfinfo);
extern Temporal *tfunc_temporal_temporal(const Temporal *temp1,
  const Temporal *temp2, LiftedFunctionInfo *lfinfo);

/*****************************************************************************/

extern int eafunc_temporal_base(const Temporal *temp, Datum value,
  LiftedFunctionInfo *lfinfo);
extern int eafunc_temporal_temporal(const Temporal *temp1,
  const Temporal *temp2, LiftedFunctionInfo *lfinfo);

/*****************************************************************************/

extern Set *lfunc_set(const Set *set, LiftedFunctionInfo *lfinfo);
extern bool *lfunc_set_bool(const Set *set, LiftedFunctionInfo *lfinfo,
  int *count);

/*****************************************************************************/

extern void *lifting_result(void *result, int last_errno);
extern int lifting_result_int(int result, int last_errno);
extern double distance_result(double result, int last_errno);
extern int distance_result_int(int result, int last_errno);
extern int64 distance_result_bigint(int64 result, int last_errno);

/*****************************************************************************/

#endif
