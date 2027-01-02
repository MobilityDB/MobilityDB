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
 * @brief General functions for temporal instants
 */

#include "temporal/tinstant.h"

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <port/pg_bitutils.h>
#include <utils/timestamp.h>
#include <utils/varlena.h>
#include <common/hashfn.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/meos_catalog.h"
#include "temporal/span.h"
#include "temporal/tsequence.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#if CBUFFER
  #include <meos_cbuffer.h>
  #include "cbuffer/cbuffer.h"
#endif
#if H3
  #include <meos_h3.h>
  #include "h3/h3index.h"
#endif
#if JSON
  #include <meos_json.h>
#endif
#if NPOINT
  #include <meos_npoint.h>
  #include "npoint/tnpoint.h"
#endif
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/pcpoint.h"
  #include "pointcloud/pcpatch.h"
#endif
#if POSE || RGEO
  #include <meos_pose.h>
  #include "pose/pose.h"
#endif
#if POSE
  #include "pose/posechain.h"
#endif
#if QUADBIN
  #include <meos_quadbin.h>
  #include "quadbin/quadbin.h"
#endif
#if RGEO
  #include <meos_rgeo.h>
#endif
#if S2CELL
  #include <meos_s2cell.h>
  #include "s2cell/s2cell.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>
#include <pg_int.h>

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return (a pointer to) the base value of a temporal instant
 * @param[in] inst Temporal instant
 * @csqlfn #Tinstant_value()
 */
inline Datum
tinstant_value_p(const TInstant *inst)
{
  assert(inst);
  return MEOS_FLAGS_GET_BYVAL(inst->flags) ?
    inst->value :                   /* For base types passed by value */
    PointerGetDatum(&inst->value);  /* For base types passed by reference */
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a copy of the base value of a temporal instant
 * @param[in] inst Temporal instant
 * @csqlfn #Tinstant_value()
 */
Datum
tinstant_value(const TInstant *inst)
{
  assert(inst);
  return datum_copy(tinstant_value_p(inst), temptype_basetype(inst->temptype));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the timestamptz of a temporal instant
 * @param[in] inst Temporal instant
 * @errval DT_NOEND
 * @csqlfn #Tinstant_timestamptz()
 */
TimestampTz
tinstant_timestamptz(const TInstant *inst)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(inst, DT_NOEND);
  if (! ensure_temporal_isof_subtype((const Temporal *) inst, TINSTANT))
    return DT_NOEND;
  return inst->t;
}

/**
 * @brief Return the first argument initialized with the value and the
 * timestamptz
 * @param[in,out] inst Temporal instant to be modified
 * @param[in] value Value
 * @param[in] t Timestamp
 * @pre This function only works for for base types passed by value.
 * This should be ensured by the calling function!
 */
void
tinstant_set(TInstant *inst, Datum value, TimestampTz t)
{
  assert(inst);
  inst->t = t;
  inst->value = datum_zero_canon(value, temptype_basetype(inst->temptype));
  return;
}

/**
 * @brief Return the value of a temporal number instant converted to a double
 */
double
tnumberinst_double(const TInstant *inst)
{
  assert(inst);
  assert(tnumber_type(inst->temptype));
  Datum value = tinstant_value_p(inst);
  if (inst->temptype == T_TINT)
    return (double)(DatumGetInt32(value));
  else if (inst->temptype == T_TBIGINT)
    return (double)(DatumGetInt64(value));
  else /* inst->temptype == T_TFLOAT */
    return DatumGetFloat8(value);
}

/*****************************************************************************
 * Intput/output functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] temptype Temporal type
 */
TInstant *
tinstant_in(const char *str, MeosType temptype)
{
  assert(str);
  return tinstant_parse(&str, temptype, true);
}

/**
 * @brief Return the Well-Known Text (WKT) representation of a temporal instant
 * @param[in] inst Temporal instant
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] value_out Function called to output the base value depending on
 * its type
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tinstant_to_string(const TInstant *inst, int maxdd, outfunc value_out,
  size_t *size_out)
{
  assert(inst); assert(maxdd >= 0);
  char *t = pg_timestamptz_out(inst->t);
  MeosType basetype = temptype_basetype(inst->temptype);
  char *value = value_out(tinstant_value_p(inst), basetype, maxdd);
  const char *out = value;
#if JSON
  /* A tjsonb value starts with '{' and contains characters that conflict with
   * the temporal grammar, so it is wrapped in quotes to round-trip through the
   * input parser. ttext values are already escaped by the base type output
   * function #basetype_out. */
  char *quoted = NULL;
  if (inst->temptype == T_TJSONB && string_escape(value, QUOTES, &quoted))
    out = quoted;
#endif /* JSON */
  size_t size = strlen(out) + strlen(t) + 2;
  char *result = palloc(size);
  snprintf(result, size, "%s@%s", out, t);
  pfree(t); pfree(value);
  if (size_out)
    *size_out = size;
#if JSON
  if (quoted)
    pfree(quoted);
#endif /* JSON */
  return result;
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal instant
 * @param[in] inst Temporal instant
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
inline char *
tinstant_out(const TInstant *inst, int maxdd, size_t *size_out)
{
  return tinstant_to_string(inst, maxdd, &basetype_out, size_out);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal boolean instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 */
TInstant *
tboolinst_in(const char *str)
{
  return tinstant_in(str, T_TBOOL);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal integer instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 */
TInstant *
tintinst_in(const char *str)
{
  return tinstant_in(str, T_TINT);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal big integer instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 */
TInstant *
tbigintinst_in(const char *str)
{
  return tinstant_in(str, T_TBIGINT);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal float instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 */
TInstant *
tfloatinst_in(const char *str)
{
  return tinstant_in(str, T_TFLOAT);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal text instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 */
TInstant *
ttextinst_in(const char *str)
{
  return tinstant_in(str, T_TTEXT);
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @brief Ensure that a value is one a temporal instant of a temporal type
 * can hold, as #ensure_valid_tinstarr ensures it of the instants of a
 * sequence
 * @param[in] value Value
 * @param[in] temptype Temporal type
 */
bool
ensure_valid_tinstant_value(Datum value, MeosType temptype)
{
  // TODO Should we bypass the tests on tnpoint ?
  if (tspatial_type(temptype) && temptype != T_TNPOINT)
  {
    MeosType basetype = temptype_basetype(temptype);
    /* Ensure that the SRID is geodetic for geography. The SRID is read inside
     * the test that consumes it: a value holding its reference system by
     * reference resolves it through a facility the caller may not have, and
     * reading one the test never looks at makes that resolution a
     * precondition of construction */
    if (tgeodetic_type(temptype))
    {
      int32_t srid = spatial_srid(value, basetype);
      if (srid != SRID_UNKNOWN && ! ensure_srid_is_latlong(srid))
        return false;
    }
    /* Ensure that a geometry/geography is not empty, has no M, which states
     * the time where a temporal point is converted to a geometry, and has
     * finite coordinates */
    if (tgeo_type_all(temptype) &&
        (! ensure_not_empty(DatumGetGserializedP(value)) ||
         ! ensure_has_not_M_geo(DatumGetGserializedP(value)) ||
         ! ensure_finite_geo(DatumGetGserializedP(value))))
      return false;
  }
  /* Ensure that a float value is finite */
  if (temptype == T_TFLOAT && ! ensure_finite(DatumGetFloat8(value)))
    return false;
#if POINTCLOUD
  /* Ensure that a point cloud value has finite coordinates */
  if (temptype == T_TPCPOINT &&
      ! ensure_finite_pcpoint((const Pcpoint *) DatumGetPointer(value)))
    return false;
  if (temptype == T_TPCPATCH &&
      ! ensure_finite_pcpatch((const Pcpatch *) DatumGetPointer(value)))
    return false;
#endif /* POINTCLOUD */
  /* Ensure that an integer value is not the maximum of its type, since the
   * value span of the bounding box, whose upper bound is the next value, has
   * no representation */
  if ((temptype == T_TINT || temptype == T_TBIGINT) &&
      ! ensure_span_bound_has_next(value, temptype_basetype(temptype)))
    return false;
  return true;
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal instant from the arguments
 * @param[in] value Value
 * @param[in] temptype Temporal type
 * @param[in] t Timestamp
 * @note A value passed by reference is missing when the function computing it
 * raised an error under an error handler that returns. The answer is then
 * NULL, as #tfunc_tinstant answers, and the error number keeps the code that
 * function raised
 */
TInstant *
tinstant_make(Datum value, MeosType temptype, TimestampTz t)
{
  if (unlikely(! value) && ! basetype_byvalue(temptype_basetype(temptype)))
    return NULL;
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tinstant_value(value, temptype) ||
      ! ensure_finite_timestamptz(t))
    return NULL;
  return tinstant_make_intl(value, temptype, t);
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal instant from the arguments, the value being one
 * the instant can hold
 * @details The memory structure of a temporal instant is as follows
 * @code
 * ----------------
 * ( TInstant )_X |
 * ----------------
 * @endcode
 * where the attribute `value` of type `Datum` in the struct stores the base
 * value independently of whether it is passed by value or by reference.
 * For values passed by reference, the additional bytes needed are appended at
 * the end of the struct upon creation.
 *
 * @param[in] value Value
 * @param[in] temptype Temporal type
 * @param[in] t Timestamp
 * @note The function is called where the value is the value of an instant of
 * a temporal value or the value of one of its segments at a timestamp, which
 * #tinstant_make has already tested
 */
TInstant *
tinstant_make_intl(Datum value, MeosType temptype, TimestampTz t)
{
  assert(ensure_valid_tinstant_value(value, temptype));
  size_t value_offset = offsetof(TInstant, value);
  size_t size = value_offset;
  /* Create the temporal instant */
  size_t value_size;
  size_t value_copy_size;
  void *value_from;
  MeosType basetype = temptype_basetype(temptype);
  bool typbyval = basetype_byvalue(basetype);
  /* Copy value */
  if (typbyval)
  {
    /* For base types passed by value */
    value_size = DOUBLE_PAD(sizeof(Datum));
    value_copy_size = sizeof(Datum);
    value = datum_zero_canon(value, basetype);
    value_from = &value;
  }
  else
  {
    /* For base types passed by reference */
    int16 typlen = meostype_length(basetype);
    value_from = DatumGetPointer(value);
    if (typlen != -1)
    {
      value_size = DOUBLE_PAD((unsigned int) typlen);
      value_copy_size = (unsigned int) typlen;
    }
    else
    {
      value_copy_size = VARSIZE(value_from);
      value_size = DOUBLE_PAD(value_copy_size);
    }
  }
  size += value_size;
  TInstant *result = palloc0(size);
  void *value_to = ((char *) result) + value_offset;
  /* Copy only the actual value bytes; palloc0 already zeroed any DOUBLE_PAD
   * trailing bytes in the destination, so reading past the source object
   * (which may be a tightly-allocated varlena) is unnecessary and unsafe. */
  memcpy(value_to, value_from, value_copy_size);
  if (! typbyval)
    datum_ptr_zero_canon(value_to, basetype);
  /* Initialize fixed-size values */
  result->temptype = temptype;
  result->subtype = TINSTANT;
  result->t = t;
  SET_VARSIZE(result, size);
  MEOS_FLAGS_SET_BYVAL(result->flags, typbyval);
  MEOS_FLAGS_SET_CONTINUOUS(result->flags, temptype_supports_linear(temptype));
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_T(result->flags, true);
  // TODO Should we bypass the tests on tnpoint ?
  if (tspatial_type(temptype) && temptype != T_TNPOINT)
  {
    int16 flags = spatial_flags(value, basetype);
    MEOS_FLAGS_SET_Z(result->flags, MEOS_FLAGS_GET_Z(flags));
    MEOS_FLAGS_SET_GEODETIC(result->flags, MEOS_FLAGS_GET_GEODETIC(flags));
  }
  return result;
}

/**
 * @brief Return a temporal instant created from the values
 * and free the base value after the creation
 * @param[in] value Values
 * @param[in] temptype Temporal type
 * @param[in] t Timestamp
 */
TInstant *
tinstant_make_free(Datum value, MeosType temptype, TimestampTz t)
{
  TInstant *result = tinstant_make(value, temptype, t);
  DATUM_FREE(value, temptype_basetype(temptype));
  return result;
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a copy of a temporal instant
 * @param[in] inst Temporal instant
 */
TInstant *
tinstant_copy(const TInstant *inst)
{
  assert(inst);
  TInstant *result = palloc0(VARSIZE(inst));
  memcpy(result, inst, VARSIZE(inst));
  return result;
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal boolean instant from a boolean and a timestamptz
 * @param[in] b Value
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
tboolinst_make(bool b, TimestampTz t)
{
  return tinstant_make(BoolGetDatum(b), T_TBOOL, t);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal integer instant from an integer and a timestamptz
 * @param[in] i Value
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
tintinst_make(int i, TimestampTz t)
{
  return tinstant_make(Int32GetDatum(i), T_TINT, t);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal big integer instant from a big integer and a
 * timestamptz
 * @param[in] i Value
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
tbigintinst_make(int64 i, TimestampTz t)
{
  return tinstant_make(Int64GetDatum(i), T_TBIGINT, t);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal float instant from a float and a timestamptz
 * @param[in] d Value
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
tfloatinst_make(double d, TimestampTz t)
{
  if (! ensure_finite(d))
    return NULL;
  return tinstant_make(Float8GetDatum(d), T_TFLOAT, t);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal text instant from a text and a timestamptz
 * @param[in] txt Value
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
ttextinst_make(const text *txt, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(txt, NULL);
  return tinstant_make(PointerGetDatum(txt), T_TTEXT, t);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the singleton (pointer to the) base value of a temporal instant
 * @param[in] inst Temporal instant
 * @param[out] count Number of values in the output array
 * @post The output parameter @p count is equal to 1
 * @csqlfn #Temporal_valueset()
 */
Datum *
tinstant_values_p(const TInstant *inst, int *count)
{
  assert(inst); assert(count);
  Datum *result = palloc(sizeof(Datum));
  result[0] = tinstant_value_p(inst);
  *count = 1;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the base values of a temporal instant number as a span set
 * @param[in] inst Temporal instant
 * @csqlfn #Temporal_valueset()
 */
SpanSet *
tnumberinst_valuespans(const TInstant *inst)
{
  assert(inst);
  Datum value = tinstant_value_p(inst);
  MeosType basetype = temptype_basetype(inst->temptype);
  MeosType spantype = basetype_spantype(basetype);
  Span s;
  span_set(value, value, true, true, basetype, spantype, &s);
  return span_to_spanset(&s);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the time frame of a temporal instant as a span set
 * @param[in] inst Temporal instant
 * @csqlfn #Temporal_time()
 */
SpanSet *
tinstant_time(const TInstant *inst)
{
  assert(inst);
  return value_spanset(TimestampTzGetDatum(inst->t), T_TIMESTAMPTZ);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument the time span of a temporal instant
 * @param[in] inst Temporal instant
 * @param[out] s Result
 */
void
tinstant_set_tstzspan(const TInstant *inst, Span *s)
{
  assert(inst); assert(s);
  span_set(TimestampTzGetDatum(inst->t), TimestampTzGetDatum(inst->t),
    true, true, T_TIMESTAMPTZ, T_TSTZSPAN, s);
  return;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the singleton array of timestamps of a temporal instant
 * @param[in] inst Temporal instant
 * @param[out] count Number of values in the output array
 * @post The output parameter @p count is equal to 1
 * @csqlfn #Temporal_timestamps()
 */
TimestampTz *
tinstant_timestamps(const TInstant *inst, int *count)
{
  assert(inst); assert(count);
  TimestampTz *result = palloc(sizeof(TimestampTz));
  result[0] = inst->t;
  *count = 1;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the singleton array of instants of a temporal instant
 * @param[in] inst Temporal instant
 * @param[out] count Number of values in the output array
 * @post The output parameter @p count is equal to 1
 */
const TInstant **
tinstant_insts(const TInstant *inst, int *count)
{
  assert(inst); assert(count);
  const TInstant **result = palloc(sizeof(TInstant *));
  result[0] = inst;
  *count = 1;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a copy of the the value of a temporal
 * instant at a timestamptz
 * @param[in] inst Temporal instant
 * @param[in] t Timestamp
 * @param[out] result Result
 * @note Since the corresponding function for temporal sequences need to
 * interpolate the value, it is necessary to return a copy of the value
 */
bool
tinstant_value_at_timestamptz(const TInstant *inst, TimestampTz t,
  Datum *result)
{
  assert(inst); assert(result);
  if (t != inst->t)
    return false;
  *result = tinstant_value(inst);
  return true;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to the instants before or equal a
 * timestamptz
 * @param[in] inst Temporal instant
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly before, false when
 * the restriction is before or equal
 * @csqlfn #Temporal_before_timestamptz()
 */
TInstant *
tinstant_before_timestamptz(const TInstant *inst, TimestampTz t, bool strict)
{
  assert(inst);
  if (inst->t < t || (! strict && t == inst->t))
    return tinstant_copy(inst);
  return NULL;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to the instants after or equal a
 * timestamptz
 * @param[in] inst Temporal instant
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly after, false when
 * the restriction is after or equal
 * @csqlfn #Temporal_after_timestamptz()
 */
TInstant *
tinstant_after_timestamptz(const TInstant *inst, TimestampTz t, bool strict)
{
  assert(inst);
  if (inst->t > t|| (! strict && t == inst->t))
    return tinstant_copy(inst);
  return NULL;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal boolean instant
 * @param[in] temp Temporal value
 * @errval false
 * @csqlfn #Tinstant_value()
 */
bool
tbool_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, false);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return false;
  return DatumGetBool(tinstant_value((const TInstant *) temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal integer instant
 * @param[in] temp Temporal value
 * @errval INT_MAX
 * @csqlfn #Tinstant_value()
 */
int32
tint_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, INT_MAX);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return INT_MAX;
  return DatumGetInt32(tinstant_value((const TInstant *) temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal big integer instant
 * @param[in] temp Temporal value
 * @errval INT64_MAX
 * @csqlfn #Tinstant_value()
 */
int64
tbigint_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, INT64_MAX);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return INT64_MAX;
  return DatumGetInt64(tinstant_value((const TInstant *) temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal float instant
 * @param[in] temp Temporal value
 * @errval DBL_MAX
 * @csqlfn #Tinstant_value()
 */
double
tfloat_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, DBL_MAX);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return DBL_MAX;
  return DatumGetFloat8(tinstant_value((const TInstant *) temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the value of a temporal text instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
text *
ttext_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetTextP(tinstant_value((const TInstant *) temp));
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return a copy of the value of a temporal geo instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
GSERIALIZED *
tgeo_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetGserializedP(tinstant_value((const TInstant *) temp));
}

#if CBUFFER
/**
 * @ingroup meos_cbuffer_accessor
 * @brief Return a copy of the value of a temporal circular buffer instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
Cbuffer *
tcbuffer_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TCBUFFER(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetCbufferP(tinstant_value((const TInstant *) temp));
}
#endif /* CBUFFER */

#if H3
/**
 * @ingroup meos_h3_accessor
 * @brief Return the value of a temporal H3 index instant
 * @param[in] temp Temporal value
 * @errval 0
 * @csqlfn #Tinstant_value()
 */
H3Index
th3index_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TH3INDEX(temp, (H3Index) 0);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return (H3Index) 0;
  return DatumGetH3Index(tinstant_value((const TInstant *) temp));
}
#endif /* H3 */

#if JSON
/**
 * @ingroup meos_json_accessor
 * @brief Return a copy of the value of a temporal JSONB instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
Jsonb *
tjsonb_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetJsonbP(tinstant_value((const TInstant *) temp));
}
#endif /* JSON */

#if NPOINT
/**
 * @ingroup meos_npoint_accessor
 * @brief Return a copy of the value of a temporal network point instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
Npoint *
tnpoint_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetNpointP(tinstant_value((const TInstant *) temp));
}
#endif /* NPOINT */

#if POINTCLOUD
/**
 * @ingroup meos_pointcloud_accessor
 * @brief Return a copy of the value of a temporal pgpointcloud point instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
Pcpoint *
tpcpoint_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetPcpointP(tinstant_value((const TInstant *) temp));
}

/**
 * @ingroup meos_pointcloud_accessor
 * @brief Return a copy of the value of a temporal pgpointcloud patch instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
Pcpatch *
tpcpatch_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPATCH(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetPcpatchP(tinstant_value((const TInstant *) temp));
}
#endif /* POINTCLOUD */

#if POSE
/**
 * @ingroup meos_pose_accessor
 * @brief Return a copy of the value of a temporal pose instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
Pose *
tpose_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetPoseP(tinstant_value((const TInstant *) temp));
}

/**
 * @ingroup meos_posechain_accessor
 * @brief Return a copy of the value of a temporal pose chain instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
PoseChain *
tposechain_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetPoseChainP(tinstant_value((const TInstant *) temp));
}
#endif /* POSE */

#if QUADBIN
/**
 * @ingroup meos_quadbin_accessor
 * @brief Return the value of a temporal quadbin instant
 * @param[in] temp Temporal value
 * @errval 0
 * @csqlfn #Tinstant_value()
 */
Quadbin
tquadbin_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TQUADBIN(temp, (Quadbin) 0);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return (Quadbin) 0;
  return DatumGetQuadbin(tinstant_value((const TInstant *) temp));
}
#endif /* QUADBIN */

#if RGEO
/**
 * @ingroup meos_rgeo_accessor
 * @brief Return a copy of the pose of a temporal rigid geometry instant
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tinstant_value()
 */
Pose *
trgeometry_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return NULL;
  return DatumGetPoseP(tinstant_value((const TInstant *) temp));
}
#endif /* RGEO */

#if S2CELL
/**
 * @ingroup meos_s2cell_accessor
 * @brief Return the value of a temporal S2 cell instant
 * @param[in] temp Temporal value
 * @errval 0
 * @csqlfn #Tinstant_value()
 */
S2CellId
ts2cell_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TS2CELL(temp, (S2CellId) 0);
  if (! ensure_temporal_isof_subtype(temp, TINSTANT))
    return (S2CellId) 0;
  return DatumGetS2Cell(tinstant_value((const TInstant *) temp));
}
#endif /* S2CELL */

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence transformed into a temporal instant
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_as_tinstant()
 */
TInstant *
tsequence_as_tinstant(const TSequence *seq)
{
  assert(seq);
  if (seq->count != 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot transform input value to a temporal instant");
    return NULL;
  }
  return tinstant_copy(TSEQUENCE_INST_N(seq, 0));
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence set transformed into a temporal instant
 * @param[in] ss Temporal sequence set
 * @csqlfn #Temporal_as_tinstant()
 */
TInstant *
tsequenceset_as_tinstant(const TSequenceSet *ss)
{
  assert(ss);
  if (ss->totalcount != 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot transform input value to a temporal instant");
    return NULL;
  }
  return tinstant_copy(TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, 0), 0));
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal instant whose value is shifted by a value
 * @param[in] inst Temporal instant
 * @param[in] shift Value to shift the instant
 */
TInstant *
tnumberinst_shift_value(const TInstant *inst, Datum shift)
{
  assert(inst);
  MeosType basetype = temptype_basetype(inst->temptype);
  Datum value;
  if (! datum_add_in_range(tinstant_value_p(inst), shift, basetype, &value))
    return NULL;
  return tinstant_make(value, inst->temptype, inst->t);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal instant shifted by an interval
 * @param[in] inst Temporal instant
 * @param[in] interv Interval to shift the instant
 * @csqlfn #Temporal_shift_time()
 */
TInstant *
tinstant_shift_time(const TInstant *inst, const Interval *interv)
{
  assert(inst); assert(interv);
  assert(! INTERVAL_NOT_FINITE(interv));
  TimestampTz t;
  if (! timestamptz_shift_in_range(inst->t, interv, &t))
    return NULL;
  TInstant *result = tinstant_copy(inst);
  result->t = t;
  return result;
}

/*****************************************************************************
 * Intersection function
 *****************************************************************************/

/**
 * @brief Temporally intersect two temporal instants
 * @param[in] inst1,inst2 Input values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the values do not overlap on time
 */
bool
intersection_tinstant_tinstant(const TInstant *inst1, const TInstant *inst2,
  TInstant **inter1, TInstant **inter2)
{
  assert(inst1); assert(inst2);
  assert(inter1); assert(inter2);
  /* Test whether the two temporal instants overlap on time */
  if (inst1->t != inst2->t)
    return false;
  *inter1 = tinstant_copy(inst1);
  *inter2 = tinstant_copy(inst2);
  return true;
}

/*****************************************************************************
 * Comparison functions for defining B-tree index
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return true if two temporal instants are equal
 * @param[in] inst1,inst2 Temporal instants
 * @pre The arguments are of the same base type
 * @note The function #tinstant_cmp() is not used to increase efficiency.
 * This function supposes for optimization purposes that the flags of
 * two temporal instants of the same base type are equal.
 * This hypothesis may change in the future and the function must be
 * adapted accordingly.
 * @csqlfn #Temporal_eq()
 */
bool
tinstant_eq(const TInstant *inst1, const TInstant *inst2)
{
  assert(inst1); assert(inst2); assert(inst1->temptype == inst2->temptype);
  /* Compare values and timestamps */
  Datum value1 = tinstant_value_p(inst1);
  Datum value2 = tinstant_value_p(inst2);
  return inst1->t == inst2->t && datum_eq(value1, value2,
    temptype_basetype(inst1->temptype));
}

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return -1, 0, or 1 depending on whether the first temporal instant is
 * less than, equal to, or greater than the second one
 * @param[in] inst1,inst2 Temporal instants
 * @pre The arguments are of the same base type
 * @note The internal B-tree comparator is not used to increase efficiency.
 * This function supposes for optimization purposes that the flags of
 * two temporal instants of the same base type are equal.
 * This hypothesis may change in the future and the function must be
 * adapted accordingly.
 * @csqlfn #Temporal_cmp()
 */
int
tinstant_cmp(const TInstant *inst1, const TInstant *inst2)
{
  assert(inst1); assert(inst2); assert(inst1->temptype == inst2->temptype);
  /* Compare timestamps */
  int cmp = timestamptz_cmp_internal(inst1->t, inst2->t);
  if (cmp < 0)
    return -1;
  if (cmp > 0)
    return 1;
  /* Compare values */
  if (datum_lt(tinstant_value_p(inst1), tinstant_value_p(inst2),
      temptype_basetype(inst1->temptype)))
    return -1;
  if (datum_gt(tinstant_value_p(inst1), tinstant_value_p(inst2),
      temptype_basetype(inst1->temptype)))
    return 1;
  /* The two values are equal */
  return 0;
}

/*****************************************************************************
 * Function for defining hash indexes
 * The function reuses the approach for span types for combining the hash of
 * the lower and upper bounds.
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return the 32-bit hash of a temporal instant
 * @param[in] inst Temporal instant
 * @errval UINT32_MAX
 * @csqlfn #Temporal_hash()
 */
uint32
tinstant_hash(const TInstant *inst)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(inst, UINT32_MAX);

  MeosType basetype = temptype_basetype(inst->temptype);
  /* Apply the hash function to the base type */
  uint32 value_hash = datum_hash(tinstant_value_p(inst), basetype);
  /* Apply the hash function to the timestamp */
  uint32 time_hash = int64_hash(inst->t);
  /* Merge hashes of value and timestamp */
  uint32 result = value_hash;
  result = pg_rotate_left32(result, 1);
  result ^= time_hash;
  return result;
}

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return the 64-bit hash of a temporal instant using a seed
 * @param[in] inst Temporal instant
 * @param[in] seed Seed
 * @errval UINT64_MAX
 * @csqlfn #Temporal_hash_extended()
 */
uint64
tinstant_hash_extended(const TInstant *inst, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(inst, UINT64_MAX);

  MeosType basetype = temptype_basetype(inst->temptype);
  /* Apply the hash function to the base type */
  uint64 value_hash = datum_hash_extended(tinstant_value_p(inst), basetype,
    seed);
  /* Apply the hash function to the timestamp */
  uint64 time_hash = datum_hash_extended(TimestampTzGetDatum(inst->t),
    T_TIMESTAMPTZ, seed);
  /* Merge hashes of value and timestamp */
  uint64 result = value_hash;
  result = ROTATE_HIGH_AND_LOW_32BITS(result);
  result ^= time_hash;
  return result;
}

/*****************************************************************************/
