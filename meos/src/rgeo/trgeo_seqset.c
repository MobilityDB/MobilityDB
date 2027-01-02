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
 * @brief Functions for temporal rigid geometries of sequence set subtype
 */

#include "rgeo/trgeo_seqset.h"

/* C */
#include <assert.h>
/* C */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_rgeo.h>
#include <meos_internal.h>
#include "temporal/tsequenceset.h"
#include "temporal/temporal.h"
#include "temporal/type_util.h"
#include "temporal/temporal_boxops.h"
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"
#include "rgeo/trgeo_all.h"
#include "rgeo/trgeo_boxops.h"
#include "rgeo/trgeo_seq.h"
#include "rgeo/trgeo_utils.h"

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @brief Return the reference geometry of the temporal value
 */
const GSERIALIZED *
trgeoseqset_geom_p(const TSequenceSet *ss)
{
  assert(ss); assert(ss->temptype == T_TRGEOMETRY);
  assert(ensure_has_geom(ss->flags));
  return (GSERIALIZED *) (
    /* start of data */
    ((char *) ss) + DOUBLE_PAD(sizeof(TSequenceSet)) +
      /* The period component of the bbox is already declared in the struct */
      (ss->bboxsize - sizeof(Span)) + ss->count * sizeof(size_t) +
      /* offset */
      (TSEQUENCESET_OFFSETS_PTR(ss))[ss->count]);
}

/**
 * @brief Return a new temporal pose sequence obtained by removing the
 * reference geometry of a temporal rigid geometry
 */
TSequenceSet *
trgeoseqset_tposeseqset(const TSequenceSet *ss)
{
  assert(ss->temptype == T_TRGEOMETRY);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = trgeoseq_tposeseq(TSEQUENCESET_SEQ_N(ss, i));
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE_NO);
}

/*****************************************************************************/

/**
 * @brief Construct a temporal sequence set from an array of temporal sequences
 * @details For example, the memory structure of a temporal sequence set with
 * two sequences is as follows
 * @code
 * -------------------------------------------------------------------------
 * ( TSequenceSet )_X | ( bbox )_X | offset_0 | offset_1 | offset_geom | ...
 * -------------------------------------------------------------------------
 * ----------------------------------------------------
 * ( TSequence_0 )_X | ( TSequence_1 )_X | ( Geom )_X |
 * ----------------------------------------------------
 * @endcode
 * where the `_X` are unused bytes added for double padding, `offset_0` and
 * `offset_1` are offsets for the corresponding sequences.
 * @param[in] geom Reference geometry
 * @param[in] sequences Array of sequences
 * @param[in] count Number of elements in the array
 * @param[in] maxcount Maximum number of elements in the array
 * @param[in] normalize True if the resulting value should be normalized.
 * In particular, normalize is false when synchronizing two temporal sequence
 * sets before applying an operation to them.
 */
TSequenceSet *
trgeoseqset_make1_exp(const GSERIALIZED *geom, TSequence **sequences,
  int count, int maxcount, bool normalize)
{
  assert(maxcount >= count);

  /* Test the validity of the sequences */
  assert(count > 0);
  if (! ensure_valid_tseqarr(sequences, count))
    return NULL;
  for (int i = 0; i < count; ++i)
    if (MEOS_FLAGS_GET_GEOM(sequences[i]->flags) &&
        ! ensure_same_geom(geom, trgeoseq_geom_p(sequences[i])))
      return NULL;

  /* A closed polyhedral surface is kept as the solid it bounds
   * (#geom_solid_from_closed) */
  GSERIALIZED *solid = geom_solid_from_closed(geom);
  if (solid)
    geom = solid;

  /* Normalize the array of sequences, which is itself where no two
   * consecutive sequences join (#tseqarr_join_any) */
  TSequence **normseqs = (TSequence **) sequences;
  int newcount = count;
  bool norm = normalize && count > 1 && tseqarr_join_any(sequences, count);
  if (norm)
    normseqs = tseqarr_normalize(sequences, count, &newcount);

  /* Get the bounding box size */
  size_t bboxsize = temporal_bbox_size(sequences[0]->temptype);
  /* The period component of the bbox is already declared in the struct */
  size_t bboxsize_extra = bboxsize - sizeof(Span);

  /* Compute the size of the temporal sequence set */
  size_t seqs_size = 0;
  int totalcount = 0;
  for (int i = 0; i < newcount; i++)
  {
    totalcount += normseqs[i]->count;
    seqs_size += DOUBLE_PAD(trgeoseq_pose_varsize(normseqs[i]));
  }
  /* Compute the total size for maxcount sequences as a proportion of the size
   * of the count sequences provided. Note that this is only an initial
   * estimation. The functions adding sequences to a sequence set must verify
   * both the maximum number of sequences and the remaining space for adding an
   * additional variable-length sequences of arbitrary size */
  if (count != maxcount)
    seqs_size *= (double) maxcount / count;
  else
    maxcount = newcount;
  /* Size of the reference geometry */
  size_t geom_size = DOUBLE_PAD(VARSIZE(geom));
  /* Total size of the struct */
  size_t memsize = DOUBLE_PAD(sizeof(TSequenceSet)) + bboxsize_extra +
    (maxcount + 1) * sizeof(size_t) + seqs_size + geom_size;

  /* Create the temporal sequence set */
  TSequenceSet *result = palloc0(memsize);
  SET_VARSIZE(result, memsize);
  result->count = newcount;
  result->maxcount = maxcount;
  result->totalcount = totalcount;
  result->temptype = sequences[0]->temptype;
  result->subtype = TSEQUENCESET;
  result->bboxsize = bboxsize;
  MEOS_FLAGS_SET_CONTINUOUS(result->flags,
    MEOS_FLAGS_GET_CONTINUOUS(sequences[0]->flags));
  MEOS_FLAGS_SET_INTERP(result->flags,
    MEOS_FLAGS_GET_INTERP(sequences[0]->flags));
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_T(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags,
    MEOS_FLAGS_GET_Z(sequences[0]->flags));
  MEOS_FLAGS_SET_GEODETIC(result->flags,
    MEOS_FLAGS_GET_GEODETIC(sequences[0]->flags));
  MEOS_FLAGS_SET_GEOM(result->flags, WITH_GEOM);
  /* Initialization of the variable-length part */
  /* Compute the bounding box */
  tseqarr_compute_bbox(normseqs, newcount, TSEQUENCESET_BBOX_PTR(result));
  /* Store the composing instants */
  size_t pdata = DOUBLE_PAD(sizeof(TSequenceSet)) + bboxsize_extra +
    sizeof(size_t) * newcount;
  size_t pos = sizeof(size_t); /* Account for geom offset pointer */
  for (int i = 0; i < newcount; i++)
  {
    size_t seq_size = trgeoseq_pose_varsize(normseqs[i]);
    memcpy(((char *) result) + pdata + pos, normseqs[i], seq_size);
    (TSEQUENCESET_OFFSETS_PTR(result))[i] = pos;
    trgeoseq_set_pose((TSequence *) (((char *)result) + pdata + pos));
    pos += DOUBLE_PAD(seq_size);
  }
  /* Store the reference geometry */
  void *geom_from = (void *) geom;
  void *geom_to = ((char *) result) + pdata + pos;
  memcpy(geom_to, geom_from, VARSIZE(geom_from));
  geo_zero_canon((GSERIALIZED *) geom_to);
  (TSEQUENCESET_OFFSETS_PTR(result))[newcount] = pos;

  if (norm)
    pfree_array((void **) normseqs, newcount);
  if (solid)
    pfree(solid);
  return result;
}

/**
 * @ingroup meos_internal_rgeo_constructor
 * @brief Construct a temporal sequence set from an array of temporal sequences
 * @param[in] geom Reference geometry
 * @param[in] sequences Array of sequences
 * @param[in] count Number of elements in the array
 * @param[in] maxcount Maximum number of elements in the array
 * @param[in] normalize True if the resulting value should be normalized.
 * In particular, normalize is false when synchronizing two
 * temporal sequence sets before applying an operation to them.
 */
TSequenceSet *
trgeoseqset_make_exp(const GSERIALIZED *geom, TSequence **sequences,
  int count, int maxcount, bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geom, NULL); VALIDATE_NOT_NULL(sequences, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; i++)
    VALIDATE_NOT_NULL(sequences[i], NULL);
  if (! ensure_temporal_isof_type((Temporal *) sequences[0], T_TRGEOMETRY) ||
      ! ensure_valid_tseqarr(sequences, count))
    return NULL;
  return trgeoseqset_make1_exp(geom, sequences, count, maxcount, normalize);
}

/**
 * @ingroup meos_rgeo_constructor
 * @brief Construct a temporal sequence set from an array of temporal sequences
 * @param[in] geom Reference geometry
 * @param[in] sequences Array of sequences
 * @param[in] count Number of elements in the array
 * @param[in] normalize True if the resulting value should be normalized.
 * In particular, normalize is false when synchronizing two
 * temporal sequence sets before applying an operation to them.
 */
TSequenceSet *
trgeometryseqset_make(const GSERIALIZED *geom, TSequence **sequences, int count,
  bool normalize)
{
  return trgeoseqset_make_exp(geom, sequences, count, count, normalize);
}

/**
 * @ingroup meos_internal_rgeo_constructor
 * @brief Construct a temporal sequence set from an array of temporal
 * sequences and free the array and the sequences after the creation
 * @param[in] geom Reference geometry
 * @param[in] sequences Array of sequences
 * @param[in] count Number of elements in the array
 * @param[in] normalize True if the resulting value should be normalized
 * @note Does not free the reference geometry
 * @see tsequenceset_make
 */
TSequenceSet *
trgeoseqset_make_free(const GSERIALIZED *geom, TSequence **sequences,
  int count, bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geom, NULL); VALIDATE_NOT_NULL(sequences, NULL);
  if (! ensure_not_empty_array(count) || ! ensure_valid_tseqarr(sequences, count))
    return NULL;

  if (count == 0)
  {
    pfree(sequences);
    return NULL;
  }
  TSequenceSet *result = trgeometryseqset_make(geom, sequences, count, normalize);
  pfree_array((void **) sequences, count);
  return result;
}

/**
 * @brief Ensure the validity of the arguments when creating a temporal value
 * @details This function extends function #tsequence_make_valid by spliting
 * the sequences according the maximum distance or interval between instants
 */
static int *
trgeoseqset_make_valid_gaps(const GSERIALIZED *geom, TInstant **instants,
  int count, bool lower_inc, bool upper_inc, interpType interp, double maxdist,
  const Interval *maxt, int *nsplits)
{
  assert(interp != DISCRETE);
  if (! trgeoseq_make_valid(geom, instants, count, lower_inc, upper_inc,
      interp))
    return NULL;
  return ensure_valid_tinstarr_gaps(instants, count, MERGE_NO, maxdist, maxt,
    nsplits);
}

/**
 * @ingroup meos_rgeo_constructor
 * @brief Construct a temporal sequence set from an array of temporal instants
 * introducing gaps
 * @details A gap is introduced when two consecutive instants are separated
 * from each other by at least the given distance or the given time interval.
 * @param[in] geom Geometry
 * @param[in] instants Array of instants
 * @param[in] count Number of elements in the array
 * @param[in] interp Interpolation
 * @param[in] maxdist Maximum distance for defining a gap
 * @param[in] maxt Maximum time interval for defining a gap @nullable
 */
TSequenceSet *
trgeometryseqset_make_gaps(const GSERIALIZED *geom, TInstant **instants,
  int count, interpType interp, const Interval *maxt, double maxdist)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geom, NULL); VALIDATE_NOT_NULL(instants, NULL);
  if (! ensure_finite(maxdist))
    return NULL;
  if (maxt && ! ensure_finite_interval(maxt))
    return NULL;
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; i++)
    VALIDATE_NOT_NULL(instants[i], NULL);
  if (! ensure_temporal_isof_type((Temporal *) instants[0], T_TRGEOMETRY))
    return NULL;

  TSequence *seq;
  TSequenceSet *result;

  /* If no gaps are given construt call the standard sequence constructor */
  if (maxt == NULL && maxdist <= 0.0)
  {
    seq = trgeometryseq_make(geom, instants, count, true, true, interp, NORMALIZE);
    if (! seq)
      return NULL;
    result = trgeometryseqset_make(geom, &seq, 1, NORMALIZE_NO);
    pfree(seq);
    return result;
  }

  /* Ensure that the array of instants is valid and determine the splits */
  int countsplits = 0;
  int *splits = trgeoseqset_make_valid_gaps(geom, instants, count, true, true,
    interp, maxdist, maxt, &countsplits);
  if (! splits)
    return NULL;
  if (countsplits == 0)
  {
    /* There are no gaps */
    seq = trgeoseq_make1(geom, instants, count, true, true, interp, NORMALIZE);
    result = trgeometryseqset_make(geom, &seq, 1, NORMALIZE_NO);
    pfree(seq);
  }
  else
  {
    int newcount = 0;
    /* Split according to gaps */
    TInstant **newinsts = palloc(sizeof(TInstant *) * count);
    TSequence **sequences = palloc(sizeof(TSequence *) * (countsplits + 1));
    int j = 0, k = 0;
    for (int i = 0; i < count; i++)
    {
      if (j < countsplits && splits[j] == i)
      {
        /* Finalize the current sequence and start a new one */
        assert(k > 0);
        sequences[newcount++] = trgeoseq_make1(geom, newinsts, k, true, true,
          interp, NORMALIZE);
        j++; k = 0;
      }
      /* Continue with the current sequence */
      newinsts[k++] = instants[i];
    }
    /* Construct last sequence */
    if (k > 0)
      sequences[newcount++] = trgeoseq_make1(geom, newinsts, k, true, true,
        interp, NORMALIZE);
    result = trgeoseqset_make_free(geom, sequences, newcount, NORMALIZE);
    pfree(newinsts);
  }
  pfree(splits);
  return result;
}

/*****************************************************************************/
