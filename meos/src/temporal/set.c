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
 * @brief General functions for set values composed of an ordered list of
 * distinct values
 */

#include "temporal/set.h"

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <utils/datetime.h>
#include <utils/timestamp.h>
#include <utils/varlena.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/span.h"
#include "temporal/ttext_funcs.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_boxops.h"
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/pcpoint.h"
  #include "pointcloud/pcpatch.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/*****************************************************************************
 * Parameter tests
 *****************************************************************************/

/**
 * @brief Ensure that a set is of a given set type
 */
bool
ensure_set_isof_type(const Set *s, MeosType settype)
{
  if (s->settype == settype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The set must be of type %s", meostype_name(settype));
  return false;
}

/**
 * @brief Ensure that a temporal number and a temporal box have the same span
 * type
 * @param[in] s1,s2 Sets
 */
bool
ensure_valid_set_set(const Set *s1, const Set *s2)
{
  VALIDATE_NOT_NULL(s1, false); VALIDATE_NOT_NULL(s2, false);
  if (s1->settype != s2->settype)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "Operation on different set types: %s, %s",
      meostype_name(s1->settype), meostype_name(s2->settype));
    return false;
  }
  if (spatialset_type(s1->settype) && 
      ! ensure_same_srid(spatialset_srid(s1), spatialset_srid(s2)))
    return false;
  return true;
}


/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @brief Return the location of a value in a set using binary search
 * @details If the value is found, the index of the value is returned in the
 * output parameter. Otherwise, return a number encoding whether it is before,
 * between two values, or after the set.
 * For example, given a set composed of 3 values and a parameter
 * value, the result of the function is as follows:
 * @code
 *            0       1        2
 *            |       |        |
 * 1)    d^                            => loc = 0
 * 2)        d^                        => loc = 0
 * 3)            d^                    => loc = 1
 * 4)                    d^            => loc = 2
 * 5)                            d^    => loc = 3
 * @endcode
 * @param[in] s Set
 * @param[in] d Value
 * @param[out] loc Location
 * @return Return true if the value is contained in the set
 */
bool
set_find_value(const Set *s, Datum d, int *loc)
{
  int first = 0;
  int last = s->count - 1;
  int middle = 0; /* make compiler quiet */
  while (first <= last)
  {
    middle = (first + last) / 2;
    Datum d1 = SET_VAL_N(s, middle);
    int cmp = datum_cmp(d, d1, s->basetype);
    if (cmp == 0)
    {
      *loc = middle;
      return true;
    }
    if (cmp < 0)
      last = middle - 1;
    else
      first = middle + 1;
  }
  *loc = middle;
  return false;
}

/*****************************************************************************
 * Input/output functions in string format
 *****************************************************************************/

/**
 * @ingroup meos_internal_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @param[in] settype Set type
 * @csqlfn #Set_in()
 */
Set *
set_in(const char *str, MeosType settype)
{
  assert(str);
  return set_parse(&str, settype);
}

/**
 * @brief Return the quoting mode used when a base type value is output
 */
static int
set_basetype_quotes(MeosType type)
{
  /* Timestamps and spatial values are enclosed in quotes without escaping.
   * Text values are already escaped and quoted (when needed) by the base type
   * output function #basetype_out, so they must not be quoted again here */
  if (type == T_TIMESTAMPTZ || spatial_basetype(type))
    return QUOTES;
#if JSON
  if (type == T_JSONB)
    return QUOTES_ESCAPE;
#endif /* JSON */
  return QUOTES_NO;
}

/**
 * @brief Return the output representation of a set given by a function
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
set_out_fn(const Set *s, int maxdd, outfunc value_out, size_t *size_out)
{
  assert(s); assert(maxdd >= 0);

  char **strings = palloc(sizeof(char *) * s->count);
  for (int i = 0; i < s->count; i++)
    strings[i] = value_out(SET_VAL_N(s, i), s->basetype, maxdd);
  char *result = stringarr_to_string(strings, s->count, "", '{', '}',
    set_basetype_quotes(s->basetype), SPACES, size_out);
  return result;
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return the Well-Known Text (WKT) representation of a set, the output
 * of every set type, as #set_as_wkb writes its Well-Known Binary
 * @param[in] s Set
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Set_out(), #Set_as_text()
 */
char *
set_out(const Set *s, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return set_out_fn(s, maxdd, &basetype_out, size_out);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Set_from_text()
 */
Set *
intset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_INTSET);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Set_from_text()
 */
Set *
bigintset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_BIGINTSET);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Set_from_text()
 */
Set *
floatset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_FLOATSET);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Set_from_text()
 */
Set *
textset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_TEXTSET);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Set_from_text()
 */
Set *
dateset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_DATESET);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @csqlfn #Set_in(), #Set_from_text()
 */
Set *
tstzset_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return set_parse(&str, T_TSTZSET);
}

/*****************************************************************************/

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @brief Return the size of a bounding box of a temporal type
 */
static size_t
set_bbox_size(MeosType settype)
{
  /* The bounding box a set stores is the one its type prescribes. A number or
   * time set stores none, its span being the one its first and last values
   * state, and a set type that prescribes no box — an alphanumeric set, and a
   * point cloud set whose schema-dependent dimensions the MEOS layer cannot
   * extract — stores none either, TPCBox being the separate type that carries
   * point cloud spatial bounds. */
  MeosType bboxtype = type_bboxtype(settype);
  return (bboxtype == T_UNKNOWN || set_spantype(settype)) ? 0 :
    bbox_get_size(bboxtype);
}

#if DEBUG_BUILD
/**
 * @brief Return a pointer to the bounding box of a temporal sequence
 */
void *
SET_BBOX_PTR(const Set *s)
{
  return (void *)( ((char *) s) + DOUBLE_PAD(sizeof(Set)) );
}

/**
 * @brief Return a pointer to the offsets array of a set
 */
size_t *
SET_OFFSETS_PTR(const Set *s)
{
  return (size_t *)( ((char *) s) + DOUBLE_PAD(sizeof(Set)) +
    DOUBLE_PAD(s->bboxsize) );
}

/**
 * @ingroup meos_internal_setspan_accessor
 * @brief Return the n-th value of a set
 * @param[in] s Set
 * @param[in] index Element number
 * @pre The argument @p index is less than the number of values in the set
 */
Datum
SET_VAL_N(const Set *s, int index)
{
  assert(s); assert(index >= 0);
  /* For base types passed by value */
  if (MEOS_FLAGS_GET_BYVAL(s->flags))
    return (SET_OFFSETS_PTR(s))[index];
  /* For base types passed by reference */
  return PointerGetDatum(
    /* start of data : start address + size of struct + size of bbox + */
    ((char *) s) + DOUBLE_PAD(sizeof(Set)) + DOUBLE_PAD(s->bboxsize) +
      /* offset array + offset */
      (sizeof(size_t) * s->maxcount) + (SET_OFFSETS_PTR(s))[index] );
}
#endif /* DEBUG_BUILD */

/**
 * @ingroup meos_internal_setspan_constructor
 * @brief Return a set from an array of values enabling the data structure
 * to expand
 * @details The memory structure depends on whether the value is passed by
 * value or by reference. For example, the memory structure of a set with two
 * values passed by value and passed by reference are, respectively, as follows
 *
 * @code
 * --------------------------------------------------------------------------
 * | Header | count |  maxcount | bboxsize | ( bbox )_X | Value_0 | Value_1 |
 * --------------------------------------------------------------------------
 * @endcode
 *
 * @code
 * ----------------------------------------------------------------------
 * | Header | count |  maxcount | bboxsize | ( bbox )_X | offset_0 | ...
 * ----------------------------------------------------------------------
 * -------------------------------------
 *  ... | offset_1 | Value_0 | Value_1 |
 * -------------------------------------
 * @endcode
 * where
 * - `Header` contains internal information (size, type identifiers, flags)
 * - `count` is the number of current values
 * - `max count` is the maximum number of values
 * - `bboxsize` is the size of the bounding box
 * - `bbox` is the bounding box and `X` are unused bytes added for double
 *   padding.
 * - `offset_i` are offsets from the begining of the struct for the values
 *
 * @param[in] values Array of values
 * @param[in] count Number of elements in the array
 * @param[in] maxcount Maximum number of elements in the array
 * @param[in] basetype Type of the values
 * @param[in] order True when the values should be ordered and duplicates
 * should be removed
 */
Set *
set_make_exp(const Datum *values, int count, int maxcount, MeosType basetype,
  bool order)
{
  assert(values); assert(count > 0); assert(count <= maxcount);
  /* Ensure that every float, timestamp and date value and every coordinate of
   * a geometry is finite */
  if (basetype == T_FLOAT8)
  {
    for (int i = 0; i < count; i++)
      if (! ensure_finite(DatumGetFloat8(values[i])))
        return NULL;
  }
  else if (basetype == T_TIMESTAMPTZ)
  {
    for (int i = 0; i < count; i++)
      if (! ensure_finite_timestamptz(DatumGetTimestampTz(values[i])))
        return NULL;
  }
  else if (basetype == T_DATE)
  {
    for (int i = 0; i < count; i++)
      if (! ensure_finite_date(DatumGetDateADT(values[i])))
        return NULL;
  }
  else if (geo_basetype(basetype))
  {
    for (int i = 0; i < count; i++)
      if (! ensure_finite_geo(DatumGetGserializedP(values[i])))
        return NULL;
  }
#if POINTCLOUD
  else if (basetype == T_PCPOINT)
  {
    for (int i = 0; i < count; i++)
      if (! ensure_finite_pcpoint((const Pcpoint *) DatumGetPointer(values[i])))
        return NULL;
  }
  else if (basetype == T_PCPATCH)
  {
    for (int i = 0; i < count; i++)
      if (! ensure_finite_pcpatch((const Pcpatch *) DatumGetPointer(values[i])))
        return NULL;
  }
#endif /* POINTCLOUD */
  bool hasz = false;
  bool geodetic = false;
#if POINTCLOUD
  /* Enforce schema (pcid) uniformity across the elements of a pcpoint /
   * pcpatch set. This is the pgpointcloud analogue of the same-SRID check
   * performed by the spatial branch below — two values with different
   * schemas cannot live in the same set because their byte layouts are
   * incomparable. */
  if (basetype == T_PCPOINT)
  {
    uint32 pcid0 =
      pcpoint_get_pcid((const Pcpoint *) DatumGetPointer(values[0]));
    for (int i = 1; i < count; i++)
    {
      uint32 pcid_i =
        pcpoint_get_pcid((const Pcpoint *) DatumGetPointer(values[i]));
      if (pcid_i != pcid0)
      {
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "Set elements have different pcpoint schemas: %u vs %u",
          pcid0, pcid_i);
        return NULL;
      }
    }
  }
  else if (basetype == T_PCPATCH)
  {
    uint32 pcid0 =
      pcpatch_get_pcid((const Pcpatch *) DatumGetPointer(values[0]));
    for (int i = 1; i < count; i++)
    {
      uint32 pcid_i =
        pcpatch_get_pcid((const Pcpatch *) DatumGetPointer(values[i]));
      if (pcid_i != pcid0)
      {
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "Set elements have different pcpatch schemas: %u vs %u",
          pcid0, pcid_i);
        return NULL;
      }
    }
  }
#endif /* POINTCLOUD */
  // TODO Should we bypass the tests on tnpoint ?
  if (spatial_basetype(basetype) && basetype != T_NPOINT)
  {
    /* The first element supplies the SRID and the flags every other element
     * is compared against, so the loop below starts at the second one. Its
     * own emptiness is a property of that element alone and is tested here:
     * an empty geometry has no bounding box, so #geoarr_set_stbox seeds the
     * set's stored box from #geo_set_stbox answering false and leaves that
     * box unwritten */
    if (geo_basetype(basetype) &&
        ! ensure_not_empty(DatumGetGserializedP(values[0])))
      return NULL;
    /* Ensure the spatial validity of the elements */
    int32_t srid = spatial_srid(values[0], basetype);
    int16 flags = spatial_flags(values[0], basetype);
    hasz = MEOS_FLAGS_GET_Z(flags);
    geodetic = MEOS_FLAGS_GET_GEODETIC(flags);
    /* Test the validity of the values */
    for (int i = 1; i < count; i++)
    {
      /* Test that the geometry is not empty */
      if (! ensure_same_srid(srid, spatial_srid(values[i], basetype)) ||
          ! ensure_same_spatial_dimensionality(flags,
            spatial_flags(values[i], basetype)) ||
          (geo_basetype(basetype) && ! 
            ensure_not_empty(DatumGetGserializedP(values[i]))))
        return NULL;
    }
  }

  /* Sort the values and remove duplicates */
  Datum *newvalues;
  int newcount;
  if (order && count > 1)
  {
  /* Sort the values and remove duplicates */
    newvalues = palloc(sizeof(Datum) * count);
    memcpy(newvalues, values, sizeof(Datum) * count);
    datumarr_sort(newvalues, count, basetype);
    newcount = datumarr_remove_duplicates(newvalues, count, basetype);
  }
  else
  {
    newvalues = (Datum *) values;
    newcount = count;
  }

  /* Get the bounding box size */
  MeosType settype = basetype_settype(basetype);
  size_t bboxsize = DOUBLE_PAD(set_bbox_size(settype));

  /* Determine whether the values are passed by value or by reference  */
  int16 typlen;
  bool typbyval = basetype_byvalue(basetype);
  if (typbyval)
    /* For base values passed by value */
    typlen = DOUBLE_PAD(sizeof(Datum));
  else
    /* For base values passed by reference */
    typlen = meostype_length(basetype);

  /* Compute the size of the set for values passed by reference */
  size_t values_size = 0;
  if (! typbyval)
  {
    if (typlen == -1)
    {
      for (int i = 0; i < newcount; i++)
        /* VARSIZE_ANY is used for oblivious data alignment, see postgres.h */
        values_size += DOUBLE_PAD(VARSIZE_ANY(DatumGetPointer(newvalues[i])));
    }
    else
      values_size = (size_t) DOUBLE_PAD(typlen) * newcount;
  }

  /* Compute the total size for maxcount elements as a proportion of the size
   * of the count elements provided. Note that this is only an INITIAL
   * ESTIMATION. The functions adding elements to a set must verify BOTH
   * the maximum number of elements AND the remaining space for adding an
   * additional variable-length element of arbitrary size */
  if (count != maxcount)
    values_size = (double) values_size * (double) maxcount / (double) count;

  /* Total size of the struct */
  size_t memsize = DOUBLE_PAD(sizeof(Set)) + DOUBLE_PAD(bboxsize) +
    (sizeof(size_t) * maxcount) + values_size;

  /* Create the Set */
  Set *result = palloc0(memsize);
  SET_VARSIZE(result, memsize);
  MEOS_FLAGS_SET_BYVAL(result->flags, typbyval);
  MEOS_FLAGS_SET_ORDERED(result->flags, true);
  if (spatial_basetype(basetype))
  {
    MEOS_FLAGS_SET_X(result->flags, true);
    MEOS_FLAGS_SET_Z(result->flags, hasz);
    MEOS_FLAGS_SET_GEODETIC(result->flags, geodetic);
  }
  result->count = newcount;
  result->maxcount = maxcount;
  result->settype = settype;
  result->basetype = basetype;
  result->bboxsize = (int16) bboxsize;
  /* Copy the array of values */
  if (typbyval)
  {
    for (int i = 0; i < newcount; i++)
      (SET_OFFSETS_PTR(result))[i] = newvalues[i];
  }
  else
  {
    /* Store the composing values */
    size_t pdata = DOUBLE_PAD(sizeof(Set)) + DOUBLE_PAD(bboxsize) +
      sizeof(size_t) * maxcount;
    size_t pos = 0;
    for (int i = 0; i < newcount; i++)
    {
      /* VARSIZE_ANY is used for oblivious data alignment, see postgres.h */
      size_t size_elem = (typlen == -1) ?
        VARSIZE_ANY(DatumGetPointer(newvalues[i])) : (uint32) typlen;
      memcpy(((char *) result) + pdata + pos, DatumGetPointer(newvalues[i]),
        size_elem);
      (SET_OFFSETS_PTR(result))[i] = pos;
      pos += DOUBLE_PAD(size_elem);
    }
  }

  /* Compute the bounding box */
  if (bboxsize != 0)
    spatialarr_set_bbox(newvalues, basetype, newcount, SET_BBOX_PTR(result));

  if (order && count > 1)
    pfree(newvalues);
  return result;
}

/**
 * @ingroup meos_internal_setspan_constructor
 * @brief Return a set from an array of values
 * @param[in] values Array of values
 * @param[in] count Number of elements in the array
 * @param[in] basetype Type of the values
 * @param[in] order True when the values should be ordered and duplicates
 * should be removed
 */
Set *
set_make(const Datum *values, int count, MeosType basetype, bool order)
{
  assert(values); assert(count > 0);
  return set_make_exp(values, count, count, basetype, order);
}

/**
 * @ingroup meos_internal_setspan_constructor
 * @brief Return a set from the array of values and free the input array
 * after the creation
 * @param[in] values Array of values
 * @param[in] count Number of elements in the array
 * @param[in] basetype Type of the values
 * @param[in] order True when the values should be ordered and duplicates
 * should be removed
 */
Set *
set_make_free(Datum *values, int count, MeosType basetype, bool order)
{
  assert(values); assert(count >= 0);
  if (! count)
  {
    pfree(values);
    return NULL;
  }
  Set *result = set_make_exp(values, count, count, basetype, order);
  pfree(values);
  return result;
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a copy of a set
 * @param[in] s Set
 */
Set *
set_copy(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  Set *result = palloc(VARSIZE(s));
  memcpy(result, s, VARSIZE(s));
  return result;
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return an integer set from an array of values
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
intset_make(const int32 *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;

  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
    datums[i] = Int32GetDatum(values[i]);
  return set_make_free(datums, count, T_INT4, ORDER);
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a big integer set from an array of values
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
bigintset_make(const int64 *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;

  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
    datums[i] = Int64GetDatum(values[i]);
  return set_make_free(datums, count, T_INT8, ORDER);
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a float set from an array of values
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
floatset_make(const double *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; i++)
    if (! ensure_finite(values[i]))
      return NULL;

  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
    datums[i] = Float8GetDatum(values[i]);
  return set_make_free(datums, count, T_FLOAT8, ORDER);
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a text set from an array of values
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
textset_make(text **values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;

  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
    datums[i] = PointerGetDatum(values[i]);
  return set_make_free(datums, count, T_TEXT, ORDER);
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a date set from an array of values
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
dateset_make(const DateADT *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;

  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
    datums[i] = DateADTGetDatum(values[i]);
  return set_make_free(datums, count, T_DATE, ORDER);
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a timestamptz set from an array of values
 * @param[in] values Array of values
 * @param[in] count Number of elements of the array
 * @csqlfn #Set_constructor()
 */
Set *
tstzset_make(const TimestampTz *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;

  Datum *datums = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; ++i)
    datums[i] = TimestampTzGetDatum(values[i]);
  return set_make_free(datums, count, T_TIMESTAMPTZ, ORDER);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Convert a value into a set
 * @param[in] value Value
 * @param[in] basetype Type of the value
 */
Set *
value_set(Datum value, MeosType basetype)
{
  return set_make_exp(&value, 1, 1, basetype, ORDER_NO);
}

/*****************************************************************************/

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert an integer set into a float set
 * @param[in] s Set
 * @csqlfn #Intset_to_floatset()
 */
Set *
intset_to_floatset(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, NULL);
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = Float8GetDatum((double) DatumGetInt32(SET_VAL_N(s, i)));
  /* All distinct integers will yield distinct floats */
  return set_make_free(values, s->count, T_FLOAT8, ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a float set into an integer set
 * @param[in] s Set
 * @csqlfn #Floatset_to_intset()
 */
Set *
floatset_to_intset(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, NULL);
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = Int32GetDatum((int) DatumGetFloat8(SET_VAL_N(s, i)));
  /* Two distinct floats can yield the same integer */
  return set_make_free(values, s->count, T_INT4, ORDER);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a date set into a timestamptz set
 * @param[in] s Set
 * @csqlfn #Dateset_to_tstzset()
 */
Set *
dateset_to_tstzset(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, NULL);
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = TimestampTzGetDatum(date_to_timestamptz(DatumGetDateADT(
      SET_VAL_N(s, i))));
  /* All distinct dates will yield distinct timestamptz */
  return set_make_free(values, s->count, T_TIMESTAMPTZ, ORDER_NO);
}

/**
 * @brief Return the origins of the days of a date set in a time zone, read
 * at a local time or at the origin of the General Transit Feed Specification
 * @param[in] s Set
 * @param[in] zone Time zone
 * @param[in] local Local time as an interval from the local midnight, or
 * @p NULL for the local noon minus twelve hours
 * @note The arguments are tested by #dateset_origins and
 * #dateset_origins_interval
 */
static Set *
dateset_origins_intl(const Set *s, const text *zone, const Interval *local)
{
  assert(s); assert(s->settype == T_DATESET); assert(zone);
  int last_errno = meos_errno_reset();
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
  {
    /* The dates of a set are finite */
    Timestamp midnight = date_to_timestamp(DatumGetDateADT(SET_VAL_N(s, i)));
    /* A day beyond the timestamps raises an error */
    if (meos_errno())
      break;
    Timestamp clock = local ? add_timestamp_interval(midnight, local) :
      midnight + USECS_PER_DAY / 2;
    if (meos_errno())
      break;
    /* A time zone that is not known raises an error */
    TimestampTz instant = pg_timestamp_zone(clock, zone);
    if (meos_errno() || TIMESTAMP_NOT_FINITE(instant))
      break;
    values[i] = TimestampTzGetDatum(local ? instant :
      instant - USECS_PER_DAY / 2);
  }
  if (meos_errno())
  {
    pfree(values);
    return NULL;
  }
  meos_errno_restore(last_errno);
  /* The origins of distinct days at noon are distinct and keep the order of
   * the days; a local time of months may read two days as one instant */
  return set_make_free(values, s->count, T_TIMESTAMPTZ,
    local ? ORDER : ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Return the origins of the days of a date set in a time zone
 * @details The origin of a day is the instant at which the clock of the time
 * zone reads noon on that day, minus twelve hours, as the General Transit Feed
 * Specification measures the times of a service day. It is the local midnight
 * of every day except those of a change of the offset of the time zone, such
 * as a daylight-saving change, where it lies twelve hours before the local
 * noon as on every other day. A temporal value describing a service day from
 * the origin of one day is therefore moved to another day by the difference
 * of the two origins.
 * @param[in] s Set
 * @param[in] zone Time zone, a full name such as `Europe/Zurich`, an
 * abbreviation, or an offset, read as PostgreSQL reads the zone of
 * `AT TIME ZONE`
 * @errval NULL
 * @note Built as #dateset_to_tstzset, the local noon of each date read in the
 * time zone by #timestamp_zone
 * @csqlfn #Dateset_origins()
 */
Set *
dateset_origins(const Set *s, const text *zone)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, NULL); VALIDATE_NOT_NULL(zone, NULL);
  return dateset_origins_intl(s, zone, NULL);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Return the instants at which the clock of a time zone reads a local
 * time on the days of a date set
 * @details The local time is an interval from the local midnight, as the
 * schedules stated in clock times (NeTEx, TransXChange, iCalendar) state the
 * start of a run, a time past 24:00 falling on the next day. The instant of a
 * day is that of PostgreSQL's `(date + interval) AT TIME ZONE zone`: a local
 * time that the clock skips or reads twice on the day of a change of the
 * offset of the zone is read as PostgreSQL reads it. A temporal value
 * describing a run from its start on one day is moved to another day by the
 * difference of the two instants, and keeps its clock times there when the
 * offset of the zone does not change during the run.
 * @param[in] s Set
 * @param[in] zone Time zone, read as PostgreSQL reads the zone of
 * `AT TIME ZONE`
 * @param[in] local Local time, an interval from the local midnight
 * @return A set of the instants in order; two days that an interval of months
 * reads as the same local time give one instant
 * @errval NULL
 * @note Built as #dateset_origins, the local time of each date added by
 * #add_timestamp_interval
 * @csqlfn #Dateset_origins_interval()
 */
Set *
dateset_origins_interval(const Set *s, const text *zone,
  const Interval *local)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, NULL); VALIDATE_NOT_NULL(zone, NULL);
  VALIDATE_NOT_NULL(local, NULL);
  return dateset_origins_intl(s, zone, local);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Return the dates of a date span that fall on the given days of the
 * week
 * @details The days are the bits of a mask, numbered as ISO 8601 numbers the
 * days of the week: bit 0 for Monday to bit 6 for Sunday, so that 31 is
 * Monday to Friday and 96 is Saturday and Sunday. This is the weekly rule
 * every schedule format states, the seven columns of the calendar of the
 * General Transit Feed Specification among them, and the dates it answers
 * are the service dates of that rule over the span.
 * @param[in] s Span
 * @param[in] weekdays Mask of the days of the week, from 0 to 127
 * @return On a mask or a span with no date falling on its days, NULL with no
 * error, as a set has at least one value
 * @errval NULL
 * @note The service dates it answers are those #dateset_origins maps to
 * origins; the day of a date is read with #j2day, as PostgreSQL reads it for
 * `extract(isodow ...)`
 * @csqlfn #Datespan_weekdays()
 */
Set *
datespan_weekdays(const Span *s, int weekdays)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, NULL);
  if (weekdays < 0 || weekdays > 127)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The days of the week must be a mask from 0 to 127: %d", weekdays);
    return NULL;
  }
  /* The bounds of a date span are finite, as its constructors require, and
   * the span is canonicalized, so the dates are those from the lower bound up
   * to the upper bound excluded */
  DateADT lower = DatumGetDateADT(s->lower);
  DateADT upper = DatumGetDateADT(s->upper);
  Datum *values = palloc(sizeof(Datum) * (upper - lower));
  int count = 0;
  for (DateADT d = lower; d < upper; d++)
  {
    /* The locution of PostgreSQL for the days of the week numbered from 0
     * for Monday to 6 for Sunday */
    int day = j2day(d + POSTGRES_EPOCH_JDATE - 1);
    if (weekdays & (1 << day))
      values[count++] = DateADTGetDatum(d);
  }
  if (count == 0)
  {
    pfree(values);
    return NULL;
  }
  /* The dates are distinct and increasing */
  return set_make_free(values, count, T_DATE, ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a timestamptz set into a date set
 * @param[in] s Set
 * @csqlfn #Tstzset_to_dateset()
 */
Set *
tstzset_to_dateset(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = DateADTGetDatum(timestamptz_to_date(DatumGetTimestampTz(
      SET_VAL_N(s, i))));
  /* Two distinct timestamptz can yield the same date */
  return set_make_free(values, s->count, T_DATE, ORDER);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert an integer into a set
 * @param[in] i Value
 * @csqlfn #Value_to_set()
 */
Set *
int_to_set(int32 i)
{
  Datum v = Int32GetDatum(i);
  return set_make_exp(&v, 1, 1, T_INT4, ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a big integer into a set
 * @param[in] i Value
 * @csqlfn #Value_to_set()
 */
Set *
bigint_to_set(int64 i)
{
  Datum v = Int64GetDatum(i);
  return set_make_exp(&v, 1, 1, T_INT8, ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a float into a set
 * @param[in] d Value
 * @csqlfn #Value_to_set()
 */
Set *
float_to_set(double d)
{
  if (! ensure_finite(d))
    return NULL;
  Datum v = Float8GetDatum(d);
  return set_make_exp(&v, 1, 1, T_FLOAT8, ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a text into a set
 * @param[in] txt Value
 * @csqlfn #Value_to_set()
 */
Set *
text_to_set(const text *txt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(txt, NULL);
  Datum v = PointerGetDatum(txt);
  return set_make_exp(&v, 1, 1, T_TEXT, ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a date into a set
 * @param[in] d Value
 * @csqlfn #Value_to_set()
 */
Set *
date_to_set(DateADT d)
{
  Datum v = DateADTGetDatum(d);
  return set_make_exp(&v, 1, 1, T_DATE, ORDER_NO);
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a timestamptz into a set
 * @param[in] t Value
 * @csqlfn #Value_to_set()
 */
Set *
timestamptz_to_set(TimestampTz t)
{
  Datum v = TimestampTzGetDatum(t);
  return set_make_exp(&v, 1, 1, T_TIMESTAMPTZ, ORDER_NO);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the size in bytes of a set
 * @details The size is the number of bytes of the flat memory image of the
 * set, which #set_copy duplicates
 * @param[in] s Set
 * @errval INT_MAX
 * @csqlfn #Set_mem_size()
 */
int
set_mem_size(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, INT_MAX);
  return (int) VARSIZE(s);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the number of values of a set
 * @errval -1
 * @param[in] s Set
 * @csqlfn #Set_num_values()
 */
int
set_num_values(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, -1);
  return s->count;
}

/**
 * @ingroup meos_internal_setspan_accessor
 * @brief Return a copy of the start value of a set
 * @param[in] s Set
 * @csqlfn #Set_start_value()
 */
Datum
set_start_value(const Set *s)
{
  assert(s);
  return MEOS_FLAGS_GET_BYVAL(s->flags) ? SET_VAL_N(s, 0) :
    datum_copy(SET_VAL_N(s, 0), s->basetype);
}

/**
 * @ingroup meos_internal_setspan_accessor
 * @brief Return a copy of the end value of a set
 * @param[in] s Set
 * @csqlfn #Set_end_value()
 */
Datum
set_end_value(const Set *s)
{
  assert(s);
  return MEOS_FLAGS_GET_BYVAL(s->flags) ? SET_VAL_N(s, s->count - 1) :
    datum_copy(SET_VAL_N(s, s->count - 1), s->basetype);
}

/**
 * @ingroup meos_internal_setspan_accessor
 * @brief Return in the last argument a copy of the n-th value of a set
 * @param[in] s Set
 * @param[in] n Number (1-based)
 * @param[out] result Value
 * @return Return true if the value is found
 */
bool
set_value_n(const Set *s, int n, Datum *result)
{
  assert(s); assert(result);
  if (n < 1 || n > s->count)
    return false;
  *result = MEOS_FLAGS_GET_BYVAL(s->flags) ? SET_VAL_N(s, n - 1) :
    datum_copy(SET_VAL_N(s, n - 1), s->basetype);
  return true;
}

/**
 * @ingroup meos_internal_setspan_accessor
 * @brief Return the array of (pointers to the) values of a set
 * @param[in] s Set
 * @csqlfn #Set_values()
 */
Datum *
set_vals(const Set *s)
{
  assert(s);
  Datum *result = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = SET_VAL_N(s, i);
  return result;
}

/**
 * @ingroup meos_internal_setspan_accessor
 * @brief Return the array of (copies of) values of a set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @csqlfn #Set_values(), #Set_unnest()
 */
Datum *
set_values(const Set *s, int *count)
{
  assert(s);
  assert(count);
  Datum *result = palloc(sizeof(Datum) * s->count);
  bool byval = MEOS_FLAGS_GET_BYVAL(s->flags);
  for (int i = 0; i < s->count; i++)
    result[i] = byval ? SET_VAL_N(s, i) : datum_copy(SET_VAL_N(s, i),
      s->basetype);
  *count = s->count;
  return result;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the start value of an integer set
 * @param[in] s Set
 * @errval INT_MAX
 * @csqlfn #Set_start_value()
 */
int32
intset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, INT_MAX);
  return DatumGetInt32(SET_VAL_N(s, 0));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the start value of a big integer set
 * @param[in] s Set
 * @errval INT64_MAX
 * @csqlfn #Set_start_value()
 */
int64
bigintset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSET(s, INT64_MAX);
  return DatumGetInt64(SET_VAL_N(s, 0));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the start value of a float set
 * @param[in] s Set
 * @errval DBL_MAX
 * @csqlfn #Set_start_value()
 */
double
floatset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, DBL_MAX);
  return DatumGetFloat8(SET_VAL_N(s, 0));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return a copy of the start value of a text set
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Set_start_value()
 */
text *
textset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TEXTSET(s, NULL);
  return DatumGetTextP(datum_copy(SET_VAL_N(s, 0), s->basetype));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the start value of a date set
 * @param[in] s Set
 * @errval DATEVAL_NOEND
 * @csqlfn #Set_start_value()
 */
DateADT
dateset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, DATEVAL_NOEND);
  return DatumGetDateADT(SET_VAL_N(s, 0));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the start value of a timestamptz set
 * @param[in] s Set
 * @errval DT_NOEND
 * @csqlfn #Set_start_value()
 */
TimestampTz
tstzset_start_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, DT_NOEND);
  return DatumGetTimestampTz(SET_VAL_N(s, 0));
}

/*****************************************************************************/

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the end value of an integer set
 * @param[in] s Set
 * @errval INT_MAX
 * @csqlfn #Set_end_value()
 */
int32
intset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, INT_MAX);
  return DatumGetInt32(SET_VAL_N(s, s->count - 1));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the end value of a big integer set
 * @param[in] s Set
 * @errval INT64_MAX
 * @csqlfn #Set_end_value()
 */
int64
bigintset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSET(s, INT64_MAX);
  return DatumGetInt64(SET_VAL_N(s, s->count - 1));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the end value of a float set
 * @param[in] s Set
 * @errval DBL_MAX
 * @csqlfn #Set_end_value()
 */
double
floatset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, DBL_MAX);
  return DatumGetFloat8(SET_VAL_N(s, s->count - 1));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return a copy of the end value of a text set
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Set_end_value()
 */
text *
textset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TEXTSET(s, NULL);
  return DatumGetTextP(datum_copy(SET_VAL_N(s, s->count - 1), s->basetype));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the end value of a date set
 * @param[in] s Set
 * @errval DATEVAL_NOEND
 * @csqlfn #Set_end_value()
 */
DateADT
dateset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, DATEVAL_NOEND);
  return DatumGetDateADT(SET_VAL_N(s, s->count - 1));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the end value of a timestamptz set
 * @param[in] s Set
 * @errval DT_NOEND
 * @csqlfn #Set_end_value()
 */
TimestampTz
tstzset_end_value(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, DT_NOEND);
  return DatumGetTimestampTz(SET_VAL_N(s, s->count - 1));
}

/*****************************************************************************/

/**
 * @ingroup meos_setspan_accessor
 * @brief Return in the last argument the n-th value of an integer set
 * @param[in] s Integer set
 * @param[in] n Number (1-based)
 * @param[out] result Value
 * @return Return true if the value is found
 * @csqlfn #Set_value_n()
 */
bool
intset_value_n(const Set *s, int n, int32 *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetInt32(SET_VAL_N(s, n - 1));
  return true;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return in the last argument the n-th value of a big integer set
 * @param[in] s Integer set
 * @param[in] n Number (1-based)
 * @param[out] result Value
 * @return Return true if the value is found
 * @csqlfn #Set_value_n()
 */
bool
bigintset_value_n(const Set *s, int n, int64 *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetInt64(SET_VAL_N(s, n - 1));
  return true;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return in the last argument the n-th value of a float set
 * @param[in] s Float set
 * @param[in] n Number (1-based)
 * @param[out] result Value
 * @return Return true if the value is found
 * @csqlfn #Set_value_n()
 */
bool
floatset_value_n(const Set *s, int n, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetFloat8(SET_VAL_N(s, n - 1));
  return true;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return in the last argument a copy of the n-th value of a text set
 * @param[in] s Text set
 * @param[in] n Number (1-based)
 * @param[out] result Value
 * @return Return true if the value is found
 * @csqlfn #Set_value_n()
 */
bool
textset_value_n(const Set *s, int n, text **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TEXTSET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetTextP(datum_copy(SET_VAL_N(s, n - 1), s->basetype));
  return true;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return in the last argument the n-th value of a date set
 * @param[in] s Date set
 * @param[in] n Number (1-based)
 * @param[out] result Date
 * @return Return true if the date is found
 * @csqlfn #Set_value_n()
 */
bool
dateset_value_n(const Set *s, int n, DateADT *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetDateADT(SET_VAL_N(s, n - 1));
  return true;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return in the last argument the n-th value of a timestamptz set
 * @param[in] s Timestamptz set
 * @param[in] n Number (1-based)
 * @param[out] result Timestamptz
 * @return Return true if the timestamptz is found
 * @csqlfn #Set_value_n()
 */
bool
tstzset_value_n(const Set *s, int n, TimestampTz *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, false); VALIDATE_NOT_NULL(result, false);
  if (n < 1 || n > s->count)
    return false;
  *result = DatumGetTimestampTz(SET_VAL_N(s, n - 1));
  return true;
}

/*****************************************************************************/

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the array of values of an integer set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
int32 *
intset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, NULL);
  int *result = palloc(sizeof(int) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetInt32(SET_VAL_N(s, i));
  *count = s->count;
  return result;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the array of values of a big integer set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
int64 *
bigintset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSET(s, NULL);
  int64 *result = palloc(sizeof(int64) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetInt64(SET_VAL_N(s, i));
  *count = s->count;
  return result;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the array of values of a float set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
double *
floatset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, NULL);
  double *result = palloc(sizeof(double) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetFloat8(SET_VAL_N(s, i));
  *count = s->count;
  return result;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the array of copies of the values of a text set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
text **
textset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TEXTSET(s, NULL);
  text **result = palloc(sizeof(text *) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetTextP(datum_copy(SET_VAL_N(s, i), s->basetype));
  *count = s->count;
  return result;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the array of values of a date set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
DateADT *
dateset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, NULL);
  DateADT *result = palloc(sizeof(DateADT) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetDateADT(SET_VAL_N(s, i));
  *count = s->count;
  return result;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the array of values of a timestamptz set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_values(), #Set_unnest()
 */
TimestampTz *
tstzset_values(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  TimestampTz *result = palloc(sizeof(TimestampTz) * s->count);
  for (int i = 0; i < s->count; i++)
    result[i] = DatumGetTimestampTz(SET_VAL_N(s, i));
  *count = s->count;
  return result;
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/
 
/**
 * @ingroup meos_setspan_transf
 * @brief Return a set with the precision of the values set to a number of
 * decimal places
 * @param[in] s Set
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Set_round()
 */
Set *
set_round(const Set *s, int maxdd)
{
  VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  Datum *values = palloc(sizeof(Datum) * s->count);
  Datum size = Int32GetDatum(maxdd);
  datum_func2 func = round_fn(s->basetype);
  /* A base type carrying no decimal has no round function and #round_fn
   * reports it, so the decline is propagated rather than called */
  if (! func)
  {
    pfree(values);
    return NULL;
  }
  for (int i = 0; i < s->count; i++)
    values[i] = func(SET_VAL_N(s, i), size);
  return set_make_free(values, s->count, s->basetype, ORDER);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return a copy of a set ordered, without duplicates, and without any
 * additional free space
 * @param[in] s Set
 */
Set *
set_compact(const Set *s)
{
  assert(s);
  /* Collect the values which may be not ordered */
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = SET_VAL_N(s, i);

  Set *result = set_make_exp(values, s->count, s->count, s->basetype, ORDER);
  pfree(values);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return a float set obtained by applying a function to each element
 */
Set *
floatset_func(const Set *s, Datum (*func)(Datum))
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, NULL);
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = func(SET_VAL_N(s, i));
  Set *result = set_make_exp(values, s->count, s->count, T_FLOAT8, ORDER);
  pfree(values);
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float set rounded down to the nearest integer
 * @csqlfn #Floatset_floor()
 */
Set *
floatset_floor(const Set *s)
{
  return floatset_func(s, &datum_floor);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float set rounded up to the nearest integer
 * @csqlfn #Floatset_ceil()
 */
Set *
floatset_ceil(const Set *s)
{
  return floatset_func(s, &datum_ceil);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Convert a float set with the values into degrees
 * @param[in] s Set
 * @param[in] normalize True when the result must be normalized
 * @csqlfn #Floatset_degrees()
 */
Set *
floatset_degrees(const Set *s, bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, NULL);
  Set *result = set_copy(s);
  for (int i = 0; i < s->count; i++)
  {
    (SET_OFFSETS_PTR(result))[i] = datum_degrees(SET_VAL_N(s, i), normalize);
    /* An infinite value has no normalized angle, see
     * #ensure_finite_result */
    if (! ensure_finite_result(DatumGetFloat8(SET_VAL_N(result, i))))
    {
      pfree(result);
      return NULL;
    }
  }
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Convert a float set with the values into radians
 * @param[in] s Set
 * @csqlfn #Floatset_radians()
 */
Set *
floatset_radians(const Set *s)
{
  return floatset_func(s, &datum_radians);
}

/*****************************************************************************/

/**
 * @brief Return a float set obtained by applying a function to each element
 */
Set *
textset_func(const Set *s, Datum (*func)(Datum))
{
  /* Ensure the validity of the arguments */
  VALIDATE_TEXTSET(s, NULL);
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = func(SET_VAL_N(s, i));
  Set *result = set_make_exp(values, s->count, s->count, T_TEXT, ORDER);
  pfree_array((void **) values, s->count);
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a text set transformed to lowercase
 * @param[in] s Set
 * @csqlfn #Textset_lower()
 */
Set *
textset_lower(const Set *s)
{
  return textset_func(s, &datum_lower);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a text set transformed to uppercase
 * @param[in] s Set
 * @csqlfn #Textset_upper()
 */
Set *
textset_upper(const Set *s)
{
  return textset_func(s, &datum_upper);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a text set transformed to initcap
 * @param[in] s Set
 * @csqlfn #Textset_initcap()
 */
Set *
textset_initcap(const Set *s)
{
  return textset_func(s, &datum_initcap);
}

/**
 * @brief Return the concatenation of a text set and a set (internal function)
 * @param[in] s Set
 * @param[in] txt Text
 * @param[in] invert True when the arguments must be inverted
 */
Set *
textcat_textset_text_common(const Set *s, const text *txt, bool invert)
{
  assert(s); assert(txt); assert((s->settype == T_TEXTSET));
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
    values[i] = invert ?
      datum_textcat(PointerGetDatum(txt), SET_VAL_N(s, i)) :
      datum_textcat(SET_VAL_N(s, i), PointerGetDatum(txt));
  Set *result = set_make(values, s->count, T_TEXT, ORDER_NO);
  pfree_array((void **) values, s->count);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return a number set shifted and/or scaled by two values
 * @param[in] s Set
 * @param[in] shift Value for shifting the elements
 * @param[in] width Width of the result
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 */
Set *
numset_shift_scale(const Set *s, Datum shift, Datum width, bool hasshift,
  bool haswidth)
{
  MeosType type = s->basetype;
  /* Ensure the validity of the arguments */
  VALIDATE_NUMSET(s, NULL);
  if (! ensure_one_true(hasshift, haswidth) ||
      (haswidth && ! ensure_positive_datum(width, type)))
    return NULL;

  /* Set the first and last instants */
  Datum lower, lower1, upper, upper1;
  lower = lower1 = SET_VAL_N(s, 0);
  upper = upper1 = SET_VAL_N(s, s->count - 1);
  if (! span_bounds_shift_scale_value(shift, width, type, hasshift, haswidth,
        &lower1, &upper1))
    return NULL;
  /* The width of a float set to scale can be beyond the largest double */
  double width1 = distance_value_value_double(upper1, lower1, type);
  double width2 = distance_value_value_double(upper, lower, type);
  if (haswidth &&
      (! ensure_finite_result(width1) || ! ensure_finite_result(width2)))
    return NULL;

  /* Copy the input set to the output set */
  Set *result = set_copy(s);
  (SET_OFFSETS_PTR(result))[0] = lower1;
  (SET_OFFSETS_PTR(result))[s->count - 1] = upper1;
  if (s->count > 1)
  {
    /* Shift and/or scale from the second to the penultimate values */
    Datum delta = 0;    /* make compiler quiet */
    double scale = 1.0; /* make compiler quiet */
    /* The float shift is the one that the rounding of the bound leaves */
    if (hasshift)
      delta = (type == T_FLOAT8) ? datum_sub(lower1, lower, type) : shift;
    if (haswidth)
      scale = width1 / width2;
    for (int i = 1; i < s->count - 1; i++)
    {
      (SET_OFFSETS_PTR(result))[i] = datum_shift_scale(SET_VAL_N(s, i), lower1,
        upper1, delta, hasshift, haswidth, scale, type);
    }
  }
  /* An infinite value of a float set can give a result with no value, see
   * #ensure_finite_result */
  for (int i = 0; type == T_FLOAT8 && i < s->count; i++)
  {
    if (! ensure_finite_result(DatumGetFloat8(SET_VAL_N(result, i))))
    {
      pfree(result);
      return NULL;
    }
  }
  return result;
}

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return a timestamptz set shifted and/or scaled by two intervals
 * @param[in] s Set
 * @param[in] shift Interval to shift the elements, NULL for none
 * @param[in] duration Duration of the result, NULL for none
 * @pre At least one of the two intervals is given
 * @csqlfn #Tstzset_shift(), #Tstzset_scale(), #Tstzset_shift_scale()
 */
Set *
tstzset_shift_scale_intl(const Set *s, const Interval *shift,
  const Interval *duration)
{
  assert(s); assert(s->settype == T_TSTZSET); assert(shift || duration);
  assert(! duration || positive_duration(duration));
  /* Set the first and last instants */
  TimestampTz lower, lower1, upper, upper1;
  lower = lower1 = DatumGetTimestampTz(SET_VAL_N(s, 0));
  upper = upper1 = DatumGetTimestampTz(SET_VAL_N(s, s->count - 1));
  if (! span_bounds_shift_scale_time(shift, duration, &lower1, &upper1))
    return NULL;
  Set *result = set_copy(s);
  (SET_OFFSETS_PTR(result))[0] = TimestampTzGetDatum(lower1);
  (SET_OFFSETS_PTR(result))[s->count - 1] = TimestampTzGetDatum(upper1);
  if (s->count > 1)
  {
    /* Shift and/or scale from the second to the penultimate instant */
    TimestampTz delta = 0; /* make compiler quiet */
    double scale = 0; /* make compiler quiet */
    if (shift)
      delta = lower1 - lower;
    if (duration)
      scale = (double) (upper1 - lower1) / (double) (upper - lower);
    for (int i = 1; i < s->count - 1; i++)
    {
      if (shift)
        (SET_OFFSETS_PTR(result))[i] += delta;
      if (duration)
        (SET_OFFSETS_PTR(result))[i] = lower1 +
          (TimestampTz) ((SET_VAL_N(result, i) - lower1) * scale);
    }
  }
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz set shifted by an interval
 * @param[in] s Set
 * @param[in] shift Interval to shift the elements
 * @csqlfn #Tstzset_shift()
 */
Set *
tstzset_shift(const Set *s, const Interval *shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL); VALIDATE_NOT_NULL(shift, NULL);
  return tstzset_shift_scale_intl(s, shift, NULL);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz set scaled by an interval
 * @param[in] s Set
 * @param[in] duration Duration of the result
 * @csqlfn #Tstzset_scale()
 */
Set *
tstzset_scale(const Set *s, const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;
  return tstzset_shift_scale_intl(s, NULL, duration);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz set shifted and scaled by two intervals
 * @param[in] s Set
 * @param[in] shift Interval to shift the elements
 * @param[in] duration Duration of the result
 * @csqlfn #Tstzset_shift_scale()
 */
Set *
tstzset_shift_scale(const Set *s, const Interval *shift,
  const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL); VALIDATE_NOT_NULL(shift, NULL);
  VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;
  return tstzset_shift_scale_intl(s, shift, duration);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return the concatenation of a text and a text set
 * @param[in] txt Text
 * @param[in] s Set
 * @csqlfn #Textcat_text_textset()
 */
Set *
textcat_text_textset(const text *txt, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TEXTSET(s, NULL); VALIDATE_NOT_NULL(txt, NULL);
  return textcat_textset_text_common(s, txt, INVERT);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return the concatenation of a text set and a text
 * @param[in] s Set
 * @param[in] txt Text
 * @csqlfn #Textcat_textset_text()
 */
Set *
textcat_textset_text(const Set *s, const text *txt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TEXTSET(s, NULL); VALIDATE_NOT_NULL(txt, NULL);
  return textcat_textset_text_common(s, txt, INVERT_NO);
}

/*****************************************************************************/

/**
 * @ingroup meos_setspan_transf
 * @brief Return an integer set shifted by a value
 * @param[in] s Set
 * @param[in] shift Value for shifting the elements
 * @csqlfn #Numset_shift()
 */
Set *
intset_shift(const Set *s, int32 shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, NULL);
  return numset_shift_scale(s, Int32GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return an integer set scaled to a width
 * @param[in] s Set
 * @param[in] width Width of the result
 * @csqlfn #Numset_scale()
 */
Set *
intset_scale(const Set *s, int32 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, NULL);
  return numset_shift_scale(s, 0, Int32GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return an integer set shifted by a value and scaled to a width
 * @param[in] s Set
 * @param[in] shift Value for shifting the elements
 * @param[in] width Width of the result
 * @csqlfn #Numset_shift_scale()
 */
Set *
intset_shift_scale(const Set *s, int32 shift, int32 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSET(s, NULL);
  return numset_shift_scale(s, Int32GetDatum(shift), Int32GetDatum(width),
    true, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a big integer set shifted by a value
 * @param[in] s Set
 * @param[in] shift Value for shifting the elements
 * @csqlfn #Numset_shift()
 */
Set *
bigintset_shift(const Set *s, int64 shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSET(s, NULL);
  return numset_shift_scale(s, Int64GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a big integer set scaled to a width
 * @param[in] s Set
 * @param[in] width Width of the result
 * @csqlfn #Numset_scale()
 */
Set *
bigintset_scale(const Set *s, int64 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSET(s, NULL);
  return numset_shift_scale(s, 0, Int64GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a big integer set shifted by a value and scaled to a width
 * @param[in] s Set
 * @param[in] shift Value for shifting the elements
 * @param[in] width Width of the result
 * @csqlfn #Numset_shift_scale()
 */
Set *
bigintset_shift_scale(const Set *s, int64 shift, int64 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSET(s, NULL);
  return numset_shift_scale(s, Int64GetDatum(shift), Int64GetDatum(width),
    true, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float set shifted by a value
 * @param[in] s Set
 * @param[in] shift Value for shifting the elements
 * @csqlfn #Numset_shift()
 */
Set *
floatset_shift(const Set *s, double shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, NULL);
  if (! ensure_finite(shift))
    return NULL;
  return numset_shift_scale(s, Float8GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float set scaled to a width
 * @param[in] s Set
 * @param[in] width Width of the result
 * @csqlfn #Numset_scale()
 */
Set *
floatset_scale(const Set *s, double width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, NULL);
  if (! ensure_finite(width))
    return NULL;
  return numset_shift_scale(s, 0, Float8GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float set shifted by a value and scaled to a width
 * @param[in] s Set
 * @param[in] shift Value for shifting the elements
 * @param[in] width Width of the result
 * @csqlfn #Numset_shift_scale()
 */
Set *
floatset_shift_scale(const Set *s, double shift, double width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSET(s, NULL);
  if (! ensure_finite(shift) || ! ensure_finite(width))
    return NULL;
  return numset_shift_scale(s, Float8GetDatum(shift), Float8GetDatum(width),
    true, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a date set shifted by a number of days
 * @param[in] s Set
 * @param[in] shift Number of days for shifting the elements
 * @csqlfn #Numset_shift()
 */
Set *
dateset_shift(const Set *s, int shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, NULL);
  return numset_shift_scale(s, Int32GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a date set scaled to a width in days
 * @param[in] s Set
 * @param[in] width Width of the result in days
 * @csqlfn #Numset_scale()
 */
Set *
dateset_scale(const Set *s, int width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, NULL);
  return numset_shift_scale(s, 0, Int32GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a date set shifted by a number of days and scaled to a width
 * in days
 * @param[in] s Set
 * @param[in] shift Number of days for shifting the elements
 * @param[in] width Width of the result in days
 * @csqlfn #Numset_shift_scale()
 */
Set *
dateset_shift_scale(const Set *s, int shift, int width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESET(s, NULL);
  return numset_shift_scale(s, Int32GetDatum(shift), Int32GetDatum(width),
    true, true);
}

/*****************************************************************************
 * Unnest function
 *****************************************************************************/

/**
 * @brief Create the initial state that persists across multiple calls of the
 * function
 * @param[in] set Set value
 */
SetUnnestState *
set_unnest_state_make(const Set *set)
{
  SetUnnestState *state = palloc0(sizeof(SetUnnestState));
  /* Fill in state */
  state->done = false;
  state->i = 0;
  state->count = set->count;
  int nvalues;
  state->values = set_values(set, &nvalues);
  state->set = set_copy(set);
  return state;
}

/**
 * @brief Increment the current state to the next unnest value
 * @param[in] state State to increment
 */
void
set_unnest_state_next(SetUnnestState *state)
{
  if (! state || state->done)
    return;
  /* Move to the next bin */
  state->i++;
  if (state->i == state->count)
    state->done = true;
  return;
}

/*****************************************************************************
 * Comparison functions for defining B-tree index
 *****************************************************************************/

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the two sets are equal
 * @param[in] s1,s2 Sets
 * @note The function #set_cmp() is not used to increase efficiency
 * @csqlfn #Set_eq()
 */
bool
set_eq(const Set *s1, const Set *s2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_set(s1, s2))
    return false;

  if (s1->count != s2->count)
    return false;
  /* s1 and s2 have the same number of values */
  for (int i = 0; i < s1->count; i++)
    if (datum_ne(SET_VAL_N(s1, i), SET_VAL_N(s2, i), s1->basetype))
      return false;
  /* All values of the two sets are equal */
  return true;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first set is not equal to the second one
 * @param[in] s1,s2 Sets
 * @csqlfn #Set_ne()
 */
bool
set_ne(const Set *s1, const Set *s2)
{
  return ! set_eq(s1, s2);
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return -1, 0, or 1 depending on whether the first set is less
 * than, equal to, or greater than the second one
 * @param[in] s1,s2 Sets
 * @errval INT_MAX
 * @note Function used for B-tree comparison
 * @csqlfn #Set_cmp()
 */
int
set_cmp(const Set *s1, const Set *s2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_set_set(s1, s2))
    return INT_MAX;
  int count = Min(s1->count, s2->count);
  int result = 0;
  for (int i = 0; i < count; i++)
  {
    result = datum_cmp(SET_VAL_N(s1, i), SET_VAL_N(s2, i), s1->basetype);
    if (result)
      break;
  }
  /* The first count times of the two Set are equal */
  if (! result)
  {
    if (count < s1->count) /* s1 has more values than s2 */
      result = 1;
    else if (count < s2->count) /* s2 has more values than s1 */
      result = -1;
    else
      result = 0;
  }
  /* datum_cmp states the order in the sign of its result */
  if (result == INT_MAX)
    return INT_MAX;
  if (result < 0)
    return -1;
  if (result > 0)
    return 1;
  return 0;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first set is less than the second one
 * @param[in] s1,s2 Sets
 * @csqlfn #Set_lt()
 */
bool
set_lt(const Set *s1, const Set *s2)
{
  return set_cmp(s1, s2) < 0;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first set is less than or equal to the second one
 * @param[in] s1,s2 Sets
 * @csqlfn #Set_le()
 */
bool
set_le(const Set *s1, const Set *s2)
{
  return set_cmp(s1, s2) <= 0;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first set is greater than the second one
 * @param[in] s1,s2 Sets
 * @csqlfn #Set_gt()
 */
bool
set_gt(const Set *s1, const Set *s2)
{
  return set_cmp(s1, s2) > 0;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first set is greater than or equal to the second one
 * @param[in] s1,s2 Sets
 * @csqlfn #Set_ge()
 */
bool
set_ge(const Set *s1, const Set *s2)
{
  return set_cmp(s1, s2) >= 0;
}

/*****************************************************************************
 * Functions for defining hash index
 * The function reuses PostgreSQL approach for array types for combining the
 * hash of the elements.
 *****************************************************************************/

/**
 * @ingroup meos_setspan_comp
 * @brief Return the 32-bit hash of a set
 * @param[in] s Set
 * @errval UINT32_MAX
 * @csqlfn #Set_hash()
 */
uint32
set_hash(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, UINT32_MAX);
  uint32 result = 1;
  for (int i = 0; i < s->count; i++)
  {
    uint32 value_hash = datum_hash(SET_VAL_N(s, i), s->basetype);
    result = (result << 5) - result + value_hash;
  }
  return result;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return the 64-bit hash of a set using a seed
 * @param[in] s Set
 * @param[in] seed Seed
 * @csqlfn #Set_hash_extended()
 * @errval UINT64_MAX
 */
uint64
set_hash_extended(const Set *s, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, UINT64_MAX);
  uint64 result = 1;
  for (int i = 0; i < s->count; i++)
  {
    uint64 value_hash = datum_hash_extended(SET_VAL_N(s, i), s->basetype, seed);
    result = (result << 5) - result + value_hash;
  }
  return result;
}

/*****************************************************************************
 * Sort keys
 *****************************************************************************/

/**
 * @ingroup meos_internal_setspan_comp
 * @brief Return the sort key of a set
 * @details The key is the set type followed by the key of each value, as
 * #datum_sortkey_put writes it, so that comparing two keys byte by byte as
 * unsigned values orders the sets as #set_cmp does: value by value, and the
 * set whose values are a prefix of the other's first
 * @param[in] s Set
 * @param[out] size Number of bytes of the key
 * @errval NULL
 * @see #set_sortkey
 */
uint8 *
set_sortkey_intl(const Set *s, size_t *size)
{
  assert(s); assert(size); assert(datum_sortkey_type(s->basetype));
  *size = 1;
  for (int i = 0; i < s->count; i++)
  {
    size_t n = datum_sortkey_len(SET_VAL_N(s, i), s->basetype);
    if (! n)
    {
      *size = 0;
      return NULL;
    }
    *size += n;
  }
  uint8_t *result = palloc(*size);
  result[0] = s->settype;
  uint8_t *out = result + 1;
  for (int i = 0; i < s->count; i++)
  {
    Datum value = SET_VAL_N(s, i);
    datum_sortkey_put(value, s->basetype, out);
    out += datum_sortkey_len(value, s->basetype);
  }
  return result;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return the sort key of a set, the bytes whose unsigned byte order is
 * the order of #set_cmp and whose byte equality is #set_eq
 * @details The sets of integers, big integers, floats, dates, timestamps,
 * texts, cells, circular buffers, network points, poses and pose chains have
 * a sort key
 * @param[in] s Set
 * @param[out] size Number of bytes of the key
 * @errval NULL
 */
uint8 *
set_sortkey(const Set *s, size_t *size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL); VALIDATE_NOT_NULL(size, NULL);
  if (! datum_sortkey_type(s->basetype))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "No sort key for a set of type %s", meostype_name(s->settype));
    return NULL;
  }
  return set_sortkey_intl(s, size);
}

/*****************************************************************************/
