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

#include "temporal/temporal.h"

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <common/int.h>
#include <utils/float.h>
#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <utils/varlena.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/doxygen_meos.h"
#include "temporal/lifting.h"
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/tbox.h"
#include <pgtypes.h>
#include "temporal/temporal_boxops.h"
#include "temporal/temporal_tile.h"
#include "temporal/tinstant.h"
#include "temporal/tsequence.h"
#include "temporal/tsequenceset.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/stbox.h"
#include "geo/tgeo.h"
#include "geo/tgeo_spatialfuncs.h"
#if CBUFFER
  #include "cbuffer/cbuffer.h"
#endif
#if NPOINT
  #include "npoint/tnpoint.h"
#endif
#if POINTCLOUD
  #include "pointcloud/tpcbox.h"
#endif
#if POSE
  #include "pose/pose.h"
  #include "pose/posechain.h"
#endif
#if RGEO
  #include <meos_rgeo.h>
  #include "rgeo/trgeo.h"
  #include "rgeo/trgeo_utils.h"
#endif

/*****************************************************************************
 * Parameter tests
 *****************************************************************************/

/**
 * @brief Ensure that a MEOS type has not Z dimension
 */
bool
ensure_has_not_Z(MeosType type, int16 flags)
{
  if (! MEOS_FLAGS_GET_Z(flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The %s cannot have Z dimension", meostype_name(type));
  return false;
}

/**
 * @brief Ensure that at least one of the values is true
 */
bool
ensure_one_true(bool hasshift, bool haswidth)
{
  if (hasshift || haswidth)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG,
    "At least one of the arguments shift or width must be given");
  return false;
}

/**
 * @brief Ensure that an interpolation is valid
 * @note Used for the constructor functions
 */
bool
ensure_valid_interp(MeosType temptype, interpType interp)
{
  if (interp == LINEAR && ! temptype_supports_linear(temptype))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The temporal type cannot have linear interpolation");
    return false;
  }
  return true;
}

/**
 * @brief Ensure that a temporal value has continuous, that is, step or linear,
 * interpolation
 * @details The test excludes temporal instants, which carry no interpolation,
 * and values with discrete interpolation. Therefore, the value is necessarily
 * a temporal sequence (set) whose interpolation is either step or linear.
 * @note This tests the interpolation of the value. Whether the temporal type
 * is able to carry linear interpolation is a distinct question, tested by
 * #ensure_valid_interp()
 */
bool
ensure_continuous_interp(const Temporal *temp)
{
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype != TINSTANT && ! MEOS_FLAGS_DISCRETE_INTERP(temp->flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Input must be a temporal continuous sequence (set)");
  return false;
}

/**
 * @brief Ensure that two temporal values have the same interpolation
 * @param[in] temp1,temp2 Temporal values
 */
bool
ensure_same_interp(const Temporal *temp1, const Temporal *temp2)
{
  if (MEOS_FLAGS_GET_INTERP(temp1->flags) ==
      MEOS_FLAGS_GET_INTERP(temp2->flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The temporal values must have the same interpolation");
  return false;
}

/**
 * @brief Ensure that two temporal values have the same continuous
 * interpolation
 */
bool
ensure_same_continuous_interp(int16 flags1, int16 flags2)
{
  if (MEOS_FLAGS_STEP_LINEAR_INTERP(flags1) &&
      MEOS_FLAGS_STEP_LINEAR_INTERP(flags2) &&
      MEOS_FLAGS_GET_INTERP(flags1) != MEOS_FLAGS_GET_INTERP(flags2))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The temporal values must have the same continuous interpolation");
    return false;
  }
  return true;
}

/**
 * @brief Ensure that a temporal value has linear interpolation
 */
bool
ensure_linear_interp(int16 flags)
{
  if (MEOS_FLAGS_LINEAR_INTERP(flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The temporal value must have linear interpolation");
  return false;
}

/**
 * @brief Ensure that a temporal value does not have linear interpolation
 * @details This is a precondition of the calling operation, which enumerates
 * the discrete values of the temporal value and thus cannot account for the
 * values taken between two consecutive instants. It does not state that the
 * temporal type is unable to carry linear interpolation, which is tested by
 * #ensure_valid_interp()
 */
bool
ensure_nonlinear_interp(int16 flags)
{
  if (! MEOS_FLAGS_LINEAR_INTERP(flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Operation not supported for temporal values with linear interpolation");
  return false;
}

#if MEOS
/**
 * @brief Ensure that a temporal value has a given base type
 * @param[in] temp Temporal value
 * @param[in] basetype Base type
 */
bool
ensure_temporal_isof_basetype(const Temporal *temp, MeosType basetype)
{
  if (temptype_basetype(temp->temptype) == basetype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "Operation on mixed temporal type and base type: %s, %s",
    meostype_name(temp->temptype), meostype_name(basetype));
  return false;
}
#endif /* MEOS */

/**
 * @brief Ensure that a temporal value is of a temporal type
 */
bool
ensure_temporal_isof_type(const Temporal *temp, MeosType temptype)
{
  if (temp->temptype == temptype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be of type %s", meostype_name(temptype));
  return false;
}

/**
 * @brief Ensure that two temporal values have the same temporal type
 * @param[in] temp1,temp2 Temporal values
 */
bool
ensure_same_temporal_type(const Temporal *temp1, const Temporal *temp2)
{
  if (temp1->temptype == temp2->temptype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "Operation on mixed temporal types: %s and %s",
    meostype_name(temp1->temptype), meostype_name(temp2->temptype));
  return false;
}

/**
 * @brief Ensure that a temporal value is of a given subtype
 */
bool
ensure_temporal_isof_subtype(const Temporal *temp, tempSubtype subtype)
{
  if (temp->subtype == subtype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The temporal value must be of subtype %s", tempsubtype_name(subtype));
  return false;
}

/**
 * @brief Ensure that a temporal number and a span have the same span type
 * @param[in] temp Temporal value
 * @param[in] s Span value
 */
bool
ensure_valid_tnumber_numspan(const Temporal *temp, const Span *s)
{
  VALIDATE_TNUMBER(temp, false); VALIDATE_NOT_NULL(s, false);
  if (temptype_basetype(temp->temptype) == s->basetype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "Operation on mixed temporal number and span types: %s, %s",
    meostype_name(temp->temptype), meostype_name(s->spantype));
  return false;
}

/**
 * @brief Ensure that a temporal number and a span set have the same span type
 * @param[in] temp Temporal value
 * @param[in] ss Span set value
 */
bool
ensure_valid_tnumber_numspanset(const Temporal *temp, const SpanSet *ss)
{
  VALIDATE_TNUMBER(temp, false); VALIDATE_NOT_NULL(ss, false);
  if (temptype_basetype(temp->temptype) == ss->basetype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "Operation on mixed temporal number and span set types: %s, %s",
    meostype_name(temp->temptype), meostype_name(ss->spantype));
  return false;
}

/**
 * @brief Ensure that a temporal number and a temporal box have the same span
 * type
 * @param[in] temp Temporal value
 * @param[in] box Temporal box value
 */
bool
ensure_valid_tnumber_tbox(const Temporal *temp, const TBox *box)
{
  VALIDATE_TNUMBER(temp, false); VALIDATE_NOT_NULL(box, false);
  if (MEOS_FLAGS_GET_X(box->flags) &&
      temptype_basetype(temp->temptype) != box->span.basetype)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "Operation on mixed temporal number and box span types: %s, %s",
      meostype_name(temp->temptype), meostype_name(box->span.spantype));
    return false;
  }
  return true;
}

/**
 * @brief Ensure that a temporal number and a set have the same span type
 * @param[in] temp Temporal value
 * @param[in] s Span value
 */
bool
ensure_valid_temporal_set(const Temporal *temp, const Set *s)
{
  VALIDATE_NOT_NULL(temp, false); VALIDATE_NOT_NULL(s, false);
  if (temptype_basetype(temp->temptype) == s->basetype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "Operation on mixed temporal and set types: %s, %s",
    meostype_name(temp->temptype), meostype_name(s->settype));
  return false;
}

/**
 * @brief Ensure that two temporal values have the same temporal type and, when
 * they are spatial, the same SRID as #ensure_valid_tspatial_tspatial requires,
 * since values in two reference systems are not comparable
 * @param[in] temp1,temp2 Temporal values
 */
bool
ensure_valid_temporal_temporal(const Temporal *temp1, const Temporal *temp2)
{
  VALIDATE_NOT_NULL(temp1, false); VALIDATE_NOT_NULL(temp2, false);
  if (temp1->temptype != temp2->temptype)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "Operation on mixed temporal types: %s, %s",
      meostype_name(temp1->temptype), meostype_name(temp2->temptype));
    return false;
  }
  if (tspatial_type(temp1->temptype) &&
      ! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)))
    return false;
  return true;
}

/**
 * @brief Ensure that two temporal numbers have the same span type
 * @param[in] temp1,temp2 Temporal values
 */
bool
ensure_valid_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2)
{
  VALIDATE_TNUMBER(temp1, false); VALIDATE_TNUMBER(temp2, false);
  if (temp1->temptype != temp2->temptype)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "Operation on mixed temporal number types: %s, %s",
      meostype_name(temp1->temptype), meostype_name(temp2->temptype));
    return false;
  }
  return true;
}

/*****************************************************************************/

/**
 * @brief Return true if a number is not negative
 */
bool
not_negative_datum(Datum d, MeosType basetype)
{
  assert(span_basetype(basetype));
  if (basetype == T_INT4 && DatumGetInt32(d) < 0)
    return false;
  if (basetype == T_INT8 && DatumGetInt64(d) < 0)
    return false;
  if (basetype == T_FLOAT8)
    return DatumGetFloat8(d) >= 0.0;
  /* A date and a timestamp, and an integer that is not negative */
  else if (DatumGetInt64(d) < 0)
    return false;
  return true;
}

/**
 * @brief Ensure that a number is not negative
 */
bool
ensure_not_negative_datum(Datum d, MeosType basetype)
{
  if (not_negative_datum(d, basetype))
    return true;
  char str[256];
  assert(basetype == T_INT4 || basetype == T_INT8 || basetype == T_FLOAT8 ||
    basetype == T_DATE || basetype == T_TIMESTAMPTZ);
  if (basetype == T_INT4)
    snprintf(str, sizeof(str), "%d", DatumGetInt32(d));
  else if (basetype == T_INT8)
    snprintf(str, sizeof(str), INT64_FORMAT, DatumGetInt64(d));
  else if (basetype == T_FLOAT8)
    snprintf(str, sizeof(str), "%f", DatumGetFloat8(d));
  else /* basetype == T_TIMESTAMPTZ */
    snprintf(str, sizeof(str), INT64_FORMAT, DatumGetInt64(d));
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The value cannot be negative: %s", str);
  return false;
}

/**
 * @brief Return true if a number is strictly positive
 */
bool
positive_datum(Datum d, MeosType basetype)
{
  assert(basetype == T_INT4 || basetype == T_INT8 || basetype == T_FLOAT8 ||
    basetype == T_DATE || basetype == T_TIMESTAMPTZ);
  if (basetype == T_INT4 && DatumGetInt32(d) <= 0)
    return false;
  if (basetype == T_INT8 && DatumGetInt64(d) <= 0)
    return false;
  if (basetype == T_FLOAT8 && DatumGetFloat8(d) <= 0.0)
    return false;
  /* For dates the value expected are integers */
  if (basetype == T_DATE && DatumGetInt32(d) <= 0.0)
    return false;
  /* basetype == T_TIMESTAMPTZ */
  if (DatumGetInt64(d) <= 0)
    return false;
  return true;
}

/**
 * @brief Ensure that a number is strictly positive
 */
bool
ensure_positive_datum(Datum d, MeosType basetype)
{
  assert(basetype == T_INT4 || basetype == T_INT8 || basetype == T_FLOAT8 ||
    basetype == T_DATE || basetype == T_TIMESTAMPTZ);
  if (positive_datum(d, basetype))
    return true;
  char str[256];
  if (basetype == T_INT4 || basetype == T_DATE)
    snprintf(str, sizeof(str), "%d", DatumGetInt32(d));
  else if (basetype == T_INT8 || basetype == T_TIMESTAMPTZ)
    snprintf(str, sizeof(str), INT64_FORMAT, DatumGetInt64(d));
  else /* basetype == T_FLOAT8 */
    snprintf(str, sizeof(str), "%f", DatumGetFloat8(d));
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The value must be strictly positive: %s", str);
  return false;
}

/**
 * @brief Ensure that an interval does not have a month component
 */
bool
ensure_not_month_duration(const Interval *duration)
{
  if (! duration->month)
    return true;
  char *str = pg_interval_out(duration);
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Cannot have month intervals: %s", str);
  pfree(str);
  return false;
}

/**
 * @brief Ensure that the days and the time of an interval, which
 * #interval_units adds, are a number of microseconds of 64 bits
 */
static bool
ensure_duration_units(const Interval *duration)
{
  int64 units;
  if (! pg_mul_s64_overflow(duration->day, USECS_PER_DAY, &units) &&
      ! pg_add_s64_overflow(units, duration->time, &units))
    return true;
  char *str = pg_interval_out(duration);
  meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
    "The interval is out of range: %s", str);
  pfree(str);
  return false;
}

/**
 * @brief Ensure that the width of the bins of time is valid, as
 * #ensure_positive_duration ensures a duration without months
 * @details The width holds months alone, or days and a time that are positive
 * together. A width holding months with days or a time has two parts that
 * agree on no partition of the time line
 */
bool
ensure_bin_duration(const Interval *duration)
{
  if (! ensure_finite_interval(duration))
    return false;
  if (! duration->month)
    return ensure_positive_duration(duration);
  bool mixed = duration->day != 0 || duration->time != 0;
  if (! mixed && duration->month > 0)
    return true;
  char *str = pg_interval_out(duration);
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE, mixed ?
    "The interval must not hold months with days or a time: %s" :
    "The interval must be positive: %s", str);
  pfree(str);
  return false;
}

/**
 * @brief Ensure that the width of the bins of dates is valid, as
 * #ensure_bin_duration ensures the one of the bins of time
 * @details The width holds months alone, or is a whole number of days
 */
bool
ensure_date_bin_duration(const Interval *duration)
{
  if (duration->month)
    return ensure_bin_duration(duration);
  if (! ensure_positive_duration(duration))
    return false;

  char *str;
  int64 day = USECS_PER_DAY;
  int64 tunits = interval_units(duration);
  if (tunits < day)
  {
    str = pg_interval_out(duration);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The interval must not have sub-day precision: %s", str);
    pfree(str);
    return false;
  }
  if (tunits % day != 0)
  {
    str = pg_interval_out(duration);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The interval must be a multiple of a day: %s", str);
    pfree(str);
    return false;
  }
  return true;
}

/**
 * @brief Return true if an interval is a positive duration
 */
bool
positive_duration(const Interval *duration)
{
  if (duration->month != 0)
    return false;
  Interval intervalzero;
  memset(&intervalzero, 0, sizeof(Interval));
  if (pg_interval_cmp(duration, &intervalzero) <= 0)
    return false;
  return true;
}

/**
 * @brief Ensure that an interval is a positive duration whose number of
 * microseconds, which #interval_units returns, is an integer of 64 bits
 */
bool
ensure_positive_duration(const Interval *duration)
{
  if (! ensure_finite_interval(duration))
    return false;
  if (positive_duration(duration))
    return ensure_duration_units(duration);

  if (! ensure_not_month_duration(duration))
    return false;

  char *str = pg_interval_out(duration);
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The interval must be positive: %s", str);
  pfree(str);
  return false;
}

/**
 * @brief Ensure that an interval is finite
 * @details An infinite interval moves every timestamp out of the time line and
 * states no duration, so a function that shifts, expands, bins or splits a
 * value by an interval refuses it, as #ensure_finite_timestamptz refuses an
 * infinite timestamp
 */
bool
ensure_finite_interval(const Interval *interv)
{
  if (! INTERVAL_NOT_FINITE(interv))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE, "The interval must be finite");
  return false;
}

/**
 * @brief Return true if an interval is the window of an aggregate: none of its
 * fields is negative and they are not all zero, so that adding it moves every
 * timestamp forward
 * @details A window may hold months, which #positive_duration refuses for the
 * size of a tile, since a month moves a timestamp forward whatever its length
 */
bool
positive_window(const Interval *interv)
{
  /* The fields of infinity are the largest ones */
  if (INTERVAL_NOT_FINITE(interv))
    return false;
  return interv->month >= 0 && interv->day >= 0 && interv->time >= 0 &&
    (interv->month > 0 || interv->day > 0 || interv->time > 0);
}

/**
 * @brief Ensure that an interval is the window of an aggregate, as
 * #ensure_positive_duration ensures the duration of a tile
 */
bool
ensure_positive_window(const Interval *interv)
{
  if (! ensure_finite_interval(interv))
    return false;
  if (positive_window(interv))
    return true;
  char *str = pg_interval_out(interv);
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The window must be positive with no negative field: %s", str);
  pfree(str);
  return false;
}

/*****************************************************************************
 * Reference geometry of the temporal types that carry one
 *****************************************************************************/

/**
 * @brief Return the reference geometry a temporal value carries, NULL for
 * every type that carries none
 * @details A temporal rigid geometry is a reference geometry moved by a
 * temporal pose. Its value is the geometry and the poses together, so its
 * equality, its comparison and its sort key read the geometry as well as the
 * instants. This function is the one place that recognizes such a type; it
 * reads the geometry in place, without copying the value
 * @param[in] temp Temporal value
 * @note The geometry is the argument's own, so it is read while the argument
 * lives
 */
const GSERIALIZED *
temporal_geom_p(const Temporal *temp)
{
  assert(temp);
  (void) temp;
#if RGEO
  if (temp->temptype == T_TRGEOMETRY)
    return trgeometry_geom_p(temp);
#endif /* RGEO */
  return NULL;
}

/**
 * @brief Return the temporal value an operation is to be computed on, and the
 * reference geometry it carries
 * @details A temporal rigid geometry is a temporal pose with a reference
 * geometry appended to it, and an operation that rebuilds a temporal value
 * from its instants reproduces the poses and not the geometry. Such an
 * operation therefore computes on the poses this function answers, and gives
 * the result its geometry back with #temporal_attach_geom.
 * @param[in] temp Temporal value
 * @param[out] geom Reference geometry the value carries, NULL where it carries
 * none
 * @return The temporal value to compute on, which is the argument itself for
 * every type that carries no reference geometry
 * @note The geometry is the argument's own, so it is read while the argument
 * lives, and #temporal_attach_geom copies it into the result
 */
Temporal *
temporal_strip_geom(const Temporal *temp, const GSERIALIZED **geom)
{
  assert(temp); assert(geom);
  *geom = temporal_geom_p(temp);
#if RGEO
  if (*geom)
    return trgeometry_to_tpose(temp);
#endif /* RGEO */
  return (Temporal *) temp;
}

/**
 * @brief Return whether two temporal values carry a reference geometry that
 * allows them to be combined into one
 * @details Two values carrying a reference geometry combine into one only
 * where the body is the same, since the result carries a single one. A value
 * carrying none imposes nothing.
 * @param[in] geom1,geom2 Reference geometries, NULL where a value carries none
 */
bool
temporal_geom_combinable(const GSERIALIZED *geom1, const GSERIALIZED *geom2)
{
  if (! geom1 || ! geom2)
    return true;
#if RGEO
  return ensure_same_geom(geom1, geom2);
#else
  return true;
#endif /* RGEO */
}

/**
 * @brief Return the temporal value that carries a reference geometry again
 * @param[in] geom Reference geometry, NULL where the value carries none
 * @param[in] temp Temporal value the operation computed
 * @return The temporal value the caller answers, which is the argument itself
 * where there is no geometry to give back
 * @note The argument is freed where a value carrying the geometry replaces it
 */
Temporal *
temporal_attach_geom(const GSERIALIZED *geom, Temporal *temp)
{
  if (! geom || ! temp)
    return temp;
#if RGEO
  Temporal *result = geometry_tpose_to_trgeometry_intl(geom, temp);
  pfree(temp);
  return result;
#else
  return temp;
#endif /* RGEO */
}

/**
 * @brief Give a reference geometry back to each temporal value of an array, as
 * #temporal_attach_geom gives it back to one
 * @param[in] geom Reference geometry, NULL where the values carry none
 * @param[in,out] temparr Array of temporal values, each element becoming the
 * value that carries the geometry
 * @param[in] count Number of values in the array
 */
void
temporal_attach_geom_array(const GSERIALIZED *geom, Temporal **temparr,
  int count)
{
  if (! geom || ! temparr)
    return;
  for (int i = 0; i < count; i++)
    temparr[i] = temporal_attach_geom(geom, temparr[i]);
}

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @brief Return a pointer to the precomputed bounding box of a temporal value
 * @return Return NULL for temporal instants since they do not have bounding box
 */
void *
temporal_bbox_ptr(const Temporal *temp)
{
  if (temp->subtype == TSEQUENCE)
    return TSEQUENCE_BBOX_PTR((TSequence *) temp);
  if (temp->subtype == TSEQUENCESET)
    return TSEQUENCESET_BBOX_PTR((TSequenceSet *) temp);
  /* Values of TINSTANT subtype have not bounding box */
  return NULL;
}

/**
 * @brief Return the temporal intersection of two temporal values
 * @param[in] temp1,temp2 Temporal values
 * @param[in] mode Either intersection or synchronization mode
 * @param[out] inter1,inter2 Output values
 * @return Return false if the values do not overlap on time
 */
bool
intersection_temporal_temporal(const Temporal *temp1, const Temporal *temp2,
  SyncMode mode, Temporal **inter1, Temporal **inter2)
{
  assert(temptype_subtype(temp1->subtype));
  assert(temptype_subtype(temp2->subtype));
  switch (temp1->subtype)
  {
    case TINSTANT:
      switch (temp2->subtype)
      {
        case TINSTANT:
          return intersection_tinstant_tinstant(
            (TInstant *) temp1, (TInstant *) temp2,
            (TInstant **) inter1, (TInstant **) inter2);
        case TSEQUENCE:
          return intersection_tinstant_tsequence(
            (TInstant *) temp1, (TSequence *) temp2,
            (TInstant **) inter1, (TInstant **) inter2);
        default: /* TSEQUENCESET */
          return intersection_tinstant_tsequenceset(
            (TInstant *) temp1, (TSequenceSet *) temp2,
            (TInstant **) inter1, (TInstant **) inter2);
      }
    case TSEQUENCE:
      switch (temp2->subtype)
      {
        case TINSTANT:
          return intersection_tsequence_tinstant(
            (TSequence *) temp1, (TInstant *) temp2,
            (TInstant **) inter1, (TInstant **) inter2);
        case TSEQUENCE:
          {
            bool disc1 = MEOS_FLAGS_DISCRETE_INTERP(temp1->flags);
            bool disc2 = MEOS_FLAGS_DISCRETE_INTERP(temp2->flags);
            if (disc1 && disc2)
              return intersection_tdiscseq_tdiscseq(
                  (TSequence *) temp1, (TSequence *) temp2,
                  (TSequence **) inter1, (TSequence **) inter2);
            else if (disc1 && ! disc2)
              return intersection_tdiscseq_tcontseq(
                  (TSequence *) temp1, (TSequence *) temp2,
                  (TSequence **) inter1, (TSequence **) inter2);
            else if (! disc1 && disc2)
              return intersection_tcontseq_tdiscseq(
                  (TSequence *) temp1, (TSequence *) temp2,
                  (TSequence **) inter1, (TSequence **) inter2);
            else /* !disc1 && ! disc2 */
              return synchronize_tsequence_tsequence(
                  (TSequence *) temp1, (TSequence *) temp2,
                  (TSequence **) inter1, (TSequence **) inter2,
                    mode == SYNCHRONIZE_CROSS);
          }
        default: /* TSEQUENCESET */
          return MEOS_FLAGS_DISCRETE_INTERP(temp1->flags) ?
            intersection_tdiscseq_tsequenceset(
              (TSequence *) temp1, (TSequenceSet *) temp2,
              (TSequence **) inter1, (TSequence **) inter2) :
            intersection_tsequence_tsequenceset(
                (TSequence *) temp1, (TSequenceSet *) temp2, mode,
                (TSequenceSet **) inter1, (TSequenceSet **) inter2);
      }
    default: /* TSEQUENCESET */
      switch (temp2->subtype)
      {
        case TINSTANT:
          return intersection_tsequenceset_tinstant(
            (TSequenceSet *) temp1, (TInstant *) temp2,
            (TInstant **) inter1, (TInstant **) inter2);
        case TSEQUENCE:
          return MEOS_FLAGS_DISCRETE_INTERP(temp2->flags) ?
            intersection_tsequenceset_tdiscseq(
              (TSequenceSet *) temp1, (TSequence *) temp2,
              (TSequence **) inter1, (TSequence **) inter2) :
            synchronize_tsequenceset_tsequence(
              (TSequenceSet *) temp1, (TSequence *) temp2, mode,
              (TSequenceSet **) inter1, (TSequenceSet **) inter2);
        default: /* TSEQUENCESET */
          return synchronize_tsequenceset_tsequenceset(
            (TSequenceSet *) temp1, (TSequenceSet *) temp2, mode,
            (TSequenceSet **) inter1, (TSequenceSet **) inter2);
      }
  }
}

/**
 * @brief Synchronize a temporal point and a temporal float that a constructor
 * combines into one temporal value
 * @details The synchronization is the one of #intersection_temporal_temporal
 * without adding crossings. The steps of a float over a point with linear
 * interpolation are kept as linear sequences, a new one starting where the
 * float changes, since one linear sequence does not hold them
 * @param[in] tpoint Temporal point
 * @param[in] tfloat Temporal float
 * @param[out] sync1,sync2 Output values
 * @return Return false if the values do not overlap on time
 */
bool
synchronize_tpoint_tfloat(const Temporal *tpoint, const Temporal *tfloat,
  Temporal **sync1, Temporal **sync2)
{
  assert(tpoint); assert(tfloat); assert(tfloat->temptype == T_TFLOAT);
  if (! MEOS_FLAGS_LINEAR_INTERP(tpoint->flags) ||
      ! MEOS_FLAGS_STEP_INTERP(tfloat->flags))
    return intersection_temporal_temporal(tpoint, tfloat, SYNCHRONIZE_NOCROSS,
      sync1, sync2);

  Temporal *linear = temporal_set_interp(tfloat, LINEAR);
  bool result = intersection_temporal_temporal(tpoint, linear,
    SYNCHRONIZE_NOCROSS, sync1, sync2);
  pfree(linear);
  return result;
}

/*****************************************************************************
 * Version functions
 *****************************************************************************/

#define MOBDB_VERSION_STR_MAXLEN 256
/**
 * @ingroup meos_misc
 * @brief Return the version of the MEOS library
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @return A string the caller frees, as the one of #meos_full_version
 * @csqlfn #Meos_version()
 */
char *
meos_version(size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  return cstring_size(pstrdup(MEOS_VERSION_STRING), size_out);
}

/**
 * @ingroup meos_misc
 * @brief Return the versions of the MEOS library and its dependencies
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Meos_full_version()
 */
char *
meos_full_version(size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  PJ_INFO pji = proj_info();
  const char *proj_vers = pji.version;
  const char *json_c_vers = json_c_version();

  char *result = palloc(MOBDB_VERSION_STR_MAXLEN);
  size_t len = snprintf(result, MOBDB_VERSION_STR_MAXLEN,
    "%s, %s, %s, PROJ %s, JSON-C %s",
    MEOS_VERSION_STRING, POSTGRESQL_VERSION_STRING,
    POSTGIS_VERSION_STRING, proj_vers, json_c_vers);
  result[len] = '\0';
  return cstring_size(result, size_out);
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal value from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @param[in] temptype Temporal type
 * @csqlfn #Temporal_in()
 */
Temporal *
temporal_in(const char *str, MeosType temptype)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return temporal_parse(&str, temptype);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal value,
 * the output of every temporal type, as #temporal_as_wkb writes its
 * Well-Known Binary
 * @param[in] temp Temporal value
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Temporal_out(), #Temporal_as_text()
 */
char *
temporal_out(const Temporal *temp, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

#if RGEO
  /* A temporal rigid geometry writes its reference geometry before its poses */
  if (temp->temptype == T_TRGEOMETRY)
    return trgeometry_out(temp, maxdd, size_out);
#endif /* RGEO */
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_out((TInstant *) temp, maxdd, size_out);
    case TSEQUENCE:
      return tsequence_out((TSequence *) temp, maxdd, size_out);
    default: /* TSEQUENCESET */
      return tsequenceset_out((TSequenceSet *) temp, maxdd, size_out);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_inout
 * @brief Return the Well-Known Text (WKT) representation of an array of
 * temporal values
 * @param[in] temparr Array of temporal values
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Number of decimal digits
 * @csqlfn #Temporalarr_as_text()
 */
char **
temparr_out(const Temporal **temparr, int count, int maxdd)
{
  size_t str_size;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temparr, NULL);
  if (! ensure_positive(count) || ! ensure_not_negative(maxdd))
    return NULL;

  char **result = palloc(sizeof(text *) * count);
  for (int i = 0; i < count; i++)
    result[i] = temporal_out(temparr[i], maxdd, &str_size);
  return result;
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal boolean from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @csqlfn #Temporal_in(), #Temporal_from_text()
 */
Temporal *
tbool_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL); 
  return temporal_parse(&str, T_TBOOL);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal integer from its Well-Known Text (WKT) 
 * representation
 * @param[in] str String
 * @csqlfn #Temporal_in(), #Temporal_from_text()
 */
Temporal *
tint_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL); 
  return temporal_parse(&str, T_TINT);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal big integer from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @csqlfn #Temporal_in(), #Temporal_from_text()
 */
Temporal *
tbigint_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return temporal_parse(&str, T_TBIGINT);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal float from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Temporal_in(), #Temporal_from_text()
 */
Temporal *
tfloat_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL); 
  return temporal_parse(&str, T_TFLOAT);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal text from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Temporal_in(), #Temporal_from_text()
 */
Temporal *
ttext_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL); 
  return temporal_parse(&str, T_TTEXT);
}

/*****************************************************************************/

/*****************************************************************************
 * Constructor functions
 ****************************************************************************/

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a copy of a temporal value
 * @param[in] temp Temporal value
 */
Temporal *
temporal_copy(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  Temporal *result = palloc(VARSIZE(temp));
  memcpy(result, temp, VARSIZE(temp));
  return result;
}

/**
 * @brief Return a temporal discrete sequence from a base value and time frame
 * of another temporal discrete sequence
 */
static TSequence *
tdiscseq_from_base_temp(Datum value, MeosType temptype, const TSequence *seq)
{
  assert(seq); assert(MEOS_FLAGS_DISCRETE_INTERP(seq->flags));
  /* A value that an instant cannot hold leaves nothing to construct */
  if (! ensure_valid_tinstant_value(value, temptype))
    return NULL;
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    instants[i] = tinstant_make_intl(value, temptype,
      TSEQUENCE_INST_N(seq, i)->t);
  return tsequence_make_free(instants, seq->count, true, true, DISCRETE,
    NORMALIZE_NO);
}

/**
 * @brief Return a temporal sequence from a base value and the time frame of
 * another temporal sequence
 */
TSequence *
tsequence_from_base_temp(Datum value, MeosType temptype, const TSequence *seq)
{
  assert(seq);
  return MEOS_FLAGS_DISCRETE_INTERP(seq->flags) ? 
    tdiscseq_from_base_temp(value, temptype, seq) :
    tsequence_from_base_tstzspan(value, temptype, &seq->period,
      temptype_supports_linear(temptype) ? LINEAR : STEP);
}

/**
 * @brief Return a temporal sequence set from a base value and the time
 * frame of another temporal sequence set
 * @param[in] value Base value
 * @param[in] temptype Temporal type
 * @param[in] ss Sequence set
 * @note The interpolation of the result is step or linear depending on whether
 * the base type is continous or not.
 */
TSequenceSet *
tsequenceset_from_base_temp(Datum value, MeosType temptype,
  const TSequenceSet *ss)
{
  assert(ss);
  interpType interp = temptype_supports_linear(temptype) ? LINEAR : STEP;
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    sequences[i] = tsequence_from_base_tstzspan(value, temptype, &seq->period,
      interp);
    /* The first sequence refuses a value that every sequence refuses */
    if (! sequences[i])
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
  }
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal value from a base value and the time frame of
 * another temporal value
 * @note For continuous sequence (sets), the resulting interpolation is linear
 * or step depending on whether the argument temporal type is, respectively,
 * continuous or not.
 * @param[in] value Value
 * @param[in] temptype Type of the resulting temporal value
 * @param[in] temp Temporal value
 */
Temporal *
temporal_from_base_temp(Datum value, MeosType temptype, const Temporal *temp)
{
  assert(temp);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tinstant_make(value, temptype,
        ((TInstant *) temp)->t);
    case TSEQUENCE:
      return (Temporal *) tsequence_from_base_temp(value, temptype,
        (TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) tsequenceset_from_base_temp(value, temptype,
        (TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal boolean from a boolean and the time frame of
 * another temporal value
 * @param[in] b Value
 * @param[in] temp Temporal value
 */
Temporal *
tbool_from_base_temp(bool b, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); 
  return temporal_from_base_temp(BoolGetDatum(b), T_TBOOL, temp);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal integer from an integer and the time frame of
 * another temporal value
 * @param[in] i Value
 * @param[in] temp Temporal value
 */
Temporal *
tint_from_base_temp(int32 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); 
  return temporal_from_base_temp(Int32GetDatum(i), T_TINT, temp);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal big integer from an big integer and the time frame
 * of another temporal value
 * @param[in] i Value
 * @param[in] temp Temporal value
 */
Temporal *
tbigint_from_base_temp(int64 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  return temporal_from_base_temp(Int64GetDatum(i), T_TBIGINT, temp);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal float from a float and the time frame of
 * another temporal value
 * @param[in] d Value
 * @param[in] temp Temporal value
 */
Temporal *
tfloat_from_base_temp(double d, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); 
  if (! ensure_finite(d))
    return NULL;
  return temporal_from_base_temp(Float8GetDatum(d), T_TFLOAT, temp);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal text from a text and the time frame of
 * another temporal value
 * @param[in] txt Value
 * @param[in] temp Temporal value
 */
Temporal *
ttext_from_base_temp(const text *txt, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(txt, NULL); VALIDATE_NOT_NULL(temp, NULL); 
  return temporal_from_base_temp(PointerGetDatum(txt), T_TTEXT, temp);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @brief Convert a Boolean into an integer
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_bool_to_int(Datum d)
{
  return Int32GetDatum((int) DatumGetBool(d));
}

/**
 * @brief Convert an integer into a big integer
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_int_to_bigint(Datum d)
{
  return Int64GetDatum((int64) DatumGetInt32(d));
}

/**
 * @brief Convert an integer into a float
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_int_to_float(Datum d)
{
  return Float8GetDatum((double) DatumGetInt32(d));
}

/**
 * @brief Convert a big integer into an integer
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_bigint_to_int(Datum d)
{
  return Int32GetDatum((int) DatumGetInt64(d));
}

/**
 * @brief Convert a big integer into a float
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_bigint_to_float(Datum d)
{
  return Float8GetDatum((double) DatumGetInt64(d));
}

/**
 * @brief Convert a float into an integer
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_float_to_int(Datum d)
{
  return Int32GetDatum((int) DatumGetFloat8(d));
}

/**
 * @brief Convert a float into a big integer
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_float_to_bigint(Datum d)
{
  return Int64GetDatum((int64) DatumGetFloat8(d));
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal Boolean into a temporal integer
 * @param[in] temp Temporal value
 * @csqlfn #Tbool_to_tint()
 */
Temporal *
tbool_to_tint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_bool_to_int;
  lfinfo.argtype[0] = T_TBOOL;
  lfinfo.restype = T_TINT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal integer into a temporal big integer
 * @param[in] temp Temporal value
 * @csqlfn #Tint_to_tbigint()
 */
Temporal *
tint_to_tbigint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_int_to_bigint;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TINT;
  lfinfo.restype = T_TBIGINT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal integer into a temporal float
 * @param[in] temp Temporal value
 * @csqlfn #Tint_to_tfloat()
 */
Temporal *
tint_to_tfloat(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_int_to_float;
  lfinfo.argtype[0] = T_TINT;
  lfinfo.restype = T_TFLOAT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal big integer into a temporal integer
 * @param[in] temp Temporal value
 * @csqlfn #Tbigint_to_tint()
 */
Temporal *
tbigint_to_tint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);

  /* Return NULL if there is overflow, a temporal integer holding no value
   * at the maximum of its type */
  if (ever_ge_temporal_base(temp, INT_MAX) ||
      ever_lt_temporal_base(temp, INT_MIN))
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
      "Integer out of range");
    return NULL;
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_bigint_to_int;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TBIGINT;
  lfinfo.restype = T_TINT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal big integer into a temporal float
 * @param[in] temp Temporal value
 * @csqlfn #Tbigint_to_tfloat()
 */
Temporal *
tbigint_to_tfloat(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_bigint_to_float;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TBIGINT;
  lfinfo.restype = T_TFLOAT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal float into a temporal integer
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_to_tint()
 */
Temporal *
tfloat_to_tint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (MEOS_FLAGS_LINEAR_INTERP(temp->flags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot cast temporal float with linear interpolation to temporal integer");
    return NULL;
  }
  /* Ensure that each value truncates to an integer, as #tbigint_to_tint
   * ensures it for a big integer */
  if (ever_ge_temporal_base(temp, Float8GetDatum(2147483648.0)) ||
      ever_le_temporal_base(temp, Float8GetDatum(-2147483649.0)))
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE, "integer out of range");
    return NULL;
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_float_to_int;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TINT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal float into a temporal big integer
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_to_tbigint()
 */
Temporal *
tfloat_to_tbigint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (MEOS_FLAGS_LINEAR_INTERP(temp->flags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot cast temporal float with linear interpolation to temporal big integer");
    return NULL;
  }
  /* Ensure that each value truncates to a big integer, the bounds being
   * those of FLOAT8_FITS_IN_INT64 */
  if (ever_ge_temporal_base(temp, Float8GetDatum(0x1p63)) ||
      ever_lt_temporal_base(temp, Float8GetDatum(-0x1p63)))
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE, "bigint out of range");
    return NULL;
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_float_to_bigint;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TBIGINT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument the time span of a temporal value
 * @param[in] temp Temporal value
 * @param[out] s Span
 */
void
temporal_set_tstzspan(const Temporal *temp, Span *s)
{
  assert(temp); assert(s);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      tinstant_set_tstzspan((TInstant *) temp, s);
      break;
    case TSEQUENCE:
      tsequence_set_tstzspan((TSequence *) temp, s);
      break;
    default: /* TSEQUENCESET */
      tsequenceset_set_tstzspan((TSequenceSet *) temp, s);
  }
  return;
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Return the bounding period of a temporal value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_to_tstzspan()
 */
Span *
temporal_to_tstzspan(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  Span *result = palloc(sizeof(Span));
  temporal_set_tstzspan(temp, result);
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument the value span of a temporal number
 * @param[in] temp Temporal value
 * @param[out] s Span
 */
void
tnumber_set_span(const Temporal *temp, Span *s)
{
  assert(temp); assert(s); assert(tnumber_type(temp->temptype));
  assert(temptype_subtype(temp->subtype));

  MeosType basetype = temptype_basetype(temp->temptype);
  MeosType spantype = basetype_spantype(basetype);
  if (temp->subtype == TINSTANT)
  {
    Datum value = tinstant_value_p((TInstant *) temp);
    span_set(value, value, true, true, basetype, spantype, s);
  }
  else
  {
    const TBox *box = (const TBox *) temporal_bbox_ptr(temp);
    memcpy(s, &box->span, sizeof(Span));
  }
  return;
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Return the value span of a temporal number
 * @param[in] temp Temporal value
 * @csqlfn #Tnumber_to_span()
 */
Span *
tnumber_to_span(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, NULL); 
  Span *result = palloc(sizeof(Span));
  tnumber_set_span(temp, result);
  return result;
}

/**
 * @ingroup meos_temporal_conversion
 * @brief Convert a temporal number into a temporal box
 * @param[in] temp Temporal value
 * @csqlfn #Tnumber_to_tbox()
 */
TBox *
tnumber_to_tbox(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, NULL); 
  TBox *result = palloc(sizeof(TBox));
  tnumber_set_tbox(temp, result);
  return result;
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @brief Return the function for rounding a base type
 */
datum_func2
round_fn(MeosType basetype)
{
  assert(meos_basetype(basetype));
  switch (basetype)
  {
    case T_FLOAT8:
      return &datum_float_round;
    case T_GEOMETRY:
    case T_GEOGRAPHY:
      return &datum_geo_round;
#if CBUFFER
    case T_CBUFFER:
      return &datum_cbuffer_round;
#endif
#if NPOINT
    case T_NPOINT:
      return &datum_npoint_round;
#endif
#if POSE
    case T_POSE:
      return &datum_pose_round;
    case T_POSECHAIN:
      return &datum_posechain_round;
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown round function for type: %s", meostype_name(basetype));
    return NULL;
  }
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value rounded to a given number of decimal places
 * @param[in] temp Temporal value
 * @param[in] maxdd Maximum number of decimal digits to output
 * @csqlfn #Temporal_round()
 */
Temporal *
temporal_round(const Temporal *temp, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) round_fn(temptype_basetype(work->temptype));
  /* A base type carrying no decimal has no round function and #round_fn
   * reports it, so the decline is propagated rather than lifted */
  if (! lfinfo.func)
  {
    if (work != temp)
      pfree(work);
    return NULL;
  }
  lfinfo.numparam = 1;
  lfinfo.param[0] = Int32GetDatum(maxdd);
  lfinfo.argtype[0] = work->temptype;
  lfinfo.restype = work->temptype;
  /* Rounding to a precision finer than the segment's variation is effectively
   * affine; the chord-of-f deviation is bounded by 0.5*10^-maxdd which is below
   * the user-requested precision.  Treat as affine and inherit interpolation. */
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(work->flags);
  Temporal *result = tfunc_temporal(work, &lfinfo);
  if (work != temp)
    pfree(work);
  if (! geom || ! result)
    return result;
  /* The reference geometry is rounded as the poses are */
  GSERIALIZED *geom_round = geo_round(geom, maxdd);
  if (! geom_round)
  {
    pfree(result);
    return NULL;
  }
  result = temporal_attach_geom(geom_round, result);
  pfree(geom_round);
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return an array of temporal values rounded to a given number of
 * decimal places
 * @param[in] temparr Array of temporal values
 * @param[in] count Number of values in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Temporalarr_round()
 */
Temporal **
temparr_round(const Temporal **temparr, int count, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temparr, NULL);
  if (! ensure_positive(count) || ! ensure_not_negative(maxdd))
    return NULL;

  Temporal **result = palloc(sizeof(Temporal *) * count);
  for (int i = 0; i < count; i++)
    result[i] = temporal_round(temparr[i], maxdd);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_base_types
 * @brief Return a float number rounded to a given number of decimal places
 * @param[in] d Value
 * @param[in] maxdd Maximum number of decimal digits
 * @errval DBL_MAX
 * @csqlfn #Float_round()
 */
double
float_round(double d, int maxdd)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(d))
    return DBL_MAX;
  if (! ensure_not_negative(maxdd))
    return DBL_MAX;
  return float8_round(d, maxdd);
}

/**
 * @brief Return a float number rounded to a given number of decimal places
 */
Datum
datum_float_round(Datum value, Datum size)
{
  return Float8GetDatum(float8_round(DatumGetFloat8(value),
    DatumGetInt32(size)));
}

/*****************************************************************************/

/**
 * @brief Return a number rounded down to the nearest integer
 */
Datum
datum_floor(Datum value)
{
  return Float8GetDatum(floor(DatumGetFloat8(value)));
}

/**
 * @brief Return a number rounded up to the nearest integer
 */
Datum
datum_ceil(Datum value)
{
  return Float8GetDatum(ceil(DatumGetFloat8(value)));
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal float rounded down to the nearest temporal integer
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_floor()
 */
Temporal *
tfloat_floor(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_floor;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal float rounded up to the nearest temporal integer
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_ceil()
 */
Temporal *
tfloat_ceil(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_ceil;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_transf
 * @brief Return a float converted from radians to degrees
 * @param[in] value Value
 * @param[in] normalize True when the result is normalized
 * @errval DBL_MAX
 * @csqlfn #Float_degrees()
 */
double
float_degrees(double value, bool normalize)
{
  if (! ensure_finite(value))
    return DBL_MAX;
  double result = DatumGetFloat8(datum_degrees(Float8GetDatum(value),
    BoolGetDatum(normalize)));
  /* An infinite value has no normalized angle */
  if (! ensure_finite_result(result))
    return DBL_MAX;
  return result;
}

/**
 * @brief Return a double converted from radians to degrees
 * @note A value beyond the largest double divided by the degrees of a
 * radian raises an error (#float8_div)
 */
Datum
datum_degrees(Datum value, Datum normalize)
{
  double result = float8_div(DatumGetFloat8(value), RADIANS_PER_DEGREE);
  if (DatumGetBool(normalize))
  {
    /* The value would be in the range (-360, 360) */
    result = fmod(result, 360.0);
    if (result < 0)
      result += 360.0; /* The value would be in the range [0, 360) */
  }
  /* fmod() of a negative multiple of 360 is -0.0 */
  return Float8GetDatum(double_zero_canon(result));
}

/**
 * @brief Return a double converted from degrees to radians
 */
Datum
datum_radians(Datum value)
{
  return Float8GetDatum(float8_mul(DatumGetFloat8(value), RADIANS_PER_DEGREE));
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal float transformed from radians to degrees
 * @param[in] temp Temporal value
 * @param[in] normalize True when the result is normalized
 * @csqlfn #Tfloat_degrees()
 */
Temporal *
tfloat_degrees(const Temporal *temp, bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_degrees;
  lfinfo.numparam = 1;
  lfinfo.param[0] = BoolGetDatum(normalize);
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  /* Scale by 180/pi is affine: linear input -> linear output */
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal float transformed from degrees to radians
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_radians()
 */
Temporal *
tfloat_radians(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_radians;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  /* Scale by pi/180 is affine: linear input -> linear output */
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a copy of a temporal value without any extra storage space
 * @param[in] temp Temporal value
 */
Temporal *
temporal_compact(const Temporal *temp)
{
  assert(temp);
  assert(temptype_subtype(temp->subtype));
  /* A value rebuilt from its instants reproduces the poses of a value
   * carrying a reference geometry and not the geometry, which is given back
   * through #temporal_strip_geom and #temporal_attach_geom */
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  Temporal *result;
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_copy((TInstant *) work);
      break;
    case TSEQUENCE:
      result = (Temporal *) tsequence_compact((TSequence *) work);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_compact((TSequenceSet *) work);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

#if MEOS
/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence (set) that keepsg only the last n instants
 * or sequences
 * @param[in] temp Temporal value
 * @param[in] count Number of instants or sequences kept
 */
void
temporal_restart(Temporal *temp, int count)
{
  assert(temp); assert(count > 0);
  assert(temptype_subtype(temp->subtype));
  assert(temp->subtype != TINSTANT);

  if (temp->subtype == TSEQUENCE)
    tsequence_restart((TSequence *) temp, count);
  else /* temp->subtype == TSEQUENCESET */
    tsequenceset_restart((TSequenceSet *) temp, count);
  return;
}
#endif /* MEOS */

/*****************************************************************************/

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value transformed to a temporal instant
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_as_tinstant()
 */
TInstant *
temporal_as_tinstant(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_copy((TInstant *) temp);
    case TSEQUENCE:
      return tsequence_as_tinstant((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tsequenceset_as_tinstant((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal value transformed to a temporal sequence
 * @param[in] temp Temporal value
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequence()
 */
TSequence *
temporal_tsequence(const Temporal *temp, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_valid_interp(temp->temptype, interp))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
    return tinstant_as_tsequence((TInstant *) temp, interp);

  /* A sequence set is a sequence when it has a single one */
  const TSequence *seq;
  if (temp->subtype == TSEQUENCE)
    seq = (const TSequence *) temp;
  else
  {
    const TSequenceSet *ss = (const TSequenceSet *) temp;
    if (ss->count != 1)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Cannot transform input value to a temporal sequence");
      return NULL;
    }
    seq = TSEQUENCESET_SEQ_N(ss, 0);
  }

  /* The answer of tsequence_set_interp is a sequence set where the value is
   * not one sequence in the interpolation asked for: a discrete sequence with
   * several instants, or a step sequence that changes value, asked for a step
   * or a linear one. A set of one sequence is answered as that sequence, a
   * set of several is refused. */
  Temporal *result = tsequence_set_interp(seq, interp);
  if (! result || result->subtype == TSEQUENCE)
    return (TSequence *) result;
  const TSequenceSet *rss = (const TSequenceSet *) result;
  if (rss->count == 1)
  {
    TSequence *result1 = tsequence_copy(TSEQUENCESET_SEQ_N(rss, 0));
    pfree(result);
    return result1;
  }
  pfree(result);
  /* The first character should be transformed to lowercase */
  char *str = pstrdup(interptype_name(interp));
  str[0] = tolower(str[0]);
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Cannot transform input value to a temporal sequence with %s interpolation",
    str);
  pfree(str);
  return NULL;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value transformed to a temporal sequence
 * @param[in] temp Temporal value
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequence()
 */
TSequence *
temporal_as_tsequence(const Temporal *temp, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  /* If the interpolation was not given, keep the one of the value, an
   * instant taking the default one of its type */
  if (interp == INTERP_NONE)
  {
    if (temp->subtype == TINSTANT)
      interp = MEOS_FLAGS_GET_CONTINUOUS(temp->flags) ? LINEAR : STEP;
    else
      interp = MEOS_FLAGS_GET_INTERP(temp->flags);
  }
  return temporal_tsequence(temp, interp);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal value transformed to a temporal sequence set
 * @param[in] temp Temporal value
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequenceset()
 */
TSequenceSet *
temporal_tsequenceset(const Temporal *temp, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_valid_interp(temp->temptype, interp))
    return NULL;
  /* Discrete interpolation is only valid for TSequence */
  if (interp == DISCRETE)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The temporal sequence set cannot have discrete interpolation");
    return NULL;
  }

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_as_tsequenceset((TInstant *) temp, interp);
    case TSEQUENCE:
      return tsequence_to_tsequenceset_interp((TSequence *) temp, interp);
    default: /* TSEQUENCESET */
      /* Since interp != DISCRETE the result subtype is TSequenceSet */
      return (TSequenceSet *) tsequenceset_set_interp((TSequenceSet *) temp,
        interp);
  }
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value transformed to a temporal sequence set
 * @param[in] temp Temporal value
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequenceset()
 */
TSequenceSet *
temporal_as_tsequenceset(const Temporal *temp, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  /* If the interpolation was not given */
  if (interp == INTERP_NONE)
  {
    interp = MEOS_FLAGS_GET_INTERP(temp->flags);
    if (interp == INTERP_NONE || interp == DISCRETE)
      interp = MEOS_FLAGS_GET_CONTINUOUS(temp->flags) ? LINEAR : STEP;
  }
  return temporal_tsequenceset(temp, interp);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value transformed to an interpolation
 * @param[in] temp Temporal value
 * @param[in] interp Interpolation
 * @errval NULL
 * @csqlfn #Temporal_set_interp()
 */
Temporal *
temporal_set_interp(const Temporal *temp, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_valid_interp(temp->temptype, interp))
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
      result = (Temporal *) tinstant_as_tsequence((TInstant *) work, interp);
      break;
    case TSEQUENCE:
      result = (Temporal *) tsequence_set_interp((TSequence *) work, interp);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_set_interp((TSequenceSet *) work,
        interp);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal number with the value dimension shifted and/or
 * scaled by two values
 * @param[in] temp Temporal value
 * @param[in] shift Value for shifting the temporal value
 * @param[in] width Width of the result
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 * @csqlfn #Tnumber_shift_value(), #Tnumber_scale_value(),
 *   #Tnumber_shift_scale_value()
 */
Temporal *
tnumber_shift_scale_value(const Temporal *temp, Datum shift, Datum width,
  bool hasshift, bool haswidth)
{
  assert(temp);
  MeosType basetype = temptype_basetype(temp->temptype);
  /* Ensure the validity of the arguments */
  if (! ensure_one_true(hasshift, haswidth) ||
      (width && ! ensure_positive_datum(width, basetype)))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (hasshift) ?
        (Temporal *) tnumberinst_shift_value((TInstant *) temp, shift) :
        (Temporal *) tinstant_copy((TInstant *) temp);
    case TSEQUENCE:
      return (Temporal *) tnumberseq_shift_scale_value((TSequence *) temp,
        shift, width, hasshift, haswidth);
    default: /* TSEQUENCESET */
      return (Temporal *) tnumberseqset_shift_scale_value((TSequenceSet *) temp,
        shift, width, hasshift, haswidth);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal value shifted and/or scaled by two intervals
 * @param[in] temp Temporal value
 * @param[in] shift Interval for shift, NULL for none
 * @param[in] duration Interval for scale, NULL for none
 * @pre At least one of the two intervals is given
 * @csqlfn #Temporal_shift_time(), #Temporal_scale_time(),
 *   #Temporal_shift_scale_time()
 */
Temporal *
temporal_shift_scale_time_intl(const Temporal *temp, const Interval *shift,
  const Interval *duration)
{
  assert(temp); assert(shift || duration);
  assert(! duration || positive_duration(duration));
  assert(! shift || ! INTERVAL_NOT_FINITE(shift));
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (shift) ?
        (Temporal *) tinstant_shift_time((TInstant *) temp, shift) :
        (Temporal *) tinstant_copy((TInstant *) temp);
    case TSEQUENCE:
      return (Temporal *) tsequence_shift_scale_time((TSequence *) temp,
        shift, duration);
    default: /* TSEQUENCESET */
      return (Temporal *) tsequenceset_shift_scale_time((TSequenceSet *) temp,
        shift, duration);
  }
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value shifted by an interval
 * @param[in] temp Temporal value
 * @param[in] shift Interval for shifting the temporal value
 * @csqlfn #Temporal_shift_time()
 */
Temporal *
temporal_shift_time(const Temporal *temp, const Interval *shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(shift, NULL);
  if (! ensure_finite_interval(shift))
    return NULL;
  return temporal_shift_scale_time_intl(temp, shift, NULL);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the occurrence of a temporal value at an origin
 * @details A temporal value describing a periodic phenomenon from a
 * reference origin, its template, occurs again at every other origin, such as
 * the origin of another service day given by #dateset_origins. The occurrence
 * at an origin is the template shifted by the elapsed duration from the
 * reference origin to that origin, so that every instant keeps its distance
 * from the origin.
 * @param[in] temp Temporal value, the template
 * @param[in] reference Reference origin of the template
 * @param[in] origin Origin of the occurrence
 * @errval NULL
 * @note Built as #temporal_shift_time, with an interval of microseconds
 * @csqlfn #Temporal_occurrence()
 */
Temporal *
temporal_occurrence(const Temporal *temp, TimestampTz reference, TimestampTz origin)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_finite_timestamptz(reference) || ! ensure_finite_timestamptz(origin))
    return NULL;
  Interval shift = {0};
  if (pg_sub_s64_overflow(origin, reference, &shift.time))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "timestamp out of range");
    return NULL;
  }
  return temporal_shift_scale_time_intl(temp, &shift, NULL);
}

/**
 * @brief Return the position of the first value of a timestamptz set after a
 * timestamptz, or the number of values when there is none
 * @param[in] s Set
 * @param[in] t Timestamptz
 * @param[in] inc True when a value equal to the timestamptz is after it
 * @note Built on the binary search of #set_find_value
 */
static int
tstzset_first_after(const Set *s, TimestampTz t, bool inc)
{
  int loc;
  if (set_find_value(s, TimestampTzGetDatum(t), &loc))
    return inc ? loc : loc + 1;
  /* The location is the last value the search read */
  return (DatumGetTimestampTz(SET_VAL_N(s, loc)) < t) ? loc + 1 : loc;
}

/**
 * @brief Subtract two timestamps, saturating at the extreme values
 */
static TimestampTz
tstz_minus_saturate(TimestampTz t, int64 d)
{
  TimestampTz result;
  if (pg_sub_s64_overflow(t, d, &result))
    return (d > 0) ? PG_INT64_MIN : PG_INT64_MAX;
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the origins at which the occurrence of a temporal value meets
 * a period
 * @details The occurrence at an origin is the template shifted by the
 * elapsed duration from the reference origin to that origin, as in
 * #temporal_occurrence. Its period, the period of the template so shifted,
 * overlaps the period given exactly when the origin lies between the start of
 * the period minus the end of the template, and the end of the period minus
 * the start of the template, both measured from the reference origin, a bound
 * included when the two bounds it is computed from are. Two binary searches
 * in the origins find them.
 * @param[in] temp Temporal value, the template
 * @param[in] reference Reference origin of the template
 * @param[in] origins Origins, a timestamptz set
 * @param[in] s Period, a timestamptz span
 * @return The origins, or @p NULL when no occurrence meets the period
 * @errval NULL
 * @csqlfn #Temporal_occurrence_origins()
 */
Set *
temporal_occurrence_origins(const Temporal *temp, TimestampTz reference,
  const Set *origins, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_TSTZSET(origins, NULL);
  VALIDATE_TSTZSPAN(s, NULL);
  if (! ensure_finite_timestamptz(reference))
    return NULL;

  Span p;
  temporal_set_tstzspan(temp, &p);
  /* Offsets of the start and the end of the template from its origin */
  int64 umin, umax;
  if (pg_sub_s64_overflow(DatumGetTimestampTz(p.lower), reference, &umin) ||
      pg_sub_s64_overflow(DatumGetTimestampTz(p.upper), reference, &umax))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "timestamp out of range");
    return NULL;
  }
  TimestampTz lower = tstz_minus_saturate(DatumGetTimestampTz(s->lower), umax);
  TimestampTz upper = tstz_minus_saturate(DatumGetTimestampTz(s->upper), umin);
  bool lower_inc = p.upper_inc && s->lower_inc;
  bool upper_inc = p.lower_inc && s->upper_inc;

  int first = tstzset_first_after(origins, lower, lower_inc);
  int last = tstzset_first_after(origins, upper, ! upper_inc) - 1;
  if (first > last)
    return NULL;
  int count = last - first + 1;
  Datum *values = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; i++)
    values[i] = SET_VAL_N(origins, first + i);
  return set_make_free(values, count, T_TIMESTAMPTZ, ORDER_NO);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the occurrences of a temporal value that meet a period, with
 * their origins
 * @details The occurrences are those at the origins that
 * #temporal_occurrence_origins finds, each built by #temporal_occurrence, in
 * the order of the origins; no other occurrence is built.
 * @param[in] temp Temporal value, the template
 * @param[in] reference Reference origin of the template
 * @param[in] origins Origins, a timestamptz set
 * @param[in] s Period, a timestamptz span
 * @param[out] occ_origins Array of the origins of the occurrences
 * @param[out] count Number of values in the output arrays
 * @return The occurrences, or @p NULL with a count of zero when no
 * occurrence meets the period
 * @errval NULL
 * @note The out parameters are set as #temporal_time_split sets them
 * @csqlfn #Temporal_occurrences()
 * @csqlrows #temporal_occurrence_origins()
 */
Temporal **
temporal_occurrences(const Temporal *temp, TimestampTz reference,
  const Set *origins, const Span *s, TimestampTz **occ_origins, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(occ_origins, NULL);
  Set *found = temporal_occurrence_origins(temp, reference, origins, s);
  if (! found)
    return NULL;
  Temporal **result = palloc(sizeof(Temporal *) * found->count);
  TimestampTz *orig = palloc(sizeof(TimestampTz) * found->count);
  for (int i = 0; i < found->count; i++)
  {
    orig[i] = DatumGetTimestampTz(SET_VAL_N(found, i));
    result[i] = temporal_occurrence(temp, reference, orig[i]);
  }
  *count = found->count;
  *occ_origins = orig;
  pfree(found);
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the estimated number of occurrences of a periodic temporal
 * value that meet a period, from the means of the statistics of its origins
 * and template
 * @details An occurrence meets the period exactly when its origin lies in an
 * interval as long as the period plus the duration of the template, as
 * #temporal_occurrence_origins finds them. With origins spread evenly over the
 * time span of their set, the number in that interval is the number of
 * origins times the share of the span it covers, at most all of them. The
 * means carry no position, so a period outside the span of the origins is
 * estimated as one inside it; with constant arguments
 * #temporal_occurrence_origins gives the exact number.
 * @param[in] origins Mean number of origins of a set, at least 0
 * @param[in] origins_length Mean length of the time span of a set of origins,
 * in seconds; 0 or less when unknown, which estimates every origin
 * @param[in] duration Mean duration of the template, in seconds; less than 0
 * when unknown, read as 0
 * @param[in] s Period, a timestamptz span
 * @errval DBL_MAX
 */
double
temporal_occurrences_rows(double origins, double origins_length,
  double duration, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, DBL_MAX);
  if (! ensure_finite(origins) || ! ensure_finite(origins_length) ||
      ! ensure_finite(duration))
    return DBL_MAX;
  if (origins < 0.0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The number of origins must not be negative: %g", origins);
    return DBL_MAX;
  }
  if (origins_length <= 0.0)
    return origins;
  /* The length of the period in seconds, as the analysis of a column
   * measures the lengths of the spans it divides by */
  double period = distance_value_value_double(s->upper, s->lower,
    T_TIMESTAMPTZ);
  double share = (period + Max(duration, 0.0)) / origins_length;
  return origins * Min(share, 1.0);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value scaled by an interval
 * @param[in] temp Temporal value
 * @param[in] duration Duration of the result
 * @csqlfn #Temporal_scale_time()
 */
Temporal *
temporal_scale_time(const Temporal *temp, const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;
  return temporal_shift_scale_time_intl(temp, NULL, duration);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal value shifted and scaled by two intervals
 * @param[in] temp Temporal value
 * @param[in] shift Interval for shift
 * @param[in] duration Interval for scale
 * @csqlfn #Temporal_shift_scale_time()
 */
Temporal *
temporal_shift_scale_time(const Temporal *temp, const Interval *shift,
  const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(shift, NULL);
  VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_finite_interval(shift))
    return NULL;
  if (! ensure_positive_duration(duration))
    return NULL;
  return temporal_shift_scale_time_intl(temp, shift, duration);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal integer whose value dimension is shifted by a value
 * @csqlfn #Tnumber_shift_value()
 * @param[in] temp Temporal value
 * @param[in] shift Value for shifting the temporal value
 */
Temporal *
tint_shift_value(const Temporal *temp, int32 shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL); 
  return tnumber_shift_scale_value(temp, Int32GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal big integer whose value dimension is shifted by a
 * value
 * @csqlfn #Tnumber_shift_value()
 * @param[in] temp Temporal value
 * @param[in] shift Value for shifting the temporal value
 */
Temporal *
tbigint_shift_value(const Temporal *temp, int64 shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return tnumber_shift_scale_value(temp, Int64GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal integer whose value dimension is shifted by a value
 * @csqlfn #Tnumber_shift_value()
 * @param[in] temp Temporal value
 * @param[in] shift Value for shifting the temporal value
 */
Temporal *
tfloat_shift_value(const Temporal *temp, double shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL); 
  if (! ensure_finite(shift))
    return NULL;
  return tnumber_shift_scale_value(temp, Float8GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal integer whose value dimension is scaled by a value
 * @param[in] temp Temporal value
 * @param[in] width Width of the result
 * @csqlfn #Tnumber_scale_value()
 */
Temporal *
tint_scale_value(const Temporal *temp, int32 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL); 
  return tnumber_shift_scale_value(temp, 0, Int32GetDatum(width), false, true);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal big integer whose value dimension is scaled by a
 * value
 * @param[in] temp Temporal value
 * @param[in] width Width of the result
 * @csqlfn #Tnumber_scale_value()
 */
Temporal *
tbigint_scale_value(const Temporal *temp, int64 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return tnumber_shift_scale_value(temp, 0, Int64GetDatum(width), false, true);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal float whose value dimension is scaled by a value
 * @param[in] temp Temporal value
 * @param[in] width Width of the result
 * @csqlfn #Tnumber_scale_value()
 */
Temporal *
tfloat_scale_value(const Temporal *temp, double width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL); 
  if (! ensure_finite(width))
    return NULL;
  return tnumber_shift_scale_value(temp, 0, Float8GetDatum(width), false, true);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal integer whose value dimension is shifted and scaled
 * by two values
 * @param[in] temp Temporal value
 * @param[in] shift Value for shifting the temporal value
 * @param[in] width Width of the result
 * @csqlfn #Tnumber_shift_scale_value()
 */
Temporal *
tint_shift_scale_value(const Temporal *temp, int32 shift, int32 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL); 
  return tnumber_shift_scale_value(temp, Int32GetDatum(shift),
    Int32GetDatum(width), true, true);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal big integer whose value dimension is shifted and
 * scaled by two values
 * @param[in] temp Temporal value
 * @param[in] shift Value for shifting the temporal value
 * @param[in] width Width of the result
 * @csqlfn #Tnumber_shift_scale_value()
 */
Temporal *
tbigint_shift_scale_value(const Temporal *temp, int64 shift, int64 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return tnumber_shift_scale_value(temp, Int64GetDatum(shift),
    Int64GetDatum(width), true, true);
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return a temporal number whose value dimension is shifted and scaled
 * by two values
 * @param[in] temp Temporal value
 * @param[in] shift Value for shifting the temporal value
 * @param[in] width Width of the result
 * @csqlfn #Tnumber_shift_scale_value()
 */
Temporal *
tfloat_shift_scale_value(const Temporal *temp, double shift, double width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL); 
  if (! ensure_finite(shift) || ! ensure_finite(width))
    return NULL;
  return tnumber_shift_scale_value(temp, Float8GetDatum(shift),
    Float8GetDatum(width), true, true);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the size in bytes of a temporal value
 * @details The size is the number of bytes of the flat memory image of the
 * temporal value, which #temporal_copy duplicates
 * @param[in] temp Temporal value
 * @errval INT_MAX
 * @csqlfn #Temporal_mem_size()
 */
int
temporal_mem_size(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, INT_MAX);
  return (int) VARSIZE(temp);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the string representation of the subtype of a temporal value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_subtype()
 */
const char *
temporal_subtype(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  assert(temptype_subtype(temp->subtype));
  return tempsubtype_name(temp->subtype);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the string representation of the base type of a temporal value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_basetype_name()
 */
const char *
temporal_basetype_name(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  return meostype_name(temptype_basetype(temp->temptype));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the string representation of the interpolation of a temporal
 * value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_interp()
 */
const char *
temporal_interp(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  assert(temptype_subtype(temp->subtype));
  return interptype_name(MEOS_FLAGS_GET_INTERP(temp->flags));
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument the bounding box of a temporal value
 * @param[in] temp Temporal value
 * @param[out] bbox Boundind box
 * @note For temporal instants the bounding box must be computed. For the
 * other subtypes, a copy of the precomputed bounding box is made.
 */
void
temporal_set_bbox(const Temporal *temp, void *bbox)
{
  assert(temp); assert(bbox);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      tinstant_set_bbox((TInstant *) temp, bbox);
      return;
    case TSEQUENCE:
      tsequence_set_bbox((TSequence *) temp, bbox);
      return;
    default: /* TSEQUENCESET */
      tsequenceset_set_bbox((TSequenceSet *) temp, bbox);
      return;
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of **pointers** to the **distinct** base values of a
 * temporal value, **sorted** by base type order
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @post The output array is sorted and holds no duplicate, which each of the
 * three subtype functions establishes: #tinstant_values_p returns a single
 * value, and #tsequence_values_p and #tsequenceset_values_p both sort the
 * values they collect and remove the duplicates
 * @see #temporal_values
 */
Datum *
temporal_values_p(const Temporal *temp, int *count)
{
  assert(temp); assert(count);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_values_p((TInstant *) temp, count);
    case TSEQUENCE:
      return tsequence_values_p((TSequence *) temp, count);
    default: /* TSEQUENCESET */
      return tsequenceset_values_p((TSequenceSet *) temp, count);
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of **copies** of the **distinct** base values of a
 * temporal value
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @csqlfn #Temporal_valueset()
 * @see #temporal_values_p
 */
Datum *
temporal_values(const Temporal *temp, int *count)
{
  assert(temp); assert(count);
  /* The array arrives sorted and free of duplicates: that is the contract
   * #temporal_values_p states and each of its three subtype functions
   * establishes. #tnumberseq_valuespans reads the same array under the same
   * contract, passing ORDER_NO to the span set it builds from it */
  int newcount;
  Datum *values = temporal_values_p(temp, &newcount);
  MeosType basetype = temptype_basetype(temp->temptype);
  Datum *result = palloc(sizeof(Datum) * newcount);
  for (int i = 0; i < newcount; i++)
    result[i] = datum_copy(values[i], basetype);
  /* temporal_values_p returns a palloc'd array of borrowed value pointers (the
   * elements are views into temp). result holds owned copies, so free the
   * array only — never its elements. */
  pfree(values);
  *count = newcount;
  return result;
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return the distinct base values of a temporal value, each with the
 * span set on which the temporal value takes it
 * @param[in] temp Temporal value
 * @param[out] values Array of copies of the distinct base values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
temporal_unnest(const Temporal *temp, Datum **values, int *count)
{
  assert(temp); assert(values); assert(count);
  Datum *vals = temporal_values(temp, count);
  SpanSet **result = palloc(sizeof(SpanSet *) * *count);
  for (int i = 0; i < *count; i++)
  {
    /* The value is one the temporal value takes, so its restriction to the
     * value is never empty */
    Temporal *rest = temporal_restrict_value(temp, vals[i], REST_AT);
    assert(rest);
    result[i] = temporal_time(rest);
    pfree(rest);
  }
  *values = vals;
  return result;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the base values of a temporal value as a set
 * @details A temporal Boolean has no set of its values, there being no set
 * of Booleans; #tbool_values returns its values as an array
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_valueset()
 */
Set *
temporal_valueset(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (temp->temptype == T_TBOOL)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "The values of a temporal Boolean have no set type");
    return NULL;
  }

  int count;
  Datum *values = temporal_values_p(temp, &count);
  return set_make_free(values, count, temptype_basetype(temp->temptype),
    ORDER_NO);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the base values of a temporal number as a span set
 * @param[in] temp Temporal value
 * @csqlfn #Tnumber_valuespans()
 */
SpanSet *
tnumber_valuespans(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_tnumber_type(temp->temptype))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tnumberinst_valuespans((TInstant *) temp);
    case TSEQUENCE:
      return tnumberseq_valuespans((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tnumberseqset_valuespans((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the time frame of a temporal value as a span set
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_time()
 */
SpanSet *
temporal_time(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_time((TInstant *) temp);
    case TSEQUENCE:
      return tsequence_time((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tsequenceset_time((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a copy of the start base value of a temporal value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_start_value()
 */
Datum
temporal_start_value(const Temporal *temp)
{
  assert(temp); assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_value((TInstant *) temp);
    case TSEQUENCE:
      return tinstant_value(TSEQUENCE_INST_N((TSequence *) temp, 0));
    default: /* TSEQUENCESET */
      return tinstant_value(
        TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N((TSequenceSet *) temp, 0), 0));
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a copy of the end base value of a temporal value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_end_value()
 */
Datum
temporal_end_value(const Temporal *temp)
{
  assert(temp); assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_value((TInstant *) temp);
    case TSEQUENCE:
      return tinstant_value(TSEQUENCE_INST_N((TSequence *) temp,
        ((TSequence *) temp)->count - 1));
    default: /* TSEQUENCESET */
    {
      const TSequence *seq = TSEQUENCESET_SEQ_N((TSequenceSet *) temp,
        ((TSequenceSet *) temp)->count - 1);
      return tinstant_value(TSEQUENCE_INST_N(seq, seq->count - 1));
    }
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a copy of the minimum base value of a temporal value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_min_value()
 */
Datum
temporal_min_value(const Temporal *temp)
{
  assert(temp);
  MeosType basetype = temptype_basetype(temp->temptype);
  assert(temptype_subtype(temp->subtype));
  Datum result;
  switch (temp->subtype)
  {
    case TINSTANT:
      result = tinstant_value_p((TInstant *) temp);
      break;
    case TSEQUENCE:
      result = tsequence_min_val((TSequence *) temp);
      break;
    default: /* TSEQUENCESET */
      result = tsequenceset_min_val((TSequenceSet *) temp);
  }
  return MEOS_FLAGS_GET_BYVAL(temp->flags) ?
    result : datum_copy(result, basetype);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a copy of the maximum base value of a temporal value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_max_value()
 */
Datum
temporal_max_value(const Temporal *temp)
{
  assert(temp);
  MeosType basetype = temptype_basetype(temp->temptype);
  assert(temptype_subtype(temp->subtype));
  Datum result;
  switch (temp->subtype)
  {
    case TINSTANT:
      result = tinstant_value_p((TInstant *) temp);
      break;
    case TSEQUENCE:
      result = tsequence_max_val((TSequence *) temp);
      break;
    default: /* TSEQUENCESET */
      result = tsequenceset_max_val((TSequenceSet *) temp);
  }
  return MEOS_FLAGS_GET_BYVAL(temp->flags) ?
    result : datum_copy(result, basetype);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the average value of a temporal number
 * @param[in] temp Temporal value
 * @errval DBL_MAX
 * @csqlfn #Tnumber_avg_value()
 */
double
tnumber_avg_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, DBL_MAX);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return datum_double(tinstant_value((TInstant *) temp),
        temptype_basetype(temp->temptype));
      break;
    case TSEQUENCE:
      return tnumberseq_avg_val((TSequence *) temp);
      break;
    default: /* TSEQUENCESET */
      return tnumberseqset_avg_val((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a copy of the n-th value of a temporal
 * value 
 * @param[in] temp Temporal value
 * @param[in] n Number (1-based)
 * @param[out] result Resulting timestamp
 * @errval false
 */
bool
temporal_value_n(const Temporal *temp, int n, Datum *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, false); VALIDATE_NOT_NULL(result, false);
  if (! ensure_positive(n))
    return false;

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
    {
      if (n == 1)
      {
        *result = tinstant_value((TInstant *) temp);
        return true;
      }
      return false;
    }
    case TSEQUENCE:
    {
      if (n >= 1 && n <= ((TSequence *) temp)->count)
      {
        *result = tinstant_value(TSEQUENCE_INST_N((TSequence *) temp, n - 1));
        return true;
      }
      return false;
    }
    default: /* TSEQUENCESET */
      return tsequenceset_value_n((TSequenceSet *) temp, n, result);
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the instant with minimum base value of a
 * temporal value
 * @details Function used, e.g., for computing the shortest line between two
 * temporal points from their temporal distance
 * @param[in] temp Temporal value
 * @errval NULL
 * @note The function does not take into account whether the instant is at
 * an exclusive bound or not.
 */
const TInstant *
temporal_min_inst_p(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (TInstant *) temp;
    case TSEQUENCE:
      return tsequence_min_inst_p((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tsequenceset_min_inst_p((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the instant with minimum base value of a temporal
 * value
 * @param[in] temp Temporal value
 * @errval NULL
 * @note The function does not take into account whether the instant is at
 * an exclusive bound or not.
 * @csqlfn #Temporal_min_instant()
 */
TInstant *
temporal_min_instant(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  return tinstant_copy(temporal_min_inst_p(temp));
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a copy of the instant with maximum base value of a temporal
 * value
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_max_instant()
 */
const TInstant *
temporal_max_inst_p(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (TInstant *) temp;
    case TSEQUENCE:
      return tsequence_max_inst_p((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tsequenceset_max_inst_p((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the instant with maximum base value of a temporal
 * value
 * @param[in] temp Temporal value
 * @errval NULL
 * @note The function does not take into account whether the instant is at
 * an exclusive bound or not.
 * @csqlfn #Temporal_max_instant()
 */
TInstant *
temporal_max_instant(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  return tinstant_copy(temporal_max_inst_p(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the duration of a temporal value
 * @param[in] temp Temporal value
 * @param[in] boundspan True when the potential time gaps are ignored
 * @errval NULL
 * @csqlfn #Temporal_duration()
 */
Interval *
temporal_duration(const Temporal *temp, bool boundspan)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return palloc0(sizeof(Interval));
    case TSEQUENCE:
    {
      if (MEOS_FLAGS_DISCRETE_INTERP(temp->flags) && ! boundspan)
        return palloc0(sizeof(Interval));
      else
        return tsequence_duration((TSequence *) temp);
    }
    default: /* TSEQUENCESET */
      return tsequenceset_duration((TSequenceSet *) temp, boundspan);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the number of sequences of a temporal sequence (set)
 * @param[in] temp Temporal value
 * @errval -1
 * @csqlfn #Temporal_num_sequences()
 */
int
temporal_num_sequences(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, -1);
  if (! ensure_continuous_interp(temp))
    return -1;
  return (temp->subtype == TSEQUENCE) ? 1 : ((TSequenceSet *) temp)->count;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the start sequence of a temporal sequence (set)
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_start_sequence()
 */
TSequence *
temporal_start_sequence(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_continuous_interp(temp))
    return NULL;

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  TSequence *result = (work->subtype == TSEQUENCE) ?
    tsequence_copy((TSequence *) work) :
    tsequence_copy(TSEQUENCESET_SEQ_N((const TSequenceSet *) work, 0));
  if (work != temp)
    pfree(work);
  return (TSequence *) temporal_attach_geom(geom, (Temporal *) result);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the end sequence of a temporal sequence (set)
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_end_sequence()
 */
TSequence *
temporal_end_sequence(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_continuous_interp(temp))
    return NULL;

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  TSequence *result;
  if (work->subtype == TSEQUENCE)
    result = tsequence_copy((TSequence *) work);
  else /* work->subtype == TSEQUENCESET */
  {
    const TSequenceSet *ss = (const TSequenceSet *) work;
    result = tsequence_copy(TSEQUENCESET_SEQ_N(ss, ss->count - 1));
  }
  if (work != temp)
    pfree(work);
  return (TSequence *) temporal_attach_geom(geom, (Temporal *) result);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the n-th sequence of a temporal sequence (set)
 * @param[in] temp Temporal value
 * @param[in] n Number (1-based)
 * @errval NULL
 * @csqlfn #Temporal_sequence_n()
 */
TSequence *
temporal_sequence_n(const Temporal *temp, int n)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_continuous_interp(temp))
    return NULL;

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  TSequence *result = NULL;
  if (work->subtype == TSEQUENCE)
  {
    if (n == 1)
      result = tsequence_copy((const TSequence *) work);
  }
  else /* work->subtype == TSEQUENCESET */
  {
    const TSequenceSet *ss = (const TSequenceSet *) work;
    if (n >= 1 && n <= ss->count)
      result = tsequence_copy(TSEQUENCESET_SEQ_N(ss, n - 1));
  }
  if (work != temp)
    pfree(work);
  return (TSequence *) temporal_attach_geom(geom, (Temporal *) result);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return an array of pointers to the sequences of a temporal sequence
 * (set)
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @errval NULL
 */
const TSequence **
temporal_sequences_p(const Temporal *temp, int *count)
{
  /* Ensure the validity of the arguments */
  assert(temp); assert(count);
  if (! ensure_continuous_interp(temp))
    return NULL;

  if (temp->subtype == TSEQUENCE)
  {
    *count = 1;
    return tsequence_seqs((TSequence *) temp, count);
  }
  else /* temp->subtype == TSEQUENCE */
  {
    *count = ((TSequenceSet *) temp)->count;
    return tsequenceset_sequences_p((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return an array of copies of the sequences of a temporal sequence
 * (set)
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @errval NULL
 * @csqlfn #Temporal_sequences()
 */
TSequence **
temporal_sequences(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  /* We do a casting to avoid allocating a new array of sequences */
  TSequence **sequences = (TSequence **) temporal_sequences_p(work, count);
  if (sequences)
    for (int i = 0; i < *count; i ++)
      sequences[i] = tsequence_copy(sequences[i]);
  if (work != temp)
    pfree(work);
  if (! sequences)
    return NULL;
  temporal_attach_geom_array(geom, (Temporal **) sequences, *count);
  return sequences;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the array of segments of a temporal value
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @errval NULL
 * @csqlfn #Temporal_segments()
 */
TSequence **
temporal_segments(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (temp->subtype == TINSTANT)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The temporal value must be of subtype sequence (set)");
    return NULL;
  }

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  TSequence **result = (work->subtype == TSEQUENCE) ?
    tsequence_segments((TSequence *) work, count) :
    tsequenceset_segments((TSequenceSet *) work, count);
  if (work != temp)
    pfree(work);
  if (result)
    temporal_attach_geom_array(geom, (Temporal **) result, *count);
  return result;
}

/**
 * @brief Return true if a sequence of a temporal value does not hold one of its
 * bounds
 */
bool
temporal_open_bound(const Temporal *temp)
{
  assert(temp);
  if (temp->subtype == TINSTANT)
    return false;
  if (temp->subtype == TSEQUENCE)
  {
    const TSequence *seq = (const TSequence *) temp;
    return ! seq->period.lower_inc || ! seq->period.upper_inc;
  }
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  for (int i = 0; i < ss->count; i++)
    if (temporal_open_bound((const Temporal *) TSEQUENCESET_SEQ_N(ss, i)))
      return true;
  return false;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return true if the start instant of a temporal value is inclusive
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_lower_inc()
 */
bool
temporal_lower_inc(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, false);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return true;
    case TSEQUENCE:
      return ((TSequence *) temp)->period.lower_inc;
    default: /* TSEQUENCESET */
      return ((TSequenceSet *) temp)->period.lower_inc;
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return true if the end instant of a temporal value is inclusive
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_upper_inc()
 */
bool
temporal_upper_inc(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, false);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return true;
    case TSEQUENCE:
      return ((TSequence *) temp)->period.upper_inc;
    default: /* TSEQUENCESET */
      return ((TSequenceSet *) temp)->period.upper_inc;
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the number of distinct instants of a temporal value
 * @param[in] temp Temporal value
 * @errval -1
 * @csqlfn #Temporal_num_instants()
 */
int
temporal_num_instants(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, -1);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return 1;
    case TSEQUENCE:
      return ((TSequence *) temp)->count;
    default: /* TSEQUENCESET */
      return tsequenceset_num_instants((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the start instant of a temporal value
 * @param[in] temp Temporal value
 * @errval NULL
 */
const TInstant *
temporal_start_inst(const Temporal *temp)
{
  assert(temp);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (TInstant *) temp;
    case TSEQUENCE:
      return TSEQUENCE_INST_N((TSequence *) temp, 0);
    default: /* TSEQUENCESET */
      return TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N((TSequenceSet *) temp, 0), 0);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the start instant of a temporal value
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_start_instant()
 */
TInstant *
temporal_start_instant(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  /* A temporal value always has a start instant */
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  TInstant *result = tinstant_copy(temporal_start_inst(work));
  if (work != temp)
    pfree(work);
  return (TInstant *) temporal_attach_geom(geom, (Temporal *) result);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the end instant of a temporal value
 * @param[in] temp Temporal value
 * @errval NULL
 * @note This function is used for validity testing.
 */
const TInstant *
temporal_end_inst(const Temporal *temp)
{
  assert(temp);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (TInstant *) temp;
    case TSEQUENCE:
      return TSEQUENCE_INST_N((TSequence *) temp,
        ((TSequence *) temp)->count - 1);
    default: /* TSEQUENCESET */
    {
      const TSequence *seq = TSEQUENCESET_SEQ_N((TSequenceSet *) temp,
        ((TSequenceSet *) temp)->count - 1);
      return TSEQUENCE_INST_N(seq, seq->count - 1);
    }
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the end instant of a temporal value
 * @param[in] temp Temporal value
 * @errval NULL
 * @note This function is used for validity testing.
 * @csqlfn #Temporal_end_instant()
 */
TInstant *
temporal_end_instant(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  /* A temporal value always has an end instant */
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  TInstant *result = tinstant_copy(temporal_end_inst(work));
  if (work != temp)
    pfree(work);
  return (TInstant *) temporal_attach_geom(geom, (Temporal *) result);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the n-th instant of a temporal value
 * @param[in] temp Temporal value
 * @param[in] n Number (1-based)
 * @errval NULL
 */
const TInstant *
temporal_inst_n(const Temporal *temp, int n)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (n == 1) ? (TInstant *) temp : NULL;
    case TSEQUENCE:
      return (n >= 1 && n <= ((TSequence *) temp)->count) ?
        TSEQUENCE_INST_N((TSequence *) temp, n - 1) : NULL;
    default: /* TSEQUENCESET */
      /* This test is necessary since the n-th DISTINCT instant is requested */
      return (n >= 1 && n <= ((TSequenceSet *) temp)->totalcount) ?
        tsequenceset_inst_n((TSequenceSet *) temp, n) : NULL;
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the n-th instant of a temporal value
 * @param[in] temp Temporal value
 * @param[in] n Number (1-based)
 * @errval NULL
 * @csqlfn #Temporal_instant_n()
 */
TInstant *
temporal_instant_n(const Temporal *temp, int n)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  const TInstant *inst = temporal_inst_n(work, n);
  TInstant *result = inst ? tinstant_copy(inst) : NULL;
  if (work != temp)
    pfree(work);
  return (TInstant *) temporal_attach_geom(geom, (Temporal *) result);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return an array of pointers to the distinct instants of a temporal
 * value
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @errval NULL
 */
const TInstant **
temporal_insts_p(const Temporal *temp, int *count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(count, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      *count = 1;
      return tinstant_insts((TInstant *) temp, count);
    case TSEQUENCE:
      return tsequence_insts_p((TSequence *) temp, count);
    default: /* TSEQUENCESET */
    {
      const TInstant **result = tsequenceset_insts_p((TSequenceSet *) temp,
        count);
      *count = tinstarr_remove_duplicates((TInstant **) result,
        ((TSequenceSet *) temp)->totalcount);
      return result;
    }
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the distinct instants of a temporal value
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @errval NULL
 * @csqlfn #Temporal_instants()
 */
TInstant **
temporal_instants(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;
  TInstant **instants = (TInstant **) temporal_insts_p(work, count);
  for (int i = 0; i < *count; i ++)
    instants[i] = tinstant_copy(instants[i]);
  if (work != temp)
    pfree(work);
  temporal_attach_geom_array(geom, (Temporal **) instants, *count);
  return instants;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the number of distinct timestamps of a temporal value
 * @param[in] temp Temporal value
 * @errval -1
 * @csqlfn #Temporal_num_timestamps()
 */
int
temporal_num_timestamps(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, -1);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return 1;
    case TSEQUENCE:
      return ((TSequence *) temp)->count;
    default: /* TSEQUENCESET */
      return tsequenceset_num_timestamps((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the start timestamptz of a temporal value
 * @param[in] temp Temporal value
 * @errval DT_NOEND
 * @csqlfn #Temporal_start_timestamptz()
 */
TimestampTz
temporal_start_timestamptz(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, DT_NOEND);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return ((TInstant *) temp)->t;
    case TSEQUENCE:
      return tsequence_start_timestamptz((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tsequenceset_start_timestamptz((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the end timestamptz of a temporal value
 * @param[in] temp Temporal value
 * @errval DT_NOEND
 * @csqlfn #Temporal_end_timestamptz()
 */
TimestampTz
temporal_end_timestamptz(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, DT_NOEND);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return ((TInstant *) temp)->t;
    case TSEQUENCE:
      return tsequence_end_timestamptz((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tsequenceset_end_timestamptz((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return in last argument the n-th distinct timestamptz of a temporal
 * value
 * @param[in] temp Temporal value
 * @param[in] n Number (1-based)
 * @param[out] result Resulting timestamp
 * @errval false
 * @csqlfn #Temporal_timestamptz_n()
 */
bool
temporal_timestamptz_n(const Temporal *temp, int n, TimestampTz *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, false); VALIDATE_NOT_NULL(result, false);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
    {
      if (n == 1)
      {
        *result = ((TInstant *) temp)->t;
        return true;
      }
      return false;
    }
    case TSEQUENCE:
    {
      if (n >= 1 && n <= ((TSequence *) temp)->count)
      {
        *result = TSEQUENCE_INST_N((TSequence *) temp, n - 1)->t;
        return true;
      }
      return false;
    }
    default: /* TSEQUENCESET */
      return tsequenceset_timestamptz_n((TSequenceSet *) temp, n, result);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the array of distinct timestamps of a temporal value
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @errval NULL
 * @csqlfn #Temporal_timestamps()
 */
TimestampTz *
temporal_timestamps(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_timestamps((TInstant *) temp, count);
    case TSEQUENCE:
      return tsequence_timestamps((TSequence *) temp, count);
    default: /* TSEQUENCESET */
      return tsequenceset_timestamps((TSequenceSet *) temp, count);
  }
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the array of base values of a temporal boolean
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 * @csqlfn #Tbool_values()
 */
bool *
tbool_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  bool *result = palloc(sizeof(bool) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = DatumGetBool(datumarr[i]);
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the distinct values of a temporal boolean, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
tbool_unnest(const Temporal *temp, bool **values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  bool *vals = palloc(sizeof(bool) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetBool(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the array of base values of a temporal integer
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
int32 *
tint_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  int *result = palloc(sizeof(int) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = DatumGetInt32(datumarr[i]);
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the distinct values of a temporal integer, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
tint_unnest(const Temporal *temp, int32 **values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  int *vals = palloc(sizeof(int) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetInt32(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the array of base values of a temporal big integer
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
int64 *
tbigint_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  int64 *result = palloc(sizeof(int64) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = DatumGetInt64(datumarr[i]);
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the distinct values of a temporal big integer, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
tbigint_unnest(const Temporal *temp, int64 **values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  int64 *vals = palloc(sizeof(int64) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetInt64(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the array of base values of a temporal float
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
double *
tfloat_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  double *result = palloc(sizeof(double) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = DatumGetFloat8(datumarr[i]);
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the distinct values of a temporal float, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
tfloat_unnest(const Temporal *temp, double **values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  double *vals = palloc(sizeof(double) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetFloat8(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the array of copies of base values of a temporal text
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
text **
ttext_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  text **result = palloc(sizeof(text *) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = text_copy(DatumGetTextP(datumarr[i]));
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_temporal_transf
 * @brief Return the distinct values of a temporal text, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
ttext_unnest(const Temporal *temp, text ***values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  text **vals = palloc(sizeof(text *) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetTextP(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the start value of a temporal boolean
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_start_value()
 */
bool
tbool_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, false);
  return DatumGetBool(temporal_start_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the start value of a temporal integer
 * @param[in] temp Temporal value
 * @errval INT_MAX
 * @csqlfn #Temporal_start_value()
 */
int32
tint_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, INT_MAX);
  return DatumGetInt32(temporal_start_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the start value of a temporal big integer
 * @param[in] temp Temporal value
 * @errval INT64_MAX
 * @csqlfn #Temporal_start_value()
 */
int64
tbigint_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, INT64_MAX);
  return DatumGetInt64(temporal_start_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the start value of a temporal float
 * @param[in] temp Temporal value
 * @errval DBL_MAX
 * @csqlfn #Temporal_start_value()
 */
double
tfloat_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, DBL_MAX);
  return DatumGetFloat8(temporal_start_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the start value of a temporal text
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_start_value()
 */
text *
ttext_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);
  return DatumGetTextP(temporal_start_value(temp));
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the end value of a temporal boolean
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_end_value()
 */
bool
tbool_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, false);
  return DatumGetBool(temporal_end_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the end value of a temporal integer
 * @param[in] temp Temporal value
 * @errval INT_MAX
 * @csqlfn #Temporal_end_value()
 */
int32
tint_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, INT_MAX);
  return DatumGetInt32(temporal_end_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the end value of a temporal big integer
 * @param[in] temp Temporal value
 * @errval INT64_MAX
 * @csqlfn #Temporal_end_value()
 */
int64
tbigint_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, INT64_MAX);
  return DatumGetInt64(temporal_end_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the end value of a temporal float
 * @param[in] temp Temporal value
 * @errval DBL_MAX
 * @csqlfn #Temporal_end_value()
 */
double
tfloat_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, DBL_MAX);
  return DatumGetFloat8(temporal_end_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the end value of a temporal text
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_end_value()
 */
text *
ttext_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);
  return DatumGetTextP(temporal_end_value(temp));
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the minimum value of a temporal integer
 * @param[in] temp Temporal value
 * @errval INT_MAX
 * @csqlfn #Temporal_min_value()
 */
int32
tint_min_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, INT_MAX);
  return DatumGetInt32(temporal_min_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the minimum value of a temporal big integer
 * @param[in] temp Temporal value
 * @errval INT64_MAX
 * @csqlfn #Temporal_min_value()
 */
int64
tbigint_min_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, INT64_MAX);
  return DatumGetInt64(temporal_min_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the minimum value of a temporal float
 * @param[in] temp Temporal value
 * @errval DBL_MAX
 * @csqlfn #Temporal_min_value()
 */
double
tfloat_min_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, DBL_MAX);
  return DatumGetFloat8(temporal_min_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the minimum value of a temporal text
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_min_value()
 */
text *
ttext_min_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);
  return DatumGetTextP(temporal_min_value(temp));
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the maximum value of a temporal integer
 * @param[in] temp Temporal value
 * @errval INT_MAX
 * @csqlfn #Temporal_max_value()
 */
int32
tint_max_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, INT_MAX);
  return DatumGetInt32(temporal_max_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the maximum value of a temporal big integer
 * @param[in] temp Temporal value
 * @errval INT64_MAX
 * @csqlfn #Temporal_max_value()
 */
int64
tbigint_max_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, INT64_MAX);
  return DatumGetInt64(temporal_max_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the maximum value of a temporal float
 * @param[in] temp Temporal value
 * @errval DBL_MAX
 * @csqlfn #Temporal_max_value()
 */
double
tfloat_max_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, DBL_MAX);
  return DatumGetFloat8(temporal_max_value(temp));
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the maximum value of a temporal text
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_max_value()
 */
text *
ttext_max_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);
  return DatumGetTextP(temporal_max_value(temp));
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the n-th value of a temporal boolean
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
tbool_value_n(const Temporal *temp, int n, bool *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetBool(dresult);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the n-th value of a temporal integer
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
tint_value_n(const Temporal *temp, int n, int32 *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetInt32(dresult);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the n-th value of a temporal big integer
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
tbigint_value_n(const Temporal *temp, int n, int64 *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetInt64(dresult);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the n-th value of a temporal float
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
tfloat_value_n(const Temporal *temp, int n, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetFloat8(dresult);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return a copy of the n-th value of a temporal text
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
ttext_value_n(const Temporal *temp, int n, text **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetTextP(dresult);
  return true;
}

/*****************************************************************************
 * Segment duration functions
 *****************************************************************************/

/**
 * @brief Return the segments that have at least/at most a given duration
 * (iterator function)
 * @param[in] seq Temporal sequence
 * @param[in] tunits Duration
 * @param[in] oper Function to compare the segment duration
 * @param[out] result Resulting sequences
 */
static int
tsequence_segment_duration_iter(const TSequence *seq, int64 tunits,
  CompOper oper, TSequence **result)
{
  assert(seq); assert(seq->count > 1);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  TInstant *instants[2] = {0};
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  int nseqs = 0;
  bool cmp;
  bool lower_inc = seq->period.lower_inc;
  for (int i = 0; i < seq->count - 1; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i + 1);
    /* The last segment ends at the upper bound of the sequence */
    bool upper_inc = (i == seq->count - 2) ? seq->period.upper_inc : false;
    int64_t length = (int64)(inst2->t - inst1->t);
    switch(oper)
    {
      case LT: cmp = length < tunits; break;
      case LE: cmp = length <= tunits; break;
      case GT: cmp = length > tunits; break;
      case GE: cmp = length >= tunits; break;
      default: cmp = false; /* Should not happen */
    }
    instants[0] = tinstant_make(BoolGetDatum(cmp), T_TBOOL, inst1->t);
    instants[1] = tinstant_make(BoolGetDatum(cmp), T_TBOOL, inst2->t);
    result[nseqs++] = tsequence_make(instants, 2, lower_inc, upper_inc, STEP,
      NORMALIZE_NO);
    pfree(instants[0]); pfree(instants[1]);
    inst1 = inst2;
    /* Every segment after the first starts at an instant of the sequence */
    lower_inc = true;
  }
  return nseqs;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the segments that have at least/at most a given duration
 * @param[in] seq Temporal sequence
 * @param[in] tunits Duration
 * @param[in] oper Operator to compare the segment duration
 */
TSequenceSet *
tsequence_segment_duration(const TSequence *seq, int64 tunits, CompOper oper)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);
  /* Instantaneous sequence */
  if (seq->count == 1)
    return NULL;

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  int nseqs = tsequence_segment_duration_iter(seq, tunits, oper, sequences);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the segments that have at least/at most a given duration
 * @param[in] ss Temporal sequence set
 * @param[in] tunits Duration
 * @param[in] oper Operator to compare the segment duration
 */
TSequenceSet *
tsequenceset_segment_duration(const TSequenceSet *ss, int64 tunits,
  CompOper oper)
{
  assert(ss);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->totalcount);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    /* Instantaneous sequences do not have duration */
    if (seq->count == 1)
      continue;
    nseqs += tsequence_segment_duration_iter(seq, tunits, oper,
      &sequences[nseqs]);
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @brief Return the segments that have at least/at most a given duration
 * @param[in] temp Temporal value
 * @param[in] duration Duration
 * @param[in] atleast True when the operator is at least, false for at most
 * @param[in] strict True when the duration is strictly smaller or greater
 */
static TSequenceSet *
temporal_segment_duration(const Temporal *temp, const Interval *duration,
  bool atleast, bool strict)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;

  int64 tunits = interval_units(duration);
  CompOper oper;
  if (! atleast && ! strict)
    oper = LE;
  else if (! atleast && strict)
    oper = LT;
  else if (atleast && ! strict)
    oper = GE;
  else /* atleast && strict */
    oper = GT;
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT || 
    MEOS_FLAGS_GET_INTERP(temp->flags) == DISCRETE)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Input must be a temporal sequence (set) with continuous interpolation");
    return NULL;
  }
  else if (temp->subtype == TSEQUENCE)
    return tsequence_segment_duration((TSequence *) temp, tunits, oper);
  else /* temp->subtype == TSEQUENCESET */
    return tsequenceset_segment_duration((TSequenceSet *) temp, tunits, oper);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the segments that have at least a given duration
 * @param[in] temp Temporal value
 * @param[in] duration Duration
 * @param[in] strict True when the duration is strictly greater
 * @csqlfn #Temporal_segment_min_duration()
 */
TSequenceSet *
temporal_segment_min_duration(const Temporal *temp, const Interval *duration,
  bool strict)
{
  return temporal_segment_duration(temp, duration, true, strict);
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the segments that have at most a given duration
 * @param[in] temp Temporal value
 * @param[in] duration Duration
 * @param[in] strict True when the duration is strictly smaller
 * @csqlfn #Temporal_segment_max_duration()
 */
TSequenceSet *
temporal_segment_max_duration(const Temporal *temp, const Interval *duration,
  bool strict)
{
  return temporal_segment_duration(temp, duration, false, strict);
}

/*****************************************************************************
 * Derivative functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the derivative of a temporal sequence
 * @param[in] seq Temporal sequence
 * @param[in] spheroid True when measuring two geographies on the spheroid,
 * false on the sphere, as #datum_distance reads it
 * @csqlfn #Temporal_derivative()
 */
TSequence *
tsequence_derivative(const TSequence *seq, bool spheroid)
{
  assert(seq); assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Instantaneous sequence */
  if (seq->count == 1)
    return NULL;

  /* General case */
  MeosType basetype = temptype_basetype(seq->temptype);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  Datum value1 = tinstant_value_p(inst1);
  double derivative = 0.0; /* make compiler quiet */
  for (int i = 0; i < seq->count - 1; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i + 1);
    Datum value2 = tinstant_value_p(inst2);
    derivative = datum_eq(value1, value2, basetype) ? 0.0 :
      datum_distance(value1, value2, basetype, seq->flags, spheroid) /
        ((double)(inst2->t - inst1->t) / 1000000);
    instants[i] = tinstant_make(Float8GetDatum(derivative), T_TFLOAT, inst1->t);
    inst1 = inst2;
    value1 = value2;
  }
  instants[seq->count - 1] = tinstant_make(Float8GetDatum(derivative),
    T_TFLOAT, seq->period.upper);
  /* The resulting sequence has step interpolation */
  TSequence *result = tsequence_make(instants, seq->count,
    seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
  pfree_array((void **) instants, seq->count);
  return result;
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the derivative of a temporal sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] spheroid True when measuring two geographies on the spheroid,
 * false on the sphere, as #tsequence_derivative reads it
 * @csqlfn #Temporal_derivative()
 */
TSequenceSet *
tsequenceset_derivative(const TSequenceSet *ss, bool spheroid)
{
  assert(ss); assert(MEOS_FLAGS_LINEAR_INTERP(ss->flags));
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    if (seq->count > 1)
      sequences[nseqs++] = tsequence_derivative(seq, spheroid);
  }
  /* The resulting sequence set has step interpolation */
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the derivative of a temporal value
 * @param[in] temp Temporal value
 * @see #tsequence_derivative()
 * @see #tsequenceset_derivative()
 * @csqlfn #Temporal_derivative()
 */
Temporal *
temporal_derivative(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_linear_interp(temp->flags))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return NULL;
    case TSEQUENCE:
      return (Temporal *) tsequence_derivative((TSequence *) temp, true);
    default: /* TSEQUENCESET */
      return (Temporal *) tsequenceset_derivative((TSequenceSet *) temp, true);
  }
}

/*****************************************************************************
 * Stops functions
 *****************************************************************************/

/**
 * @brief Return the length of the minimum bounding interval of a sequence 
 * between the given start and end instants
 */
static double
mrr_distance_scalar(const TSequence *seq, int start, int end)
{
  assert(seq);
  assert(seq->temptype == T_TFLOAT);
  double min_value, max_value;
  min_value = DatumGetFloat8(tinstant_value_p(TSEQUENCE_INST_N(seq, start)));
  max_value = min_value;
  for (int i = start + 1; i < end + 1; ++i)
  {
    double curr_value = DatumGetFloat8(tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
    min_value = fmin(min_value, curr_value);
    max_value = fmax(max_value, curr_value);
  }
  return max_value - min_value;
}

/**
 * @brief Return the subsequences where the temporal value stays within a
 * given distance for at least a given duration (iterator function)
 * @param[in] seq Temporal sequence
 * @param[in] maxdist Maximum distance
 * @param[in] mintunits Minimum duration
 * @param[out] result Resulting sequences
 */
static int
tfloatseq_stops_iter(const TSequence *seq, double maxdist, int64 mintunits,
  TSequence **result)
{
  assert(seq); assert(seq->count > 1); assert(seq->temptype == T_TFLOAT);
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* The walk of #tpointseq_stops_iter, the size of a window being the range
   * of the values it takes */
  int start = 0, nseqs = 0;
  for (int end = 1; end < seq->count; end++)
  {
    if (mrr_distance_scalar(seq, start, end) <= maxdist)
      continue;
    if (end - 1 > start && TSEQUENCE_INST_N(seq, end - 1)->t -
        TSEQUENCE_INST_N(seq, start)->t >= mintunits)
    {
      result[nseqs++] = tsequence_subseq(seq, start, end - 1,
        (start == 0) ? seq->period.lower_inc : true, true);
      start = end;
      continue;
    }
    do
      start++;
    while (start < end && mrr_distance_scalar(seq, start, end) > maxdist);
  }

  /* The window reaching the last instant lies within the area */
  int last = seq->count - 1;
  if (last > start && TSEQUENCE_INST_N(seq, last)->t -
      TSEQUENCE_INST_N(seq, start)->t >= mintunits)
    result[nseqs++] = tsequence_subseq(seq, start, last,
      (start == 0) ? seq->period.lower_inc : true, seq->period.upper_inc);
  return nseqs;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the subsequences where the temporal value stays within
 * a given distance for at least a given duration
 * @param[in] seq Temporal sequence
 * @param[in] maxdist Maximum distance
 * @param[in] mintunits Minimum duration
 */
TSequenceSet *
tsequence_stops(const TSequence *seq, double maxdist, int64 mintunits)
{
  assert(seq); assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  /* Instantaneous sequence */
  if (seq->count == 1)
    return NULL;

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  int nseqs = (seq->temptype == T_TFLOAT) ?
    tfloatseq_stops_iter(seq, maxdist, mintunits, sequences) :
    tpointseq_stops_iter(seq, maxdist, mintunits, sequences);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the subsequences where the temporal value stays within
 * a given distance for at least a given duration
 * @param[in] ss Temporal sequence set
 * @param[in] maxdist Maximum distance
 * @param[in] mintunits Minimum duration
 */
TSequenceSet *
tsequenceset_stops(const TSequenceSet *ss, double maxdist, int64 mintunits)
{
  assert(ss); assert(MEOS_FLAGS_LINEAR_INTERP(ss->flags));
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->totalcount);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    /* Instantaneous sequences do not have stops */
    if (seq->count == 1)
      continue;
    nseqs += (seq->temptype == T_TFLOAT) ?
      tfloatseq_stops_iter(seq, maxdist, mintunits, &sequences[nseqs]) :
      tpointseq_stops_iter(seq, maxdist, mintunits, &sequences[nseqs]);
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the subsequences where a temporal value stays within
 * a given distance for at least a given duration
 * @param[in] temp Temporal value
 * @param[in] maxdist Maximum distance
 * @param[in] minduration Minimum duration
 * @csqlfn #Temporal_stops()
 */
TSequenceSet *
temporal_stops(const Temporal *temp, double maxdist,
  const Interval *minduration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(minduration, NULL);
  if (! ensure_finite(maxdist))
    return NULL;
  if (! ensure_finite_interval(minduration))
    return NULL;
  if (! ensure_not_negative_datum(Float8GetDatum(maxdist), T_FLOAT8))
    return NULL;

  /* We cannot call #ensure_positive_duration since the duration may be zero */
  Interval intervalzero;
  memset(&intervalzero, 0, sizeof(Interval));
  int cmp = pg_interval_cmp(minduration, &intervalzero);
  if (cmp < 0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The duration must be positive");
    return NULL;
  }
  int64 mintunits = interval_units(minduration);

  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Input must be a temporal sequence (set) with linear interpolation");
    return NULL;
  }
#if NPOINT
  /* A network point moves along its route between two instants, so its path
   * can leave the area its instants span: its stops are those of its
   * geometry, whose instants include the vertices of the route it passes,
   * restricted to the network point */
  if (temp->temptype == T_TNPOINT)
  {
    Temporal *geom = tnpoint_to_tgeompoint(temp);
    if (! geom)
      return NULL;
    TSequenceSet *stops = temporal_stops(geom, maxdist, minduration);
    pfree(geom);
    if (! stops)
      return NULL;
    SpanSet *times = temporal_time((Temporal *) stops);
    pfree(stops);
    /* The restriction of a continuous value to a span set is a sequence set */
    TSequenceSet *result = (TSequenceSet *) temporal_restrict_tstzspanset(temp,
      times, REST_AT);
    pfree(times);
    return result;
  }
#endif
#if RGEO
  /* A temporal rigid geometry stays where its pose stays, and a subsequence of
   * it keeps its reference geometry: its stops are those of its temporal
   * pose, restricted to the temporal rigid geometry */
  if (temp->temptype == T_TRGEOMETRY)
  {
    Temporal *tpose = trgeometry_to_tpose(temp);
    if (! tpose)
      return NULL;
    TSequenceSet *stops = temporal_stops(tpose, maxdist, minduration);
    pfree(tpose);
    if (! stops)
      return NULL;
    SpanSet *times = temporal_time((Temporal *) stops);
    pfree(stops);
    /* The restriction of a continuous value to a span set is a sequence set */
    TSequenceSet *result = (TSequenceSet *) temporal_restrict_tstzspanset(temp,
      times, REST_AT);
    pfree(times);
    return result;
  }
#endif
  if (temp->subtype == TSEQUENCE)
    return tsequence_stops((TSequence *) temp, maxdist, mintunits);
  else /* temp->subtype == TSEQUENCESET */
    return tsequenceset_stops((TSequenceSet *) temp, maxdist, mintunits);
}

/*****************************************************************************
 * Local aggregate functions
 *****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the integral (area under the curve) of a temporal number
 * @param[in] temp Temporal value
 * @note Every double is an answer, so an error is read from #meos_errno
 * @errval DBL_MAX
 * @csqlfn #Tnumber_integral()
 */
double
tnumber_integral(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, DBL_MAX);

  assert(temptype_subtype(temp->subtype));
  double result;
  switch (temp->subtype)
  {
    case TINSTANT:
      return 0.0;
    case TSEQUENCE:
      if (MEOS_FLAGS_DISCRETE_INTERP(temp->flags))
        return 0.0;
      result = tnumberseq_integral((TSequence *) temp);
      break;
    default: /* TSEQUENCESET */
      result = tnumberseqset_integral((TSequenceSet *) temp);
  }
  return ensure_finite_result(result) ? result : DBL_MAX;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the time-weighted average of a temporal number
 * @param[in] temp Temporal value
 * @note Every double is an answer, so an error is read from #meos_errno
 * @errval DBL_MAX
 * @csqlfn #Tnumber_twavg()
 */
double
tnumber_twavg(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, DBL_MAX);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tnumberinst_double((TInstant *) temp);
    case TSEQUENCE:
      return tnumberseq_twavg((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tnumberseqset_twavg((TSequenceSet *) temp);
  }
}

/*****************************************************************************
 * Comparison functions for defining B-tree index
 *****************************************************************************/

/**
 * @brief Return the value a temporal value holds once its one-element wrappers
 * are read through, which is the same function of time
 * @param[in] temp Temporal value
 *
 * A sequence set holding one sequence, and a sequence holding one instant,
 * carry nothing the value inside them does not: there is no second element to
 * order against and, for a lone instant, no segment over which an
 * interpolation is observable. So `1\@t`, `[1\@t]`, `Interp=Step;[1\@t]`,
 * `{1\@t}` and `{[1\@t]}` all denote the instant, and reading them through
 * this function is what lets equality, the B-tree comparison and the hash
 * answer about the function rather than about the spelling.
 *
 * The result points into @p temp, so it is valid as long as @p temp is, and
 * the function allocates nothing.
 */
static const Temporal *
temporal_unwrapped(const Temporal *temp)
{
  assert(temp);
  while (true)
  {
    if (temp->subtype == TSEQUENCESET)
    {
      const TSequenceSet *ss = (const TSequenceSet *) temp;
      if (ss->count != 1)
        return temp;
      temp = (const Temporal *) TSEQUENCESET_SEQ_N(ss, 0);
    }
    else if (temp->subtype == TSEQUENCE)
    {
      const TSequence *seq = (const TSequence *) temp;
      if (seq->count != 1)
        return temp;
      temp = (const Temporal *) TSEQUENCE_INST_N(seq, 0);
    }
    else
      return temp;
  }
}

/**
 * @brief Return the number of runs of a temporal value, a run being a maximal
 * stretch of instants the value joins
 * @param[in] temp Temporal value, read through its one-element wrappers
 *
 * An instant and a continuous sequence are one run; a discrete sequence is one
 * run per instant, since it joins none of them; a sequence set is one run per
 * sequence.
 */
static int
temporal_num_runs(const Temporal *temp)
{
  assert(temp); assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return 1;
    case TSEQUENCE:
      return MEOS_FLAGS_DISCRETE_INTERP(temp->flags) ?
        ((const TSequence *) temp)->count : 1;
    default: /* TSEQUENCESET */
      return ((const TSequenceSet *) temp)->count;
  }
}

/**
 * @brief Return what the @p i-th run of a temporal value holds
 * @param[in] temp Temporal value
 * @param[in] i Index of the run, from 0
 * @param[out] count Number of instants the run holds
 * @param[out] lower_inc,upper_inc Whether the run holds its bounds
 * @param[out] interp Interpolation the run reads between its instants, which
 * is @p DISCRETE where the run holds one instant and so has no segment
 */
static void
temporal_run(const Temporal *temp, int i, int *count, bool *lower_inc,
  bool *upper_inc, interpType *interp)
{
  assert(temp); assert(temptype_subtype(temp->subtype));
  const TSequence *seq;
  switch (temp->subtype)
  {
    case TINSTANT:
      *count = 1; *lower_inc = *upper_inc = true; *interp = DISCRETE;
      return;
    case TSEQUENCE:
      seq = (const TSequence *) temp;
      if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
      {
        *count = 1; *lower_inc = *upper_inc = true; *interp = DISCRETE;
        return;
      }
      break;
    default: /* TSEQUENCESET */
      seq = TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, i);
      break;
  }
  *count = seq->count;
  *lower_inc = seq->period.lower_inc;
  *upper_inc = seq->period.upper_inc;
  /* A run of one instant holds no segment, so no interpolation shows in it */
  *interp = (seq->count > 1) ? MEOS_FLAGS_GET_INTERP(seq->flags) : DISCRETE;
  return;
}

/**
 * @brief Return -1, 0, or 1 depending on whether the runs of the first
 * temporal value are less than, equal to, or greater than those of the second
 * @param[in] temp1,temp2 Temporal values holding the same instants
 *
 * ⛔ THE TIE AFTER THE INSTANTS MUST BE A PROPERTY OF THE FUNCTION, NEVER OF
 * THE SPELLING, or the order contradicts itself. A discrete sequence and a
 * sequence set of one-instant sequences are equal and join nothing, so both
 * must sit on the same side of a sequence that joins the same instants;
 * breaking the tie on the subtype puts one on each side, and a value then lies
 * both below and above one it equals.
 */
static int
temporal_run_cmp(const Temporal *temp1, const Temporal *temp2)
{
  int nruns1 = temporal_num_runs(temp1), nruns2 = temporal_num_runs(temp2);
  int nruns = Min(nruns1, nruns2);
  for (int i = 0; i < nruns; i++)
  {
    int count1, count2;
    bool lower1, upper1, lower2, upper2;
    interpType interp1, interp2;
    temporal_run(temp1, i, &count1, &lower1, &upper1, &interp1);
    temporal_run(temp2, i, &count2, &lower2, &upper2, &interp2);
    if (count1 != count2)
      return (count1 < count2) ? -1 : 1;
    if (lower1 != lower2)
      return lower1 ? -1 : 1;
    if (upper1 != upper2)
      return upper1 ? -1 : 1;
    if (interp1 != interp2)
      return (interp1 < interp2) ? -1 : 1;
  }
  if (nruns1 != nruns2)
    return (nruns1 < nruns2) ? -1 : 1;
  return 0;
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return true if two temporal values are equal
 * @param[in] temp1,temp2 Temporal values
 * @note The function #temporal_cmp is not used to increase efficiency
 * @csqlfn #Temporal_eq()
 */
bool
temporal_eq(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return false;

  if (tspatial_type(temp1->temptype))
  {
    if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
        ! ensure_same_spatial_dimensionality(temp1->flags, temp2->flags))
    return false;
  }

  /* A value carrying a reference geometry is equal only where the geometry is
   * equal by value (#temporal_geom_p, #geo_eq): the instants hold the poses */
  const GSERIALIZED *geom1 = temporal_geom_p(temp1);
  if (geom1 && ! geo_eq(geom1, temporal_geom_p(temp2)))
    return false;

  /* Read each value through its one-element wrappers, so that the spelling
   * does not decide the answer */
  temp1 = temporal_unwrapped(temp1);
  temp2 = temporal_unwrapped(temp2);

  assert(temptype_subtype(temp1->subtype));
  assert(temptype_subtype(temp2->subtype));
  /* If both are of the same temporal type use the specific equality */
  if (temp1->subtype == temp2->subtype)
  {
    switch (temp1->subtype)
    {
      case TINSTANT:
        return tinstant_eq((TInstant *) temp1, (TInstant *) temp2);
      case TSEQUENCE:
        return tsequence_eq((TSequence *) temp1, (TSequence *) temp2);
      default: /* TSEQUENCESET */
        return tsequenceset_eq((TSequenceSet *) temp1, (TSequenceSet *) temp2);
    }
  }

  /* Different temporal type */
  const TInstant *inst1;
  const TSequence *seq;
  const TSequenceSet *ss;
  if (temp1->subtype > temp2->subtype)
  {
    const Temporal *temp = (Temporal *) temp1;
    temp1 = temp2;
    temp2 = temp;
  }
  if (temp1->subtype == TINSTANT)
  {
    const TInstant *inst = (TInstant *) temp1;
    if (temp2->subtype == TSEQUENCE)
    {
      seq = (TSequence *) temp2;
      if (seq->count != 1)
        return false;
      inst1 = TSEQUENCE_INST_N(seq, 0);
      return tinstant_eq(inst, inst1);
    }
    if (temp2->subtype == TSEQUENCESET)
    {
      ss = (TSequenceSet *) temp2;
      if (ss->count != 1)
        return false;
      seq = TSEQUENCESET_SEQ_N(ss, 0);
      if (seq->count != 1)
        return false;
      inst1 = TSEQUENCE_INST_N(seq, 0);
      return tinstant_eq(inst, inst1);
    }
  }
  /* temp1->subtype == TSEQUENCE && temp2->subtype == TSEQUENCESET */
  seq = (TSequence *) temp1;
  ss = (TSequenceSet *) temp2;
  const TSequence *seq1;
  if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
  {
    /* A discrete sequence holds one instant where the sequence set holds one
     * sequence, so a set of another size holds another function of time. The
     * test also bounds the walk below, which reads the i-th sequence for every
     * instant the sequence carries */
    if (seq->count != ss->count)
      return false;
    for (int i = 0; i < seq->count; i++)
    {
      seq1 = TSEQUENCESET_SEQ_N(ss, i);
      if (seq1->count != 1)
        return false;
      inst1 = TSEQUENCE_INST_N(seq, i);
      const TInstant *inst2 = TSEQUENCE_INST_N(seq1, 0);
      if (! tinstant_eq(inst1, inst2))
        return false;
    }
    return true;
  }
  else
  {
    if (ss->count != 1)
      return false;
    seq1 = TSEQUENCESET_SEQ_N(ss, 0);
    return tsequence_eq(seq, seq1);
  }
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return true if two temporal values are different
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Temporal_ne()
 */
bool
temporal_ne(const Temporal *temp1, const Temporal *temp2)
{
  return ! temporal_eq(temp1, temp2);
}

/*****************************************************************************/

/**
 * @brief Return true if the base values of a temporal value are geographies
 * @details Its bounding box is written in the longitudes the value spells,
 * which do not decide the equality of its points (#geopoint_eq), so
 * #temporal_cmp and #temporal_sortkey_put read its period instead. The other
 * geodetic types, cells and poses, are equal exactly where their boxes allow
 */
static bool
temporal_geodetic(const Temporal *temp)
{
  return temptype_basetype(temp->temptype) == T_GEOGRAPHY;
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return -1, 0, or 1 depending on whether the first temporal value is
 * less than, equal to, or greater than the second one
 * @param[in] temp1,temp2 Temporal values
 * @errval INT_MAX
 * @note Function used for B-tree comparison
 * @csqlfn #Temporal_cmp()
 */
int
temporal_cmp(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return INT_MAX;

  if (tspatial_type(temp1->temptype))
  {
    if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
        ! ensure_same_spatial_dimensionality(temp1->flags, temp2->flags))
    return INT_MAX;
  }

  /* Compare the bounding box, or for a temporal geography its period: the
   * box of a geography is written in the longitudes the value spells, and one
   * point of the sphere spelled twice is one value (#geopoint_eq) with two
   * boxes but one period. #temporal_sortkey_put writes the same field */
  int result;
  if (temporal_geodetic(temp1))
  {
    Span p1, p2;
    temporal_set_tstzspan(temp1, &p1);
    temporal_set_tstzspan(temp2, &p2);
    result = span_cmp(&p1, &p2);
  }
  else
  {
    bboxunion box1, box2;
    temporal_set_bbox(temp1, &box1);
    temporal_set_bbox(temp2, &box2);
    result = temporal_bbox_cmp(&box1, &box2, temp1->temptype);
  }
  if (result)
    return result;

  /* Then the reference geometry of a value carrying one (#temporal_geom_p),
   * by value (#geo_cmp), as #temporal_eq reads it */
  const GSERIALIZED *geom1 = temporal_geom_p(temp1);
  if (geom1)
  {
    result = geo_cmp(geom1, temporal_geom_p(temp2));
    if (result)
      return result;
  }

  /* Read each value through its one-element wrappers, so that the spelling
   * does not decide the order */
  temp1 = temporal_unwrapped(temp1);
  temp2 = temporal_unwrapped(temp2);

  /* ONE RULE FOR EVERY PAIR, WHATEVER THEY ARE SPELLED AS: the instants the
   * two values hold, and then what their runs add. Reaching for a per-subtype
   * comparison where the subtypes happen to match answers a second way, and
   * the two ways disagree on a pair one of them calls equal. */
  int count1 = temporal_num_instants(temp1);
  int count2 = temporal_num_instants(temp2);
  int count = Min(count1, count2);
  for (int i = 1; i <= count; i++)
  {
    result = tinstant_cmp(temporal_inst_n(temp1, i),
      temporal_inst_n(temp2, i));
    if (result)
      return result;
  }
  if (count1 != count2)
    return (count1 < count2) ? -1 : 1;
  return temporal_run_cmp(temp1, temp2);
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return true if the first temporal value is less than the second one
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Temporal_lt()
 */
bool
temporal_lt(const Temporal *temp1, const Temporal *temp2)
{
  return temporal_cmp(temp1, temp2) < 0;
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return true if the first temporal value is less than or equal to
 * the second one
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Temporal_le()
 */
bool
temporal_le(const Temporal *temp1, const Temporal *temp2)
{
  return temporal_cmp(temp1, temp2) <= 0;
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return true if the first temporal value is greater than or equal to
 * the second one
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Temporal_ge()
 */
bool
temporal_ge(const Temporal *temp1, const Temporal *temp2)
{
  return temporal_cmp(temp1, temp2) >= 0;
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return true if the first temporal value is greater than the second one
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Temporal_gt()
 */
bool
temporal_gt(const Temporal *temp1, const Temporal *temp2)
{
  return temporal_cmp(temp1, temp2) > 0;
}

/*****************************************************************************
 * Sort keys
 *****************************************************************************/

/**
 * @brief Return true if the values of a temporal type have a sort key
 * @details A temporal type has a key when its base type has one, as
 * #datum_sortkey_type answers
 * @param[in] temptype Temporal type
 */
bool
temporal_sortkey_type(MeosType temptype)
{
  return datum_sortkey_type(temptype_basetype(temptype));
}

/**
 * @brief Write the sort key of the bounding box of a temporal value, or count
 * its bytes when the buffer is NULL
 * @param[in] box Bounding box
 * @param[in] bboxtype Type of the bounding box
 * @param[out] out Buffer @nullable
 * @return The number of bytes of the key
 */
static size_t
temporal_bbox_sortkey_put(const bboxunion *box, MeosType bboxtype,
  uint8_t *out)
{
  switch (bboxtype)
  {
    case T_TSTZSPAN:
      if (out)
        span_sortkey_body(&box->p, out);
      return span_sortkey_body_size(T_TIMESTAMPTZ);
    case T_TBOX:
      if (out)
        tbox_sortkey_put(&box->b, out);
      return tbox_sortkey_size(&box->b);
    case T_STBOX:
      if (out)
        stbox_sortkey_put(&box->g, out);
      return stbox_sortkey_size(&box->g);
#if POINTCLOUD
    case T_TPCBOX:
      if (out)
        tpcbox_sortkey_put(&box->c, out);
      return tpcbox_sortkey_size(&box->c);
#endif
    default:
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Unknown bounding box type for a sort key: %s",
        meostype_name(bboxtype));
      return 0;
  }
}

/**
 * @brief Write the sort key of a temporal instant, or count its bytes when the
 * buffer is NULL
 * @details The key is the timestamp followed by the value
 * @param[in] inst Temporal instant
 * @param[out] out Buffer @nullable
 * @return The number of bytes of the key
 * @errval 0
 */
static size_t
tinstant_sortkey_put(const TInstant *inst, uint8_t *out)
{
  Datum value = tinstant_value_p(inst);
  MeosType basetype = temptype_basetype(inst->temptype);
  size_t tsize = datum_sortkey_size(T_TIMESTAMPTZ);
  size_t vsize = datum_sortkey_len(value, basetype);
  if (! vsize)
    return 0;
  if (out)
  {
    datum_sortkey_put(TimestampTzGetDatum(inst->t), T_TIMESTAMPTZ, out);
    datum_sortkey_put(value, basetype, out + tsize);
  }
  return tsize + vsize;
}

/**
 * @brief Write the sort key of a temporal value, or count its bytes when the
 * buffer is NULL
 * @details The key holds the fields in the order #temporal_cmp compares them:
 * - the bounding box, as #tbox_sortkey_put, #stbox_sortkey_put,
 *   #tpcbox_sortkey_put or
 *   #span_sortkey_body writes it, and for a temporal geography its period, as
 *   #span_sortkey_body writes it;
 * - the reference geometry of a value carrying one, a temporal rigid
 *   geometry, as #geo_sortkey_put writes it;
 * - each instant, as #tinstant_sortkey_put writes it;
 * - each run, as #temporal_run reads it: its number of instants, whether it
 *   holds its lower and its upper bound, an inclusive bound first, and its
 *   interpolation.
 *
 * Neither list needs a mark ending it. Two values with one bounding box have
 * one period, whose upper bound is the timestamp of the last instant, so two
 * values whose first instants agree hold as many instants, and two values
 * holding the same instants hold runs over them that differ, if at all,
 * before either list ends. The instants and the runs are read through the
 * one-element wrappers, as #temporal_cmp reads them, so that the values
 * #temporal_eq holds equal have one key.
 * @param[in] temp Temporal value
 * @param[out] out Buffer @nullable
 * @return The number of bytes of the key
 * @errval 0
 */
static size_t
temporal_sortkey_put(const Temporal *temp, uint8_t *out)
{
  size_t result = 1;
  if (out)
    out[0] = temp->temptype;
  if (temporal_geodetic(temp))
  {
    /* The period, as #temporal_cmp compares a temporal geography */
    Span p;
    temporal_set_tstzspan(temp, &p);
    if (out)
      span_sortkey_body(&p, out + result);
    result += span_sortkey_body_size(T_TIMESTAMPTZ);
  }
  else
  {
    bboxunion box;
    temporal_set_bbox(temp, &box);
    result += temporal_bbox_sortkey_put(&box, type_bboxtype(temp->temptype),
      out ? out + result : NULL);
  }

  /* The reference geometry of a value carrying one, as #temporal_cmp reads
   * it after the bounding box */
  const GSERIALIZED *geom = temporal_geom_p(temp);
  if (geom)
  {
    size_t n = geo_sortkey_size(geom);
    if (! n)
      return 0;
    if (out)
      geo_sortkey_put(geom, out + result);
    result += n;
  }

  const Temporal *utemp = temporal_unwrapped(temp);
  switch (utemp->subtype)
  {
    case TINSTANT:
    {
      size_t n = tinstant_sortkey_put((const TInstant *) utemp,
        out ? out + result : NULL);
      if (! n)
        return 0;
      result += n;
      break;
    }
    case TSEQUENCE:
    {
      const TSequence *seq = (const TSequence *) utemp;
      for (int i = 0; i < seq->count; i++)
      {
        size_t n = tinstant_sortkey_put(TSEQUENCE_INST_N(seq, i),
          out ? out + result : NULL);
        if (! n)
          return 0;
        result += n;
      }
      break;
    }
    default: /* TSEQUENCESET */
    {
      const TSequenceSet *ss = (const TSequenceSet *) utemp;
      for (int i = 0; i < ss->count; i++)
      {
        const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
        for (int j = 0; j < seq->count; j++)
        {
          size_t n = tinstant_sortkey_put(TSEQUENCE_INST_N(seq, j),
            out ? out + result : NULL);
          if (! n)
            return 0;
          result += n;
        }
      }
    }
  }
  size_t csize = datum_sortkey_size(T_INT4);
  int nruns = temporal_num_runs(utemp);
  for (int i = 0; i < nruns; i++)
  {
    int count;
    bool lower_inc, upper_inc;
    interpType interp;
    temporal_run(utemp, i, &count, &lower_inc, &upper_inc, &interp);
    if (out)
    {
      uint8_t *run = out + result;
      datum_sortkey_put(Int32GetDatum(count), T_INT4, run);
      run[csize] = lower_inc ? 0 : 1;
      run[csize + 1] = upper_inc ? 0 : 1;
      run[csize + 2] = (uint8_t) interp;
    }
    result += csize + 3;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return the sort key of a temporal value
 * @details Comparing two keys byte by byte as unsigned values orders the
 * temporal values as #temporal_cmp does, and two values have the same key
 * when #temporal_eq holds; #temporal_sortkey_put states the fields of the key
 * @param[in] temp Temporal value
 * @param[out] size Number of bytes of the key
 * @errval NULL
 * @see #temporal_sortkey
 */
uint8 *
temporal_sortkey_intl(const Temporal *temp, size_t *size)
{
  assert(temp); assert(size); assert(temporal_sortkey_type(temp->temptype));
  *size = temporal_sortkey_put(temp, NULL);
  if (! *size)
    return NULL;
  uint8_t *result = palloc(*size);
  temporal_sortkey_put(temp, result);
  return result;
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return the sort key of a temporal value
 * @details The key is the bytes whose unsigned byte order is the order of
 * #temporal_cmp and whose byte equality is #temporal_eq. The temporal
 * Booleans, integers, big integers, floats, texts, points, cells, circular
 * buffers, network points, geometries, geographies, poses, pose chains,
 * rigid geometries, point-cloud points, point-cloud patches and JSON values
 * have a sort key.
 * @param[in] temp Temporal value
 * @param[out] size Number of bytes of the key
 * @errval NULL
 */
uint8 *
temporal_sortkey(const Temporal *temp, size_t *size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_NOT_NULL(size, NULL);
  if (! temporal_sortkey_type(temp->temptype))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "No sort key for a temporal value of type %s",
      meostype_name(temp->temptype));
    return NULL;
  }
  return temporal_sortkey_intl(temp, size);
}

/*****************************************************************************
 * Functions for defining hash indexes
 *****************************************************************************/

/**
 * @brief Apply a function to every instant of a temporal value, in time order
 * @param[in] temp Temporal value
 * @param[in] func Function applied to each instant, folding into @p state
 * @param[in,out] state Value the fold carries
 *
 * The walk descends the subtype rather than asking for an n-th instant, so it
 * costs one pass over whatever the value holds; addressing a sequence set by
 * index searches for the sequence owning each index in turn.
 */
static void
temporal_instant_fold(const Temporal *temp,
  void (*func)(const TInstant *, void *), void *state)
{
  assert(temp); assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      func((const TInstant *) temp, state);
      return;
    case TSEQUENCE:
    {
      const TSequence *seq = (const TSequence *) temp;
      for (int i = 0; i < seq->count; i++)
        func(TSEQUENCE_INST_N(seq, i), state);
      return;
    }
    default: /* TSEQUENCESET */
    {
      const TSequenceSet *ss = (const TSequenceSet *) temp;
      for (int i = 0; i < ss->count; i++)
      {
        const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
        for (int j = 0; j < seq->count; j++)
          func(TSEQUENCE_INST_N(seq, j), state);
      }
      return;
    }
  }
}

/**
 * @brief Fold one instant's 32-bit hash into the state
 */
static void
tinstant_hash_fold(const TInstant *inst, void *state)
{
  uint32 *result = (uint32 *) state;
  *result = (*result << 5) - *result + tinstant_hash(inst);
}

/**
 * @brief Fold one instant's 64-bit hash into the state
 */
static void
tinstant_hash_extended_fold(const TInstant *inst, void *state)
{
  uint64 *acc = (uint64 *) state;
  acc[0] = (acc[0] << 5) - acc[0] + tinstant_hash_extended(inst, acc[1]);
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return the 32-bit hash value of a temporal value
 * @param[in] temp Temporal value
 * @errval UINT32_MAX
 * @csqlfn #Temporal_hash()
 *
 * The hash reads the instants the value holds, in time order, and nothing
 * else. A hash opclass requires equal values to hash equally, and two equal
 * temporal values hold the same instants: the subtype is a spelling, so an
 * instant, the sequence holding only that instant, and the sequence set
 * holding only that sequence denote one function of time and belong in one
 * bucket. A hash that reads the subtype separates them, each wrapper folding
 * another constant in.
 *
 * Two values differing only in interpolation or in a bound therefore share a
 * hash. That is a collision, which a hash index resolves by comparing, and not
 * a wrong answer: the contract runs one way, from equality to sameness of
 * hash.
 */
uint32
temporal_hash(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, UINT32_MAX);

  uint32 result = 1;
  temporal_instant_fold(temp, &tinstant_hash_fold, &result);
  return result;
}

/**
 * @ingroup meos_temporal_comp_trad
 * @brief Return the 64-bit hash value of a temporal value using a seed
 * @param[in] temp Temporal value
 * @param[in] seed Seed
 * @errval UINT64_MAX
 * @csqlfn #Temporal_hash_extended()
 */
uint64
temporal_hash_extended(const Temporal *temp, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, UINT64_MAX);

  /* The accumulator carries the seed beside it, so that the fold reads both */
  uint64 acc[2] = {1, seed};
  temporal_instant_fold(temp, &tinstant_hash_extended_fold, acc);
  return acc[0];
}

/*****************************************************************************/
