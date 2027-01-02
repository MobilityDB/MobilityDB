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
 * @brief General functions for temporal sequence sets
 */

#include "temporal/tsequenceset.h"

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/tsequence.h"
#include "temporal/temporal_boxops.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#if CBUFFER
  #include "cbuffer/cbuffer.h"
#endif
#if POSE
  #include "pose/pose.h"
  #include "pose/posechain.h"
#endif
#if NPOINT
  #include "npoint/tnpoint_spatialfuncs.h"
  #include "npoint/tnpoint_distance.h"
#endif
#if RGEO
  #include <meos_rgeo.h>
  #include "rgeo/trgeo_inst.h"
  #include "rgeo/trgeo_seq.h"
  #include "rgeo/trgeo_seqset.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>
#include <pg_interval.h>

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @brief Return the location of a timestamp in a temporal sequence set using
 * binary search
 * @details If the timestamp is contained in the temporal sequence set, the
 * index of the sequence is returned in the output parameter. Otherwise,
 * returns a number encoding whether the timestamp is before, between two
 * sequences, or after the temporal sequence set.
 *
 * For example, given a value composed of 3 sequences
 * and a timestamp, the value returned in the output parameter is as follows:
 * @code
 *               0          1          2
 *            |-----|    |-----|    |-----|
 * 1)    t^                                         => loc = 0
 * 2)                 t^                            => loc = 1
 * 3)                       t^                      => loc = 1
 * 4)                             t^                => loc = 2
 * 5)                                         t^    => loc = 3
 * @endcode
 * @param[in] ss Temporal sequence set
 * @param[in] t Timestamp
 * @param[out] loc Location
 * @return Return true if the timestamp is contained in the temporal sequence
 * set.
 */
bool
tsequenceset_find_timestamptz(const TSequenceSet *ss, TimestampTz t, int *loc)
{
  int first = 0, last = ss->count - 1;
  int middle = 0; /* make compiler quiet */
  const TSequence *seq = NULL; /* make compiler quiet */
  while (first <= last)
  {
    middle = (first + last)/2;
    seq = TSEQUENCESET_SEQ_N(ss, middle);
    if (contains_span_timestamptz(&seq->period, t))
    {
      *loc = middle;
      return true;
    }
    if (t <= DatumGetTimestampTz(seq->period.lower))
      last = middle - 1;
    else
      first = middle + 1;
  }
  if (seq && t >= DatumGetTimestampTz(seq->period.upper))
    middle++;
  *loc = middle;
  return false;
}

/**
 * @brief Normalize the array of temporal sequences
 * @details The input sequences may be non-contiguous but must ordered and
 * either (1) are non-overlapping, or (2) share the same last/first
 * instant in the case we are merging temporal sequences.
 * @param[in] sequences Array of temporal sequences
 * @param[in] count Number of elements in the input array
 * @param[out] newcount Number of elements in the output array
 * @return Array of normalized temporal sequences values
 * @pre Each sequence in the input array is normalized.
 * When merging sequences, the test whether the value is the same
 * at the common instant should be ensured by the calling function.
 * @note The function creates new sequences and does not free the original
 * ones
 */
TSequence **
tseqarr_normalize(TSequence **sequences, int count, int *newcount)
{
  assert(sequences); assert(newcount); assert(count > 0);
  TSequence **result = palloc(sizeof(TSequence *) * count);
  /* The timestamps at which two joined pieces meet, whether the join keeps
   * or removes their shared instant, which #tsequence_drop_junctions reads
   * once the chain of pieces ends */
  TimestampTz *junctions = palloc(sizeof(TimestampTz) * count);
  int njunctions = 0;
  /* seq1 is the sequence to which we try to join subsequent seq2 */
  TSequence *seq1 = (TSequence *) sequences[0];
  /* newseq is the result of joining seq1 and seq2 */
  bool isnew = false;
  int nseqs = 0;
  for (int i = 1; i <= count; i++)
  {
    TSequence *seq2 = (i < count) ? (TSequence *) sequences[i] : NULL;
    bool removelast, removefirst;
    if (seq2 && tsequence_join_test(seq1, seq2, &removelast, &removefirst))
    {
      if (removefirst)
        junctions[njunctions++] = TSEQUENCE_INST_N(seq2, 0)->t;
      TSequence *newseq1 = tsequence_join(seq1, seq2, removelast, removefirst);
      if (isnew)
        pfree(seq1);
      seq1 = newseq1;
      isnew = true;
      continue;
    }
    /* The chain of pieces ends with seq1 */
    TSequence *norm = tsequence_drop_junctions(seq1, junctions, njunctions);
    if (norm != seq1)
    {
      if (isnew)
        pfree(seq1);
      result[nseqs++] = norm;
    }
    else
      result[nseqs++] = isnew ? seq1 : tsequence_copy(seq1);
    njunctions = 0;
    seq1 = seq2;
    isnew = false;
  }
  pfree(junctions);
  *newcount = nseqs;
  return result;
}

/**
 * @brief Return true where two consecutive sequences of an array join
 * (#tsequence_join_test), so that its normalization (#tseqarr_normalize)
 * differs from the array itself
 * @param[in] sequences Array of temporal sequences
 * @param[in] count Number of elements in the input array
 * @pre Each sequence in the input array is normalized
 */
bool
tseqarr_join_any(TSequence **sequences, int count)
{
  for (int i = 1; i < count; i++)
  {
    bool removelast, removefirst;
    if (tsequence_join_test(sequences[i - 1], sequences[i], &removelast,
        &removefirst))
      return true;
  }
  return false;
}

/**
 * @brief Return the distance between two datums
 * @param[in] value1,value2 Values
 * @param[in] type Type of the values
 * @param[in] flags Flags
 * @param[in] spheroid True when measuring two geographies on the spheroid,
 * false on the sphere, as #datum_pt_distance reads it
 * @errval DBL_MAX
 */
double
datum_distance(Datum value1, Datum value2, MeosType type, int16 flags,
  bool spheroid)
{
  if (tnumber_basetype(type))
    return distance_value_value_double(value1, value2, type);
  if (geo_basetype(type))
    return DatumGetFloat8(datum_pt_distance(value1, value2, flags, spheroid));
#if NPOINT
  if (type == T_NPOINT)
    return DatumGetFloat8(datum_npoint_distance(value1, value2));
#endif
#if CBUFFER
  if (type == T_CBUFFER)
    return cbuffer_distance(DatumGetCbufferP(value1),
      DatumGetCbufferP(value2));
#endif
#if POSE
  if (type == T_POSE)
    return DatumGetFloat8(pose_distance(value1, value2));
  if (type == T_POSECHAIN)
  {
    /* The composed poses, measured as the pose arm measures two poses */
    Datum pose1 = datum_posechain_pose(value1);
    Datum pose2 = datum_posechain_pose(value2);
    double result = DatumGetFloat8(pose_distance(pose1, pose2));
    pfree(DatumGetPointer(pose1)); pfree(DatumGetPointer(pose2));
    return result;
  }
#endif
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "Unknown types for distance between values: %s", meostype_name(type));
  return -1.0;
}

/*****************************************************************************
 * Constructor functions
 * ---------------------
 * There are two main constructor functions for temporal sequence sets
 * - #tsequenceset_make_exp: Constructs a sequence set from an array of
 *   sequences
 * - #tsequenceset_make_gaps: Constructs a sequence set from an array of
 *   instants where the composing sequences are determined by space or time
 *   gaps between consecutive instants
 * In the two cases, it is necessary to verify the validity of the argument
 * array and compute the bounding box of the resulting sequence set. In the
 * first constructor above, the computation of the bounding box is done while
 * verifying the validity of the instants to avoid an additional iteration over
 * the instants. This is not possible for the second constructor, since the
 * loop for verifying the validity of the instants is used for determining the
 * splits for constructing the composing sequences.
 *****************************************************************************/

/**
 * @brief Ensure that all temporal sequences of the array have the same
 * temporal type and increasing timestamp
 * @details If they are temporal points, they must also have the same srid and
 * the same dimensionality.
 */
bool
ensure_valid_tseqarr(TSequence **sequences, int count)
{
  interpType interp = MEOS_FLAGS_GET_INTERP(sequences[0]->flags);
  if (interp == DISCRETE)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Input sequences must be continuous");
    return false;
  }
  /* The sequence set takes its temporal type from the first sequence, both
   * here and in #tsequenceset_make_exp, and that type states which bounding
   * box the set carries: #tseqarr_compute_bbox dispatches on it and then
   * reads every sequence's box as that type. An array whose sequences do not
   * agree on one therefore expands a box of one type with the bytes of
   * another, and where the first sequence carries the wider box it reads past
   * the box the later sequence owns. The type is the frame the whole array
   * shares, and it is stated here. */
  MeosType temptype = sequences[0]->temptype;
  for (int i = 0; i < count; i++)
  {
    if (sequences[i]->subtype != TSEQUENCE)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Input values must be temporal sequences");
      return false;
    }
    if (sequences[i]->temptype != temptype)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Input values must be of the same temporal type");
      return false;
    }
    if (i > 0)
    {
      if (MEOS_FLAGS_GET_INTERP(sequences[i]->flags) != interp)
      {
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "The temporal values must have the same interpolation");
        return false;
      }
      TimestampTz upper1 = DatumGetTimestampTz(sequences[i - 1]->period.upper);
      TimestampTz lower2 = DatumGetTimestampTz(sequences[i]->period.lower);
      if ( upper1 > lower2 ||
           ( upper1 == lower2 && sequences[i - 1]->period.upper_inc &&
             sequences[i]->period.lower_inc ) )
      {
        char *t1 = pg_timestamptz_out(upper1);
        char *t2 = pg_timestamptz_out(lower2);
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "Timestamps for temporal value must be increasing: %s, %s", t1, t2);
        pfree(t1); pfree(t2);
        return false;
      }
      if (! ensure_spatial_validity((Temporal *) sequences[i - 1],
          (Temporal *) sequences[i]))
        return false;
    }
  }
  return true;
}

#if DEBUG_BUILD
/**
 * @brief Function version of the the macro of the same name for debugging
 * purposes
 */
size_t *
TSEQUENCESET_OFFSETS_PTR(const TSequenceSet *ss)
{
  return (size_t *)( ((char *) &ss->period) + ss->bboxsize );
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the n-th sequence of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] i Index
 * @note The period component of the bbox is already declared in the struct
 * @pre The argument @p i is less than the number of sequences in the
 * sequence set
 */
const TSequence *
TSEQUENCESET_SEQ_N(const TSequenceSet *ss, int i)
{
  return (const TSequence *)(
    ((char *) &ss->period) + ss->bboxsize +
    (sizeof(size_t) * ss->maxcount) + (TSEQUENCESET_OFFSETS_PTR(ss))[i] );
}
#endif /* DEBUG_BUILD */

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal sequence set from an array of temporal sequences
 * @details For example, the memory structure of a temporal sequence set with
 * two sequences is as follows
 * @code
 * ------------------------------------------------------------
 * ( TSequenceSet )_X | ( bbox )_X | offset_0 | offset_1 | ...
 * ------------------------------------------------------------
 * ---------------------------------------
 * ( TSequence_0 )_X | ( TSequence_1 )_X |
 * ---------------------------------------
 * @endcode
 * where the @p _X are unused bytes added for double padding, @p offset_0 and
 * @p offset_1 are offsets for the corresponding sequences.
 * @param[in] sequences Array of sequences
 * @param[in] count Number of elements in the array
 * @param[in] maxcount Maximum number of elements in the array
 * @param[in] normalize True if the resulting value should be normalized.
 * In particular, normalize is false when synchronizing two temporal sequence
 * sets before applying an operation to them.
 */
TSequenceSet *
tsequenceset_make_exp(TSequence **sequences, int count, int maxcount,
  bool normalize)
{
  assert(sequences); assert(count > 0); assert(count <= maxcount);
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tseqarr(sequences, count))
    return NULL;

  /* Normalize the array of sequences, which is itself where no two
   * consecutive sequences join */
  TSequence **normseqs = (TSequence **) sequences;
  int newcount = count;
  bool norm = normalize && count > 1 && tseqarr_join_any(sequences, count);
  if (norm)
    normseqs = tseqarr_normalize(sequences, count, &newcount);

  /* Get the bounding box size */
  size_t bboxsize = DOUBLE_PAD(temporal_bbox_size(normseqs[0]->temptype));
  /* The period component of the bbox is already declared in the struct */
  size_t bboxsize_extra = bboxsize - sizeof(Span);

  /* Compute the size of the temporal sequence set */
  size_t seqs_size = 0;
  int totalcount = 0;
  for (int i = 0; i < newcount; i++)
  {
    totalcount += normseqs[i]->count;
    seqs_size += DOUBLE_PAD(VARSIZE(normseqs[i]));
  }
  /* Compute the total size for maxcount sequences as a proportion of the size
   * of the count sequences provided. Note that this is only an initial
   * estimation. The functions adding sequences to a sequence set must verify
   * both the maximum number of sequences and the remaining space for adding an
   * additional variable-length sequences of arbitrary size */
  if (count != maxcount)
    seqs_size = DOUBLE_PAD((size_t) ((double) seqs_size * maxcount / count));
  else
    maxcount = newcount;
  /* Size of the struct and the offset array */
  size_t pdata = DOUBLE_PAD(sizeof(TSequenceSet)) + bboxsize_extra +
    sizeof(size_t) * maxcount;
  size_t memsize = pdata + seqs_size;

  /* Create the temporal sequence set. The sequences are copied over their
   * part of it, so only the struct, the bounding box, the offsets and the
   * bytes no sequence covers are zeroed, the bytes `palloc0` would zero, as
   * #tsequence_make_exp1 zeroes those of a sequence */
  TSequenceSet *result = palloc(memsize);
  memset(result, 0, pdata);
  SET_VARSIZE(result, memsize);
  result->count = newcount;
  result->maxcount = maxcount;
  result->totalcount = totalcount;
  result->temptype = normseqs[0]->temptype;
  result->subtype = TSEQUENCESET;
  result->bboxsize = (int16) bboxsize;
  MEOS_FLAGS_SET_CONTINUOUS(result->flags,
    MEOS_FLAGS_GET_CONTINUOUS(normseqs[0]->flags));
  MEOS_FLAGS_SET_INTERP(result->flags,
    MEOS_FLAGS_GET_INTERP(normseqs[0]->flags));
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_T(result->flags, true);
  if (tspatial_type(normseqs[0]->temptype))
  {
    MEOS_FLAGS_SET_Z(result->flags, MEOS_FLAGS_GET_Z(normseqs[0]->flags));
    MEOS_FLAGS_SET_GEODETIC(result->flags,
      MEOS_FLAGS_GET_GEODETIC(normseqs[0]->flags));
  }
  /* Initialization of the variable-length part */
  /* Compute the bounding box */
  tseqarr_compute_bbox(normseqs, newcount, TSEQUENCESET_BBOX_PTR(result));
  /* Store the composing sequences */
  size_t pos = 0;
  for (int i = 0; i < newcount; i++)
  {
    size_t size = VARSIZE(normseqs[i]);
    memcpy(((char *) result) + pdata + pos, normseqs[i], size);
    /* The padding after the piece, when its size is not a multiple of 8 */
    if (DOUBLE_PAD(size) != size)
      memset(((char *) result) + pdata + pos + size, 0,
        DOUBLE_PAD(size) - size);
    (TSEQUENCESET_OFFSETS_PTR(result))[i] = pos;
    pos += DOUBLE_PAD(size);
  }
  /* The room reserved for the pieces an expandable value may add */
  if (memsize > pdata + pos)
    memset(((char *) result) + pdata + pos, 0, memsize - pdata - pos);
  if (norm)
    pfree_array((void **) normseqs, newcount);
  return result;
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal sequence set from an array of temporal sequences
 * @param[in] sequences Array of sequences
 * @param[in] count Number of elements in the array
 * @param[in] normalize True if the resulting value should be normalized.
 * In particular, normalize is false when synchronizing two
 * temporal sequence sets before applying an operation to them.
 * @csqlfn #Tsequenceset_constructor()
 */
TSequenceSet *
tsequenceset_make(TSequence **sequences, int count, bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sequences, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; i++)
    VALIDATE_NOT_NULL(sequences[i], NULL);
#if RGEO
  /* A rigid geometry sequence set keeps once the reference geometry its
   * sequences carry, which every sequence must state alike. The sequences
   * built by the synchronization of two values carry none and build a
   * sequence set without it. */
  if (sequences[0]->temptype == T_TRGEOMETRY)
  {
    for (int i = 0; i < count; i++)
      if (MEOS_FLAGS_GET_GEOM(sequences[i]->flags))
        return trgeoseqset_make_exp(trgeoseq_geom_p(sequences[i]), sequences,
          count, count, normalize);
  }
#endif /* RGEO */
  return tsequenceset_make_exp(sequences, count, count, normalize);
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal sequence set from an array of temporal
 * sequences and free the array and the sequences after the creation
 * @param[in] sequences Array of sequences
 * @param[in] count Number of elements in the array
 * @param[in] normalize True if the resulting value should be normalized.
 * @see #tsequenceset_make
 */
TSequenceSet *
tsequenceset_make_free(TSequence **sequences, int count, bool normalize)
{
  assert(sequences);
  if (count == 0)
  {
    pfree(sequences);
    return NULL;
  }
  TSequenceSet *result = tsequenceset_make(sequences, count, normalize);
  pfree_array((void **) sequences, count);
  return result;
}

/**
 * @brief Ensure that all temporal instants of the array have increasing
 * timestamp and, if they are temporal points, the same srid and dimensionality
 * @details Consecutive timestamps may be equal if the merge parameter is true.
 * This function extends function #ensure_valid_tinstarr by determining the
 * splits that must be made according to the maximum distance or interval
 * between consecutive instants.
 * @param[in] instants Array of temporal instants
 * @param[in] count Number of elements in the input array
 * @param[in] merge True if a merge operation, which implies that the two
 *   consecutive instants may be equal
 * @param[in] maxdist Maximum distance to split the temporal sequence
 * @param[in] maxt Maximum time interval to split the temporal sequence @nullable
 * @param[out] nsplits Number of splits
 * @return Array of indices at which the temporal sequence is split
 */
int *
ensure_valid_tinstarr_gaps(TInstant **instants, int count, bool merge,
  double maxdist, const Interval *maxt, int *nsplits)
{
  assert(instants); assert(nsplits);
  /* The out parameter is defined even when a later check fails */
  *nsplits = 0;
  MeosType basetype = temptype_basetype(instants[0]->temptype);
  /* Ensure that zero-fill is done */
  int *result = palloc0(sizeof(int) * count);
  Datum value1 = tinstant_value_p(instants[0]);
  int16 flags = instants[0]->flags;
  int k = 0;
  for (int i = 1; i < count; i++)
  {
    if (! ensure_same_temporal_type((Temporal *) instants[i - 1],
          (Temporal *) instants[i]) ||
        ! ensure_increasing_timestamps(instants[i - 1], instants[i], merge) ||
        ! ensure_spatial_validity((Temporal *) instants[i - 1],
          (Temporal *) instants[i]))
    {
      pfree(result);
      return NULL;
    }
#if NPOINT
    if (instants[i]->temptype == T_TNPOINT &&
        ! ensure_same_rid_tnpointinst(instants[i - 1], instants[i]))
    {
      pfree(result);
      return NULL;
    }
#endif
    /* Determine if there should be a split */
    bool split = false;
    Datum value2 = tinstant_value_p(instants[i]);
    if (maxdist > 0.0 && ! datum_eq(value1, value2, basetype))
    {
      double dist = datum_distance(value1, value2, basetype, flags, true);
      if (dist > maxdist)
        split = true;
    }
    /* If there is not already a split by distance */
    if (maxt && ! split)
    {
      Interval *duration = minus_timestamptz_timestamptz(instants[i]->t,
        instants[i - 1]->t);
      if (pg_interval_cmp((Interval *) duration, (Interval *) maxt) > 0)
        split = true;
      pfree(duration);
    }
    if (split)
      result[k++] = i;
    value1 = value2;
  }
  *nsplits = k;
  return result;
}

/**
 * @brief Ensure the validity of the arguments when creating a temporal value
 * with gaps
 * @details This function extends function #tsequence_make_valid by spliting
 * the sequences according the maximum distance or interval between instants
 */
static int *
tsequenceset_make_gaps_valid(TInstant **instants, int count, bool lower_inc,
  bool upper_inc, interpType interp, double maxdist, const Interval *maxt,
  int *nsplits)
{
  assert(interp != DISCRETE);
  if (! ensure_valid_tinstarr_common(instants, count, lower_inc, upper_inc,
      interp))
    return NULL;
  return ensure_valid_tinstarr_gaps(instants, count, MERGE_NO, maxdist, maxt,
    nsplits);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal sequence set from an array of temporal instants
 * introducing gaps
 * @details A gap is introduced when two consecutive instants are separated
 * from each other by at least a distance or a time interval.
 * @param[in] instants Array of instants
 * @param[in] count Number of elements in the array
 * @param[in] interp Interpolation
 * @param[in] maxdist Maximum distance for defining a gap
 * @param[in] maxt Maximum time interval for defining a gap @nullable
 * @csqlfn #Tsequenceset_constructor_gaps()
 */
TSequenceSet *
tsequenceset_make_gaps(TInstant **instants, int count, interpType interp,
  const Interval *maxt, double maxdist)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(instants, NULL);
  if (! ensure_finite(maxdist))
    return NULL;
  if (maxt && ! ensure_finite_interval(maxt))
    return NULL;
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; i++)
    VALIDATE_NOT_NULL(instants[i], NULL);
#if RGEO
  /* A rigid geometry splits keeping the reference geometry of its instants,
   * when they carry it */
  if (instants[0]->temptype == T_TRGEOMETRY)
  {
    for (int i = 0; i < count; i++)
      if (MEOS_FLAGS_GET_GEOM(instants[i]->flags))
        return trgeometryseqset_make_gaps(trgeoinst_geom_p(instants[i]),
          instants, count, interp, maxt, maxdist);
  }
#endif /* RGEO */

  TSequence *seq;
  TSequenceSet *result;

  /* If no gaps are given call the standard sequence constructor */
  if (maxt == NULL && maxdist <= 0.0)
  {
    seq = tsequence_make_exp(instants, count, count, true, true, interp,
      NORMALIZE);
    if (! seq)
      return NULL;
    result = tsequenceset_make_exp(&seq, 1, 1, NORMALIZE_NO);
    pfree(seq);
    return result;
  }

  /* Ensure that the array of instants is valid and determine the splits */
  int nsplits = 0;
  int *splits = tsequenceset_make_gaps_valid(instants, count, true, true,
    interp, maxdist, maxt, &nsplits);
  if (! splits)
    return NULL;
  if (nsplits == 0)
  {
    /* There are no gaps  */
    seq = tsequence_make_exp1(instants, count, count, true, true, interp,
      NORMALIZE, NULL);
    result = tsequenceset_make(&seq, 1, NORMALIZE_NO);
    pfree(seq);
  }
  else
  {
    int nseqs = 0;
    /* Split according to gaps  */
    TInstant **newinsts = palloc(sizeof(TInstant *) * count);
    TSequence **sequences = palloc(sizeof(TSequence *) * (nsplits + 1));
    int j = 0, ninsts = 0;
    for (int i = 0; i < count; i++)
    {
      if (j < nsplits && splits[j] == i)
      {
        /* Finalize the current sequence and start a new one */
        assert(ninsts > 0);
        sequences[nseqs++] = tsequence_make_exp1(newinsts, ninsts, ninsts,
          true, true, interp, NORMALIZE, NULL);
        j++; ninsts = 0;
      }
      /* Continue with the current sequence */
      newinsts[ninsts++] = instants[i];
    }
    /* Construct the last sequence */
    if (ninsts > 0)
      sequences[nseqs++] = tsequence_make_exp1(newinsts, ninsts, ninsts, true,
        true, interp, NORMALIZE, NULL);
    result = tsequenceset_make_free(sequences, nseqs, NORMALIZE);
    pfree(newinsts);
  }
  pfree(splits);
  return result;
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a copy of a temporal sequence set
 * @param[in] ss Temporal sequence set
 */
TSequenceSet *
tsequenceset_copy(const TSequenceSet *ss)
{
  assert(ss);
  TSequenceSet *result = palloc0(VARSIZE(ss));
  memcpy(result, ss, VARSIZE(ss));
  return result;
}

/**
 * @brief Return an array of temporal sequences converted from an array of
 * temporal sequence sets
 * @details This function is called by all the functions in which the number of
 * output sequences cannot be determined in advance, typically when each
 * segment of the input sequence can produce an arbitrary number of output
 * sequences, as in the case of @p atGeometries.
 * @param[in] seqsets Array of array of temporal sequence sets
 * @param[in] count Number of elements in the input array
 * @param[in] totalseqs Number of elements in the output array
 * @pre The arguments @p count and @p totalseqs are greater than 0
 */
TSequenceSet *
tseqsetarr_to_tseqset(TSequenceSet **seqsets, int count, int totalseqs)
{
  TSequence **sequences = palloc(sizeof(TSequence *) * totalseqs);
  int nseqs = 0;
  for (int i = 0; i < count; i++)
  {
    TSequenceSet *ss1 = seqsets[i];
    if (ss1)
    {
      for (int j = 0; j < ss1->count; j++)
        sequences[nseqs++] = (TSequence *) TSEQUENCESET_SEQ_N(ss1, j);
    }
  }
  TSequenceSet *result = tsequenceset_make(sequences, nseqs, NORMALIZE);
  pfree(sequences);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal sequence set from a base value and a span set
 * @param[in] value Value
 * @param[in] temptype Temporal type
 * @param[in] ss Span set
 * @param[in] interp Interpolation
 */
TSequenceSet *
tsequenceset_from_base_tstzspanset(Datum value, MeosType temptype,
  const SpanSet *ss, interpType interp)
{
  assert(ss);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    sequences[i] = tsequence_from_base_tstzspan(value, temptype,
      SPANSET_SP_N(ss, i), interp);
    /* A sequence the interpolation does not admit leaves nothing to
     * construct: release the ones already built and report the refusal */
    if (! sequences[i])
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
  }
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE_NO);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal boolean sequence set from a boolean and a
 * timestamptz span set
 * @param[in] b Value
 * @param[in] ss Span set
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
tboolseqset_from_base_tstzspanset(bool b, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL);
  return tsequenceset_from_base_tstzspanset(BoolGetDatum(b), T_TBOOL, ss,
    STEP);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal integer sequence set from an integer and a
 * timestamptz span set
 * @param[in] i Value
 * @param[in] ss Span set
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
tintseqset_from_base_tstzspanset(int i, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL);
  return tsequenceset_from_base_tstzspanset(Int32GetDatum(i), T_TINT, ss,
    STEP);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal big integer sequence set from a big integer and a
 * timestamptz span set
 * @param[in] i Value
 * @param[in] ss Span set
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
tbigintseqset_from_base_tstzspanset(int64 i, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL);
  return tsequenceset_from_base_tstzspanset(Int64GetDatum(i), T_TBIGINT, ss,
    STEP);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal float sequence set from a float and a timestamptz
 * span set
 * @param[in] d Value
 * @param[in] ss Span set
 * @param[in] interp Interpolation
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
tfloatseqset_from_base_tstzspanset(double d, const SpanSet *ss,
  interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL);
  if (! ensure_finite(d))
    return NULL;
  return tsequenceset_from_base_tstzspanset(Float8GetDatum(d), T_TFLOAT, ss,
    interp);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal text sequence set from a text and a timestamptz
 * span set
 * @param[in] txt Value
 * @param[in] ss Span set
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
ttextseqset_from_base_tstzspanset(const text *txt, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(txt, NULL); VALIDATE_TSTZSPANSET(ss, NULL);
  return tsequenceset_from_base_tstzspanset(PointerGetDatum(txt), T_TTEXT, ss,
    STEP);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of (pointers to the) distinct values of a temporal
 * sequence set
 * @param[in] ss Temporal sequence set
 * @param[out] count Number of elements in the output array
 * @return Array of Datums
 * @csqlfn #Temporal_valueset()
 */
Datum *
tsequenceset_values_p(const TSequenceSet *ss, int *count)
{
  assert(ss); assert(count);
  Datum *result = palloc(sizeof(Datum *) * ss->totalcount);
  int nvals = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    for (int j = 0; j < seq->count; j++)
      result[nvals++] = tinstant_value_p(TSEQUENCE_INST_N(seq, j));
  }
  if (nvals > 1)
  {
    MeosType basetype = temptype_basetype(ss->temptype);
    datumarr_sort(result, nvals, basetype);
    nvals = datumarr_remove_duplicates(result, nvals, basetype);
  }
  *count = nvals;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the base values of a temporal number sequence set as a number
 * span set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tnumber_valuespans()
 */
SpanSet *
tnumberseqset_valuespans(const TSequenceSet *ss)
{
  assert(ss);
  int count, i;
  Span *spans;

  /* Temporal sequence number with linear interpolation */
  if (MEOS_FLAGS_LINEAR_INTERP(ss->flags))
  {
    spans = palloc(sizeof(Span) * ss->count);
    for (i = 0; i < ss->count; i++)
    {
      const TBox *box = TSEQUENCE_BBOX_PTR(TSEQUENCESET_SEQ_N(ss, i));
      memcpy(&spans[i], &box->span, sizeof(Span));
    }
    return spanset_make_free(spans, ss->count, NORMALIZE, ORDER);
  }

  /* Temporal sequence number with discrete or step interpolation */
  MeosType basetype = temptype_basetype(ss->temptype);
  MeosType spantype = basetype_spantype(basetype);
  Datum *values = tsequenceset_values_p(ss, &count);
  spans = palloc(sizeof(Span) * count);
  for (i = 0; i < count; i++)
    span_set(values[i], values[i], true, true, basetype, spantype, &spans[i]);
  SpanSet *result = spanset_make_free(spans, count, NORMALIZE, ORDER);
  pfree(values);
  return result;
}

/**
 * @brief Return a pointer to the instant with minimum/maximum base value of a
 * temporal sequence set
 * @details The function does not take into account whether the instant is at
 * an exclusive bound or not.
 */
const TInstant *
tsequenceset_minmax_inst_p(const TSequenceSet *ss,
  bool (*func)(Datum, Datum, MeosType))
{
  assert(ss);
  const TSequence *seq = TSEQUENCESET_SEQ_N(ss, 0);
  const TInstant *result = TSEQUENCE_INST_N(seq, 0);
  Datum min = tinstant_value_p(result);
  MeosType basetype = temptype_basetype(seq->temptype);
  for (int i = 0; i < ss->count; i++)
  {
    seq = TSEQUENCESET_SEQ_N(ss, i);
    for (int j = 0; j < seq->count; j++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, j);
      Datum value = tinstant_value_p(inst);
      if (func(value, min, basetype))
      {
        min = value;
        result = inst;
      }
    }
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the instant with minimum base value of a
 * temporal sequence set
 * @details The function does not take into account whether the instant is at
 * an exclusive bound or not.
 * @param[in] ss Temporal sequence set
 * @note This function used, e.g., for computing the shortest line between two
 * temporal points from their temporal distance.
 * @csqlfn #Temporal_min_instant()
 */
const TInstant *
tsequenceset_min_inst_p(const TSequenceSet *ss)
{
  return tsequenceset_minmax_inst_p(ss, &datum_lt);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the instant with maximum base value of a
 * temporal sequence set
 * @details The function does not take into account whether the instant is at
 * an exclusive bound or not.
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_max_instant()
 */
const TInstant *
tsequenceset_max_inst_p(const TSequenceSet *ss)
{
  return tsequenceset_minmax_inst_p(ss, &datum_gt);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return (a pointer to) the minimum base value of a temporal sequence
 * set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_min_value()
 */
Datum
tsequenceset_min_val(const TSequenceSet *ss)
{
  assert(ss);
  if (tnumber_type(ss->temptype))
  {
    TBox *box = TSEQUENCESET_BBOX_PTR(ss);
    return box->span.lower;
  }

  MeosType basetype = temptype_basetype(ss->temptype);
  Datum result = tsequence_min_val(TSEQUENCESET_SEQ_N(ss, 0));
  for (int i = 1; i < ss->count; i++)
  {
    Datum value = tsequence_min_val(TSEQUENCESET_SEQ_N(ss, i));
    if (datum_lt(value, result, basetype))
      result = value;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return (a pointer to) the maximum base value of a temporal sequence
 * set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_max_value()
 */
Datum
tsequenceset_max_val(const TSequenceSet *ss)
{
  assert(ss);
  if (tnumber_type(ss->temptype))
  {
    TBox *box = TSEQUENCESET_BBOX_PTR(ss);
    Datum max = box->span.upper;
    /* The upper bound of an integer span in canonical form is non exclusive */
    MeosType basetype = temptype_basetype(ss->temptype);
    if (basetype == T_INT4)
      max = Int32GetDatum(DatumGetInt32(max) - 1);
    else if (basetype == T_INT8)
      max = Int64GetDatum(DatumGetInt64(max) - 1);
    return max;
  }

  MeosType basetype = temptype_basetype(ss->temptype);
  Datum result = tsequence_max_val(TSEQUENCESET_SEQ_N(ss, 0));
  for (int i = 1; i < ss->count; i++)
  {
    Datum value = tsequence_max_val(TSEQUENCESET_SEQ_N(ss, i));
    if (datum_gt(value, result, basetype))
      result = value;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the average value of a temporal number
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tnumber_avg_value()
 */
double
tnumberseqset_avg_val(const TSequenceSet *ss)
{
  assert(ss); assert(tnumber_type(ss->temptype));
  double result = 0;
  for (int i = 0; i < ss->count; i++)
    result += tnumberseq_avg_val(TSEQUENCESET_SEQ_N(ss, i));
  return result / ss->count;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a copy of the n-th value of a temporal
 * sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] n Number
 * @param[out] result Value
 */
bool
tsequenceset_value_n(const TSequenceSet *ss, int n, Datum *result)
{
  const TInstant *inst = tsequenceset_inst_n(ss, n);
  if (! inst)
    return false;
  *result = tinstant_value(inst);
  return true;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a pointer to the n-th value of a temporal
 * sequence set
 * @details The returned value is borrowed from @p ss (no copy is made) and is
 * valid for as long as @p ss lives; it must not be freed by the caller
 * @param[in] ss Temporal sequence set
 * @param[in] n Number
 * @param[out] result Value
 */
bool
tsequenceset_value_n_p(const TSequenceSet *ss, int n, Datum *result)
{
  const TInstant *inst = tsequenceset_inst_n(ss, n);
  if (! inst)
    return false;
  *result = tinstant_value_p(inst);
  return true;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the time frame a temporal sequence set as a timestamptz span
 * set
 * @details Consecutive sequences may meet at an instant, as in
 * `{[a, b), [b, c]}` when the value jumps at `b`, so their periods are
 * normalized into a single span
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_time()
 */
SpanSet *
tsequenceset_time(const TSequenceSet *ss)
{
  assert(ss);
  Span *periods = palloc(sizeof(Span) * ss->count);
  for (int i = 0; i < ss->count; i++)
    periods[i] = (TSEQUENCESET_SEQ_N(ss, i))->period;
  return spanset_make_free(periods, ss->count, NORMALIZE, ORDER_NO);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the duration of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] boundspan True when the potential time gaps are ignored
 * @csqlfn #Temporal_duration()
 */
Interval *
tsequenceset_duration(const TSequenceSet *ss, bool boundspan)
{
  assert(ss);
  /* Compute the duration of the bounding period */
  if (boundspan)
    return minus_timestamptz_timestamptz(DatumGetTimestampTz(ss->period.upper),
      DatumGetTimestampTz(ss->period.lower));

  const TSequence *seq = TSEQUENCESET_SEQ_N(ss, 0);
  Interval *result = minus_timestamptz_timestamptz(
    DatumGetTimestampTz(seq->period.upper),
    DatumGetTimestampTz(seq->period.lower));
  for (int i = 1; i < ss->count; i++)
  {
    seq = TSEQUENCESET_SEQ_N(ss, i);
    Interval *interv1 = minus_timestamptz_timestamptz(
      DatumGetTimestampTz(seq->period.upper),
      DatumGetTimestampTz(seq->period.lower));
    Interval *inter2 = add_interval_interval(result, interv1);
    pfree(result); pfree(interv1);
    result = inter2;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument the time span of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @param[out] s Span
 */
void
tsequenceset_set_tstzspan(const TSequenceSet *ss, Span *s)
{
  assert(ss); assert(s);
  memcpy(s, &ss->period, sizeof(Span));
  return;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return an array of pointers to the sequences of a temporal sequence
 * set
 * @param[in] ss Temporal sequence set
 */
const TSequence **
tsequenceset_sequences_p(const TSequenceSet *ss)
{
  assert(ss);
  const TSequence **result = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    result[i] = TSEQUENCESET_SEQ_N(ss, i);
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of segments of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @param[out] count Number of values in the output array
 */
TSequence **
tsequenceset_segments(const TSequenceSet *ss, int *count)
{
  assert(ss); assert(count);
  TSequence **result = palloc(sizeof(TSequence *) * ss->totalcount);
  int nsegms = 0;
  for (int i = 0; i < ss->count; i++)
    nsegms += tsequence_segments_iter(TSEQUENCESET_SEQ_N(ss, i),
      &result[nsegms]);
  *count = nsegms;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the number of distinct instants of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_num_instants()
 */
int
tsequenceset_num_instants(const TSequenceSet *ss)
{
  assert(ss);
  const TInstant *lastinst = NULL; /* make compiler quiet */
  bool first = true;
  int result = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    result += seq->count;
    if (! first)
    {
      if (tinstant_eq(lastinst, TSEQUENCE_INST_N(seq, 0)))
        result --;
    }
    lastinst = TSEQUENCE_INST_N(seq, seq->count - 1);
    first = false;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the n-th distinct instant of a temporal sequence
 * set
 * @param[in] ss Temporal sequence set
 * @param[in] n Number
 * @csqlfn #Temporal_instant_n()
 */
const TInstant *
tsequenceset_inst_n(const TSequenceSet *ss, int n)
{
  assert(ss);
  assert(n >= 1 && n <= ss->totalcount);
  if (n == 1)
    return TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, 0), 0);

  /* Continue the search 0-based */
  n--;
  const TInstant *prev = NULL, *next = NULL; /* make compiler quiet */
  bool first = true, found = false;
  int i = 0, count = 0, prevcount = 0;
  while (i < ss->count)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    count += seq->count;
    if (! first && tinstant_eq(prev, TSEQUENCE_INST_N(seq, 0)))
    {
        prevcount --;
        count --;
    }
    if (prevcount <= n && n < count)
    {
      next = TSEQUENCE_INST_N(seq, n - prevcount);
      found = true;
      break;
    }
    prevcount = count;
    prev = TSEQUENCE_INST_N(seq, seq->count - 1);
    first = false;
    i++;
  }
  if (! found)
    return NULL;
  return next;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return an array of pointers to the instants of a temporal sequence
 * set
 * @note The function does NOT remove duplicate instants
 * @param[in] ss Temporal sequence set
 * @param[out] count Number of elements in the output array
 */
const TInstant **
tsequenceset_insts_p(const TSequenceSet *ss, int *count)
{
  assert(ss);
  const TInstant **result = palloc(sizeof(TInstant *) * ss->totalcount);
  int ninsts = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    for (int j = 0; j < seq->count; j++)
      result[ninsts++] = TSEQUENCE_INST_N(seq, j);
  }
  *count = ss->totalcount;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the start timestamptz of a temporal sequence set
 * @note Reads the bounding period, since the caller may have only the header
 * of the value
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_start_timestamptz()
 */
TimestampTz
tsequenceset_start_timestamptz(const TSequenceSet *ss)
{
  assert(ss);
  return DatumGetTimestampTz(ss->period.lower);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the end timestamptz of a temporal sequence set
 * @note Reads the bounding period, since the caller may have only the header
 * of the value
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_end_timestamptz()
 */
TimestampTz
tsequenceset_end_timestamptz(const TSequenceSet *ss)
{
  assert(ss);
  return DatumGetTimestampTz(ss->period.upper);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the number of distinct timestamptz values of a temporal
 * sequence set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_num_timestamps()
 */
int
tsequenceset_num_timestamps(const TSequenceSet *ss)
{
  assert(ss);
  TimestampTz lasttime = 0; /* make compilier quiet */
  bool first = true;
  int result = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    result += seq->count;
    if (! first)
    {
      if (lasttime == TSEQUENCE_INST_N(seq, 0)->t)
        result --;
    }
    lasttime = TSEQUENCE_INST_N(seq, seq->count - 1)->t;
    first = false;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument the n-th distinct timestamptz of a
 * temporal sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] n Number
 * @param[out] result Timestamps
 * @csqlfn #Temporal_timestamptz_n()
 */
bool
tsequenceset_timestamptz_n(const TSequenceSet *ss, int n, TimestampTz *result)
{
  assert(ss); assert(result);
  bool found = false;
  if (n < 1)
    return false;
  if (n == 1)
  {
    *result = TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, 0), 0)->t;
    return true;
  }

  /* Continue the search 0-based */
  n--;
  TimestampTz prev = 0, next = 0; /* make compiler quiet */
  bool first = true;
  int i = 0, count = 0, prevcount = 0;
  while (i < ss->count)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    count += seq->count;
    if (! first && prev == TSEQUENCE_INST_N(seq, 0)->t)
    {
        prevcount --;
        count --;
    }
    if (prevcount <= n && n < count)
    {
      next = TSEQUENCE_INST_N(seq, n - prevcount)->t;
      found = true;
      break;
    }
    prevcount = count;
    prev = TSEQUENCE_INST_N(seq, seq->count - 1)->t;
    first = false;
    i++;
  }
  if (! found)
    return false;
  *result = next;
  return true;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of distinct timestamps of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @param[out] count Number of elements in the output array
 * @csqlfn #Temporal_timestamps()
 */
TimestampTz *
tsequenceset_timestamps(const TSequenceSet *ss, int *count)
{
  assert(ss); assert(count);
  TimestampTz *result = palloc(sizeof(TimestampTz) * ss->totalcount);
  int ntimes = 0;
  for (int i = 0; i < ss->count; i++)
    ntimes += tsequence_timestamps_iter(TSEQUENCESET_SEQ_N(ss, i),
      &result[ntimes]);
  if (ntimes > 1)
  {
    tstzarr_sort(result, ntimes);
    ntimes = tstzarr_remove_duplicates(result, ntimes);
  }
  *count = ntimes;
  return result;
}

/*****************************************************************************
 * Value at timestamp function
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a copy of the value of a temporal
 * sequence set at a timestamptz
 * @param[in] ss Temporal sequence set
 * @param[in] t Timestamp
 * @param[in] strict True if exclusive bounds are taken into account
 * @param[out] result Base value
 * @return Return true if the timestamp is contained in the temporal sequence set
 * @pre A bounding box test has been done before by the calling function
 */
bool
tsequenceset_value_at_timestamptz(const TSequenceSet *ss, TimestampTz t,
  bool strict, Datum *result)
{
  assert(ss); assert(result);
  /* Return the value even when the timestamp is at an exclusive bound */
  if (! strict)
  {
    /* Singleton sequence set */
    if (ss->count == 1)
      return tsequence_value_at_timestamptz(TSEQUENCESET_SEQ_N(ss, 0), t,
        false, result);

    for (int i = 0; i < ss->count; i++)
    {
      const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
      /* Test whether the timestamp is at one of the bounds */
      const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
      if (inst->t == t)
        return tinstant_value_at_timestamptz(inst, t, result);
      inst = TSEQUENCE_INST_N(seq, seq->count - 1);
      if (inst->t == t)
        return tinstant_value_at_timestamptz(inst, t, result);
      /* Call the function on the sequence with strict set to true */
      if (contains_span_timestamptz(&seq->period, t))
        return tsequence_value_at_timestamptz(seq, t, true, result);
    }
    /* Since this function is always called with a timestamp that appears
     * in the sequence set the next statement is never reached */
    return false;
  }

  /* Singleton sequence set */
  if (ss->count == 1)
    return tsequence_value_at_timestamptz(TSEQUENCESET_SEQ_N(ss, 0), t, true,
      result);

  /* General case */
  int loc;
  if (! tsequenceset_find_timestamptz(ss, t, &loc))
    return false;
  return tsequence_value_at_timestamptz(TSEQUENCESET_SEQ_N(ss, loc), t, true,
    result);
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a copy of a temporal sequence set without any extra storage
 * space
 * @param[in] ss Temporal sequence set
 * @note We cannot simply test whether `s->count == ss->maxcount` since
 * there could be extra space allocated for the (variable-length) sequences
 */
TSequenceSet *
tsequenceset_compact(const TSequenceSet *ss)
{
  assert(ss);
  /* Extra size needed for the bounding box of each sequence */
  size_t bboxsize_extra = ss->bboxsize - sizeof(Span);
  /* Size of the fixed-length part of a sequence (set) */
  size_t seqheader = DOUBLE_PAD(sizeof(TSequence)) + bboxsize_extra;
  size_t ssheader = DOUBLE_PAD(sizeof(TSequenceSet)) + bboxsize_extra;
  /* Total size of the composing sequences */
  size_t seqs_size = 0;
  /* Array keeping the total size of the instants of each composing sequence */
  size_t *insts_size = palloc0(sizeof(size_t) * ss->count);
  const TSequence *seq;
  for (int i = 0; i < ss->count; i++)
  {
    seq = TSEQUENCESET_SEQ_N(ss, i);
    for (int j = 0; j < seq->count; j++)
      insts_size[i] += DOUBLE_PAD(VARSIZE(TSEQUENCE_INST_N(seq, j)));
    seqs_size += seqheader + sizeof(size_t) * seq->count + insts_size[i];
  }
  /* Compute the total size of the sequence set */
  size_t ss_size = ssheader + sizeof(size_t) * ss->count + seqs_size;

  /* Create the sequence set */
  TSequenceSet *result = palloc0(ss_size);
  /* Copy the fix part of the sequence set */
  memcpy(result, ss, ssheader);
  /* Update the size and the maxcount */
  SET_VARSIZE(result, ss_size);
  result->maxcount = ss->count;
  /* Copy the composing sequences */
  size_t pdata_ss = ssheader + sizeof(size_t) * ss->count;
  size_t pos = 0;
  for (int i = 0; i < ss->count; i++)
  {
    seq = TSEQUENCESET_SEQ_N(ss, i);
    size_t pdata_seq = seqheader + sizeof(size_t) * seq->count;
    /* Copy the entire sequence if it has no extra space */
    if (seq->count == seq->maxcount)
      memcpy(((char *) result) + pdata_ss + pos, seq, VARSIZE(seq));
    else
    {
      /* Copy until the last used element of the offsets array */
      memcpy(((char *) result) + pdata_ss + pos, seq, pdata_seq);
      /* Set the size and maxcount of the compacted sequence */
      TSequence *resultseq = (TSequence *) ((char *) result + pdata_ss + pos);
      SET_VARSIZE(resultseq, pdata_seq + insts_size[i]);
      resultseq->maxcount = seq->count;
      /* Copy the instants */
      memcpy(((char *) result) + pdata_ss + pos + pdata_seq,
        ((char *) seq) + seqheader + sizeof(size_t) * seq->maxcount,
        insts_size[i]);
#if DEBUG_EXPAND
      meos_error(WARNING, 0, " Sequence -> %d ", seq->count);
#endif
    }
    /* Set the offset */
    (TSEQUENCESET_OFFSETS_PTR(result))[i] = pos;
    pos += pdata_seq + insts_size[i];
  }
  pfree(insts_size);
  return result;
}

#if MEOS
/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence set restared by keeping only the last n
 * sequences
 * @param[in] ss Temporal sequence set
 * @param[in] count Number of sequences kept
 */
void
tsequenceset_restart(TSequenceSet *ss, int count)
{
  assert(ss);
  assert(count > 0 && count < ss->count);
  /* Singleton sequence set */
  if (ss->count == 1)
    return;

  /* General case */
  TSequence *first = (TSequence *) TSEQUENCESET_SEQ_N(ss, 0);
  const TSequence *last_n;
  size_t seq_size = 0;
  int totalcount = 0;
  for (int i = 0; i < count; i++)
  {
    last_n = TSEQUENCESET_SEQ_N(ss, ss->count - i - 1);
    totalcount += last_n->count;
    seq_size += DOUBLE_PAD(VARSIZE(last_n));
  }
  /* Copy the last instants at the beginning */
  last_n = TSEQUENCESET_SEQ_N(ss, ss->count - count);
  memcpy(first, last_n, seq_size);
  /* Update the counts and the bounding box */
  ss->count = count;
  ss->totalcount = totalcount;
  size_t bboxsize = DOUBLE_PAD(temporal_bbox_size(ss->temptype));
  if (bboxsize != 0)
    tsequenceset_compute_bbox(ss);
  return;
}
#endif /* MEOS */

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal instant transformed into a temporal sequence set
 * @param[in] inst Temporal instant
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequenceset()
 */
TSequenceSet *
tinstant_as_tsequenceset(const TInstant *inst, interpType interp)
{
  assert(inst); assert(interp == STEP || interp == LINEAR);
  return tsequence_to_tsequenceset_free(tinstant_as_tsequence(inst, interp));
}

/**
 * @brief Return a temporal discrete sequence transformed into a temporal
 * sequence set
 */
TSequenceSet *
tdiscseq_as_tsequenceset(const TSequence *seq, interpType interp)
{
  assert(seq); assert(interp == STEP || interp == LINEAR);
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    sequences[i] = tinstant_as_tsequence(TSEQUENCE_INST_N(seq, i), interp);
  return tsequenceset_make_free(sequences, seq->count, NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence transformed into a temporal sequence set
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_as_tsequenceset()
 */
TSequenceSet *
tsequence_as_tsequenceset(const TSequence *seq)
{
  assert(seq);
  /* For discrete sequences, each composing instant will be transformed in
   * an instantaneous sequence in the resulting sequence set */
  if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
  {
    interpType interp = MEOS_FLAGS_GET_CONTINUOUS(seq->flags) ? LINEAR : STEP;
    return tdiscseq_as_tsequenceset(seq, interp);
  }
  return tsequenceset_make((TSequence **) &seq, 1, NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence transformed into a temporal sequence set
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_as_tsequenceset()
 */
TSequenceSet *
tsequence_to_tsequenceset_free(TSequence *seq)
{
  assert(seq);
  TSequenceSet *result = tsequence_as_tsequenceset((const TSequence *) seq);
  pfree(seq);
  return result;
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence transformed into a temporal sequence set
 * @param[in] seq Temporal sequence
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequenceset()
 */
TSequenceSet *
tsequence_to_tsequenceset_interp(const TSequence *seq, interpType interp)
{
  assert(seq);
  interpType interp1 = MEOS_FLAGS_GET_INTERP(seq->flags);
  if (interp == interp1)
    return tsequenceset_make((TSequence **) &seq, 1, NORMALIZE_NO);

  Temporal *temp = tsequence_set_interp(seq, interp);
  if (! temp)
    return NULL;
  if (temp->subtype == TSEQUENCESET)
    return (TSequenceSet *) temp;
  else
    return tsequence_to_tsequenceset_free((TSequence *) temp);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence set transformed into a temporal sequence
 * value
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_as_tsequence()
 */
TSequence *
tsequenceset_as_tsequence(const TSequenceSet *ss)
{
  assert(ss);
  if (ss->count != 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot transform input value to a temporal sequence");
    return NULL;
  }
  return tsequence_copy(TSEQUENCESET_SEQ_N(ss, 0));
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence set transformed into a temporal discrete
 * sequence
 * @param[in] ss Temporal sequence set
 * @note Return an error if any of the composing temporal sequences has
 * more than one instant
 */
TSequence *
tsequenceset_to_discrete(const TSequenceSet *ss)
{
  assert(ss);
  if (ss->count != ss->totalcount)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot transform input value to a temporal discrete sequence");
    return NULL;
  }

  TInstant **instants = palloc(sizeof(TInstant *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    instants[i] = (TInstant *) TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, i), 0);
  TSequence *result = tsequence_make(instants, ss->count, true, true, DISCRETE,
    NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @ingroup meos_internal_temporal_transf
 * @param[in] ss Temporal sequence set
 * @brief Return a temporal sequence set with continuous base type from
 * linear to step interpolation
 */
TSequenceSet *
tsequenceset_to_step(const TSequenceSet *ss)
{
  assert(ss);
  /* If the sequence set has step interpolation return a copy */
  if (! MEOS_FLAGS_LINEAR_INTERP(ss->flags))
    return tsequenceset_copy(ss);

  /* Test whether it is possible to set the interpolation to step */
  MeosType basetype = temptype_basetype(ss->temptype);
  const TSequence *seq;
  for (int i = 0; i < ss->count; i++)
  {
    seq = TSEQUENCESET_SEQ_N(ss, i);
    if ((seq->count > 2) ||
        (seq->count == 2 && ! datum_eq(
          tinstant_value_p(TSEQUENCE_INST_N(seq, 0)),
          tinstant_value_p(TSEQUENCE_INST_N(seq, 1)), basetype)))
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Cannot transform input value to step interpolation");
      return NULL;
    }
  }

  /* Construct the result */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    seq = TSEQUENCESET_SEQ_N(ss, i);
    TInstant *instants[2];
    for (int j = 0; j < seq->count; j++)
      instants[j] = (TInstant *) TSEQUENCE_INST_N(seq, j);
    sequences[i] = tsequence_make(instants, seq->count, seq->period.lower_inc,
      seq->period.upper_inc, STEP, NORMALIZE_NO);
  }
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence set with continuous base type from
 * step to linear interpolation
 * @param[in] ss Temporal sequence set
 */
TSequenceSet *
tsequenceset_to_linear(const TSequenceSet *ss)
{
  assert(ss);
  /* If the sequence set has linear interpolation return a copy */
  if (MEOS_FLAGS_LINEAR_INTERP(ss->flags))
    return tsequenceset_copy(ss);

  /* Singleton sequence set */
  if (ss->count == 1)
    return tstepseq_to_linear(TSEQUENCESET_SEQ_N(ss, 0));

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->totalcount);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
    nseqs += tstepseq_to_linear_iter(TSEQUENCESET_SEQ_N(ss, i),
      &sequences[nseqs]);
  assert(nseqs > 0);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal value transformed to the given interpolation
 * @param[in] ss Temporal sequence set
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_set_interp()
 */
Temporal *
tsequenceset_set_interp(const TSequenceSet *ss, interpType interp)
{
  assert(ss);
  if (interp == DISCRETE)
    return (Temporal *) tsequenceset_to_discrete(ss);
  else if (interp == STEP)
    return (Temporal *) tsequenceset_to_step(ss);
  else /* interp == LINEAR */
    return (Temporal *) tsequenceset_to_linear(ss);
}

/*****************************************************************************/

/**
 * @brief Return a temporal sequence set normalized with its sequences
 * @param[in] ss Temporal sequence set
 */
TSequenceSet *
tsequenceset_normalize(const TSequenceSet *ss)
{
  assert(ss);
  /* A temporal rigid geometry is normalized as the poses it is made of. One
   * that the synchronization of two values builds carries no geometry. */
  const GSERIALIZED *geom = NULL;
  const TSequenceSet *work = MEOS_FLAGS_GET_GEOM(ss->flags) ?
    (TSequenceSet *) temporal_strip_geom((Temporal *) ss, &geom) : ss;
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = tsequence_normalize(TSEQUENCESET_SEQ_N(work, i));
  TSequenceSet *result = tsequenceset_make_free(sequences, ss->count,
    NORMALIZE);
  if (work != ss)
    pfree((void *) work);
  return (TSequenceSet *) temporal_attach_geom(geom, (Temporal *) result);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence set where the value dimension is shifted
 * and/or scaled by two values
 * @param[in] ss Temporal sequence set
 * @param[in] shift Value for shifting the temporal value
 * @param[in] width Width of the result
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 * @pre The duration is greater than 0 if it is not NULL
 * @csqlfn #Tnumber_shift_value(), #Tnumber_scale_value(),
 * #Tnumber_shift_scale_value()
 */
TSequenceSet *
tnumberseqset_shift_scale_value(const TSequenceSet *ss, Datum shift,
  Datum width, bool hasshift, bool haswidth)
{
  assert(ss); assert(hasshift || haswidth);

  /* Copy the input sequence set to the result */
  TSequenceSet *result = tsequenceset_copy(ss);
  /* Shift and/or scale the bounding span */
  ShiftScale state;
  TBox *box = TSEQUENCESET_BBOX_PTR(result);
  if (! numspan_shift_scale_iter(&box->span, shift, width, hasshift, haswidth,
        &state))
  {
    pfree(result);
    return NULL;
  }

  /* Shift and/or scale each composing sequence */
  for (int i = 0; i < result->count; i++)
  {
    TSequence *seq = (TSequence *) TSEQUENCESET_SEQ_N(result, i);
    /* Shift and/or scale the bounding span of the sequence */
    box = TSEQUENCE_BBOX_PTR(seq);
    numspan_delta_scale_iter(&box->span, &state);
    /* Shift and/or scale each instant of the composing sequence */
    if (! tnumberseq_shift_scale_value_iter(seq, &state))
    {
      pfree(result);
      return NULL;
    }
  }
  /* The values of floats that meet can reach an exclusive bound of the box */
  if (state.canmeet && state.basetype == T_FLOAT8)
    tsequenceset_compute_bbox(result);
  if (! state.canmeet)
    return result;
  /* Several values can meet after scaling, within a sequence or where a
   * sequence ends and the next one starts */
  bool meet = state.meet;
  for (int i = 1; ! meet && i < result->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(result, i - 1);
    const TInstant *inst1 = TSEQUENCE_INST_N(seq, seq->count - 1);
    const TInstant *inst2 = TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(result, i), 0);
    meet = (inst1->t == inst2->t && datum_eq(tinstant_value_p(inst1),
      tinstant_value_p(inst2), state.basetype));
  }
  if (! meet)
    return result;
  TSequenceSet *normss = tsequenceset_normalize(result);
  pfree(result);
  return normss;
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence set shifted and/or scaled by two intervals
 * @param[in] ss Temporal sequence set
 * @param[in] shift Interval for shift
 * @param[in] duration Interval for scale
 * @pre The duration is greater than 0 if it is not NULL
 * @csqlfn #Temporal_shift_time(), #Temporal_scale_time(),
 * #Temporal_shift_scale_time()
 */
TSequenceSet *
tsequenceset_shift_scale_time(const TSequenceSet *ss, const Interval *shift,
  const Interval *duration)
{
  assert(ss);
  assert(shift || duration);
  assert(! shift || ! INTERVAL_NOT_FINITE(shift));

  /* Copy the input sequence set to the result */
  TSequenceSet *result = tsequenceset_copy(ss);

  /* Shift and/or scale the bounding period */
  ShiftScale state;
  if (! tstzspan_shift_scale_iter(&result->period, shift, duration, &state))
  {
    pfree(result);
    return NULL;
  }

  /* Shift and/or scale each composing sequence */
  bool meet = false;
  for (int i = 0; i < result->count; i++)
  {
    TSequence *seq = (TSequence *) TSEQUENCESET_SEQ_N(result, i);
    /* Shift and/or scale the bounding period of the sequence */
    numspan_delta_scale_iter(&seq->period, &state);
    /* Shift and/or scale each instant of the composing sequence */
    if (! tsequence_shift_scale_time_iter(seq, &state))
    {
      pfree(result);
      return NULL;
    }
    if (! state.canmeet || i == 0)
      continue;
    /* A sequence can end where the next one starts after scaling */
    const TSequence *prev = TSEQUENCESET_SEQ_N(result, i - 1);
    if (prev->period.upper != seq->period.lower)
      continue;
    if (prev->period.upper_inc && seq->period.lower_inc &&
        ! ensure_increasing_timestamps(TSEQUENCE_INST_N(prev, prev->count - 1),
          TSEQUENCE_INST_N(seq, 0), false))
    {
      pfree(result);
      return NULL;
    }
    meet = true;
  }
  if (! meet)
    return result;
  TSequenceSet *normss = tsequenceset_normalize(result);
  pfree(result);
  return normss;
}

/*****************************************************************************
 * Synchronize functions
 *****************************************************************************/

/**
 * @brief Temporally intersect or synchronize a temporal sequence set and a
 * temporal sequence
 * @details The resulting values are composed of denormalized sequences
 * covering the intersection of their time spans
 *
 * @param[in] ss,seq Input values
 * @param[in] mode Enumeration for either intersect or synchronize
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
synchronize_tsequenceset_tsequence(const TSequenceSet *ss, const TSequence *seq,
  SyncMode mode, TSequenceSet **inter1, TSequenceSet **inter2)
{
  assert(ss); assert(seq);
  assert(inter1); assert(inter2);
  /* The temporal types of the arguments may be different */
  /* Bounding period test */
  if (! overlaps_span_span(&ss->period, &seq->period))
    return false;

  int loc;
  tsequenceset_find_timestamptz(ss, DatumGetTimestampTz(seq->period.lower), &loc);
  /* We are sure that loc < ss->count due to the bounding period test above */
  TSequence **sequences1 = palloc(sizeof(TSequence *) * ss->count - loc);
  TSequence **sequences2 = palloc(sizeof(TSequence *) * ss->count - loc);
  int nseqs = 0;
  for (int i = loc; i < ss->count; i++)
  {
    const TSequence *seq1 = TSEQUENCESET_SEQ_N(ss, i);
    TSequence *interseq1, *interseq2;
    bool hasinter;
    /* mode == SYNCHRONIZE or SYNCHRONIZE_CROSS */
    hasinter = synchronize_tsequence_tsequence(seq1, seq,
      &interseq1, &interseq2, mode == SYNCHRONIZE_CROSS);
    if (hasinter)
    {
      sequences1[nseqs] = interseq1;
      sequences2[nseqs++] = interseq2;
    }
    int cmp = timestamptz_cmp_internal(DatumGetTimestampTz(seq->period.upper),
      DatumGetTimestampTz(seq1->period.upper));
    if (cmp < 0 ||
      (cmp == 0 && (! seq->period.upper_inc || seq1->period.upper_inc)))
      break;
  }
  *inter1 = tsequenceset_make_free(sequences1, nseqs, NORMALIZE_NO);
  *inter2 = tsequenceset_make_free(sequences2, nseqs, NORMALIZE_NO);
  return nseqs > 0;
}

/**
 * @brief Temporally intersect or synchronize two temporal sequence sets
 * @param[in] ss1,ss2 Input values
 * @param[in] mode Intersection or synchronization (with or without adding crossings)
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
synchronize_tsequenceset_tsequenceset(const TSequenceSet *ss1,
  const TSequenceSet *ss2, SyncMode mode, TSequenceSet **inter1,
  TSequenceSet **inter2)
{
  assert(ss1); assert(ss2);
  /* The temporal types of the arguments may be different */
  assert(inter1); assert(inter2);
  /* Bounding period test */
  if (! overlaps_span_span(&ss1->period, &ss2->period))
    return false;

  int count = ss1->count + ss2->count;
  TSequence **sequences1 = palloc(sizeof(TSequence *) * count);
  TSequence **sequences2 = palloc(sizeof(TSequence *) * count);
  int i = 0, j = 0, nseqs = 0;
  while (i < ss1->count && j < ss2->count)
  {
    const TSequence *seq1 = TSEQUENCESET_SEQ_N(ss1, i);
    const TSequence *seq2 = TSEQUENCESET_SEQ_N(ss2, j);
    TSequence *interseq1, *interseq2;
    bool hasinter;
    /* mode == SYNCHRONIZE or SYNCHRONIZE_CROSS */
    hasinter = synchronize_tsequence_tsequence(seq1, seq2,
      &interseq1, &interseq2, mode == SYNCHRONIZE_CROSS);
    if (hasinter)
    {
      sequences1[nseqs] = interseq1;
      sequences2[nseqs++] = interseq2;
    }
    int cmp = timestamptz_cmp_internal(DatumGetTimestampTz(seq1->period.upper),
      DatumGetTimestampTz(seq2->period.upper));
    if (cmp == 0 && seq1->period.upper_inc == seq2->period.upper_inc)
    {
      i++; j++;
    }
    else if (cmp < 0 ||
      (cmp == 0 && ! seq1->period.upper_inc && seq2->period.upper_inc))
      i++;
    else
      j++;
  }
  *inter1 = tsequenceset_make_free(sequences1, nseqs, NORMALIZE_NO);
  *inter2 = tsequenceset_make_free(sequences2, nseqs, NORMALIZE_NO);
  return nseqs > 0;
}

/*****************************************************************************
 * Intersection functions
 *****************************************************************************/

/**
 * @brief Temporally intersect two temporal values
 * @param[in] ss,inst Input values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
intersection_tsequenceset_tinstant(const TSequenceSet *ss, const TInstant *inst,
  TInstant **inter1, TInstant **inter2)
{
  assert(ss); assert(inst);
  /* The temporal types of the arguments may be different */
  assert(inter1); assert(inter2);
  TInstant *inst1 = (TInstant *)
    tsequenceset_restrict_timestamptz(ss, inst->t, REST_AT);
  if (inst1 == NULL)
    return false;

  *inter1 = inst1;
  *inter2 = tinstant_copy(inst);
  return true;
}

/**
 * @brief Temporally intersect two temporal values
 * @param[in] inst,ss Input values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
intersection_tinstant_tsequenceset(const TInstant *inst, const TSequenceSet *ss,
  TInstant **inter1, TInstant **inter2)
{
  return intersection_tsequenceset_tinstant(ss, inst, inter2, inter1);
}

/**
 * @brief Temporally intersect two temporal values
 * @param[in] ss,seq Input values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
intersection_tsequenceset_tdiscseq(const TSequenceSet *ss,
  const TSequence *seq, TSequence **inter1, TSequence **inter2)
{
  assert(ss); assert(seq);
  /* The temporal types of the arguments may be different */
  assert(inter1); assert(inter2);
  /* Bounding period test */
  if (! overlaps_span_span(&ss->period, &seq->period))
    return false;

  TInstant **instants1 = palloc(sizeof(TInstant *) * seq->count);
  TInstant **instants2 = palloc(sizeof(TInstant *) * seq->count);
  int i = 0, j = 0, ninsts = 0;
  while (i < ss->count && j < seq->count)
  {
    const TSequence *seq1 = TSEQUENCESET_SEQ_N(ss, i);
    const TInstant *inst = TSEQUENCE_INST_N(seq, j);
    if (contains_span_timestamptz(&seq1->period, inst->t))
    {
      instants1[ninsts] = tsequence_at_timestamptz(seq1, inst->t);
      instants2[ninsts++] = (TInstant *) inst;
    }
    int cmp = timestamptz_cmp_internal(DatumGetTimestampTz(seq1->period.upper),
      inst->t);
    /* The next sequence may start at an instant the current one excludes */
    if (cmp == 0 && ! seq1->period.upper_inc)
      cmp = -1;
    if (cmp == 0)
    {
      i++; j++;
    }
    else if (cmp < 0)
      i++;
    else
      j++;
  }
  if (ninsts == 0)
  {
    pfree(instants1); pfree(instants2);
    return false;
  }

  *inter1 = tsequence_make_free(instants1, ninsts, true, true, DISCRETE,
    NORMALIZE_NO);
  *inter2 = tsequence_make(instants2, ninsts, true, true, DISCRETE,
    NORMALIZE_NO);
  pfree(instants2);
  return true;
}

/**
 * @brief Temporally intersect two temporal values
 * @param[in] seq,ss Input values
 * @param[out] inter1,inter2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
intersection_tdiscseq_tsequenceset(const TSequence *seq,
  const TSequenceSet *ss, TSequence **inter1, TSequence **inter2)
{
  return intersection_tsequenceset_tdiscseq(ss, seq, inter2, inter1);
}

/**
 * @brief Temporally intersect or synchronize two temporal values
 * @param[in] seq,ss Input values
 * @param[in] mode Enumeration for either intersect or synchronize
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on times
 */
bool
intersection_tsequence_tsequenceset(const TSequence *seq, const TSequenceSet *ss,
  SyncMode mode, TSequenceSet **inter1, TSequenceSet **inter2)
{
  return synchronize_tsequenceset_tsequence(ss, seq, mode, inter2, inter1);
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal sequence set from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 */
TSequenceSet *
tsequenceset_in(const char *str, MeosType temptype, interpType interp)
{
  assert(str);
  return tsequenceset_parse(&str, temptype, interp);
}

/**
 * @brief Return the Well-Known Text (WKT) representation of a temporal
 * sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] value_out Function called to output the base value
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tsequenceset_to_string(const TSequenceSet *ss, int maxdd, outfunc value_out,
  size_t *size_out)
{
  assert(ss); assert(maxdd >= 0);

  char **strings = palloc(sizeof(char *) * ss->count);
  char prefix[13];
  if (MEOS_FLAGS_GET_CONTINUOUS(ss->flags) &&
      ! MEOS_FLAGS_LINEAR_INTERP(ss->flags))
    snprintf(prefix, sizeof(prefix), "Interp=Step;");
  else
    prefix[0] = '\0';
  for (int i = 0; i < ss->count; i++)
  {
    strings[i] = tsequence_to_string(TSEQUENCESET_SEQ_N(ss, i), maxdd, true,
      value_out, NULL);
  }
  return stringarr_to_string(strings, ss->count, prefix, '{', '}',
    QUOTES_NO, SPACES, size_out);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal
 * sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tsequenceset_out(const TSequenceSet *ss, int maxdd, size_t *size_out)
{
  assert(ss);
  return tsequenceset_to_string(ss, maxdd, &basetype_out, size_out);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal boolean sequence set from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @errval NULL
 */
TSequenceSet *
tboolseqset_in(const char *str)
{
  return (TSequenceSet *) temporal_in_subtype(tbool_in(str), TSEQUENCESET);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal integer sequence set from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @errval NULL
 */
TSequenceSet *
tintseqset_in(const char *str)
{
  return (TSequenceSet *) temporal_in_subtype(tint_in(str), TSEQUENCESET);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal big integer sequence set from its Well-Known Text
 * (WKT) representation
 * @param[in] str String
 * @errval NULL
 */
TSequenceSet *
tbigintseqset_in(const char *str)
{
  return (TSequenceSet *) temporal_in_subtype(tbigint_in(str), TSEQUENCESET);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal float sequence set from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @errval NULL
 */
TSequenceSet *
tfloatseqset_in(const char *str)
{
  return (TSequenceSet *) temporal_in_subtype(tfloat_in(str), TSEQUENCESET);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal text sequence set from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @errval NULL
 */
TSequenceSet *
ttextseqset_in(const char *str)
{
  return (TSequenceSet *) temporal_in_subtype(ttext_in(str), TSEQUENCESET);
}

/*****************************************************************************
 * Local aggregate functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the integral (area under the curve) of a temporal number
 * @param[in] ss Temporal sequence set
 */
double
tnumberseqset_integral(const TSequenceSet *ss)
{
  assert(ss);
  assert(tnumber_type(ss->temptype));
  double scale = tnumber_integral_scale(TSEQUENCESET_BBOX_PTR(ss));
  double result = 0.0;
  for (int i = 0; i < ss->count; i++)
    result += tnumberseq_integral_scaled(TSEQUENCESET_SEQ_N(ss, i), scale);
  return result / scale;
}

/**
 * @brief Return the duration of a temporal sequence set as a double
 */
static double
tsequenceset_interval_double(const TSequenceSet *ss)
{
  assert(ss);
  assert(tnumber_type(ss->temptype));
  double result = 0.0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    result += (double) (DatumGetTimestampTz(seq->period.upper) -
      DatumGetTimestampTz(seq->period.lower));
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the time-weighted average of a temporal number
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tnumber_twavg()
 */
double
tnumberseqset_twavg(const TSequenceSet *ss)
{
  assert(ss);
  assert(tnumber_type(ss->temptype));
  double duration = tsequenceset_interval_double(ss);
  double scale = tnumber_integral_scale(TSEQUENCESET_BBOX_PTR(ss));
  double result = 0.0;
  if (duration == 0.0)
  {
    for (int i = 0; i < ss->count; i++)
      result += tnumberseq_cont_twavg(TSEQUENCESET_SEQ_N(ss, i)) * scale;
    return result / ss->count / scale;
  }
  for (int i = 0; i < ss->count; i++)
    result += tnumberseq_integral_scaled(TSEQUENCESET_SEQ_N(ss, i), scale);
  return result / duration / scale;
}

/*****************************************************************************
 * Comparison functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return true if two temporal sequence sets are equal
 * @param[in] ss1,ss2 Temporal sequence sets
 * @pre The arguments are of the same base type
 * @note The function #tsequenceset_cmp() is not used to increase efficiency
 * @csqlfn #Temporal_eq()
 */
bool
tsequenceset_eq(const TSequenceSet *ss1, const TSequenceSet *ss2)
{
  assert(ss1); assert(ss2);
  assert(ss1->temptype == ss2->temptype);
  /* If number of sequences or flags are not equal */
  if (ss1->count != ss2->count || ss1->flags != ss2->flags)
    return false;

  /* If bounding boxes are not equal, for a pair of values other than
   * geographies, as #tsequence_eq reads them */
  if (temptype_basetype(ss1->temptype) != T_GEOGRAPHY &&
      ! temporal_bbox_eq(TSEQUENCESET_BBOX_PTR(ss1),
        TSEQUENCESET_BBOX_PTR(ss2), ss1->temptype))
    return false;

  /* Compare the composing sequences */
  for (int i = 0; i < ss1->count; i++)
  {
    if (! tsequence_eq(TSEQUENCESET_SEQ_N(ss1, i), TSEQUENCESET_SEQ_N(ss2, i)))
      return false;
  }
  return true;
}

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return -1, 0, or 1 depending on whether the first temporal sequence
 * set is less than, equal to, or greater than the second one
 * @param[in] ss1,ss2 Temporal sequence sets
 * @pre The arguments are of the same base type
 * @note Period and bounding box comparison have been done by the calling
 * function #temporal_cmp
 * @csqlfn #Temporal_cmp()
 */
int
tsequenceset_cmp(const TSequenceSet *ss1, const TSequenceSet *ss2)
{
  assert(ss1); assert(ss2);
  assert(ss1->temptype == ss2->temptype);

  /* Compare composing instants */
  int count = Min(ss1->count, ss2->count);
  for (int i = 0; i < count; i++)
  {
    int result = tsequence_cmp(TSEQUENCESET_SEQ_N(ss1, i),
      TSEQUENCESET_SEQ_N(ss2, i));
    if (result)
      return result;
  }

  /* ss1->count == ss2->count because of the bounding box and the
   * composing sequence tests above */

  /* ss1->flags == ss2->flags since all the composing sequences are equal */

  /* The two values are equal */
  return 0;
}

/*****************************************************************************
 * Function for defining hash index
 * The function reuses the approach for array types for combining the hash of
 * the elements.
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return the 32-bit hash value of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_hash()
 */
uint32
tsequenceset_hash(const TSequenceSet *ss)
{
  assert(ss);
  uint32 result = 1;
  for (int i = 0; i < ss->count; i++)
  {
    uint32 seq_hash = tsequence_hash(TSEQUENCESET_SEQ_N(ss, i));
    result = (result << 5) - result + seq_hash;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return the 64-bit hash of a temporal sequence set using a seed
 * @param[in] ss Temporal sequence set
 * @param[in] seed Seed
 * @csqlfn #Temporal_hash_extended()
 */
uint64
tsequenceset_hash_extended(const TSequenceSet *ss, uint64 seed)
{
  assert(ss);
  uint64 result = 1;
  for (int i = 0; i < ss->count; i++)
  {
    uint64 seq_hash = tsequence_hash_extended(TSEQUENCESET_SEQ_N(ss, i), seed);
    result = (result << 5) - result + seq_hash;
  }
  return result;
}

/*****************************************************************************/
