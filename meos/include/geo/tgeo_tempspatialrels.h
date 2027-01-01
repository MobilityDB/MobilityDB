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
 * @brief Spatiotemporal relationships for temporal points
 */

#ifndef __TGEO_TEMPSPATIALRELS_H__
#define __TGEO_TEMPSPATIALRELS_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include "temporal/lifting.h"
#include "temporal/temporal.h"

/* Compute either the tintersects or the tdisjoint relationship */
#define TINTERSECTS true
#define TDISJOINT   false

/**
 * @brief Spatial relationship of a temporal point and a temporal geometry
 * computed on the stretches where the temporal geometry keeps its value
 */
typedef enum
{
  TGEOREL_INTERSECTS,
  TGEOREL_DISJOINT,
  TGEOREL_TOUCHES,
  TGEOREL_CONTAINS,
  TGEOREL_COVERS,
} tgeoRel;

/**
 * @brief State of a walk emitting the sequences of a tdwithin result
 * @details Consecutive segments of a lifted walk mostly take the same value,
 * and the constant sequences they yield are joined again by the @p NORMALIZE
 * the sequence set is built with. The walk therefore HOLDS a constant
 * sequence instead of emitting it, and extends it while the segments keep the
 * value, so it allocates one sequence per run of equal value rather than one
 * per segment.
 *
 * Holding changes no answer: a run is extended only where
 * #tsequence_join_test joins, that is where the held sequence and the next
 * one are adjacent and take the same value, and the sequence set is still
 * built with @p NORMALIZE, which joins whatever the walk leaves unjoined. A
 * held sequence also states step interpolation validly whatever its bounds,
 * its two instants taking the same value.
 */
typedef struct
{
  TSequence **result;  /**< Array the emitted sequences are stored in */
  int nseqs;           /**< Number of sequences emitted so far */
  TInstant **instants; /**< Scratch instants an emission is built from */
  bool held;           /**< True when a constant sequence is held */
  Datum value;         /**< Value the held sequence takes */
  TimestampTz lower;   /**< Start of the held sequence */
  TimestampTz upper;   /**< End of the held sequence */
  bool lower_inc;      /**< Whether the held sequence contains its start */
  bool upper_inc;      /**< Whether the held sequence contains its end */
} TDwithinRun;

/*****************************************************************************/

extern void tdwithin_run_flush(TDwithinRun *run);
extern void tdwithin_run_add(TDwithinRun *run, Datum value, TimestampTz lower,
  TimestampTz upper, bool lower_inc, bool upper_inc);
extern int geo_is_one_point(const GSERIALIZED *gs);
extern bool tgeo_tgeo_moving_point(const Temporal *temp1,
  const Temporal *temp2);
extern Temporal *tspatialrel_tgeo_tpoint_stretch(const Temporal *temp1,
  const Temporal *temp2, tgeoRel rel);

extern Temporal *tspatialrel_tspatial_base(const Temporal *temp,
  Datum base, const Datum *param, varfunc func, int numparam, bool invert);
extern Temporal *tspatialrel_tspatial_tspatial(const Temporal *temp1,
  const Temporal *temp2, const Datum *param, varfunc func, int numparam,
  bool invert);

extern Temporal *tinterrel_tgeo_geo(const Temporal *temp,
  const GSERIALIZED *gs, bool tinter);
extern Temporal *tinterrel_tspatial_base(const Temporal *temp, Datum base,
  bool tinter, datum_func2 func);
extern Temporal *tinterrel_tspatial_tspatial(const Temporal *temp1,
  const Temporal *temp2, bool tinter);

extern Temporal *tdwithin_tspatial_tspatial(const Temporal *sync1,
  const Temporal *sync2, LiftedFunctionInfo *lfinfo, tpfunc_temp tpfn);

extern Temporal *tdwithin_tspatial_spatial(const Temporal *temp, Datum base,
  LiftedFunctionInfo *lfinfo, tpfunc_temp tpfn);

/*****************************************************************************/

#endif /* __TGEO_TEMPSPATIALRELS_H__ */
