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
 * @brief Set of network-based static point and segment types
 */

#include "npoint/tnpoint.h"

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include "temporal/set.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_set_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Spatialset_from_ewkt()
 */
Set *
npointset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_NPOINTSET);
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_set_constructor
 * @brief Return a network point set from an array of values
 * @details The values are read from an array the caller owns, as
 * #spanset_make reads its spans, and each is checked as #npoint_make checks
 * its arguments
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
npointset_make(const Npoint *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; ++i)
    if (! ensure_route_exists(values[i].rid) ||
        ! ensure_valid_position(values[i].pos))
      return NULL;

  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
    datums[i] = PointerGetDatum(&values[i]);
  return set_make_free(datums, count, T_NPOINT, ORDER);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_set_conversion
 * @brief Convert a network point into a network point set
 * @param[in] np Value
 * @csqlfn #Value_to_set()
 */
Set *
npoint_to_set(const Npoint *np)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(np, NULL);
  Datum v = PointerGetDatum(np);
  return set_make_exp(&v, 1, 1, T_NPOINT, ORDER_NO);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_set_accessor
 * @brief Return a copy of the start value of a network point set
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Set_start_value()
 */
Npoint *
npointset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NPOINTSET(s, NULL);
  return DatumGetNpointP(datum_copy(SET_VAL_N(s, 0), s->basetype));
}

/**
 * @ingroup meos_npoint_set_accessor
 * @brief Return a copy of the end value of a network point set
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Set_end_value()
 */
Npoint *
npointset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NPOINTSET(s, NULL);
  return DatumGetNpointP(datum_copy(SET_VAL_N(s, s->count - 1), s->basetype));
}

/**
 * @ingroup meos_npoint_set_accessor
 * @brief Return in the last argument a copy of the n-th value of a circular
 * buffer set
 * @param[in] s Set
 * @param[in] n Number (1-based)
 * @param[out] result Value
 * @return Return true if the value is found
 * @csqlfn #Set_value_n()
 */
bool
npointset_value_n(const Set *s, int n, Npoint **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NPOINTSET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetNpointP(datum_copy(SET_VAL_N(s, n - 1), s->basetype));
  return true;
}

/**
 * @ingroup meos_npoint_set_accessor
 * @brief Return the array of copies of the values of a network point set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
Npoint **
npointset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NPOINTSET(s, NULL);
  Npoint **result = palloc(sizeof(Npoint *) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetNpointP(datum_copy(SET_VAL_N(s, i), s->basetype));
  *count = s->count;
  return result;
}

/*****************************************************************************
 * Operators
 *****************************************************************************/

/**
 * @brief Return true if a set and a network point are valid for set
 * operations
 * @param[in] s Set
 * @param[in] np Value
 * @note The validation macros alone read the arguments, and they compile to
 * nothing in a release build of the extension, hence the arguments are
 * marked unused as in #npoint_srid
 */
bool
ensure_valid_set_npoint(const Set *s UNUSED, const Npoint *np UNUSED)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NPOINTSET(s, false); VALIDATE_NOT_NULL(np, false);
  return true;
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return true if a set contains a network point
 * @param[in] s Set
 * @param[in] np Value
 * @csqlfn #Contains_set_value()
 */
bool
contains_set_npoint(const Set *s, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_npoint(s, np))
    return false;
  return contains_set_value(s, PointerGetDatum(np));
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return true if a network point is contained in a set
 * @param[in] np Value
 * @param[in] s Set
 * @csqlfn #Contained_value_set()
 */
bool
contained_npoint_set(const Npoint *np, const Set *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_npoint(s, np))
    return false;
  return contained_value_set(PointerGetDatum(np), s);
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return the union of a set and a network point
 * @param[in] s Set
 * @param[in] np Value
 * @csqlfn #Union_set_value()
 */
Set *
union_set_npoint(const Set *s, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_npoint(s, np))
    return NULL;
  return union_set_value(s, PointerGetDatum(np));
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return the union of a network point and a set
 * @param[in] np Value
 * @param[in] s Set
 * @csqlfn #Union_value_set()
 */
Set *
union_npoint_set(const Npoint *np, const Set *s)
{
  return union_set_npoint(s, np);
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return the intersection of a set and a network point
 * @param[in] s Set
 * @param[in] np Value
 * @csqlfn #Intersection_set_value()
 */
Set *
intersection_set_npoint(const Set *s, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_npoint(s, np))
    return NULL;
  return intersection_set_value(s, PointerGetDatum(np));
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return the intersection of a network point and a set
 * @param[in] np Value
 * @param[in] s Set
 * @csqlfn #Intersection_value_set()
 */
Set *
intersection_npoint_set(const Npoint *np, const Set *s)
{
  return intersection_set_npoint(s, np);
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return the difference of a network point and a set
 * @param[in] np Value
 * @param[in] s Set
 * @csqlfn #Minus_value_set()
 */
Set *
minus_npoint_set(const Npoint *np, const Set *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_npoint(s, np))
    return NULL;
  return minus_value_set(PointerGetDatum(np), s);
}

/**
 * @ingroup meos_npoint_set_setops
 * @brief Return the difference of a set and a network point
 * @param[in] s Set
 * @param[in] np Value
 * @csqlfn #Minus_set_value()
 */
Set *
minus_set_npoint(const Set *s, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_npoint(s, np))
    return NULL;
  return minus_set_value(s, PointerGetDatum(np));
}

/*****************************************************************************
 * Aggregate functions for set types
 *****************************************************************************/

/**
 * @ingroup meos_npoint_set_setops
 * @brief Transition function for set union aggregate of network points
 * @param[in,out] state Current aggregate state @nullable
 * @param[in] np Value
 * @csqlfn #Value_union_transfn()
 * @csqlaggfn #setUnionTransition()
 */
Set *
npoint_union_transfn(Set *state, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(np, NULL);
  if (state && ! ensure_set_isof_type(state, T_NPOINTSET))
    return NULL;
  return value_union_transfn(state, PointerGetDatum(np), T_NPOINT);
}

/*****************************************************************************
 * Distance functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_set_dist
 * @brief Return the distance between a network point set and a network point,
 * as #distance_set_geo does for a geo set
 * @param[in] s Set
 * @param[in] np Value
 * @errval -1.0
 * @csqlfn #Distance_set_value(), #Distance_value_set()
 */
double
distance_set_npoint(const Set *s, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_npoint(s, np))
    return -1.0;
  return DatumGetFloat8(distance_set_value(s, PointerGetDatum(np)));
}

/**
 * @ingroup meos_npoint_set_dist
 * @brief Return the distance between two network point sets, as
 * #distance_geoset_geoset does for two geo sets
 * @param[in] s1,s2 Sets
 * @errval -1.0
 * @csqlfn #Distance_set_set()
 */
double
distance_npointset_npointset(const Set *s1, const Set *s2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NPOINTSET(s1, -1.0); VALIDATE_NPOINTSET(s2, -1.0);
  if (! ensure_valid_set_set(s1, s2) ||
      ! ensure_same_srid(spatialset_srid(s1), spatialset_srid(s2)))
    return -1.0;
  return DatumGetFloat8(distance_set_set(s1, s2));
}

/*****************************************************************************/
