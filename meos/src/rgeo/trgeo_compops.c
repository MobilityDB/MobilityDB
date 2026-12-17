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
 * @brief Ever/always and temporal comparisons for temporal rigid geometries
 */

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_rgeo.h>
#include <pgtypes.h>
#include "temporal/lifting.h"
#include "temporal/temporal.h"
#include "temporal/temporal_compops.h"
#include "temporal/type_util.h"
#include "rgeo/trgeo.h"
#include "rgeo/trgeo_spatialfuncs.h"

/*****************************************************************************
 * Ever/always comparisons
 *****************************************************************************/

/**
 * @brief Return the comparison of the posed reference polygon of a temporal
 * rigid geometry at a timestamp with a geometry
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] gs Geometry
 * @param[in] func Comparison function
 */
static bool
eacomp_trgeometry_geo_inst(const Temporal *temp, TimestampTz t,
  const GSERIALIZED *gs, Datum (*func)(Datum, Datum, MeosType))
{
  Datum mat;
  if (! trgeometry_value_at_timestamptz_intl(temp, t, false, &mat))
    return false;
  bool result = DatumGetBool(func(mat, PointerGetDatum(gs), T_GEOMETRY));
  pfree(DatumGetPointer(mat));
  return result;
}

/**
 * @brief Return true if a temporal rigid geometry and a geometry satisfy the
 * ever/always comparison
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] func Comparison function
 * @note The generic lifting infrastructure cannot be used here because the
 * base type of a temporal rigid geometry is a pose, not a geometry. The posed
 * reference polygon is materialised at every instant and compared to the
 * static geometry.
 */
static int
eacomp_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs,
  Datum (*func)(Datum, Datum, MeosType), bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_trgeometry_geo(temp, gs))
    return -1;
  /* An empty geometry has no point, so it equals no value at any instant */
  if (gserialized_is_empty(gs))
    return (func == &datum2_ne) ? 1 : 0;
  assert(func);

  if (temp->subtype == TINSTANT)
    return (int) eacomp_trgeometry_geo_inst(temp, ((TInstant *) temp)->t, gs, func);
  if (temp->subtype == TSEQUENCE)
  {
    const TSequence *seq = (const TSequence *) temp;
    for (int i = 0; i < seq->count; i++)
    {
      bool val = eacomp_trgeometry_geo_inst(temp,
        TSEQUENCE_INST_N(seq, i)->t, gs, func);
      if (ever && val) return 1;
      if (! ever && ! val) return 0;
    }
    return ever ? 0 : 1;
  }
  /* TSEQUENCESET */
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    for (int j = 0; j < seq->count; j++)
    {
      bool val = eacomp_trgeometry_geo_inst(temp,
        TSEQUENCE_INST_N(seq, j)->t, gs, func);
      if (ever && val) return 1;
      if (! ever && ! val) return 0;
    }
  }
  return ever ? 0 : 1;
}

/**
 * @brief Return true if two temporal rigid geometries satisfy the ever/always
 * comparison
 * @param[in] temp1,temp2 Temporal values
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] func Comparison function
 */
static int
eacomp_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2,
  Datum (*func)(Datum, Datum, MeosType), bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_trgeometry_trgeometry(temp1, temp2))
    return -1;
  assert(func);
  return eacomp_temporal_temporal(temp1, temp2, func, ever);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is ever equal to a temporal rigid geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Ever_eq_geo_trgeometry()
 */
int
ever_eq_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is ever equal to a rigid
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Ever_eq_trgeometry_geo()
 */
int
ever_eq_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is ever different from a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Ever_ne_geo_trgeometry()
 */
int
ever_ne_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is ever different from a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Ever_ne_trgeometry_geo()
 */
int
ever_ne_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is always equal to a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Always_eq_geo_trgeometry()
 */
int
always_eq_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is always equal to a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Always_eq_trgeometry_geo()
 */
int
always_eq_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is always different from a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Always_ne_geo_trgeometry()
 */
int
always_ne_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is always different from a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Always_ne_trgeometry_geo()
 */
int
always_ne_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, ALWAYS);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are ever equal
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Ever_eq_trgeometry_trgeometry()
 */
int
ever_eq_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_eq, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are ever different
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Ever_ne_trgeometry_trgeometry()
 */
int
ever_ne_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_ne, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are always equal
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Always_eq_trgeometry_trgeometry()
 */
int
always_eq_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_eq, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are always different
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Always_ne_trgeometry_trgeometry()
 */
int
always_ne_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_ne, ALWAYS);
}

/*****************************************************************************
 * Ever/always overlaps of a temporal rigid geometry and a spatiotemporal box
 *****************************************************************************/

/**
 * @brief Return 1 if a temporal rigid geometry ever (or always) lies in a
 * spatiotemporal box, 0 if not, and -1 on error, as #eaoverlaps_tgeo_stbox
 * answers it for a temporal geo
 * @details The value ever lies in the box when its restriction to the box by
 * #trgeometry_restrict_stbox is not empty, and always lies in it when its
 * restriction to the complement of the box is empty; a box with only the T
 * dimension restricts the value to its period
 * @param[in] temp Temporal rigid geometry
 * @param[in] box Spatiotemporal box
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
static int
eaoverlaps_trgeometry_stbox(const Temporal *temp, const STBox *box, bool ever)
{
  /* Ensure the validity of the arguments: a box with the X dimension shares
   * the SRID of the value, as #trgeometry_restrict_stbox reads it */
  VALIDATE_TRGEOMETRY(temp, -1); VALIDATE_NOT_NULL(box, -1);
  bool hasx = MEOS_FLAGS_GET_X(box->flags);
  if (hasx && ! ensure_valid_trgeometry_stbox(temp, box))
    return -1;

  bool atfunc = ever ? REST_AT : REST_MINUS;
  Temporal *res = hasx ? trgeometry_restrict_stbox(temp, box, true, atfunc) :
    temporal_restrict_tstzspan(temp, &box->period, atfunc);
  int result = ever ? (res != NULL) : (res == NULL);
  if (res)
    pfree(res);
  return result;
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry ever lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] temp Temporal rigid geometry
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Ever_overlaps_trgeometry_stbox()
 */
int
ever_overlaps_trgeometry_stbox(const Temporal *temp, const STBox *bbox)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry ever lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Ever_overlaps_stbox_trgeometry()
 */
int
ever_overlaps_stbox_trgeometry(const STBox *bbox, const Temporal *temp)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry always lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] temp Temporal rigid geometry
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Always_overlaps_trgeometry_stbox()
 */
int
always_overlaps_trgeometry_stbox(const Temporal *temp, const STBox *bbox)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry always lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Always_overlaps_stbox_trgeometry()
 */
int
always_overlaps_stbox_trgeometry(const STBox *bbox, const Temporal *temp)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, ALWAYS);
}

/*****************************************************************************
 * Temporal comparisons
 *****************************************************************************/

/**
 * @brief Return the temporal comparison of a temporal rigid geometry and a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @param[in] func Comparison function
 */
static Temporal *
tcomp_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs,
  Datum (*func)(Datum, Datum, MeosType))
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_trgeometry_geo(temp, gs))
    return NULL;
  /* An empty geometry has no point, so it equals no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(func == &datum2_ne),
      T_TBOOL, temp);
  assert(func);

  /* The generic lifting infrastructure cannot be used here because the base
   * type of a temporal rigid geometry is a pose, not a geometry. Materialise
   * the posed reference polygon at every instant and compare it to the static
   * geometry, building a step-interpolated temporal boolean. */
  Datum gsdat = PointerGetDatum(gs);

  if (temp->subtype == TINSTANT)
  {
    const TInstant *inst = (const TInstant *) temp;
    Datum mat;
    if (! trgeometry_value_at_timestamptz_intl(temp, inst->t, false, &mat))
      return NULL;
    bool val = DatumGetBool(func(mat, gsdat, T_GEOMETRY));
    pfree(DatumGetPointer(mat));
    return (Temporal *) tinstant_make(BoolGetDatum(val), T_TBOOL, inst->t);
  }

  if (temp->subtype == TSEQUENCE)
  {
    const TSequence *seq = (const TSequence *) temp;
    interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
    TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
    for (int i = 0; i < seq->count; i++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, i);
      Datum mat;
      if (! trgeometry_value_at_timestamptz_intl(temp, inst->t, false, &mat))
      {
        pfree_array((void **) instants, i);
        return NULL;
      }
      bool val = DatumGetBool(func(mat, gsdat, T_GEOMETRY));
      pfree(DatumGetPointer(mat));
      instants[i] = tinstant_make(BoolGetDatum(val), T_TBOOL, inst->t);
    }
    if (interp == DISCRETE)
      return (Temporal *) tsequence_make_free(instants, seq->count,
        seq->period.lower_inc, seq->period.upper_inc, DISCRETE, NORMALIZE);
    if (interp == STEP)
      return (Temporal *) tsequence_make_free(instants, seq->count,
        seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
    /* Linear: wrap in a sequence set to match the generic result shape */
    TSequence *seq_bool = tsequence_make_free(instants, seq->count,
      seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
    TSequence **seqs = palloc(sizeof(TSequence *));
    seqs[0] = seq_bool;
    return (Temporal *) tsequenceset_make_free(seqs, 1, NORMALIZE);
  }

  /* TSEQUENCESET: each inner sequence becomes a step temporal boolean */
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
    for (int j = 0; j < seq->count; j++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, j);
      Datum mat;
      if (! trgeometry_value_at_timestamptz_intl(temp, inst->t, false, &mat))
      {
        pfree_array((void **) instants, j);
        pfree_array((void **) sequences, i);
        return NULL;
      }
      bool val = DatumGetBool(func(mat, gsdat, T_GEOMETRY));
      pfree(DatumGetPointer(mat));
      instants[j] = tinstant_make(BoolGetDatum(val), T_TBOOL, inst->t);
    }
    sequences[i] = tsequence_make_free(instants, seq->count,
      seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
  }
  return (Temporal *) tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @brief Return the temporal comparison of a geometry and a temporal rigid
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @param[in] func Comparison function
 */
static Temporal *
tcomp_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp,
  Datum (*func)(Datum, Datum, MeosType))
{
  /* datum2_eq / datum2_ne are commutative, so the geometry-first comparison
   * reuses the trgeometry-first materialise-and-compare path. */
  return tcomp_trgeometry_geo(temp, gs, func);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal equality of a geometry and a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Teq_geo_trgeometry()
 */
Temporal *
teq_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return tcomp_geo_trgeometry(gs, temp, &datum2_eq);
}

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal inequality of a geometry and a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Tne_geo_trgeometry()
 */
Temporal *
tne_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return tcomp_geo_trgeometry(gs, temp, &datum2_ne);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal equality of a temporal rigid geometry and a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Teq_trgeometry_geo()
 */
Temporal *
teq_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tcomp_trgeometry_geo(temp, gs, &datum2_eq);
}

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal inequality of a temporal rigid geometry and a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Tne_trgeometry_geo()
 */
Temporal *
tne_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tcomp_trgeometry_geo(temp, gs, &datum2_ne);
}

/*****************************************************************************/
