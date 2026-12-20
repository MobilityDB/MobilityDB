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
 * @brief Basic functions for temporal types of any subtype
 */

#ifndef __TEMPORAL_H__
#define __TEMPORAL_H__

/* C */
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#if POSTGRESQL_VERSION_NUMBER >= 160000
  #include "varatt.h"
#endif
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_geo.h>
#include "temporal/doublen.h"
#include <meos_error.h>
#include "temporal/meos_catalog.h"

/* To avoid including pg_collation_d */
#define DEFAULT_COLLATION_OID 100
#define C_COLLATION_OID 950
#define POSIX_COLLATION_OID 951

/**
 * Floating point precision
 */
#define MEOS_EPSILON   1.0e-06
#define MEOS_FP_EQ(A, B) (fabs((A)-(B)) <= MEOS_EPSILON)
#define MEOS_FP_NE(A, B) (fabs((A)-(B)) > MEOS_EPSILON)
#define MEOS_FP_LT(A, B) (((A) + MEOS_EPSILON) < (B))
#define MEOS_FP_LE(A, B) (((A) - MEOS_EPSILON) <= (B))
#define MEOS_FP_GT(A, B) (((A) - MEOS_EPSILON) > (B))
#define MEOS_FP_GE(A, B) (((A) + MEOS_EPSILON) >= (B))

/* only GCC supports the unused attribute */
#if ! MEOS
#ifdef __GNUC__
#define UNUSED __attribute__((unused))
#else
#define UNUSED
#endif
#endif /* ! MEOS */

/** Symbolic constants for lifting */
#define DISCONTINUOUS   true
#define CONTINUOUS      false

/** Symbolic constants for sets and for normalizing spans */
#define ORDER           true
#define ORDER_NO        false

/** Symbolic constants for the output of string elements */
#define QUOTES_ESCAPE   2
#define QUOTES          1
#define QUOTES_NO       0

/** Symbolic constants for the output of string elements */
#define SPACES          true
#define SPACES_NO       false

/** Symbolic constants for lifting */
#define INVERT          true
#define INVERT_NO       false

/** Symbolic constants for the restriction functions */
#define REST_AT         true
#define REST_MINUS      false

/** Symbolic constants for the restriction functions with boxes */
#define BORDER_INC       true
#define BORDER_EXC       false

/** Symbolic constants for the ever/always functions */
#define EVER            true
#define ALWAYS          false

/** Symbolic constants for the temporal point/geo functions */
#define TPOINT          true
#define TGEO            false

/** Symbolic constants for the restriction and the aggregation functions */
#define GET_MIN          true
#define GET_MAX          false

/** Symbolic constants for the synchronization and the aggregation functions */
#define CROSSINGS       true
#define CROSSINGS_NO    false

/** Symbolic constants for the synchronization and the aggregation functions */
#define BBOX_TEST       true
#define BBOX_TEST_NO    false

/** Symbolic constants for the make functions */
#define MERGE           true
#define MERGE_NO        false

#define NORMALIZE       true
#define NORMALIZE_NO    false

/** Symbolic constants for spatial relationships */
#define WITH_Z          true
#define NO_Z            false

/** Symbolic constants for the span selectivity functions */
#define VALUE_SEL       true
#define TIME_SEL        false

/** Symbolic constants for the restriction functions */
#define UPPER_EXC       true
#define TIME_SEL        false

/** Symbolic constants for trajectory function */
#define UNARY_UNION     true
#define UNARY_UNION_NO  false

/** Enumeration for the intersection/synchronization functions */
typedef enum
{
  SYNCHRONIZE_NOCROSS,
  SYNCHRONIZE_CROSS,
} SyncMode;

/** Enumeration for the families of temporal types */
typedef enum
{
  TEMPORALTYPE,
  TNUMBERTYPE,
  TSPATIALTYPE,
  SPANTYPE,
} TemporalFamily;

/** Enumeration for the set operations of span and temporal types */
typedef enum
{
  UNION,
  INTER,
  MINUS
} SetOper;

/** Enumeration for the comparison operations */
typedef enum
{
  EQ,
  NE,
  LT,
  LE,
  GT,
  GE
} CompOper;

/* PostgreSQL removed pg_atoi in version 15 */
#if POSTGRESQL_VERSION_NUMBER >= 150000
  extern int32 pg_strtoint32(const char *s);
#else
  /* To avoid including <utils/builtins.h> */
  extern int32 pg_atoi(const char *s, int size, int c);
#endif /* POSTGRESQL_VERSION_NUMBER >= 150000 */

/*****************************************************************************
 * Additional operator strategy numbers used in the GiST and SP-GiST temporal
 * opclasses with respect to those defined in the file stratnum.h
 *****************************************************************************/

#define RTOverBeforeStrategyNumber    28    /* for &<# */
#define RTBeforeStrategyNumber        29    /* for <<# */
#define RTAfterStrategyNumber         30    /* for #>> */
#define RTOverAfterStrategyNumber     31    /* for #&> */
#define RTOverFrontStrategyNumber     32    /* for &</ */
#define RTFrontStrategyNumber         33    /* for <</ */
#define RTBackStrategyNumber          34    /* for />> */
#define RTOverBackStrategyNumber      35    /* for /&> */
#define RTEverOverlapStrategyNumber   36    /* for ?&& */
#define RTAlwaysOverlapStrategyNumber 37    /* for %&& */

/*****************************************************************************
 * Well-Known Binary (WKB)
 *****************************************************************************/

/* Data type size */
#define MEOS_WKB_BYTE_SIZE        1
#define MEOS_WKB_INT2_SIZE        2
#define MEOS_WKB_INT4_SIZE        4
#define MEOS_WKB_INT8_SIZE        8
#define MEOS_WKB_DOUBLE_SIZE      8
#define MEOS_WKB_DATE_SIZE        4
#define MEOS_WKB_TIMESTAMP_SIZE   8

/* Temporal subtype */
enum MEOS_WKB_TSUBTYPE
{
  MEOS_WKB_TINSTANT =         1,  /**< temporal instant subtype */
  MEOS_WKB_TSEQUENCE =        2,  /**< temporal sequence subtype */
  MEOS_WKB_TSEQUENCESET =     3,  /**< temporal sequence set subtype */
};

/* Span bounds */
#define MEOS_WKB_LOWER_INC        0x01
#define MEOS_WKB_UPPER_INC        0x02

/* Machine endianness */
#define XDR                        0  /* big endian */
#define NDR                        1  /* little endian */

/* Variation flags
 * The first byte of the variation flag depends on the type we are sending
 * - Set types: xxxO where O states whether the set is ordered or not
 * - Box types: xxTX where X and T state whether the corresponding dimensions
 *   are present
 * - Temporal types: xxSS where SS correspond to the subtype
 * and x are unused bits
 */
#define MEOS_WKB_ORDERED          0x01  // 1
#define MEOS_WKB_XFLAG            0x01  // 1
#define MEOS_WKB_TFLAG            0x02  // 2
#define MEOS_WKB_INTERPFLAGS      0x0C  // 4 + 8
#define MEOS_WKB_ZFLAG            0x10  // 16
#define MEOS_WKB_GEODETICFLAG     0x20  // 32
#define MEOS_WKB_SRIDFLAG         0x40  // 64
#define MEOS_WKB_PCSCHEMAFLAG     0x80  // 128 — pgPointCloud schema XML embedded

#define MEOS_WKB_GET_INTERP(flags) (((flags) & MEOS_WKB_INTERPFLAGS) >> 2)
#define MEOS_WKB_SET_INTERP(flags, value) ((flags) = (((flags) & ~MEOS_WKB_INTERPFLAGS) | ((value & 0x0003) << 2)))

// #define MEOS_WKB_GET_LINEAR(flags)     ((bool) (((flags) & MEOS_WKB_LINEARFLAG)>>3))

/*****************************************************************************
 * Definitions for binning and tiling
 *****************************************************************************/

/*
 * The default origin is Monday 2000-01-03. We don't use PG epoch since it
 * starts on a Saturday. This makes time bins by a week more intuitive and
 * aligns it with date_trunc.
 */
#define JAN_3_2000 (2 * USECS_PER_DAY)
#define DEFAULT_TIME_ORIGIN (JAN_3_2000)
#define DEFAULT_FLOATSPAN_ORIGIN (0.0)
#define DEFAULT_INTSPAN_ORIGIN (0)
#define DEFAULT_BIGINTSPAN_ORIGIN (0)

/*****************************************************************************
 * Additional struct definitions for temporal types
 *****************************************************************************/

/**
 * Structure to represent all types of bounding boxes
 */
typedef union bboxunion
{
  Span p;      /**< Span */
  TBox b;      /**< Temporal box */
  STBox g;     /**< Spatiotemporal box */
#if POINTCLOUD
  TPCBox c;    /**< Point cloud spatiotemporal box */
#endif
} bboxunion;

/*****************************************************************************
 * Miscellaneous
 *****************************************************************************/

/* Definition of output function */
typedef char *(*outfunc)(Datum value, MeosType type, int maxdd);

/* Definition of qsort comparator for integers */
typedef int (*qsort_comparator) (const void *a, const void *b);

/* Definition of a variadic function type for temporal lifting */
typedef Datum (*varfunc) (Datum, ...);

/* Definition of a turning point function for a unary temporal lift. It writes
 * in its array, in increasing order, at most as many instants of a segment as
 * the capacity it receives, and returns how many there are, which may exceed
 * the capacity */
typedef int (*tpfunc_unary)(Datum, Datum, TimestampTz, TimestampTz,
  TimestampTz *, int);

/* Definition of a turning point function for a temporal and a base types,
 * writing and counting its instants as a #tpfunc_unary does. When the array
 * of values it receives is not NULL, it writes there, beside each instant,
 * the value of the lifted function computed at the exact time of which the
 * instant is the nearest microsecond, which the readers take in place of
 * evaluating the function at the instant (field tpfn_value of
 * LiftedFunctionInfo) */
typedef int (*tpfunc_base)(Datum, Datum, Datum, TimestampTz, TimestampTz,
  TimestampTz *, Datum *, int);

/* Definition of a turning point function for two temporal types, writing and
 * counting its instants and their values as a #tpfunc_base does. The
 * instants of a predicate are the interval of a segment during which it
 * holds: its enter and exit instants, or the one instant of a touch */
typedef int (*tpfunc_temp)(Datum, Datum, Datum, Datum, Datum, TimestampTz,
  TimestampTz, TimestampTz *, Datum *, int);

/* Capacity of the array a caller of a turning point function holds on its
 * stack, which it replaces by a larger one only when the function counts more
 * instants */
#define TPFN_STACK_CAP 8

/* Definition of the value of a predicate of two temporal types at a turning
 * point of a segment */
typedef bool (*tpfunc_temp_at)(Datum, Datum, Datum, Datum, Datum,
  TimestampTz, TimestampTz, TimestampTz);

/* Definition of the ever or always semantics of a predicate of two temporal
 * types strictly inside a segment, decided over continuous time: whether it
 * holds at some instant there (ever) or at every one */
typedef bool (*tpfunc_temp_inside)(Datum, Datum, Datum, Datum, Datum, bool);

/*****************************************************************************
 * fmgr macros temporal types
 *****************************************************************************/

/* doubleN */

#define DatumGetDouble2P(X)       ((double2 *) DatumGetPointer(X))
#define Double2PGetDatum(X)       PointerGetDatum(X)
#define DatumGetDouble3P(X)       ((double3 *) DatumGetPointer(X))
#define Double3PGetDatum(X)       PointerGetDatum(X)
#define DatumGetDouble4P(X)       ((double4 *) DatumGetPointer(X))
#define Double4PGetDatum(X)       PointerGetDatum(X)

/* Temporal types */

#if MEOS
  #define DatumGetTemporalP(X)       ((Temporal *) DatumGetPointer(X))
  #define DatumGetTInstantP(X)       ((TInstant *) DatumGetPointer(X))
  #define DatumGetTSequenceP(X)      ((TSequence *) DatumGetPointer(X))
  #define DatumGetTSequenceSetP(X)   ((TSequenceSet *) DatumGetPointer(X))
#else
  #define DatumGetTemporalP(X)       ((Temporal *) PG_DETOAST_DATUM(X))
  #define DatumGetTInstantP(X)       ((TInstant *) PG_DETOAST_DATUM(X))
  #define DatumGetTSequenceP(X)      ((TSequence *) PG_DETOAST_DATUM(X))
  #define DatumGetTSequenceSetP(X)   ((TSequenceSet *) PG_DETOAST_DATUM(X))
#endif /* MEOS */

/* Seconds separating the Unix epoch from the PostgreSQL epoch that a
 * TimestampTz counts microseconds from. Every conversion between a
 * TimestampTz and Unix time goes through this one constant, whatever
 * resolution the target encoding asks for. */
#define DELTA_UNIX_POSTGRES_EPOCH 946684800

#define PG_GETARG_TEMPORAL_P(X)      ((Temporal *) PG_GETARG_VARLENA_P(X))
#define PG_GETARG_TINSTANT_P(X)      ((TInstant *) PG_GETARG_VARLENA_P(X))
#define PG_GETARG_TSEQUENCE_P(X)     ((TSequence *) PG_GETARG_VARLENA_P(X))
#define PG_GETARG_TSEQUENCESET_P(X)  ((TSequenceSet *) PG_GETARG_VARLENA_P(X))

#define PG_RETURN_TEMPORAL_P(X)      PG_RETURN_POINTER(X)
#define PG_RETURN_TINSTANT_P(X)      PG_RETURN_POINTER(X)
#define PG_RETURN_TSEQUENCE_P(X)     PG_RETURN_POINTER(X)
#define PG_RETURN_TSEQUENCESET_P(X)  PG_RETURN_POINTER(X)

#define TemporalPGetDatum(X)         PointerGetDatum(X)
#define TInstantPGetDatum(X)         PointerGetDatum(X)
#define TSequencePGetDatum(X)        PointerGetDatum(X)
#define TSequenceSetPGetDatum(X)     PointerGetDatum(X)

#define DATUM_FREE(value, basetype) \
  do { \
    if (! basetype_byvalue(basetype)) \
      pfree(DatumGetPointer(value)); \
  } while (0)

#define DATUM_FREE_IF_COPY(value, basetype, n) \
  do { \
    if (! basetype_byvalue(basetype) && DatumGetPointer(value) != PG_GETARG_POINTER(n)) \
      pfree(DatumGetPointer(value)); \
  } while (0)

/**
 * This macro is based on PG_FREE_IF_COPY, except that it accepts two pointers.
 * See PG_FREE_IF_COPY comment in src/include/fmgr.h in postgres source code
 * for more details.
 * This macro is the same as POSTGIS_FREE_IF_COPY_P.
 */
#define PG_FREE_IF_COPY_P(ptrsrc, ptrori) \
  do { \
    if ((Pointer) (ptrsrc) != (Pointer) (ptrori)) \
      pfree(ptrsrc); \
  } while (0)

#define PG_DATUM_NEEDS_DETOAST(datum) \
  (VARATT_IS_EXTENDED((datum)) || VARATT_IS_EXTERNAL((datum)) || \
   VARATT_IS_COMPRESSED((datum)))

/*****************************************************************************/

/* Parameter tests */

/**
 * @brief Ensure that a MEOS type has X dimension
 */
pg_nodiscard static inline bool
ensure_has_X(MeosType type, int16 flags)
{
  if (MEOS_FLAGS_GET_X(flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The %s must have X dimension", meostype_name(type));
  return false;
}

/**
 * @brief Ensure that a MEOS type has Z dimension
 */
pg_nodiscard static inline bool
ensure_has_Z(MeosType type, int16 flags)
{
  if (MEOS_FLAGS_GET_Z(flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The %s must have Z dimension", meostype_name(type));
  return false;
}

/**
 * @brief Ensure that a MEOS type has T dimension
 */
pg_nodiscard static inline bool
ensure_has_T(MeosType type, int16 flags)
{
  if (MEOS_FLAGS_GET_T(flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The %s must have T dimension", meostype_name(type));
  return false;
}
pg_nodiscard extern bool ensure_has_not_Z(MeosType type, int16 flags);
pg_nodiscard extern bool ensure_not_null(const void *ptr);
pg_nodiscard extern bool ensure_one_not_null(const void *ptr1, const void *ptr2);
pg_nodiscard extern bool ensure_one_true(bool hasshift, bool haswidth);
pg_nodiscard extern bool ensure_valid_interp(MeosType temptype, interpType interp);
pg_nodiscard extern bool ensure_continuous_interp(const Temporal *temp);
pg_nodiscard extern bool ensure_same_interp(const Temporal *temp1, const Temporal *temp2);
pg_nodiscard extern bool ensure_same_continuous_interp(int16 flags1, int16 flags2);
pg_nodiscard extern bool ensure_linear_interp(int16 flags);
pg_nodiscard extern bool ensure_nonlinear_interp(int16 flags);
/**
 * @brief Return true if two temporal values have at least one common
 * dimension
 */
static inline bool
dimension_is_common(int16 flags1, int16 flags2)
{
  return MEOS_FLAGS_GET_X(flags1) == MEOS_FLAGS_GET_X(flags2) ||
    MEOS_FLAGS_GET_T(flags1) == MEOS_FLAGS_GET_T(flags2);
}

/**
 * @brief Ensure that two temporal values have at least one common dimension
 */
pg_nodiscard static inline bool
ensure_common_dimension(int16 flags1, int16 flags2)
{
  if (dimension_is_common(flags1, flags2))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The temporal values must have at least one common dimension");
  return false;
}
pg_nodiscard extern bool ensure_temporal_isof_type(const Temporal *temp, MeosType type);
pg_nodiscard extern bool ensure_temporal_isof_basetype(const Temporal *temp,
  MeosType basetype);
pg_nodiscard extern bool ensure_temporal_isof_subtype(const Temporal *temp,
  tempSubtype type);
pg_nodiscard extern bool ensure_same_temporal_type(const Temporal *temp1,
  const Temporal *temp2);

pg_nodiscard extern bool ensure_valid_tnumber_numspan(const Temporal *temp, const Span *s);
pg_nodiscard extern bool ensure_valid_tnumber_numspanset(const Temporal *temp,
  const SpanSet *ss);
pg_nodiscard extern bool ensure_valid_tnumber_tbox(const Temporal *temp, const TBox *box);
pg_nodiscard extern bool ensure_valid_temporal_set(const Temporal *temp, const Set *s);
pg_nodiscard extern bool ensure_valid_temporal_temporal(const Temporal *temp1, const Temporal *temp2);
pg_nodiscard extern bool ensure_valid_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2);
pg_nodiscard extern bool ensure_not_negative(int i);
pg_nodiscard extern bool ensure_positive(int i);
pg_nodiscard extern bool ensure_not_empty_array(int count);
/**
 * @brief Ensure that a number is finite
 * @details A NaN has no position among the numbers, and an infinity no
 * position a coordinate, a bound or a value of MEOS can hold: neither is the
 * rational every finite double is, so neither can be compared exactly,
 * bounded or indexed, and MEOS refuses both where a number enters it. Every
 * temporal float instant is tested, so the test is expanded where it is
 * called
 */
pg_nodiscard static inline bool
ensure_finite(double d)
{
  if (isfinite(d))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE, "The value must be finite");
  return false;
}
/**
 * @brief Ensure that a timestamp is finite
 * @details `infinity` and `-infinity` have no position on the time line a
 * span, a set or a temporal value bounds and interpolates over, so MEOS
 * refuses them where a timestamp enters a value, as #ensure_finite refuses a
 * number
 */
pg_nodiscard static inline bool
ensure_finite_timestamptz(TimestampTz t)
{
  if (! TIMESTAMP_NOT_FINITE(t))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE, "The timestamp must be finite");
  return false;
}
/**
 * @brief Ensure that a date is finite
 * @details A date span, a date set and a date bound hold finite dates only,
 * as #ensure_finite_timestamptz states for a timestamp
 */
pg_nodiscard static inline bool
ensure_finite_date(DateADT d)
{
  if (! DATE_NOT_FINITE(d))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE, "The date must be finite");
  return false;
}
/**
 * @brief Ensure that the result of an operation is finite
 * @details Every MEOS value is finite (#ensure_finite), and an operation on
 * finite operands can leave the doubles, as a sum or a product beyond
 * DBL_MAX, so the operation raises an error, as PostgreSQL does for a result
 * out of the range of its type
 */
pg_nodiscard static inline bool
ensure_finite_result(double d)
{
  if (isfinite(d))
    return true;
  meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE, "value out of range: overflow");
  return false;
}
extern bool not_negative_datum(Datum size, MeosType basetype);
pg_nodiscard extern bool ensure_not_negative_datum(Datum size, MeosType basetype);
extern bool positive_datum(Datum size, MeosType basetype);
pg_nodiscard extern bool ensure_positive_datum(Datum size, MeosType basetype);
pg_nodiscard extern bool ensure_valid_day_duration(const Interval *duration);
extern bool positive_duration(const Interval *duration);
pg_nodiscard extern bool ensure_positive_duration(const Interval *duration);
extern bool positive_window(const Interval *interv);
pg_nodiscard extern bool ensure_positive_window(const Interval *interv);

/* General functions */

extern void *temporal_bbox_ptr(const Temporal *temp);
extern const GSERIALIZED *temporal_geom_p(const Temporal *temp);
extern Temporal *temporal_strip_geom(const Temporal *temp,
  const GSERIALIZED **geom);
extern Temporal *temporal_attach_geom(const GSERIALIZED *geom, Temporal *temp);
extern void temporal_attach_geom_array(const GSERIALIZED *geom,
  Temporal **temparr, int count);
extern bool temporal_geom_combinable(const GSERIALIZED *geom1,
  const GSERIALIZED *geom2);

extern bool intersection_temporal_temporal(const Temporal *temp1,
const Temporal *temp2, SyncMode mode, Temporal **inter1, Temporal **inter2);

/* Transformations */

extern datum_func2 round_fn(MeosType basetype);

/* Comparison functions */

extern bool temporal_sortkey_type(MeosType temptype);

/* Restriction functions */

extern bool temporal_bbox_restrict_value(const Temporal *temp, Datum value);

/* Interrupt functions */

extern void meos_check_for_interrupts(void);

/*****************************************************************************/

#endif
