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
 * @brief Internal API of the Mobility Engine Open Source(MEOS) library
 */

#ifndef __MEOS_INTERNAL_H__
#define __MEOS_INTERNAL_H__

/* C */
#include <assert.h>
#include <stddef.h>
/* JSON-C */
#include <json-c/json.h>
/* PROJ */
#include <proj.h>
/* PostgreSQL */
/* MEOS */
#include <meos.h>
#include "base/meos_alloc_internal.h"
#include "base/meos_array_internal.h"
#include "temporal/meos_catalog.h" /* For MeosType */

/* The functions declared below are the MEOS API, which the MobilityDB
 * extension exports as libmeos does, so that another extension loaded in the
 * backend can call them; every other function of the extension stays hidden */
#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility push(default)
#endif


/*****************************************************************************
 * Validity macros
 *****************************************************************************/

/**
 * @brief Macro for ensuring that a pointer is not null
 */
#if MEOS
  #define VALIDATE_NOT_NULL(ptr, ret) \
    do { if (! ensure_not_null((void *) (ptr))) return (ret); } while (0)
#else
  #define VALIDATE_NOT_NULL(ptr, ret) \
    do { assert(ptr); } while (0)
#endif /* MEOS */

/*****************************************************************************/

/**
 * @brief Macro for ensuring that a set is an integer set
 */
#if MEOS
  #define VALIDATE_INTSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_INTSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_INTSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_INTSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a set is a big integer set
 */
#if MEOS
  #define VALIDATE_BIGINTSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_BIGINTSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_BIGINTSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_BIGINTSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a set is a float set
 */
#if MEOS
  #define VALIDATE_FLOATSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_FLOATSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_FLOATSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_FLOATSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a set is a text set
 */
#if MEOS
  #define VALIDATE_TEXTSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_TEXTSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TEXTSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_TEXTSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a set is a date set
 */
#if MEOS
  #define VALIDATE_DATESET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_DATESET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_DATESET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_DATESET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a set is a timestamptz set
 */
#if MEOS
  #define VALIDATE_TSTZSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_TSTZSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TSTZSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_TSTZSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the span is a number span
 */
#if MEOS
  #define VALIDATE_NUMSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_numset_type((set)->settype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_NUMSET(set, ret) \
    do { \
      assert(set); \
      assert(numset_type((set)->settype)); \
    } while (0)
#endif /* MEOS */

/*****************************************************************************/

/**
 * @brief Macro for ensuring that a span is an integer span
 */
#if MEOS
  #define VALIDATE_INTSPAN(span, ret) \
    do { \
          if (! ensure_not_null((void *) (span)) || \
              ! ensure_span_isof_type((span), T_INTSPAN) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_INTSPAN(span, ret) \
    do { \
      assert(span); \
      assert((span)->spantype == T_INTSPAN); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a span is a big integer span
 */
#if MEOS
  #define VALIDATE_BIGINTSPAN(span, ret) \
    do { \
          if (! ensure_not_null((void *) (span)) || \
              ! ensure_span_isof_type((span), T_BIGINTSPAN) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_BIGINTSPAN(span, ret) \
    do { \
      assert(span); \
      assert((span)->spantype == T_BIGINTSPAN); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a span is a float span
 */
#if MEOS
  #define VALIDATE_FLOATSPAN(span, ret) \
    do { \
          if (! ensure_not_null((void *) (span)) || \
              ! ensure_span_isof_type((span), T_FLOATSPAN) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_FLOATSPAN(span, ret) \
    do { \
      assert(span); \
      assert((span)->spantype == T_FLOATSPAN); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a span is a date span
 */
#if MEOS
  #define VALIDATE_DATESPAN(span, ret) \
    do { \
          if (! ensure_not_null((void *) (span)) || \
              ! ensure_span_isof_type((span), T_DATESPAN) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_DATESPAN(span, ret) \
    do { \
      assert(span); \
      assert((span)->spantype == T_DATESPAN); \
    } while (0)
#endif /* MEOS */


/**
 * @brief Macro for ensuring that the span is a timestamptz span
 */
#if MEOS
  #define VALIDATE_TSTZSPAN(span, ret) \
    do { \
          if (! ensure_not_null((void *) (span)) || \
              ! ensure_span_isof_type((span), T_TSTZSPAN) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TSTZSPAN(span, ret) \
    do { \
      assert(span); \
      assert((span)->spantype == T_TSTZSPAN); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the span is a number span
 */
#if MEOS
  #define VALIDATE_NUMSPAN(span, ret) \
    do { \
          if (! ensure_not_null((void *) (span)) || \
              ! ensure_numspan_type((span)->spantype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_NUMSPAN(span, ret) \
    do { \
      assert(span); \
      assert(numspan_type((span)->spantype)); \
    } while (0)
#endif /* MEOS */

/*****************************************************************************/

/**
 * @brief Macro for ensuring that a span set is an integer span set
 */
#if MEOS
  #define VALIDATE_INTSPANSET(ss, ret) \
    do { \
          if (! ensure_not_null((void *) (ss)) || \
              ! ensure_spanset_isof_type((ss), T_INTSPANSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_INTSPANSET(ss, ret) \
    do { \
      assert(ss); \
      assert((ss)->spansettype == T_INTSPANSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a span set is a big integer span set
 */
#if MEOS
  #define VALIDATE_BIGINTSPANSET(ss, ret) \
    do { \
          if (! ensure_not_null((void *) (ss)) || \
              ! ensure_spanset_isof_type((ss), T_BIGINTSPANSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_BIGINTSPANSET(ss, ret) \
    do { \
      assert(ss); \
      assert((ss)->spansettype == T_BIGINTSPANSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a span set is a float span set
 */
#if MEOS
  #define VALIDATE_FLOATSPANSET(ss, ret) \
    do { \
          if (! ensure_not_null((void *) (ss)) || \
              ! ensure_spanset_isof_type((ss), T_FLOATSPANSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_FLOATSPANSET(ss, ret) \
    do { \
      assert(ss); \
      assert((ss)->spansettype == T_FLOATSPANSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that a span set is a date span set
 */
#if MEOS
  #define VALIDATE_DATESPANSET(ss, ret) \
    do { \
          if (! ensure_not_null((void *) (ss)) || \
              ! ensure_spanset_isof_type((ss), T_DATESPANSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_DATESPANSET(ss, ret) \
    do { \
      assert(ss); \
      assert((ss)->spansettype == T_DATESPANSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the span set is a timestamptz span set
 */
#if MEOS
  #define VALIDATE_TSTZSPANSET(ss, ret) \
    do { \
          if (! ensure_not_null((void *) (ss)) || \
              ! ensure_spanset_isof_type(ss, T_TSTZSPANSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TSTZSPANSET(ss, ret) \
    do { \
      assert(ss); \
      assert((ss)->spansettype == T_TSTZSPANSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the span set is a number span set
 */
#if MEOS
  #define VALIDATE_NUMSPANSET(ss, ret) \
    do { \
          if (! ensure_not_null((void *) (ss)) || \
              ! ensure_numspanset_type((ss)->spansettype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_NUMSPANSET(ss, ret) \
    do { \
      assert(ss); \
      assert(numspanset_type((ss)->spansettype)); \
    } while (0)
#endif /* MEOS */

/*****************************************************************************/

/**
 * @brief Macro for ensuring that the temporal value is a temporal Boolean
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TBOOL(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TBOOL) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TBOOL(temp, ret) \
    do { \
      assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TBOOL); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the temporal value is a temporal integer
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TINT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TINT) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TINT(temp, ret) \
    do { \
      assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TINT); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the temporal value is a temporal big integer
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TBIGINT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TBIGINT) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TBIGINT(temp, ret) \
    do { \
      assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TBIGINT); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the temporal value is a temporal float
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TFLOAT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TFLOAT) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TFLOAT(temp, ret) \
    do { \
      assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TFLOAT); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the temporal value is a temporal text
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TTEXT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TTEXT) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TTEXT(temp, ret) \
    do { \
      assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TTEXT); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the temporal value is a temporal number
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TNUMBER(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_tnumber_type(((Temporal *) (temp))->temptype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TNUMBER(temp, ret) \
    do { \
      assert(temp); \
      assert(tnumber_type(((Temporal *) (temp))->temptype)); \
    } while (0)
#endif /* MEOS */

/*****************************************************************************
 * Macros for manipulating the 'flags' element where the less significant
 * bits are MGTZXIICB, where
 *   M: (GEOM) the reference geometry is stored
 *   G: coordinates are geodetic
 *   T: has T coordinate,
 *   Z: has Z coordinate
 *   X: has value or X coordinate
 *   II: interpolation, whose values are
 *   - 00: INTERP_NONE (undetermined) for TInstant
 *   - 01: DISCRETE
 *   - 10: STEP
 *   - 11: LINEAR
 *   C: continuous base type / Ordered set
 *   B: base type passed by value
 * Notice that the interpolation flags are only needed for sequence and
 * sequence set subtypes.
 *****************************************************************************/

/* The following flag is only used for Set and TInstant */
#define MEOS_FLAG_BYVAL      0x0001  // 1
/* The following flag is only used for Set */
#define MEOS_FLAG_ORDERED    0x0002  // 2
/* The following flag is only used for Temporal */
#define MEOS_FLAG_CONTINUOUS 0x0002  // 2
/* The following two interpolation flags are only used for TSequence and TSequenceSet */
#define MEOS_FLAGS_INTERP    0x000C  // 4 / 8
/* The following two flags are used for both bounding boxes and temporal types */
#define MEOS_FLAG_X          0x0010  // 16
#define MEOS_FLAG_Z          0x0020  // 32
#define MEOS_FLAG_T          0x0040  // 64
#define MEOS_FLAG_GEODETIC   0x0080  // 128
#define MEOS_FLAG_GEOM       0x0100  // 256
/* The following flag is only used for the keys of a PostgreSQL index over
 * bounding boxes: a key standing for boxes of several structures, see
 * #bbox_same_structure */
#define MEOS_FLAG_PARTS      0x0200  // 512
/* The following flag is only used for the keys of a multi-entry index over
 * bounding boxes: the key of the box of a whole value, beside the keys of the
 * boxes of its pieces, a structure of its own, see #bbox_same_structure */
#define MEOS_FLAG_WHOLE      0x0400  // 1024

#define MEOS_FLAGS_GET_BYVAL(flags)      ((bool) (((flags) & MEOS_FLAG_BYVAL)))
#define MEOS_FLAGS_GET_ORDERED(flags)    ((bool) (((flags) & MEOS_FLAG_ORDERED)>>1))
#define MEOS_FLAGS_GET_CONTINUOUS(flags) ((bool) (((flags) & MEOS_FLAG_CONTINUOUS)>>1))
#define MEOS_FLAGS_GET_X(flags)          ((bool) (((flags) & MEOS_FLAG_X)>>4))
#define MEOS_FLAGS_GET_Z(flags)          ((bool) (((flags) & MEOS_FLAG_Z)>>5))
#define MEOS_FLAGS_GET_T(flags)          ((bool) (((flags) & MEOS_FLAG_T)>>6))
#define MEOS_FLAGS_GET_GEODETIC(flags)   ((bool) (((flags) & MEOS_FLAG_GEODETIC)>>7))
#define MEOS_FLAGS_GET_GEOM(flags)       ((bool) (((flags) & MEOS_FLAG_GEOM)>>8))
#define MEOS_FLAGS_GET_PARTS(flags)      ((bool) (((flags) & MEOS_FLAG_PARTS)>>9))
#define MEOS_FLAGS_GET_WHOLE(flags)      ((bool) (((flags) & MEOS_FLAG_WHOLE)>>10))

#define MEOS_FLAGS_BYREF(flags)          ((bool) (((flags) & ! MEOS_FLAG_BYVAL)))

#define MEOS_FLAGS_SET_BYVAL(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_BYVAL) : ((flags) & ~MEOS_FLAG_BYVAL))
#define MEOS_FLAGS_SET_ORDERED(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_ORDERED) : ((flags) & ~MEOS_FLAG_ORDERED))
#define MEOS_FLAGS_SET_CONTINUOUS(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_CONTINUOUS) : ((flags) & ~MEOS_FLAG_CONTINUOUS))
#define MEOS_FLAGS_SET_X(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_X) : ((flags) & ~MEOS_FLAG_X))
#define MEOS_FLAGS_SET_Z(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_Z) : ((flags) & ~MEOS_FLAG_Z))
#define MEOS_FLAGS_SET_T(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_T) : ((flags) & ~MEOS_FLAG_T))
#define MEOS_FLAGS_SET_GEODETIC(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_GEODETIC) : ((flags) & ~MEOS_FLAG_GEODETIC))
#define MEOS_FLAGS_SET_GEOM(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_GEOM) : ((flags) & ~MEOS_FLAG_GEOM))
#define MEOS_FLAGS_SET_PARTS(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_PARTS) : ((flags) & ~MEOS_FLAG_PARTS))
#define MEOS_FLAGS_SET_WHOLE(flags, value) \
  ((flags) = (value) ? ((flags) | MEOS_FLAG_WHOLE) : ((flags) & ~MEOS_FLAG_WHOLE))

#define MEOS_FLAGS_GET_INTERP(flags) (((flags) & MEOS_FLAGS_INTERP) >> 2)
#define MEOS_FLAGS_SET_INTERP(flags, value) ((flags) = (((flags) & ~MEOS_FLAGS_INTERP) | ((value & 0x0003) << 2)))

#define MEOS_FLAGS_DISCRETE_INTERP(flags)   ((bool) (MEOS_FLAGS_GET_INTERP((flags)) == DISCRETE))
#define MEOS_FLAGS_STEP_INTERP(flags)       ((bool) (MEOS_FLAGS_GET_INTERP((flags)) == STEP))
#define MEOS_FLAGS_LINEAR_INTERP(flags)     ((bool) (MEOS_FLAGS_GET_INTERP((flags)) == LINEAR))
#define MEOS_FLAGS_STEP_LINEAR_INTERP(flags)  \
  ((bool) (MEOS_FLAGS_GET_INTERP((flags)) == STEP || MEOS_FLAGS_GET_INTERP((flags)) == LINEAR))

/*****************************************************************************
 *  Macros for speeding up access to component values
 *****************************************************************************/

/* Macros for speeding up access to component values of sets and span sets */

#if DEBUG_BUILD
extern void *SET_BBOX_PTR(const Set *s);
extern size_t *SET_OFFSETS_PTR(const Set *s);
extern Datum SET_VAL_N(const Set *s, int index);
extern const Span *SPANSET_SP_N(const SpanSet *ss, int index);
#else
/**
 * @brief Return a pointer to the bounding box of a set (if any)
 */
#define SET_BBOX_PTR(s) ( (void *)( \
  ((char *) (s)) + DOUBLE_PAD(sizeof(Set)) ) )

/**
 * @brief Return a pointer to the offsets array of a set
 */
#define SET_OFFSETS_PTR(s) ( (size_t *)( \
  ((char *) (s)) + DOUBLE_PAD(sizeof(Set)) + DOUBLE_PAD((s)->bboxsize) ) )

/**
 * @brief Return the n-th value of a set
 * @pre The argument @p index is less than the number of values in the set
 */
#define SET_VAL_N(s, index) ( (Datum) ( \
  MEOS_FLAGS_GET_BYVAL((s)->flags) ? (SET_OFFSETS_PTR(s))[index] : \
  PointerGetDatum( ((char *) (s)) + DOUBLE_PAD(sizeof(Set)) + \
    DOUBLE_PAD((s)->bboxsize) + (sizeof(size_t) * (s)->maxcount) + \
    (SET_OFFSETS_PTR(s))[index] ) ) )

/**
 * @brief Return the n-th span of a span set.
 * @pre The argument @p index is less than the number of spans in the span set
 * @note This is the macro equivalent to #spanset_span_n.
 * This function does not verify that the index is is in the correct bounds
 */
#define SPANSET_SP_N(ss, index) (const Span *) &((ss)->elems[(index)])
#endif

/*****************************************************************************/

/* Macros for speeding up access to components of temporal sequences (sets)*/

#if DEBUG_BUILD
extern size_t *TSEQUENCE_OFFSETS_PTR(const TSequence *seq);
extern const TInstant *TSEQUENCE_INST_N(const TSequence *seq, int index);
extern size_t *TSEQUENCESET_OFFSETS_PTR(const TSequenceSet *ss);
extern const TSequence *TSEQUENCESET_SEQ_N(const TSequenceSet *ss, int index);
#else
/**
 * @brief Return a pointer to the offsets array of a temporal sequence
 * @note The period component of the bbox is already declared in the struct
 */
#define TSEQUENCE_OFFSETS_PTR(seq) ( (size_t *)( \
  ((char *) &((seq)->period)) + (seq)->bboxsize ) )

/**
 * @brief Return the n-th instant of a temporal sequence.
 * @note The period component of the bbox is already declared in the struct
 * @pre The argument @p index is less than the number of instants in the
 * sequence
 */
#define TSEQUENCE_INST_N(seq, index) ( (const TInstant *)( \
  ((char *) &((seq)->period)) + (seq)->bboxsize + \
  (sizeof(size_t) * (seq)->maxcount) + (TSEQUENCE_OFFSETS_PTR(seq))[index] ) )

/**
 * @brief Return a pointer to the offsets array of a temporal sequence set
 * @note The period component of the bbox is already declared in the struct
 */
#define TSEQUENCESET_OFFSETS_PTR(ss) ( (size_t *)( \
  ((char *) &((ss)->period)) + (ss)->bboxsize ) )

/**
 * @brief Return the n-th sequence of a temporal sequence set
 * @note The period component of the bbox is already declared in the struct
 * @pre The argument @p index is less than the number of sequences in the
 * sequence set
 */
#define TSEQUENCESET_SEQ_N(ss, index) ( (const TSequence *)( \
  ((char *) &((ss)->period)) + (ss)->bboxsize + \
  (sizeof(size_t) * (ss)->maxcount) + (TSEQUENCESET_OFFSETS_PTR(ss))[index] ) )
#endif /* DEBUG_BUILD */

/*****************************************************************************/

/**
 * @brief Return the n-th id, 0-based, of an array collecting the ids an
 * in-memory index answers
 * @note Internal counterpart of #index_result_id, for a caller holding an
 * array made by #index_result_create and a position below its count
 */
#define INDEX_RESULT_ID_N(result, n) (((const int64 *) (result)->elems)[(n)])

/*****************************************************************************/

/**
 * Structure to represent skiplist elements
 */

#define SKIPLIST_MAXLEVEL 32  /**< maximum possible is 47 with current RNG */

typedef struct
{
  void *key;
  void *value;
  int height;
  int next[SKIPLIST_MAXLEVEL];
} SkipListElem;

/**
 * Structure to represent skiplists that keep the current state of an aggregation
 */
struct SkipList
{
  size_t key_size;     /**< Size in bytes of the keys */
  size_t value_size;   /**< Size in bytes of the values */
  int capacity;        /**< Maximum number of elements */
  int length;          /**< Number of elements */
  int next;            /**< Index of the next free element */
  int tail;            /**< Index of the tail element  */
  int *freed;          /**< Array of index values of deleted elements */
  int freecount;       /**< Number of deleted elements */
  int freecap;         /**< Maximum number of deleted elements */
  void *extra;         /**< Pointer to additional data needed for processing */
  size_t extrasize;    /**< Size of additional data needed for processing */
  int (*comp_fn)(void *, void *); /**< Comparison function for the elements */
  void *(*merge_fn)(void *, void *); /**< Merge function for the elements */
  SkipListElem *elems; /**< Array of elements */
};

/**
 * @brief Skiplist mode discriminator
 *
 * SKIPLIST_TEMPORAL is the mode used by every production aggregate
 * (temporal_aggfuncs.c, tgeo_aggfuncs.c, tnpoint_aggfuncs.c); elements are
 * Temporal* values and merging routes through tsequence_tagg.
 *
 * SKIPLIST_KEYVALUE is the (key, value)-pair mode used by MEOS-direct
 * streaming consumers (see meos/examples/ais_expand_skiplist.c). A value is
 * inserted either alone after a search for its key misses, or in a sorted
 * batch, whose values with a key already in the list are combined with the
 * stored ones by the merge_fn of the list, which updates the stored value in
 * place and returns it or returns a value it builds.
 */
typedef enum
{
  SKIPLIST_TEMPORAL,
  SKIPLIST_KEYVALUE
} SkipListType;

/*****************************************************************************
 * Definition of a function with one to seven Datum arguments and returning
 * a Datum
 *****************************************************************************/

typedef Datum (*datum_func1) (Datum);
typedef Datum (*datum_func2) (Datum, Datum);
typedef Datum (*datum_func3) (Datum, Datum, Datum);
typedef Datum (*datum_func4) (Datum, Datum, Datum, Datum);
typedef Datum (*datum_func5) (Datum, Datum, Datum, Datum, Datum);
typedef Datum (*datum_func6) (Datum, Datum, Datum, Datum, Datum, Datum);
typedef Datum (*datum_func7) (Datum, Datum, Datum, Datum, Datum, Datum,
  Datum);

/*****************************************************************************
 * Internal functions accessing the PostgreSQL pseudo-random number generator
 *****************************************************************************/

extern pg_prng_state *prng_get_generation_rng(void);
extern pg_prng_state *prng_get_aggregation_rng(void);

extern double meos_random_double(pg_prng_state *rng);
extern double meos_random_exponential(pg_prng_state *rng, double mean);
extern uint32 meos_random_binomial20_half(pg_prng_state *rng);

/*****************************************************************************
 * Generic type functions
 *****************************************************************************/

extern bool basetype_in(const char *str, MeosType basetype, bool end,
  Datum *result);
extern Datum datum_ceil(Datum d);
extern Datum datum_degrees(Datum d, Datum normalize);
extern Datum datum_float_round(Datum value, Datum size);
extern Datum datum_floor(Datum d);
extern uint32 datum_hash(Datum d, MeosType basetype);
extern uint64 datum_hash_extended(Datum d, MeosType basetype, uint64 seed);
extern Datum datum_radians(Datum d);
extern void floatspan_round_set(const Span *s, int maxdd, Span *result);

/*****************************************************************************
 * Functions for set and span types
 *****************************************************************************/

/* Input and output functions for set and span types */

extern Set *set_in(const char *str, MeosType settype);
extern Span *span_in(const char *str, MeosType spantype);
extern SpanSet *spanset_in(const char *str, MeosType spantype);

/*****************************************************************************/

/* Constructor functions for set and span types */

extern Set *set_make(const Datum *values, int count, MeosType basetype, bool order);
extern Set *set_make_exp(const Datum *values, int count, int maxcount, MeosType basetype, bool order);
extern Set *set_make_free(Datum *values, int count, MeosType basetype, bool order);
extern Span *span_make(Datum lower, Datum upper, bool lower_inc, bool upper_inc, MeosType basetype);
extern void span_set(Datum lower, Datum upper, bool lower_inc, bool upper_inc, MeosType basetype, MeosType spantype, Span *s);
extern SpanSet *spanset_make_exp(Span *spans, int count, int maxcount, bool normalize, bool order);
extern SpanSet *spanset_make_free(Span *spans, int count, bool normalize, bool order);

/* Comparison functions for set and span types */

extern uint8 *set_sortkey_intl(const Set *s, size_t *size);
extern uint8 *span_sortkey_intl(const Span *s, size_t *size);
extern uint8 *spanset_sortkey_intl(const SpanSet *ss, size_t *size);

/*****************************************************************************/

/* Conversion functions for set and span types */

extern Span *set_span(const Set *s);
extern SpanSet *set_spanset(const Set *s);
extern void value_set_span(Datum value, MeosType basetype, Span *s);
extern Set *value_set(Datum d, MeosType basetype);
extern Span *value_span(Datum d, MeosType basetype);
extern SpanSet *value_spanset(Datum d, MeosType basetype);

/*****************************************************************************/

/* Accessor functions for set and span types */

extern Datum numspan_width(const Span *s);
extern Datum numspanset_width(const SpanSet *ss, bool boundspan);
extern Datum set_end_value(const Set *s);
extern void set_set_subspan(const Set *s, int minidx, int maxidx, Span *result);
extern void set_set_span(const Set *s, Span *result);
extern Datum set_start_value(const Set *s);
extern bool set_value_n(const Set *s, int n, Datum *result);
extern Datum *set_vals(const Set *s);
extern Datum *set_values(const Set *s, int *count);
extern Datum spanset_lower(const SpanSet *ss);
extern const Span **spanset_sps(const SpanSet *ss, int *count);
extern Datum spanset_upper(const SpanSet *ss);

/*****************************************************************************/

/* Transformation functions for set and span types */

extern void datespan_set_tstzspan(const Span *s1, Span *s2);
extern void bigintspan_set_floatspan(const Span *s1, Span *s2);
extern void bigintspan_set_intspan(const Span *s1, Span *s2);
extern void floatspan_set_bigintspan(const Span *s1, Span *s2);
extern void floatspan_set_intspan(const Span *s1, Span *s2);
extern void intspan_set_bigintspan(const Span *s1, Span *s2);
extern void intspan_set_floatspan(const Span *s1, Span *s2);
extern Set *numset_shift_scale(const Set *s, Datum shift, Datum width, bool hasshift, bool haswidth);
extern Set *tstzset_shift_scale_intl(const Set *s, const Interval *shift, const Interval *duration);
extern Span *numspan_expand(const Span *s, Datum value);
extern Span *numspan_shift_scale(const Span *s, Datum shift, Datum width, bool hasshift, bool haswidth);
extern Span *tstzspan_shift_scale_intl(const Span *s, const Interval *shift, const Interval *duration);
extern SpanSet *numspanset_shift_scale(const SpanSet *ss, Datum shift, Datum width, bool hasshift, bool haswidth);
extern SpanSet *tstzspanset_shift_scale_intl(const SpanSet *ss, const Interval *shift, const Interval *duration);
extern Set *set_compact(const Set *s);
extern void span_expand(const Span *s1, Span *s2);
extern Span *super_union_span_span(const Span *s1, const Span *s2);
extern SpanSet *spanset_compact(const SpanSet *ss);
extern TBox *tbox_expand_value(const TBox *bbox, Datum value, MeosType basetyp);
extern Set *textcat_textset_text_common(const Set *s, const text *txt, bool invert);
extern void tstzspan_set_datespan(const Span *s1, Span *s2);

/*****************************************************************************
 * Comparison functions for set and span types
 *****************************************************************************/


/*****************************************************************************
 * Bounding box functions for set and span types
 *****************************************************************************/

/* Topological functions for set and span types */

extern bool adjacent_span_value(const Span *s, Datum value);
extern bool adjacent_spanset_value(const SpanSet *ss, Datum value);
extern bool adjacent_value_spanset(Datum value, const SpanSet *ss);
extern bool contained_value_set(Datum value, const Set *s);
extern bool contained_value_span(Datum value, const Span *s);
extern bool contained_value_spanset(Datum value, const SpanSet *ss);
extern bool contains_set_value(const Set *s, Datum value);
extern bool contains_span_value(const Span *s, Datum value);
extern bool contains_spanset_value(const SpanSet *ss, Datum value);

/*****************************************************************************/

/* Position functions for set and span types */

extern bool left_set_value(const Set *s, Datum value);
extern bool left_span_value(const Span *s, Datum value);
extern bool left_spanset_value(const SpanSet *ss, Datum value);
extern bool left_value_set(Datum value, const Set *s);
extern bool left_value_span(Datum value, const Span *s);
extern bool left_value_spanset(Datum value, const SpanSet *ss);
extern bool overleft_set_value(const Set *s, Datum value);
extern bool overleft_span_value(const Span *s, Datum value);
extern bool overleft_spanset_value(const SpanSet *ss, Datum value);
extern bool overleft_value_set(Datum value, const Set *s);
extern bool overleft_value_span(Datum value, const Span *s);
extern bool overleft_value_spanset(Datum value, const SpanSet *ss);
extern bool overright_set_value(const Set *s, Datum value);
extern bool overright_span_value(const Span *s, Datum value);
extern bool overright_spanset_value(const SpanSet *ss, Datum value);
extern bool overright_value_set(Datum value, const Set *s);
extern bool overright_value_span(Datum value, const Span *s);
extern bool overright_value_spanset(Datum value, const SpanSet *ss);
extern bool right_value_set(Datum value, const Set *s);
extern bool right_set_value(const Set *s, Datum value);
extern bool right_value_span(Datum value, const Span *s);
extern bool right_value_spanset(Datum value, const SpanSet *ss);
extern bool right_span_value(const Span *s, Datum value);
extern bool right_spanset_value(const SpanSet *ss, Datum value);

/*****************************************************************************/

/* Functions on generic bounding boxes of temporal types */

extern bool bbox_type(MeosType bboxtype);
extern size_t bbox_get_size(MeosType bboxtype);
extern int bbox_max_dims(MeosType bboxtype);
extern bool temporal_bbox_eq(const void *box1, const void *box2,
  MeosType temptype);
extern int temporal_bbox_cmp(const void *box1, const void *box2,
  MeosType temptype);
extern bool ensure_bbox_temporal_compatible(MeosType bboxtype,
  const Temporal *temp);
extern bool ensure_same_index_bboxtype(MeosType bboxtype1, MeosType bboxtype2);
extern bool ensure_index_spans_type(MeosType bboxtype, const Span *spans,
  int count);
extern bool ensure_index_join_op(IndexSearchOp op);
extern bool bbox_same_structure(MeosType bboxtype, const void *box1,
  const void *box2);
extern bool ensure_index_op(MeosType bboxtype, IndexSearchOp op);
extern bool index_op_is_valid(MeosType bboxtype, IndexSearchOp op,
  const void *bbox, const void *query);
extern bool index_op_apply(MeosType bboxtype, IndexSearchOp op,
  const void *bbox, const void *query);
extern void index_query_project(MeosType bboxtype, const void *query,
  const void *bbox, void *result);
extern bool index_distance_is_valid(MeosType bboxtype, const void *bbox,
  const void *query);
extern double index_distance_apply(MeosType bboxtype, const void *bbox,
  const void *query);
extern bool ensure_index_result(const MeosArray *result);
extern RTree *rtree_create(MeosType bboxtype);
extern SPTree *sptree_create(MeosType bboxtype, SPTreeKind kind);
extern int rtree_search_intl(const RTree *rtree, IndexSearchOp op, const void *query, MeosArray *result);
extern int sptree_search_intl(const SPTree *sptree, IndexSearchOp op, const void *query, MeosArray *result);
extern bool rtree_insert(RTree *rtree, void *bbox, int64 id);
extern bool rtree_load(RTree *rtree, const void *boxes, const int64 *ids, int count);
extern int rtree_search(const RTree *rtree, IndexSearchOp op, const void *query, MeosArray *result);
extern RTreeNNCursor *rtree_nn_cursor_open(const RTree *rtree, const void *query);
extern bool sptree_insert(SPTree *sptree, void *bbox, int64 id);
extern bool sptree_load(SPTree *sptree, const void *boxes, const int64 *ids, int count);
extern int sptree_search(const SPTree *sptree, IndexSearchOp op, const void *query, MeosArray *result);
extern SPNNCursor *sptree_nn_cursor_open(const SPTree *sptree, const void *query);
extern void *bbox_temporal_split_boxes(MeosType bboxtype, size_t boxsize,
  const Temporal *temp, int maxboxes, int *count);

/*****************************************************************************/

/* Bounding box operators for span types */

extern bool span_contains(const Span *s1, const Span *s2);
extern bool span_contained(const Span *s1, const Span *s2);
extern bool span_overlaps(const Span *s1, const Span *s2);
extern bool span_same(const Span *s1, const Span *s2);
extern bool span_adjacent(const Span *s1, const Span *s2);
extern bool span_contiguous(const Span *s1, const Span *s2);
extern bool span_left(const Span *s1, const Span *s2);
extern bool span_left_gap(const Span *s1, const Span *s2);
extern bool span_right(const Span *s1, const Span *s2);
extern bool span_overleft(const Span *s1, const Span *s2);
extern bool span_overright(const Span *s1, const Span *s2);

/*****************************************************************************/

/* Set functions for set and span types */

extern void bbox_union_span_span(const Span *s1, const Span *s2, Span *result);
extern bool inter_span_span(const Span *s1, const Span *s2, Span *result);
extern Set *intersection_set_value(const Set *s, Datum value);
extern Span *intersection_span_value(const Span *s, Datum value);
extern SpanSet *intersection_spanset_value(const SpanSet *ss, Datum value);
extern Set *intersection_value_set(Datum value, const Set *s);
extern Span *intersection_value_span(Datum value, const Span *s);
extern SpanSet *intersection_value_spanset(Datum value, const SpanSet *ss);
extern int mi_span_span(const Span *s1, const Span *s2, Span *result);
extern Set *minus_set_value(const Set *s, Datum value);
extern SpanSet *minus_span_value(const Span *s, Datum value);
extern SpanSet *minus_spanset_value(const SpanSet *ss, Datum value);
extern Set *minus_value_set(Datum value, const Set *s);
extern SpanSet *minus_value_span(Datum value, const Span *s);
extern SpanSet *minus_value_spanset(Datum value, const SpanSet *ss);
extern Set *union_set_value(const Set *s, Datum value);
extern SpanSet *union_span_value(const Span *s, Datum value);
extern SpanSet *union_spanset_value(const SpanSet *ss, Datum value);
extern Set *union_value_set(Datum value, const Set *s);
extern SpanSet *union_value_span(Datum value, const Span *s);
extern SpanSet *union_value_spanset(Datum value, const SpanSet *ss);

/*****************************************************************************/

/* Distance functions for set and span types */

extern Datum distance_set_set(const Set *s1, const Set *s2);
extern Datum distance_set_span(const Set *set, const Span *s);
extern Datum distance_set_spanset(const Set *set, const SpanSet *ss);
extern Datum distance_set_value(const Set *s, Datum value);
extern Datum distance_span_span(const Span *s1, const Span *s2);
extern Datum distance_span_value(const Span *s, Datum value);
extern Datum distance_spanset_span(const SpanSet *ss, const Span *s);
extern Datum distance_spanset_spanset(const SpanSet *ss1, const SpanSet *ss2);
extern Datum distance_spanset_value(const SpanSet *ss, Datum value);
extern Datum distance_value_value(Datum l, Datum r, MeosType basetype);

/*****************************************************************************/

/* Aggregate functions for set and span types */

extern Span *spanbase_extent_transfn(Span *state, Datum value, MeosType basetype);
extern Set *value_union_transfn(Set *state, Datum value, MeosType basetype);

/******************************************************************************
 * Functions for box types
 *****************************************************************************/

/* Constructor functions for box types */

extern TBox *number_tstzspan_to_tbox(Datum d, MeosType basetype, const Span *s);
extern TBox *number_timestamptz_to_tbox(Datum d, MeosType basetype, TimestampTz t);
extern void tbox_set(const Span *s, const Span *p, TBox *bbox);

/*****************************************************************************/

/* Conversion functions for box types */

extern void float_set_tbox(double d, TBox *bbox);
extern void int_set_tbox(int i, TBox *bbox);
extern void number_set_tbox(Datum d, MeosType basetype, TBox *bbox);
extern TBox *number_tbox(Datum value, MeosType basetype);
extern void numset_set_tbox(const Set *s, TBox *bbox);
extern void numspan_set_tbox(const Span *span, TBox *bbox);
extern void timestamptz_set_tbox(TimestampTz t, TBox *bbox);
extern void tstzset_set_tbox(const Set *s, TBox *bbox);
extern void tstzspan_set_tbox(const Span *s, TBox *bbox);
extern void tstzspanset_set_tbox(const SpanSet *ss, TBox *bbox);

/*****************************************************************************/

/* Accessor functions for box types */


/*****************************************************************************/

/* Transformation functions for box types */

extern TBox *tbox_shift_scale_time_intl(const TBox *bbox, const Interval *shift, const Interval *duration);
extern TBox *tbox_shift_scale_value(const TBox *bbox, Datum shift, Datum width, bool hasshift, bool haswidth);
extern void tbox_expand(const TBox *box1, TBox *box2);

/*****************************************************************************/

/*****************************************************************************/

/* Bounding box operators for temporal box types */

extern bool tbox_contains(const TBox *box1, const TBox *box2);
extern bool tbox_contained(const TBox *box1, const TBox *box2);
extern bool tbox_overlaps(const TBox *box1, const TBox *box2);
extern bool tbox_same(const TBox *box1, const TBox *box2);
extern bool tbox_adjacent(const TBox *box1, const TBox *box2);
extern bool tbox_contiguous(const TBox *box1, const TBox *box2);
extern bool tbox_left(const TBox *box1, const TBox *box2);
extern bool tbox_right(const TBox *box1, const TBox *box2);
extern bool tbox_overleft(const TBox *box1, const TBox *box2);
extern bool tbox_overright(const TBox *box1, const TBox *box2);
extern bool tbox_before(const TBox *box1, const TBox *box2);
extern bool tbox_after(const TBox *box1, const TBox *box2);
extern bool tbox_overbefore(const TBox *box1, const TBox *box2);
extern bool tbox_overafter(const TBox *box1, const TBox *box2);

/*****************************************************************************/

/* Set functions for box types */

extern bool inter_tbox_tbox(const TBox *box1, const TBox *box2, TBox *result);

/* Comparison functions for box types */

extern uint8 *tbox_sortkey_intl(const TBox *bbox, size_t *size);

/*****************************************************************************
 * Functions for temporal types
 *****************************************************************************/

/* Input and output functions for temporal types */

extern TInstant *tboolinst_from_mfjson(json_object *mfjson);
extern TInstant *tboolinst_in(const char *str);
extern TSequence *tboolseq_from_mfjson(json_object *mfjson);
extern TSequence *tboolseq_in(const char *str, interpType interp);
extern TSequenceSet *tboolseqset_from_mfjson(json_object *mfjson);
extern TSequenceSet *tboolseqset_in(const char *str);
extern Temporal *temporal_in(const char *str, MeosType temptype);
extern TInstant *tfloatinst_from_mfjson(json_object *mfjson);
extern TInstant *tfloatinst_in(const char *str);
extern TSequence *tfloatseq_from_mfjson(json_object *mfjson, interpType interp);
extern TSequence *tfloatseq_in(const char *str, interpType interp);
extern TSequenceSet *tfloatseqset_from_mfjson(json_object *mfjson, interpType interp);
extern TSequenceSet *tfloatseqset_in(const char *str);
extern TInstant *tinstant_from_mfjson(json_object *mfjson, bool spatial, int32 srid, MeosType temptype);
extern TInstant *tinstant_in(const char *str, MeosType temptype);
extern char *tinstant_out(const TInstant *inst, int maxdd, size_t *size_out);
extern TInstant *tbigintinst_from_mfjson(json_object *mfjson);
extern TInstant *tbigintinst_in(const char *str);
extern TSequence *tbigintseq_from_mfjson(json_object *mfjson);
extern TSequence *tbigintseq_in(const char *str, interpType interp);
extern TSequenceSet *tbigintseqset_from_mfjson(json_object *mfjson);
extern TSequenceSet *tbigintseqset_in(const char *str);
extern TInstant *tintinst_from_mfjson(json_object *mfjson);
extern TInstant *tintinst_in(const char *str);
extern TSequence *tintseq_from_mfjson(json_object *mfjson);
extern TSequence *tintseq_in(const char *str, interpType interp);
extern TSequenceSet *tintseqset_from_mfjson(json_object *mfjson);
extern TSequenceSet *tintseqset_in(const char *str);
extern TSequence *tsequence_from_mfjson(json_object *mfjson, bool spatial, int32 srid, MeosType temptype, interpType interp);
extern TSequence *tsequence_in(const char *str, MeosType temptype, interpType interp);
extern char *tsequence_out(const TSequence *seq, int maxdd, size_t *size_out);
extern TSequenceSet *tsequenceset_from_mfjson(json_object *mfjson, bool spatial, int32 srid, MeosType temptype, interpType interp);
extern TSequenceSet *tsequenceset_in(const char *str, MeosType temptype, interpType interp);
extern char *tsequenceset_out(const TSequenceSet *ss, int maxdd, size_t *size_out);
extern TInstant *ttextinst_from_mfjson(json_object *mfjson);
extern TInstant *ttextinst_in(const char *str);
extern TSequence *ttextseq_from_mfjson(json_object *mfjson);
extern TSequence *ttextseq_in(const char *str, interpType interp);
extern TSequenceSet *ttextseqset_from_mfjson(json_object *mfjson);
extern TSequenceSet *ttextseqset_in(const char *str);
extern TInstant *tjsonbinst_from_mfjson(json_object *mfjson);
extern TSequence *tjsonbseq_from_mfjson(json_object *mfjson);
extern TSequenceSet *tjsonbseqset_from_mfjson(json_object *mfjson);
extern Temporal *temporal_from_mfjson(const char *mfjson, MeosType temptype);

/*****************************************************************************/

/* Constructor functions for temporal types */

extern Temporal *temporal_from_base_temp(Datum value, MeosType temptype, const Temporal *temp);
extern TInstant *tinstant_copy(const TInstant *inst);
extern TInstant *tinstant_make(Datum value, MeosType temptype, TimestampTz t);
extern TInstant *tinstant_make_intl(Datum value, MeosType temptype, TimestampTz t);
extern TInstant *tinstant_make_free(Datum value, MeosType temptype, TimestampTz t);
extern TSequence *tsequence_copy(const TSequence *seq);
extern TSequence *tsequence_derivative(const TSequence *seq, bool spheroid);
extern TSequence *tsequence_from_base_temp(Datum value, MeosType temptype, const TSequence *seq);
extern TSequence *tsequence_from_base_tstzset(Datum value, MeosType temptype, const Set *s);
extern TSequence *tsequence_from_base_tstzspan(Datum value, MeosType temptype, const Span *s, interpType interp);
extern TSequence *tsequence_make_exp(TInstant **instants, int count, int maxcount, bool lower_inc, bool upper_inc, interpType interp, bool normalize);
extern TSequence *tsequence_make_free(TInstant **instants, int count, bool lower_inc, bool upper_inc, interpType interp, bool normalize);
extern TSequenceSet *tsequenceset_copy(const TSequenceSet *ss);
extern TSequenceSet *tsequenceset_derivative(const TSequenceSet *ss, bool spheroid);
extern TSequenceSet *tseqsetarr_to_tseqset(TSequenceSet **seqsets, int count, int totalseqs);
extern TSequenceSet *tsequenceset_from_base_temp(Datum value, MeosType temptype, const TSequenceSet *ss);
extern TSequenceSet *tsequenceset_from_base_tstzspanset(Datum value, MeosType temptype, const SpanSet *ss, interpType interp);
extern TSequenceSet *tsequenceset_make_exp(TSequence **sequences, int count, int maxcount, bool normalize);
extern TSequenceSet *tsequenceset_make_free(TSequence **sequences, int count, bool normalize);

/*****************************************************************************/

/* Conversion functions for temporal types */

extern void temporal_set_tstzspan(const Temporal *temp, Span *s);
extern void tinstant_set_tstzspan(const TInstant *inst, Span *s);
extern void tnumber_set_tbox(const Temporal *temp, TBox *bbox);
extern void tnumberinst_set_tbox(const TInstant *inst, TBox *bbox);
extern void tnumberseq_set_tbox(const TSequence *seq, TBox *bbox);
extern void tnumberseqset_set_tbox(const TSequenceSet *ss, TBox *bbox);
extern void tsequence_set_tstzspan(const TSequence *seq, Span *s);
extern void tsequenceset_set_tstzspan(const TSequenceSet *ss, Span *s);
extern Span *tinstant_spans(const TInstant *inst);
extern Span *tsequence_spans(const TSequence *seq, int *count);
extern Span *tsequenceset_spans(const TSequenceSet *ss, int *count);
extern Span *tsequence_split_n_spans(const TSequence *seq, int span_count, int *count);
extern Span *tsequenceset_split_n_spans(const TSequenceSet *ss, int span_count, int *count);
extern Span *tsequence_split_each_n_spans(const TSequence *seq, int elem_count, int *count);
extern Span *tsequenceset_split_each_n_spans(const TSequenceSet *ss, int elem_count, int *count);
extern TBox *tnumberinst_tboxes(const TInstant *inst);
extern TBox *tnumberseq_tboxes(const TSequence *seq, int *count);
extern TBox *tnumberseqset_tboxes(const TSequenceSet *ss, int *count);
extern TBox *tnumberseq_split_n_tboxes(const TSequence *seq, int box_count, int *count);
extern TBox *tnumberseqset_split_n_tboxes(const TSequenceSet *ss, int box_count, int *count);
extern TBox *tnumberseq_split_each_n_tboxes(const TSequence *seq, int elem_count, int *count);
extern TBox *tnumberseqset_split_each_n_tboxes(const TSequenceSet *ss, int elem_count, int *count);
extern Span *temporal_spans_intl(const Temporal *temp, int *count);
extern Span *temporal_split_n_spans_intl(const Temporal *temp, int span_count, int *count);
extern Span *temporal_split_each_n_spans_intl(const Temporal *temp, int elem_count, int *count);
extern Span *temporal_merge_n_spans_intl(const Temporal *temp, int span_count, int *count);
extern Span *temporal_merge_each_n_spans_intl(const Temporal *temp, int elem_count, int *count);
extern Span *temporal_merge_query_spans_intl(const Temporal *temp, const Span *query, int *count);
extern TBox *tnumber_tboxes_intl(const Temporal *temp, int *count);
extern TBox *tnumber_split_n_tboxes_intl(const Temporal *temp, int box_count, int *count);
extern TBox *tnumber_split_each_n_tboxes_intl(const Temporal *temp, int elem_count, int *count);
extern TBox *tnumber_merge_n_tboxes_intl(const Temporal *temp, int box_count, int *count);
extern TBox *tnumber_merge_each_n_tboxes_intl(const Temporal *temp, int elem_count, int *count);
extern TBox *tnumber_merge_query_tboxes_intl(const Temporal *temp, const TBox *query, int *count);

/*****************************************************************************/

/* Accessor functions for temporal types */

extern const TInstant *temporal_end_inst(const Temporal *temp);
extern Datum temporal_end_value(const Temporal *temp);
extern const TInstant *temporal_inst_n(const Temporal *temp, int n);
extern const TInstant **temporal_insts_p(const Temporal *temp, int *count);
extern const TInstant *temporal_max_inst_p(const Temporal *temp);
extern Datum temporal_max_value(const Temporal *temp);
extern const TInstant *temporal_min_inst_p(const Temporal *temp);
extern Datum temporal_min_value(const Temporal *temp);
extern const TSequence **temporal_sequences_p(const Temporal *temp, int *count);
extern void temporal_set_bbox(const Temporal *temp, void *bbox);
extern const TInstant *temporal_start_inst(const Temporal *temp);
extern Datum temporal_start_value(const Temporal *temp);
extern Datum *temporal_values_p(const Temporal *temp, int *count);
extern bool temporal_value_n(const Temporal *temp, int n, Datum *result);
extern Datum *temporal_values(const Temporal *temp, int *count);
extern uint32 tinstant_hash(const TInstant *inst);
extern uint64 tinstant_hash_extended(const TInstant *inst, uint64 seed);
extern const TInstant **tinstant_insts(const TInstant *inst, int *count);
extern void tinstant_set_bbox(const TInstant *inst, void *bbox);
extern SpanSet *tinstant_time(const TInstant *inst);
extern TimestampTz *tinstant_timestamps(const TInstant *inst, int *count);
extern Datum tinstant_value_p(const TInstant *inst);
extern Datum tinstant_value(const TInstant *inst);
extern bool tinstant_value_at_timestamptz(const TInstant *inst, TimestampTz t, Datum *result);
extern Datum *tinstant_values_p(const TInstant *inst, int *count);
extern void tnumber_set_span(const Temporal *temp, Span *s);
extern SpanSet *tnumberinst_valuespans(const TInstant *inst);
extern double tnumberseq_avg_val(const TSequence *seq);
extern SpanSet *tnumberseq_valuespans(const TSequence *seq);
extern double tnumberseqset_avg_val(const TSequenceSet *ss);
extern SpanSet *tnumberseqset_valuespans(const TSequenceSet *ss);
extern Interval *tsequence_duration(const TSequence *seq);
extern TimestampTz tsequence_end_timestamptz(const TSequence *seq);
extern uint32 tsequence_hash(const TSequence *seq);
extern uint64 tsequence_hash_extended(const TSequence *seq, uint64 seed);
extern const TInstant **tsequence_insts_p(const TSequence *seq, int *count);
extern const TInstant *tsequence_max_inst_p(const TSequence *seq);
extern Datum tsequence_max_val(const TSequence *seq);
extern const TInstant *tsequence_min_inst_p(const TSequence *seq);
extern Datum tsequence_min_val(const TSequence *seq);
extern TSequence **tsequence_segments(const TSequence *seq, int *count);
extern const TSequence **tsequence_seqs(const TSequence *seq, int *count);
extern TimestampTz tsequence_start_timestamptz(const TSequence *seq);
extern SpanSet *tsequence_time(const TSequence *seq);
extern TimestampTz *tsequence_timestamps(const TSequence *seq, int *count);
extern bool tsequence_value_at_timestamptz(const TSequence *seq, TimestampTz t, bool strict, Datum *result);
extern Datum *tsequence_values_p(const TSequence *seq, int *count);
extern Interval *tsequenceset_duration(const TSequenceSet *ss, bool boundspan);
extern TimestampTz tsequenceset_end_timestamptz(const TSequenceSet *ss);
extern uint32 tsequenceset_hash(const TSequenceSet *ss);
extern uint64 tsequenceset_hash_extended(const TSequenceSet *ss, uint64 seed);
extern const TInstant *tsequenceset_inst_n(const TSequenceSet *ss, int n);
extern const TInstant **tsequenceset_insts_p(const TSequenceSet *ss, int *count);
extern const TInstant *tsequenceset_max_inst_p(const TSequenceSet *ss);
extern Datum tsequenceset_max_val(const TSequenceSet *ss);
extern const TInstant *tsequenceset_min_inst_p(const TSequenceSet *ss);
extern Datum tsequenceset_min_val(const TSequenceSet *ss);
extern int tsequenceset_num_instants(const TSequenceSet *ss);
extern int tsequenceset_num_timestamps(const TSequenceSet *ss);
extern TSequence **tsequenceset_segments(const TSequenceSet *ss, int *count);
extern const TSequence **tsequenceset_sequences_p(const TSequenceSet *ss);
extern TimestampTz tsequenceset_start_timestamptz(const TSequenceSet *ss);
extern SpanSet *tsequenceset_time(const TSequenceSet *ss);
extern bool tsequenceset_timestamptz_n(const TSequenceSet *ss, int n, TimestampTz *result);
extern TimestampTz *tsequenceset_timestamps(const TSequenceSet *ss, int *count);
extern bool tsequenceset_value_at_timestamptz(const TSequenceSet *ss, TimestampTz t, bool strict, Datum *result);
extern bool tsequenceset_value_n(const TSequenceSet *ss, int n, Datum *result);
extern bool tsequenceset_value_n_p(const TSequenceSet *ss, int n, Datum *result);
extern Datum *tsequenceset_values_p(const TSequenceSet *ss, int *count);

/*****************************************************************************/

/* Transformation functions for temporal types */

extern void temporal_restart(Temporal *temp, int count);
extern TSequence *temporal_tsequence(const Temporal *temp, interpType interp);
extern TSequenceSet *temporal_tsequenceset(const Temporal *temp, interpType interp);
extern SpanSet **temporal_unnest(const Temporal *temp, Datum **values, int *count);
extern TInstant *tinstant_shift_time(const TInstant *inst, const Interval *interv);
extern TSequence *tinstant_as_tsequence(const TInstant *inst, interpType interp);
extern TSequence *tinstant_to_tsequence_free(TInstant *inst, interpType interp);
extern TSequenceSet *tinstant_as_tsequenceset(const TInstant *inst, interpType interp);
extern Temporal *temporal_shift_scale_time_intl(const Temporal *temp, const Interval *shift, const Interval *duration);
extern Temporal *tnumber_shift_scale_value(const Temporal *temp, Datum shift, Datum width, bool hasshift, bool haswidth);
extern TInstant *tnumberinst_shift_value(const TInstant *inst, Datum shift);
extern TSequence *tnumberseq_shift_scale_value(const TSequence *seq, Datum shift, Datum width, bool hasshift, bool haswidth);
extern TSequenceSet *tnumberseqset_shift_scale_value(const TSequenceSet *ss, Datum start, Datum width, bool hasshift, bool haswidth);
extern void tsequence_restart(TSequence *seq, int count);
extern Temporal *tsequence_set_interp(const TSequence *seq, interpType interp);
extern TSequence *tsequence_shift_scale_time(const TSequence *seq, const Interval *shift, const Interval *duration);
extern TSequence *tsequence_subseq(const TSequence *seq, int origin, int to, bool lower_inc, bool upper_inc);
extern TInstant *tsequence_as_tinstant(const TSequence *seq);
extern TSequenceSet *tsequence_as_tsequenceset(const TSequence *seq);
extern TSequenceSet *tsequence_to_tsequenceset_free(TSequence *seq);
extern TSequenceSet *tsequence_to_tsequenceset_interp(const TSequence *seq, interpType interp);
extern void tsequenceset_restart(TSequenceSet *ss, int count);
extern Temporal *tsequenceset_set_interp(const TSequenceSet *ss, interpType interp);
extern TSequenceSet *tsequenceset_shift_scale_time(const TSequenceSet *ss, const Interval *start, const Interval *duration);
extern TSequence *tsequenceset_to_discrete(const TSequenceSet *ss);
extern TSequenceSet *tsequenceset_to_linear(const TSequenceSet *ss);
extern TSequenceSet *tsequenceset_to_step(const TSequenceSet *ss);
extern TInstant *tsequenceset_as_tinstant(const TSequenceSet *ss);
extern TSequence *tsequenceset_as_tsequence(const TSequenceSet *ss);

/*****************************************************************************/

/* Modification functions for temporal types */

extern Temporal *tinstant_merge(const TInstant *inst1, const TInstant *inst2);
extern Temporal *tinstant_merge_array(TInstant **instants, int count);
extern Temporal *tsequence_append_tinstant(TSequence *seq, const TInstant *inst, double maxdist, const Interval *maxt, bool expand);
extern Temporal *tsequence_append_tsequence(const TSequence *seq1, const TSequence *seq2, bool expand);
extern Temporal *tsequence_delete_timestamptz(const TSequence *seq, TimestampTz t, bool connect);
extern Temporal *tsequence_delete_tstzset(const TSequence *seq, const Set *s, bool connect);
extern Temporal *tsequence_delete_tstzspan(const TSequence *seq, const Span *s, bool connect);
extern Temporal *tsequence_delete_tstzspanset(const TSequence *seq, const SpanSet *ss, bool connect);
extern Temporal *tsequence_insert(const TSequence *seq1, const TSequence *seq2, bool connect);
extern Temporal *tsequence_merge(const TSequence *seq1, const TSequence *seq2);
extern Temporal *tsequence_merge_array(TSequence **sequences, int count);
extern TSequenceSet *tsequenceset_append_tinstant(TSequenceSet *ss, const TInstant *inst, double maxdist, const Interval *maxt, bool expand);
extern TSequenceSet *tsequenceset_append_tsequence(TSequenceSet *ss, const TSequence *seq, bool expand);
extern TSequenceSet *tsequenceset_delete_timestamptz(const TSequenceSet *ss, TimestampTz t);
extern TSequenceSet *tsequenceset_delete_tstzset(const TSequenceSet *ss, const Set *s);
extern TSequenceSet *tsequenceset_delete_tstzspan(const TSequenceSet *ss, const Span *s);
extern TSequenceSet *tsequenceset_delete_tstzspanset(const TSequenceSet *ss, const SpanSet *ps);
extern TSequenceSet *tsequenceset_insert(const TSequenceSet *ss1, const TSequenceSet *ss2);
extern TSequenceSet *tsequenceset_merge(const TSequenceSet *ss1, const TSequenceSet *ss2);
extern TSequenceSet *tsequenceset_merge_array(TSequenceSet **seqsets, int count);

/*****************************************************************************/

/* Bounding box functions for temporal types */

extern void tsequence_expand_bbox(TSequence *seq, const TInstant *inst);
extern void tsequence_set_bbox(const TSequence *seq, void *bbox);
extern void tsequenceset_expand_bbox(TSequenceSet *ss, const TSequence *seq);
extern void tsequenceset_set_bbox(const TSequenceSet *ss, void *bbox);

/*****************************************************************************/

/* Restriction functions for temporal types */

extern TSequence *tcontseq_after_timestamptz(const TSequence *seq, TimestampTz t, bool strict);
extern TSequence *tcontseq_before_timestamptz(const TSequence *seq, TimestampTz t, bool strict);
extern TSequenceSet *tcontseq_restrict_minmax(const TSequence *seq, bool min, bool atfunc);
extern TSequence *tdiscseq_after_timestamptz(const TSequence *seq, TimestampTz t, bool strict);
extern TSequence *tdiscseq_before_timestamptz(const TSequence *seq, TimestampTz t, bool strict);
extern TSequence *tdiscseq_restrict_minmax(const TSequence *seq, bool min, bool atfunc);
extern bool temporal_bbox_restrict_set(const Temporal *temp, const Set *set);
extern Temporal *temporal_restrict_minmax(const Temporal *temp, bool min, bool atfunc);
extern Temporal *temporal_restrict_timestamptz(const Temporal *temp, TimestampTz t, bool atfunc);
extern Temporal *temporal_restrict_tstzset(const Temporal *temp, const Set *s, bool atfunc);
extern Temporal *temporal_restrict_tstzspan(const Temporal *temp, const Span *s, bool atfunc);
extern Temporal *temporal_restrict_tstzspanset(const Temporal *temp, const SpanSet *ss, bool atfunc);
extern Temporal *temporal_restrict_value(const Temporal *temp, Datum value, bool atfunc);
extern Temporal *temporal_restrict_values(const Temporal *temp, const Set *set, bool atfunc);
extern bool temporal_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict, Datum *result);
extern TInstant *tinstant_after_timestamptz(const TInstant *inst, TimestampTz t, bool strict);
extern TInstant *tinstant_before_timestamptz(const TInstant *inst, TimestampTz t, bool strict);
extern TInstant *tinstant_restrict_tstzspan(const TInstant *inst, const Span *period, bool atfunc);
extern TInstant *tinstant_restrict_tstzspanset(const TInstant *inst, const SpanSet *ss, bool atfunc);
extern TInstant *tinstant_restrict_timestamptz(const TInstant *inst, TimestampTz t, bool atfunc);
extern TInstant *tinstant_restrict_tstzset(const TInstant *inst, const Set *s, bool atfunc);
extern TInstant *tinstant_restrict_value(const TInstant *inst, Datum value, bool atfunc);
extern TInstant *tinstant_restrict_values(const TInstant *inst, const Set *set, bool atfunc);
extern Temporal *tnumber_restrict_span(const Temporal *temp, const Span *span, bool atfunc);
extern Temporal *tnumber_restrict_spanset(const Temporal *temp, const SpanSet *ss, bool atfunc);
extern TInstant *tnumberinst_restrict_span(const TInstant *inst, const Span *span, bool atfunc);
extern TInstant *tnumberinst_restrict_spanset(const TInstant *inst, const SpanSet *ss, bool atfunc);
extern TSequenceSet *tnumberseqset_restrict_span(const TSequenceSet *ss, const Span *span, bool atfunc);
extern TSequenceSet *tnumberseqset_restrict_spanset(const TSequenceSet *ss, const SpanSet *spanset, bool atfunc);
extern TInstant *tsequence_at_timestamptz(const TSequence *seq, TimestampTz t);
extern Temporal *tsequence_restrict_tstzspan(const TSequence *seq, const Span *s, bool atfunc);
extern Temporal *tsequence_restrict_tstzspanset(const TSequence *seq, const SpanSet *ss, bool atfunc);
extern TSequenceSet *tsequenceset_after_timestamptz(const TSequenceSet *ss, TimestampTz t, bool strict);
extern TSequenceSet *tsequenceset_before_timestamptz(const TSequenceSet *ss, TimestampTz t, bool strict);
extern TSequenceSet *tsequenceset_restrict_minmax(const TSequenceSet *ss, bool min, bool atfunc);
extern TSequenceSet *tsequenceset_restrict_tstzspan(const TSequenceSet *ss, const Span *s, bool atfunc);
extern TSequenceSet *tsequenceset_restrict_tstzspanset(const TSequenceSet *ss, const SpanSet *ps, bool atfunc);
extern Temporal *tsequenceset_restrict_timestamptz(const TSequenceSet *ss, TimestampTz t, bool atfunc);
extern Temporal *tsequenceset_restrict_tstzset(const TSequenceSet *ss, const Set *s, bool atfunc);
extern TSequenceSet *tsequenceset_restrict_value(const TSequenceSet *ss, Datum value, bool atfunc);
extern TSequenceSet *tsequenceset_restrict_values(const TSequenceSet *ss, const Set *s, bool atfunc);

/*****************************************************************************/

/* Traditional comparison functions for temporal types */

extern int tinstant_cmp(const TInstant *inst1, const TInstant *inst2);
extern uint8 *temporal_sortkey_intl(const Temporal *temp, size_t *size);
extern bool tinstant_eq(const TInstant *inst1, const TInstant *inst2);
extern int tsequence_cmp(const TSequence *seq1, const TSequence *seq2);
extern bool tsequence_eq(const TSequence *seq1, const TSequence *seq2);
extern int tsequenceset_cmp(const TSequenceSet *ss1, const TSequenceSet *ss2);
extern bool tsequenceset_eq(const TSequenceSet *ss1, const TSequenceSet *ss2);

/*****************************************************************************/

/* Ever/always functions for temporal types */

extern int always_eq_base_temporal(Datum value, const Temporal *temp);
extern int always_eq_temporal_base(const Temporal *temp, Datum value);
extern int always_ne_base_temporal(Datum value, const Temporal *temp);
extern int always_ne_temporal_base(const Temporal *temp, Datum value);
extern int always_ge_base_temporal(Datum value, const Temporal *temp);
extern int always_ge_temporal_base(const Temporal *temp, Datum value);
extern int always_gt_base_temporal(Datum value, const Temporal *temp);
extern int always_gt_temporal_base(const Temporal *temp, Datum value);
extern int always_le_base_temporal(Datum value, const Temporal *temp);
extern int always_le_temporal_base(const Temporal *temp, Datum value);
extern int always_lt_base_temporal(Datum value, const Temporal *temp);
extern int always_lt_temporal_base(const Temporal *temp, Datum value);
extern int ever_eq_base_temporal(Datum value, const Temporal *temp);
extern int ever_eq_temporal_base(const Temporal *temp, Datum value);
extern int ever_ne_base_temporal(Datum value, const Temporal *temp);
extern int ever_ne_temporal_base(const Temporal *temp, Datum value);
extern int ever_ge_base_temporal(Datum value, const Temporal *temp);
extern int ever_ge_temporal_base(const Temporal *temp, Datum value);
extern int ever_gt_base_temporal(Datum value, const Temporal *temp);
extern int ever_gt_temporal_base(const Temporal *temp, Datum value);
extern int ever_le_base_temporal(Datum value, const Temporal *temp);
extern int ever_le_temporal_base(const Temporal *temp, Datum value);
extern int ever_lt_base_temporal(Datum value, const Temporal *temp);
extern int ever_lt_temporal_base(const Temporal *temp, Datum value);
extern Temporal *teq_base_temporal(Datum value, const Temporal *temp);
extern Temporal *teq_temporal_base(const Temporal *temp, Datum value);
extern Temporal *tne_base_temporal(Datum value, const Temporal *temp);
extern Temporal *tne_temporal_base(const Temporal *temp, Datum value);
extern Temporal *tlt_base_temporal(Datum value, const Temporal *temp);
extern Temporal *tlt_temporal_base(const Temporal *temp, Datum value);
extern Temporal *tle_base_temporal(Datum value, const Temporal *temp);
extern Temporal *tle_temporal_base(const Temporal *temp, Datum value);
extern Temporal *tgt_base_temporal(Datum value, const Temporal *temp);
extern Temporal *tgt_temporal_base(const Temporal *temp, Datum value);
extern Temporal *tge_base_temporal(Datum value, const Temporal *temp);
extern Temporal *tge_temporal_base(const Temporal *temp, Datum value);

/*****************************************************************************/

/* Mathematical functions for temporal types */

extern TInstant *tnumberinst_abs(const TInstant *inst);
extern double tnumberinst_distance(const TInstant *inst1, const TInstant *inst2);
extern TSequence *tnumberseq_abs(const TSequence *seq);
extern TSequence *tnumberseq_angular_difference(const TSequence *seq);
extern TSequence *tnumberseq_delta_value(const TSequence *seq);
extern TSequenceSet *tnumberseqset_abs(const TSequenceSet *ss);
extern TSequence *tnumberseqset_angular_difference(const TSequenceSet *ss);
extern TSequenceSet *tnumberseqset_delta_value(const TSequenceSet *ss);

/*****************************************************************************/

/* Distance functions for temporal types */

extern Temporal *tdistance_tnumber_number(const Temporal *temp, Datum value);
extern Datum nad_tbox_tbox_intl(const TBox *box1, const TBox *box2);
extern Datum nad_tnumber_number(const Temporal *temp, Datum value);
extern Datum nad_tnumber_tbox(const Temporal *temp, const TBox *bbox);
extern Datum nad_numspan_tbox(const Span *s, const TBox *bbox);
extern Datum nad_tnumber_numspan(const Temporal *temp, const Span *s);
extern Datum nad_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2);

/*****************************************************************************/

/* Local aggregate functions for temporal types */

extern double tnumberseq_integral(const TSequence *seq);
extern double tnumberseq_twavg(const TSequence *seq);
extern double tnumberseqset_integral(const TSequenceSet *ss);
extern double tnumberseqset_twavg(const TSequenceSet *ss);

/*****************************************************************************/

/* Compact functions for final append aggregate */

extern Temporal *temporal_compact(const Temporal *temp);
extern TSequence *tsequence_compact(const TSequence *seq);
extern TSequenceSet *tsequenceset_compact(const TSequenceSet *ss);

/*****************************************************************************/

/* Aggregate functions for temporal types */

extern SkipList *temporal_skiplist_make(void);
extern SkipList *skiplist_make(size_t key_size, size_t value_size,
  int (*comp_fn)(void *, void *), void *(*merge_fn)(void *, void *));
extern int skiplist_search(SkipList *list, void *key, void *value);
extern void skiplist_splice(SkipList *list, void **keys, void **values, int count, datum_func2 aggfunc, bool crossings, SkipListType sktype);
extern void temporal_skiplist_splice(SkipList *list, void **values, int count, datum_func2 aggfunc, bool crossings);
extern void **skiplist_values(SkipList *list);
extern void **skiplist_keys_values(SkipList *list, void **values);
extern SkipList *skiplist_copy(const SkipList *list);

/*****************************************************************************/

/* Tile functions for span and temporal types */

extern Span *span_bins(const Span *s, Datum vsize, Datum vorigin, bool border_inc, int *count);
extern Span *spanset_bins(const SpanSet *ss, Datum vsize, Datum vorigin, bool border_inc, int *count);
extern Span *temporal_time_bins_intl(const Temporal *temp, const Interval *duration, TimestampTz torigin, bool border_inc, const text *zone, int *count);
extern Span *tnumber_value_bins(const Temporal *temp, Datum vsize, Datum vorigin, bool border_inc, int *count);
extern TBox *tnumber_value_time_boxes(const Temporal *temp, Datum vsize, const Interval *duration, Datum vorigin, TimestampTz torigin, bool border_inc, const text *zone, int *count);
extern Temporal **tnumber_value_split(const Temporal *temp, Datum vsize, Datum vorigin, bool border_inc, Datum **bins, int *count);
extern TBox *tbox_value_time_tile(Datum value, TimestampTz t, Datum vsize, const Interval *duration, Datum vorigin, TimestampTz torigin, MeosType basetype, MeosType spantype, const text *zone);
extern TBox *tbox_value_time_tiles(const TBox *bbox, Datum vsize, const Interval *duration, Datum vorigin, TimestampTz torigin, bool border_inc, const text *zone, int *count);
extern Temporal **tnumber_value_time_split(const Temporal *temp, Datum vsize, const Interval *duration, Datum vorigin, TimestampTz torigin, bool border_inc, const text *zone, Datum **value_bins, TimestampTz **time_bins, int *count);

/*****************************************************************************/

/* Similarity functions for temporal types */


/*****************************************************************************/

#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility pop
#endif

#endif /* __MEOS_INTERNAL_H__ */
