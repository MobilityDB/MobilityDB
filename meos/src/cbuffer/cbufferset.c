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
 * @brief Sets of circular buffer type
 */

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include "temporal/set.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "cbuffer/cbuffer.h"
#include "geo/geo_funcs.h"

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_set_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Spatialset_from_ewkt()
 */
Set *
cbufferset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_CBUFFERSET);
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_set_constructor
 * @brief Return a circular buffer set from an array of values
 * @details The values are read from an array the caller owns, as
 * #spanset_make reads its spans, and each is checked as #cbuffer_make checks
 * its radius. The varlena header of a value is set here rather than read from
 * the array, since a caller filling the structure cannot set it portably
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
cbufferset_make(const Cbuffer *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; ++i)
    if (! ensure_not_negative_datum(Float8GetDatum(values[i].radius),
        T_FLOAT8))
      return NULL;

  Cbuffer *cbs = palloc0(sizeof(Cbuffer) * count);
  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
  {
    SET_VARSIZE(&cbs[i], sizeof(Cbuffer));
    cbs[i].srid = values[i].srid;
    cbs[i].radius = values[i].radius;
    cbs[i].x = values[i].x;
    cbs[i].y = values[i].y;
    datums[i] = PointerGetDatum(&cbs[i]);
  }
  Set *result = set_make_free(datums, count, T_CBUFFER, ORDER);
  pfree(cbs);
  return result;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_set_accessor
 * @brief Return a copy of the start value of a circular buffer set
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Set_start_value()
 */
Cbuffer *
cbufferset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_CBUFFERSET(s, NULL);
  return DatumGetCbufferP(datum_copy(SET_VAL_N(s, 0), s->basetype));
}

/**
 * @ingroup meos_cbuffer_set_accessor
 * @brief Return a copy of the end value of a circular buffer set
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Set_end_value()
 */
Cbuffer *
cbufferset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_CBUFFERSET(s, NULL);
  return DatumGetCbufferP(datum_copy(SET_VAL_N(s, s->count - 1),
    s->basetype));
}

/**
 * @ingroup meos_cbuffer_set_accessor
 * @brief Return in the last argument a copy of the n-th value of a circular
 * buffer set
 * @param[in] s Set
 * @param[in] n Number (1-based)
 * @param[out] result Value
 * @return Return true if the value is found
 * @csqlfn #Set_value_n()
 */
bool
cbufferset_value_n(const Set *s, int n, Cbuffer **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_CBUFFERSET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetCbufferP(datum_copy(SET_VAL_N(s, n - 1), s->basetype));
  return true;
}

/**
 * @ingroup meos_cbuffer_set_accessor
 * @brief Return the array of copies of the values of a circular buffer set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
Cbuffer **
cbufferset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_CBUFFERSET(s, NULL);

  Cbuffer **result = palloc(sizeof(Cbuffer *) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetCbufferP(datum_copy(SET_VAL_N(s, i), s->basetype));
  *count = s->count;
  return result;
}

/*****************************************************************************
 * Operators
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return true if a set contains a circular buffer
 * @param[in] s Set
 * @param[in] cb Value
 * @csqlfn #Contains_set_value()
 */
bool
contains_set_cbuffer(const Set *s, Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_cbufferset_cbuffer(s, cb))
    return false;
  return contains_set_value(s, PointerGetDatum(cb));
}

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return true if a circular buffer is contained in a set
 * @param[in] cb Value
 * @param[in] s Set
 * @csqlfn #Contained_value_set()
 */
bool
contained_cbuffer_set(const Cbuffer *cb, const Set *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_cbufferset_cbuffer(s, cb))
    return false;
  return contained_value_set(PointerGetDatum(cb), s);
}

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return the union of a set and a circular buffer
 * @param[in] s Set
 * @param[in] cb Value
 * @csqlfn #Union_set_value()
 */
Set *
union_set_cbuffer(const Set *s, const Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_cbufferset_cbuffer(s, cb))
    return NULL;
  return union_set_value(s, PointerGetDatum(cb));
}

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return the union of a circular buffer and a set
 * @param[in] cb Value
 * @param[in] s Set
 * @csqlfn #Union_value_set()
 */
Set *
union_cbuffer_set(const Cbuffer *cb, const Set *s)
{
  return union_set_cbuffer(s, cb);
}

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return the intersection of a set and a circular buffer
 * @param[in] s Set
 * @param[in] cb Value
 * @csqlfn #Intersection_set_value()
 */
Set *
intersection_set_cbuffer(const Set *s, const Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_cbufferset_cbuffer(s, cb))
    return NULL;
  return intersection_set_value(s, PointerGetDatum(cb));
}

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return the intersection of a circular buffer and a set
 * @param[in] cb Value
 * @param[in] s Set
 * @csqlfn #Intersection_value_set()
 */
Set *
intersection_cbuffer_set(const Cbuffer *cb, const Set *s)
{
  return intersection_set_cbuffer(s, cb);
}

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return the difference of a circular buffer and a set
 * @param[in] cb Value
 * @param[in] s Set
 * @csqlfn #Minus_value_set()
 */
Set *
minus_cbuffer_set(const Cbuffer *cb, const Set *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_cbufferset_cbuffer(s, cb))
    return NULL;
  return minus_value_set(PointerGetDatum(cb), s);
}

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Return the difference of a set and a circular buffer
 * @param[in] s Set
 * @param[in] cb Value
 * @csqlfn #Minus_set_value()
 */
Set *
minus_set_cbuffer(const Set *s, const Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_cbufferset_cbuffer(s, cb))
    return NULL;
  return minus_set_value(s, PointerGetDatum(cb));
}

/*****************************************************************************
 * Aggregate functions for set types
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_set_setops
 * @brief Transition function for set union aggregate of circular buffers
 * @param[in,out] state Current aggregate state @nullable
 * @param[in] cb Value
 * @csqlfn #Value_union_transfn()
 * @csqlaggfn #setUnionTransition()
 */
Set *
cbuffer_union_transfn(Set *state, const Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(cb, NULL);
  if (state && ! ensure_set_isof_type(state, T_CBUFFERSET))
    return NULL;
  return value_union_transfn(state, PointerGetDatum(cb), T_CBUFFER);
}

/*****************************************************************************
 * Distance functions
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_set_dist
 * @brief Return the distance between a circular buffer set and a circular
 * buffer, as #distance_set_geo does for a geo set
 * @param[in] s Set
 * @param[in] cb Value
 * @errval -1.0
 * @csqlfn #Distance_set_value(), #Distance_value_set()
 */
double
distance_set_cbuffer(const Set *s, const Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_cbufferset_cbuffer(s, cb))
    return -1.0;
  return DatumGetFloat8(distance_set_value(s, PointerGetDatum(cb)));
}

/**
 * @ingroup meos_cbuffer_set_dist
 * @brief Return the distance between two circular buffer sets, as
 * #distance_geoset_geoset does for two geo sets
 * @param[in] s1,s2 Sets
 * @errval -1.0
 * @csqlfn #Distance_set_set()
 */
double
distance_cbufferset_cbufferset(const Set *s1, const Set *s2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_CBUFFERSET(s1, -1.0); VALIDATE_CBUFFERSET(s2, -1.0);
  if (! ensure_valid_set_set(s1, s2) ||
      ! ensure_same_srid(spatialset_srid(s1), spatialset_srid(s2)))
    return -1.0;
  return DatumGetFloat8(distance_set_set(s1, s2));
}

/*****************************************************************************/
