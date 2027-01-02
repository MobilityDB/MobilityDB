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
 * @brief Functions for spatiotemporal bounding boxes
 */

#include "geo/stbox.h"

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include "common/hashfn.h"
#include "port/pg_bitutils.h"
#include "utils/timestamp.h"
/* PostGIS */
#include <lwgeodetic.h>
/* MEOS */
#include <meos.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/tcellindex.h"
#include "temporal/spanset.h"
#include "temporal/type_inout.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/geo_ival.h"
#include "geo/meos_transform.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#if CBUFFER
  #include "cbuffer/cbuffer.h"
  #include "cbuffer/tcbuffer_boxops.h"
#endif
#if H3
  #include "h3/th3index_boxops.h"
#endif
#if NPOINT
  #include "npoint/tnpoint_boxops.h"
#endif
#if POINTCLOUD
  #include "pointcloud/meos_schema_hook.h"
  #include "pointcloud/pcpatch.h"
  #include "pointcloud/pcpoint.h"
  #include "pointcloud/tpc_boxops.h"
  #include "pointcloud/tpcbox.h"
#endif
#if POSE
  #include "pose/pose.h"
  #include "pose/posechain.h"
  #include "pose/tpose_boxops.h"
#endif
#if QUADBIN
  #include "quadbin/quadbin.h"
  #include "quadbin/tquadbin_boxops.h"
#endif
#if RGEO
  #include "rgeo/trgeo_boxops.h"
#endif
#if S2CELL
  #include "s2cell/s2cell.h"
  #include "s2cell/ts2cell_boxops.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>

/* Buffer size for input and output of STBox */
#define MAXSTBOXLEN    256

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_box_transf
 * @brief Return the second spatiotemporal box expanded with the first one
 * @param[in] box1 Spatiotemporal box
 * @param[in,out] box2 Spatiotemporal box
 * @pre No tests are made concerning the SRID, dimensionality, etc.
 * This should be ensured by the calling function.
 */
void
stbox_expand(const STBox *box1, STBox *box2)
{
  assert(box1); assert(box2);
  /* The reference system is not extent: a combine grows what the boxes measure
   * and leaves what they are measured in alone, so establishing that the two
   * state the same one belongs to the caller. #inter_stbox_stbox asserts the
   * same of its own pair. A box carrying no coordinates states no reference
   * system, so the pair carrying them is what is tested, and the field is read
   * directly because the validating accessor reports an absent X itself */
  assert(! (MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags)) ||
    (box1->srid == box2->srid &&
     MEOS_FLAGS_GET_GEODETIC(box1->flags) ==
     MEOS_FLAGS_GET_GEODETIC(box2->flags)));

  if (MEOS_FLAGS_GET_X(box2->flags))
  {
    box2->xmin = Min(box1->xmin, box2->xmin);
    box2->xmax = Max(box1->xmax, box2->xmax);
    box2->ymin = Min(box1->ymin, box2->ymin);
    box2->ymax = Max(box1->ymax, box2->ymax);
    if (MEOS_FLAGS_GET_Z(box2->flags) ||
      MEOS_FLAGS_GET_GEODETIC(box2->flags))
    {
      box2->zmin = Min(box1->zmin, box2->zmin);
      box2->zmax = Max(box1->zmax, box2->zmax);
    }
  }
  if (MEOS_FLAGS_GET_T(box2->flags))
    span_expand(&box1->period, &box2->period);
  return;
}

/*****************************************************************************
 * Input/ouput functions in string format
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_inout
 * @brief Return a spatiotemporal box from its Well-Known Text (WKT)
 * representation
 * @details Examples of input are as follows
 * @code
 * STBOX X((1.0, 2.0), (3.0, 4.0)) -> only spatial 2D
 * STBOX Z((1.0, 2.0, 3.0), (4.0, 5.0, 6.0)) -> only spatial 3D
 * STBOX XT(((1.0, 2.0), (3.0, 4.0)),[2001-01-01, 2001-01-02]) -> spatiotemporal 2D+T
 * STBOX ZT(((1.0, 2.0, 3.0), (4.0, 5.0, 6.0)),[2001-01-01, 2001-01-02]) -> spatiotemporal 3D+T
 * STBOX T([2001-01-01, 2001-01-02]) -> only temporal
 * SRID=xxxx;STBOX... -> Any of the above with SRID
 * GEODSTBOX Z((1.0, 2.0, 3.0), (4.0, 5.0, 6.0)) -> only spatial
 * GEODSTBOX T([2001-01-01, 2001-01-02]) -> only temporal
 * GEODSTBOX ZT(((1.0, 2.0, 3.0),(4.0, 5.0, 6.0)),[2001-01-01, 2001-01-02]) -> spatiotemporal
 * SRID=xxxx;GEODSTBOX... -> Any of the above with SRID
 * @endcode
 * where the commas are optional and the SRID is optional. If the SRID is not
 * stated it is by default 0 for non geodetic boxes and 4326 for geodetic boxes
 * @param[in] str String
 * @csqlfn #Stbox_in(), #Stbox_from_text()
 */
STBox *
stbox_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return stbox_parse(&str);
}

/**
 * @brief Return the text representation of a spatiotemporal box, prefixed
 * with its SRID when `extended` is true and the box has a spatial dimension
 * whose SRID is known, as #pose_wkt_out writes a pose
 * @param[in] box Spatiotemporal box
 * @param[in] extended True for the Extended Well-Known Text (EWKT)
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 */
static char *
stbox_wkt_out(const STBox *box, bool extended, int maxdd, size_t *size_out)
{
  size_t str_size;
  size_t part_size;
  static size_t size = MAXSTBOXLEN + 1;
  char *xmin = NULL, *xmax = NULL, *ymin = NULL, *ymax = NULL, *zmin = NULL,
    *zmax = NULL, *period = NULL;
  bool hasx = MEOS_FLAGS_GET_X(box->flags);
  bool hasz = MEOS_FLAGS_GET_Z(box->flags);
  bool hast = MEOS_FLAGS_GET_T(box->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(box->flags);
  assert(hasx || hast);

  char *str = palloc(size);
  char srid[18];
  if (extended && hasx && box->srid > 0)
    /* SRID_MAXIMUM is defined by PostGIS as 999999 */
    snprintf(srid, sizeof(srid), "SRID=%d;", box->srid);
  else
    srid[0] = '\0';
  const char *boxtype = geodetic ? "GEODSTBOX" : "STBOX";
  if (hast)
  {
    /* The second argument is not used for periods */
    period = span_out(&box->period, maxdd, &str_size);
    if (! period)
    {
      pfree(str);
      return NULL;
    }
  }

  if (hasx && hast)
  {
    xmin = float8_out(box->xmin, maxdd, &part_size);
    xmax = float8_out(box->xmax, maxdd, &part_size);
    ymin = float8_out(box->ymin, maxdd, &part_size);
    ymax = float8_out(box->ymax, maxdd, &part_size);
    if (hasz)
    {
      zmin = float8_out(box->zmin, maxdd, &part_size);
      zmax = float8_out(box->zmax, maxdd, &part_size);
      snprintf(str, size, "%s%s ZT(((%s,%s,%s),(%s,%s,%s)),%s)",
        srid, boxtype, xmin, ymin, zmin, xmax, ymax, zmax, period);
    }
    else
      snprintf(str, size, "%s%s XT(((%s,%s),(%s,%s)),%s)",
        srid, boxtype, xmin, ymin, xmax, ymax, period);
  }
  else if (hasx)
  {
    xmin = float8_out(box->xmin, maxdd, &part_size);
    xmax = float8_out(box->xmax, maxdd, &part_size);
    ymin = float8_out(box->ymin, maxdd, &part_size);
    ymax = float8_out(box->ymax, maxdd, &part_size);
    if (hasz)
    {
      zmin = float8_out(box->zmin, maxdd, &part_size);
      zmax = float8_out(box->zmax, maxdd, &part_size);
      snprintf(str, size, "%s%s Z((%s,%s,%s),(%s,%s,%s))",
        srid, boxtype, xmin, ymin, zmin, xmax, ymax, zmax);
    }
    else
      snprintf(str, size, "%s%s X((%s,%s),(%s,%s))",
        srid, boxtype, xmin, ymin, xmax, ymax);
  }
  else /* hast */
    snprintf(str, size, "%s%s T(%s)", srid, boxtype, period);

  if (hasx)
  {
    pfree(xmin); pfree(xmax);
    pfree(ymin); pfree(ymax);
    if (hasz)
    {
      pfree(zmin); pfree(zmax);
    }
  }
  if (hast)
    pfree(period);
  return cstring_size(str, size_out);
}

/**
 * @ingroup meos_geo_box_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a
 * spatiotemporal box, its text prefixed with its SRID
 * @param[in] bbox Spatiotemporal box
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Stbox_out(), #Stbox_as_ewkt()
 */
char *
stbox_out(const STBox *bbox, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return stbox_wkt_out(bbox, true, maxdd, size_out);
}

/**
 * @ingroup meos_geo_box_inout
 * @brief Return the Well-Known Text (WKT) representation of a spatiotemporal
 * box, its text without its SRID, as #tspatial_as_text writes a spatiotemporal
 * value
 * @param[in] bbox Spatiotemporal box
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Stbox_as_text()
 */
char *
stbox_as_text(const STBox *bbox, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return stbox_wkt_out(bbox, false, maxdd, size_out);
}

/*****************************************************************************
 * WKB and HexWKB input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_inout
 * @brief Return a spatiotemporal box from its Well-Known Binary (WKB)
 * representation
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Stbox_recv(), #Stbox_from_wkb()
 */
STBox *
stbox_from_wkb(const uint8 *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  return DatumGetSTboxP(type_from_wkb(wkb, size, T_STBOX));
}

/**
 * @ingroup meos_geo_box_inout
 * @brief Return a spatiotemporal box from its ASCII hex-encoded Well-Known
 * Binary (WKB) representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Stbox_from_hexwkb()
 */
STBox *
stbox_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
 size_t size = strlen(hexwkb);
  return DatumGetSTboxP(type_from_hexwkb(hexwkb, size, T_STBOX));
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_box_inout
 * @brief Return the Well-Known Binary (WKB) representation of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Stbox_send(), #Stbox_as_wkb()
 */
uint8 *
stbox_as_wkb(const STBox *bbox, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(bbox), T_STBOX, variant, size_out);
}

/**
 * @ingroup meos_geo_box_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Stbox_as_hexwkb()
 */
char *
stbox_as_hexwkb(const STBox *bbox, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(bbox), T_STBOX,
    variant | (uint8_t) WKB_HEX, size_out);
}

/**
 * @ingroup meos_geo_box_inout
 * @brief Return the Extended Well-Known Binary (EWKB) representation of a spatiotemporal box
 * @details It is the WKB representation carrying the SRID, whatever the
 * variant states
 * @param[in] bbox Spatiotemporal box
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Stbox_as_ewkb()
 */
uint8 *
stbox_as_ewkb(const STBox *bbox, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(bbox), T_STBOX,
    variant | (uint8_t) WKB_EXTENDED, size_out);
}

/**
 * @ingroup meos_geo_box_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB) representation of a spatiotemporal box
 * @details It is the HexWKB representation carrying the SRID, whatever the
 * variant states
 * @param[in] bbox Spatiotemporal box
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Stbox_as_hexewkb()
 */
char *
stbox_as_hexewkb(const STBox *bbox, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(bbox), T_STBOX,
    variant | (uint8_t) (WKB_EXTENDED | WKB_HEX), size_out);
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_constructor
 * @brief Return a spatiotemporal box from the arguments
 * @param[in] hasx True if there is a spatial dimension
 * @param[in] hasz True if there is a Z dimension
 * @param[in] geodetic True if geodetic
 * @param[in] srid SRID
 * @param[in] xmin,ymin,zmin Minimum bounds for the spatial dimension
 * @param[in] xmax,ymax,zmax Maximum bounds for the spatial dimension
 * @param[in] s Span @nullable
 * @csqlfn #Stbox_constructor_x(), #Stbox_constructor_z(),
 *   #Stbox_constructor_t(), #Stbox_constructor_xt(), #Stbox_constructor_zt(),
 *   #Geodstbox_constructor_z(), #Geodstbox_constructor_zt()
 */
STBox *
stbox_make(bool hasx, bool hasz, bool geodetic, int32 srid, double xmin,
  double xmax, double ymin, double ymax, double zmin, double zmax,
  const Span *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_srid_valid(srid) ||
      (s && ! ensure_span_isof_type(s, T_TSTZSPAN)))
    return NULL;
  /* A coordinate the box carries is finite */
  if (hasx && (! ensure_finite(xmin) || ! ensure_finite(xmax) ||
      ! ensure_finite(ymin) || ! ensure_finite(ymax) ||
      (hasz && (! ensure_finite(zmin) || ! ensure_finite(zmax)))))
    return NULL;

  /* Note: zero-fill is done in function stbox_set */
  STBox *result = palloc(sizeof(STBox));
  stbox_set(hasx, hasz, geodetic, srid, xmin, xmax, ymin, ymax, zmin, zmax, s,
    result);
  return result;
}

/**
 * @ingroup meos_internal_box_constructor
 * @brief Return in the last argument a spatiotemporal box constructed from the
 * given arguments
 * @param[in] hasx True if the values for the spatial dimension are given
 * @param[in] hasz True if there is a Z dimension
 * @param[in] geodetic True if geodetic
 * @param[in] srid SRID
 * @param[in] xmin,ymin,zmin Minimum bounds for the spatial dimension
 * @param[in] xmax,ymax,zmax Maximum bounds for the spatial dimension
 * @param[in] s Span
 * @param[out] result Resulting box
 * @note This function is equivalent to #stbox_make without memory allocation
 */
void
stbox_set(bool hasx, bool hasz, bool geodetic, int32 srid, double xmin,
  double xmax, double ymin, double ymax, double zmin, double zmax,
  const Span *s, STBox *result)
{
  assert(result);
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(result, 0, sizeof(STBox));
  MEOS_FLAGS_SET_X(result->flags, hasx);
  MEOS_FLAGS_SET_Z(result->flags, hasz);
  MEOS_FLAGS_SET_GEODETIC(result->flags, geodetic);
  result->srid = srid;

  if (s)
  {
    /* Process T min/max */
    memcpy(&result->period, s, sizeof(Span));
    MEOS_FLAGS_SET_T(result->flags, true);
  }
  if (hasx)
  {
    /* Process X/Y min/max */
    result->xmin = double_zero_canon(Min(xmin, xmax));
    result->xmax = double_zero_canon(Max(xmin, xmax));
    /* Process Y min/max */
    result->ymin = double_zero_canon(Min(ymin, ymax));
    result->ymax = double_zero_canon(Max(ymin, ymax));
    if (hasz)
    {
      /* Process Z min/max */
      result->zmin = double_zero_canon(Min(zmin, zmax));
      result->zmax = double_zero_canon(Max(zmin, zmax));
    }
  }
  return;
}

/**
 * @ingroup meos_geo_box_constructor
 * @brief Return a copy of a spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 */
STBox *
stbox_copy(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  STBox *result = palloc(sizeof(STBox));
  memcpy(result, bbox, sizeof(STBox));
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_box_constructor
 * @brief Return a spatiotemporal box from a geometry/geography and a
 * timestamptz
 * @param[in] gs Geometry/geography
 * @param[in] t Timestamp
 * @csqlfn #Geo_timestamptz_to_stbox()
 */
STBox *
geo_timestamptz_to_stbox(const GSERIALIZED *gs, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (gserialized_is_empty(gs) || ! ensure_finite_timestamptz(t))
    return NULL;

  STBox *result = palloc(sizeof(STBox));
  if (! geo_set_stbox(gs, result))
  {
    pfree(result);
    return NULL;
  }
  span_set(TimestampTzGetDatum(t), TimestampTzGetDatum(t), true, true,
    T_TIMESTAMPTZ, T_TSTZSPAN, &result->period);
  MEOS_FLAGS_SET_T(result->flags, true);
  return result;
}

/**
 * @ingroup meos_geo_box_constructor
 * @brief Return a spatiotemporal box from a geometry/geography and a
 * timestamptz span
 * @param[in] gs Geometry/geography
 * @param[in] s Span
 * @csqlfn #Geo_tstzspan_to_stbox()
 */
STBox *
geo_tstzspan_to_stbox(const GSERIALIZED *gs, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL); VALIDATE_TSTZSPAN(s, NULL);
  if (gserialized_is_empty(gs))
    return NULL;

  STBox *result = palloc(sizeof(STBox));
  if (! geo_set_stbox(gs, result))
  {
    pfree(result);
    return NULL;
  }
  memcpy(&result->period, s, sizeof(Span));
  MEOS_FLAGS_SET_T(result->flags, true);
  return result;
}

/*****************************************************************************
 * Conversion functions
 * The interal *_set_* functions initialize the output argument to 0
 *****************************************************************************/

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a `GBOX` constructed from a 
 * spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result GBOX
 */
void
stbox_set_gbox(const STBox *bbox, GBOX *result)
{
  assert(bbox); assert(result); assert(MEOS_FLAGS_GET_X(bbox->flags));
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(result, 0, sizeof(GBOX));
  /* Initialize existing dimensions */
  result->xmin = bbox->xmin;
  result->xmax = bbox->xmax;
  result->ymin = bbox->ymin;
  result->ymax = bbox->ymax;
  if (MEOS_FLAGS_GET_Z(bbox->flags))
  {
    result->zmin = bbox->zmin;
    result->zmax = bbox->zmax;
  }
  FLAGS_SET_Z(result->flags, MEOS_FLAGS_GET_Z(bbox->flags));
  FLAGS_SET_M(result->flags, false);
  FLAGS_SET_GEODETIC(result->flags, MEOS_FLAGS_GET_GEODETIC(bbox->flags));
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a `BOX3D` constructed from a
 * spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result BOX3D
 */
void
stbox_set_box3d(const STBox *bbox, BOX3D *result)
{
  assert(bbox); assert(result); assert(MEOS_FLAGS_GET_X(bbox->flags));
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(result, 0, sizeof(BOX3D));
  /* Initialize existing dimensions */
  result->xmin = bbox->xmin;
  result->xmax = bbox->xmax;
  result->ymin = bbox->ymin;
  result->ymax = bbox->ymax;
  if (MEOS_FLAGS_GET_Z(bbox->flags))
  {
    result->zmin = bbox->zmin;
    result->zmax = bbox->zmax;
  }
  result->srid = bbox->srid;
  /* result does not have a flags attribute */
  return;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a spatiotemporal box into a `GBOX`
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_to_box2d()
 */
GBOX *
stbox_to_gbox(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return NULL;

  GBOX *result = palloc(sizeof(GBOX));
  stbox_set_gbox(bbox, result);
  return result;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a spatiotemporal box into a `BOX3D`
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_to_box3d()
 */
BOX3D *
stbox_to_box3d(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_STBOX, bbox->flags) ||
      /* box3d does not have flags */
      ! ensure_not_geodetic(bbox->flags))
    return NULL;

  BOX3D *result = palloc(sizeof(BOX3D));
  stbox_set_box3d(bbox, result);
  return result;
}

/**
 * @ingroup meos_internal_geo_box_conversion
 * @brief Return a spatiotemporal box converted as a geometry/geography
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_to_geom(), #Stbox_to_geog()
 */
GSERIALIZED *
stbox_geo(const STBox *bbox)
{
  assert(bbox); assert(MEOS_FLAGS_GET_X(bbox->flags));
  LWGEOM *geo;
  GSERIALIZED *result;
  BOX3D box3d;
  STBox box1;
  bool hasz = MEOS_FLAGS_GET_Z(bbox->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(bbox->flags);
  /* A geodetic box holds longitudes and latitudes in degrees, the coordinates
   * of the geography, so its corners are those of the polygon as they are;
   * a geography holds no polyhedral surface, so a geodetic box with Z is
   * its rectangle at z = 0 */
  memcpy(&box1, bbox, sizeof(STBox));
  if (geodetic)
    box1.zmin = box1.zmax = 0.0;
  if (hasz)
  {
    stbox_set_box3d(&box1, &box3d);
    geo = box3d_to_lwgeom(&box3d);
  }
  else
  {
    GBOX box2d;
    stbox_set_gbox(&box1, &box2d);
    geo = box2d_to_lwgeom(&box2d, bbox->srid);
  }
  FLAGS_SET_Z(geo->flags, hasz);
  FLAGS_SET_GEODETIC(geo->flags, geodetic);
  result = geo_serialize(geo);
  /* The serialization copies, so the geometry it was built from is this
   * function's to release whatever its type. The point case was exempted to
   * avoid a crash that no longer happens: every shape this function can build
   * -- point, line, plane and polyhedron in 3D, point, line and polygon in 2D,
   * geodetic and planar alike -- survives the release */
  lwgeom_free(geo);
  return result;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Return a spatiotemporal box converted as a geometry/geography
 * @param[in] bbox Spatiotemporal box
 */
GSERIALIZED *
stbox_to_geo(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return NULL;
  return stbox_geo(bbox);
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a spatiotemporal box, planar or geodetic, into a geometry
 * @details A geodetic box converts through #geog_to_geom, as every spatial type
 * does
 * @param[in] bbox Spatiotemporal box
 * @errval NULL
 * @csqlfn #Stbox_to_geom()
 */
GSERIALIZED *
stbox_to_geom(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  GSERIALIZED *geo = stbox_to_geo(bbox);
  if (! geo || ! MEOS_FLAGS_GET_GEODETIC(bbox->flags))
    return geo;
  GSERIALIZED *result = geog_to_geom(geo);
  pfree(geo);
  return result;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a spatiotemporal box, planar or geodetic, into a geography
 * @details A planar box converts through #geom_to_geog, as every spatial type
 * does
 * @param[in] bbox Spatiotemporal box
 * @errval NULL
 * @csqlfn #Stbox_to_geog()
 */
GSERIALIZED *
stbox_to_geog(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  GSERIALIZED *geo = stbox_to_geo(bbox);
  if (! geo || MEOS_FLAGS_GET_GEODETIC(bbox->flags))
    return geo;
  GSERIALIZED *result = geom_to_geog(geo);
  pfree(geo);
  return result;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a spatiotemporal box into a timestamptz span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_to_tstzspan()
 */
Span *
stbox_to_tstzspan(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_T(T_STBOX, bbox->flags))
    return NULL;
  return span_copy(&bbox->period);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_box_conversion
 * @brief Set the a spatiotemporal box in the last argument from the `GBOX`
 * and the SRID
 * @param[in] bbox GBOX
 * @param[in] srid SRID
 * @param[out] result Spatiotemporal box
 */
void
gbox_set_stbox(const GBOX *bbox, int32 srid, STBox *result)
{
  assert(bbox);
  bool hasz = (bool) FLAGS_GET_Z(bbox->flags);
  bool geodetic = (bool) FLAGS_GET_GEODETIC(bbox->flags);
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags, hasz);
  MEOS_FLAGS_SET_T(result->flags, false);
  MEOS_FLAGS_SET_GEODETIC(result->flags, geodetic);

  result->xmin = bbox->xmin;
  result->xmax = bbox->xmax;
  result->ymin = bbox->ymin;
  result->ymax = bbox->ymax;
  if (hasz)
  {
    result->zmin = bbox->zmin;
    result->zmax = bbox->zmax;
  }
  result->srid = srid;
  return;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a `GBOX` into a spatiotemporal box
 * @param[in] bbox GBOX
 * @csqlfn #Box2d_to_stbox()
 */
STBox *
gbox_to_stbox(const GBOX *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  /* Note: zero-fill is required here, just as in heap tuples */
  STBox *result = palloc0(sizeof(STBox));
  gbox_set_stbox(bbox, 0, result);
  return result;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a `BOX3D` into a spatiotemporal box
 * @param[in] bbox BOX3D
 * @csqlfn #Box3d_to_stbox()
 */
STBox *
box3d_to_stbox(const BOX3D *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  /* Note: zero-fill is required here, just as in heap tuples */
  STBox *result = palloc0(sizeof(STBox));
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags, true);
  MEOS_FLAGS_SET_T(result->flags, false);
  MEOS_FLAGS_SET_GEODETIC(result->flags, false);

  result->xmin = bbox->xmin;
  result->xmax = bbox->xmax;
  result->ymin = bbox->ymin;
  result->ymax = bbox->ymax;
  result->zmin = bbox->zmin;
  result->zmax = bbox->zmax;
  /* The box of the host may hold a zero of negative sign */
  result->xmin = double_zero_canon(result->xmin);
  result->xmax = double_zero_canon(result->xmax);
  result->ymin = double_zero_canon(result->ymin);
  result->ymax = double_zero_canon(result->ymax);
  result->zmin = double_zero_canon(result->zmin);
  result->zmax = double_zero_canon(result->zmax);
  result->srid = bbox->srid;
  return result;
}

/**
 * @brief Get the coordinates from a geometry/geography point
 * @note This function is called for the points composing a temporal point
 * @pre The point is not empty
 */
void
point_get_coords(const GSERIALIZED *point, bool hasz, double *x, double *y,
  double *z)
{
  if (hasz)
  {
    const POINT3DZ *p = GSERIALIZED_POINT3DZ_P(point);
    *x = p->x;
    *y = p->y;
    *z = p->z;
  }
  else
  {
    const POINT2D *p = GSERIALIZED_POINT2D_P(point);
    *x = p->x;
    *y = p->y;
  }
  return;
}

/**
 * @brief Extend a box of longitudes and latitudes by the great circles joining
 * the consecutive points of a point array
 */
static void
ptarray_extend_lonlat_box(const POINTARRAY *pa, STBox *box)
{
  for (uint32_t k = 1; k < pa->npoints; k++)
  {
    const POINT2D *p1 = getPoint2d_cp(pa, k - 1);
    const POINT2D *p2 = getPoint2d_cp(pa, k);
    dggs_lonlat_segment_extend_box(p1->x, p1->y, p2->x, p2->y, &box->xmin,
      &box->ymin, &box->xmax, &box->ymax);
  }
  return;
}

/**
 * @brief Extend the box of a geography by the great circles of its edges
 * @details A geography joins its vertices by great circles, which rise above,
 * or fall below, both of their ends, so the box of the vertices alone does not
 * hold the geography, as #tgeoinstarr_extend_stbox_geodetic extends the box of
 * a temporal geography point by the great circles it travels.
 *
 * A polygon that covers a pole (#geog_poly_covers_lonlat) holds a position of
 * every longitude, the pole, which lies beyond the latitude of every edge when
 * the polygon goes around it, so its box reaches the pole and spans every
 * longitude. A ring around a pole crosses the antimeridian and one through a
 * pole reaches its latitude, so only such a box is asked for the pole
 */
static void
lwgeom_extend_lonlat_box(const LWGEOM *geom, STBox *box)
{
  if (lwgeom_is_empty(geom))
    return;
  switch (geom->type)
  {
    case LINETYPE:
      ptarray_extend_lonlat_box(((const LWLINE *) geom)->points, box);
      return;
    case POLYGONTYPE:
    {
      const LWPOLY *poly = (const LWPOLY *) geom;
      for (uint32_t i = 0; i < poly->nrings; i++)
        ptarray_extend_lonlat_box(poly->rings[i], box);
      bool wide = box->xmin <= -180.0 && box->xmax >= 180.0;
      bool north = (wide || box->ymax >= 90.0) &&
        geog_poly_covers_lonlat(poly, 0.0, 90.0);
      bool south = (wide || box->ymin <= -90.0) &&
        geog_poly_covers_lonlat(poly, 0.0, -90.0);
      if (north)
        box->ymax = 90.0;
      if (south)
        box->ymin = -90.0;
      if (north || south)
      {
        box->xmin = -180.0;
        box->xmax = 180.0;
      }
      return;
    }
    default:
    {
      /* A point has no edge; a multi-geometry or a collection reads each of
       * its parts */
      const LWCOLLECTION *coll = lwgeom_as_lwcollection(geom);
      if (! coll)
        return;
      for (uint32_t i = 0; i < coll->ngeoms; i++)
        lwgeom_extend_lonlat_box(coll->geoms[i], box);
      return;
    }
  }
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument the spatiotemporal box of a
 * geometry/geography
 * @details The box of a geography holds the great circles of its edges
 * (#lwgeom_extend_lonlat_box)
 * @param[in] gs Geometry/geography
 * @param[out] result Spatiotemporal box
 * @return False for an empty geometry, and with the error set for a geometry
 * that cannot be read
 */
bool
geo_set_stbox(const GSERIALIZED *gs, STBox *result)
{
  assert(gs); assert(result);
  /* Note: zero-fill is required here, just as in heap tuples, and is made
   * first so that a refused geometry leaves a box that can be read */
  memset(result, 0, sizeof(STBox));
  if (gserialized_is_empty(gs))
    return false;

  bool hasz = (bool) FLAGS_GET_Z(gs->gflags);
  bool geodetic = (bool) FLAGS_GET_GEODETIC(gs->gflags);
  result->srid = gserialized_get_srid(gs);
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags, hasz);
  MEOS_FLAGS_SET_T(result->flags, false);
  MEOS_FLAGS_SET_GEODETIC(result->flags, geodetic);

  /* Short-circuit the case where the geometry/geography is a point */
  if (gserialized_get_type(gs) == POINTTYPE)
  {
    double x, y, z = 0.0;
    point_get_coords(gs, hasz, &x, &y, &z);
    result->xmin = result->xmax = double_zero_canon(x);
    result->ymin = result->ymax = double_zero_canon(y);
    if (hasz)
      result->zmin = result->zmax = double_zero_canon(z);
    return true;
  }

  /* General case for arbitrary geometry/geography */
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return false;
  GBOX gbox;
  memset(&gbox, 0, sizeof(GBOX));
  /* We are sure that the geometry/geography is not empty
   * We cannot use `lwgeom_calculate_gbox` since for geography it calculates
   * a geodetic result where the coordinates are expressed in the unit sphere
   */
  lwgeom_calculate_gbox_cartesian(geom, &gbox);
  result->xmin = double_zero_canon(gbox.xmin);
  result->xmax = double_zero_canon(gbox.xmax);
  result->ymin = double_zero_canon(gbox.ymin);
  result->ymax = double_zero_canon(gbox.ymax);
  if (geodetic)
    lwgeom_extend_lonlat_box(geom, result);
  lwgeom_free(geom);
  if (hasz)
  {
    result->zmin = double_zero_canon(gbox.zmin);
    result->zmax = double_zero_canon(gbox.zmax);
  }
  return true;
}

/**
 * @ingroup meos_internal_geo_box_conversion
 * @brief Convert a geometry/geography into a spatiotemporal box
 * @param[in] gs Geometry/geography
 * @csqlfn #Geo_to_stbox()
 */
STBox *
geo_stbox(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  assert(gs); assert(! gserialized_is_empty(gs));
  STBox *result = palloc(sizeof(STBox));
  if (! geo_set_stbox(gs, result))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a geometry/geography into a spatiotemporal box
 * @param[in] gs Geometry/geography
 * @csqlfn #Geo_to_stbox()
 */
STBox *
geo_to_stbox(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (gserialized_is_empty(gs) || ! ensure_finite_geo(gs))
    return NULL;
  return geo_stbox(gs);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from
 * an array of geometries/geographies
 * @param[in] values Values
 * @param[in] count Number of elements in the array
 * @param[out] result Spatiotemporal box
 */
void
geoarr_set_stbox(const Datum *values, int count, STBox *result)
{
  assert(values); assert(result);
  geo_set_stbox(DatumGetGserializedP(values[0]), result);
  for (int i = 1; i < count; i++)
  {
    STBox box1;
    geo_set_stbox(DatumGetGserializedP(values[i]), &box1);
    stbox_expand(&box1, result);
  }
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from a
 * timestamptz
 * @param[in] t Timestamp
 * @param[out] result Spatiotemporal box
 */
void
timestamptz_set_stbox(TimestampTz t, STBox *result)
{
  assert(result);
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(result, 0, sizeof(STBox));
  Datum dt = TimestampTzGetDatum(t);
  span_set(dt, dt, true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &result->period);
  MEOS_FLAGS_SET_T(result->flags, true);
  return;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a timestamptz into a spatiotemporal box
 * @param[in] t Timestamp
 * @csqlfn #Timestamptz_to_stbox()
 */
STBox *
timestamptz_to_stbox(TimestampTz t)
{
  /* A box holds a time span of finite timestamps only */
  if (! ensure_finite_timestamptz(t))
    return NULL;
  STBox *result = palloc(sizeof(STBox));
  timestamptz_set_stbox(t, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from a 
 * timestamptz set
 * @param[in] s Set
 * @param[out] result Spatiotemporal box
 */
void
tstzset_set_stbox(const Set *s, STBox *result)
{
  assert(s); assert(result); assert(s->settype == T_TSTZSET);
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(result, 0, sizeof(STBox));
  set_set_span(s, &result->period);
  MEOS_FLAGS_SET_T(result->flags, true);
  return;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a timestamptz set into a spatiotemporal box
 * @param[in] s Set
 * @csqlfn #Tstzset_to_stbox()
 */
STBox *
tstzset_to_stbox(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  STBox *result = palloc(sizeof(STBox));
  tstzset_set_stbox(s, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from a
 * timestamptz span
 * @param[in] s Span
 * @param[out] result Spatiotemporal box
 */
void
tstzspan_set_stbox(const Span *s, STBox *result)
{
  assert(s); assert(result); assert(s->spantype == T_TSTZSPAN);
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(result, 0, sizeof(STBox));
  memcpy(&result->period, s, sizeof(Span));
  MEOS_FLAGS_SET_T(result->flags, true);
  return;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a timestamptz span into a spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Tstzspan_to_stbox()
 */
STBox *
tstzspan_to_stbox(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  STBox *result = palloc(sizeof(STBox));
  tstzspan_set_stbox(s, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from a
 * timestamptz span set
 * @param[in] ss Span set
 * @param[out] result Spatiotemporal box
 */
void
tstzspanset_set_stbox(const SpanSet *ss, STBox *result)
{
  assert(ss); assert(result); assert(ss->spansettype == T_TSTZSPANSET);
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(result, 0, sizeof(STBox));
  memcpy(&result->period, &ss->span, sizeof(Span));
  MEOS_FLAGS_SET_T(result->flags, true);
  return;
}

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a timestamptz span set into a spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Tstzspanset_to_stbox()
 */
STBox *
tstzspanset_to_stbox(const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL);
  STBox *result = palloc(sizeof(STBox));
  tstzspanset_set_stbox(ss, result);
  return result;
}

/*****************************************************************************
 * Generic functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from a
 * spatial base value
 * @param[in] d Value
 * @param[in] basetype Type of the value
 * @param[out] result Spatiotemporal box
 */
bool
spatial_set_stbox(Datum d, MeosType basetype, STBox *result)
{
  /* The pgpointcloud base types reach this dispatcher through
   * pointcloud_basetype(), the base-type counterpart of the temporal
   * predicate, exactly as they reach #spatial_srid and #spatial_flags: their
   * box is a TPCBox, whose leading layout is that of an STBox, so the box a
   * point cloud value bounds itself with projects onto the one asked for
   * here by dropping the pcid the schema keyed. */
#if POINTCLOUD
  assert(spatial_basetype(basetype) || pointcloud_basetype(basetype));
#else
  assert(spatial_basetype(basetype));
#endif
  switch (basetype)
  {
    case T_GEOMETRY:
    case T_GEOGRAPHY:
      return geo_set_stbox(DatumGetGserializedP(d), result);
#if CBUFFER
    case T_CBUFFER:
      return cbuffer_set_stbox(DatumGetCbufferP(d), result);
#endif
#if H3
    case T_H3INDEX:
      return h3index_set_stbox(DatumGetH3Index(d), result);
#endif
#if NPOINT
    case T_NPOINT:
      return npoint_set_stbox(DatumGetNpointP(d), result);
#endif
#if POINTCLOUD
    case T_PCPOINT:
    {
      const Pcpoint *pt = DatumGetPcpointP(d);
      PCSCHEMA *schema = meos_pc_schema(pcpoint_get_pcid(pt));
      if (! schema)
        return false;
      TPCBox *box = pcpoint_schema_to_tpcbox(pt, schema);
      if (! box)
        return false;
      tpcbox_set_stbox(box, result);
      pfree(box);
      return true;
    }
    case T_PCPATCH:
    {
      const Pcpatch *pa = DatumGetPcpatchP(d);
      TPCBox *box = pcpatch_srid_to_tpcbox(pa, pcpatch_srid(pa));
      if (! box)
        return false;
      tpcbox_set_stbox(box, result);
      pfree(box);
      return true;
    }
#endif
#if POSE
    case T_POSE:
      return pose_set_stbox(DatumGetPoseP(d), result);
    case T_POSECHAIN:
      return posechain_set_stbox(DatumGetPoseChainP(d), result);
#endif
#if QUADBIN
    case T_QUADBIN:
      return quadbin_set_stbox(DatumGetQuadbin(d), result);
#endif
#if S2CELL
    case T_S2CELL:
      return s2cell_set_stbox(DatumGetS2Cell(d), result);
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown set stbox function for type: %s", meostype_name(basetype));
    return false;
  }
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return true if a spatiotemporal box has value dimension
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_hasx()
 */
bool
stbox_hasx(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false);
  return MEOS_FLAGS_GET_X(bbox->flags);
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return true if a spatiotemporal box has Z dimension
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_hasz()
 */
bool
stbox_hasz(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false);
  return MEOS_FLAGS_GET_Z(bbox->flags);
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return true if a spatiotemporal box has time dimension
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_hast()
 */
bool
stbox_hast(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false);
  return MEOS_FLAGS_GET_T(bbox->flags);
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return true if a spatiotemporal box is geodetic
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Stbox_isgeodetic()
 */
bool
stbox_isgeodetic(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false);
  return MEOS_FLAGS_GET_GEODETIC(bbox->flags);
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the minimum X value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_xmin()
 */
bool
stbox_xmin(const STBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  *result = bbox->xmin;
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the maximum X value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_xmax()
 */
bool
stbox_xmax(const STBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  *result = bbox->xmax;
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the minimum Y value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_ymin()
 */
bool
stbox_ymin(const STBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  *result = bbox->ymin;
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the maximum Y value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_ymax()
 */
bool
stbox_ymax(const STBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  *result = bbox->ymax;
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the minimum Z value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_zmin()
 */
bool
stbox_zmin(const STBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_Z(bbox->flags))
    return false;
  *result = bbox->zmin;
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the maximum Z value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_zmax()
 */
bool
stbox_zmax(const STBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_Z(bbox->flags))
    return false;
  *result = bbox->zmax;
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the minimum T value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_tmin()
 */
bool
stbox_tmin(const STBox *bbox, TimestampTz *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;
  *result = DatumGetTimestampTz(bbox->period.lower);
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument whether the maximum T value of a
 * spatiotemporal box is inclusive
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_tmin_inc()
 */
bool
stbox_tmin_inc(const STBox *bbox, bool *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;
  *result = bbox->period.lower_inc;
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument the maximum T value of a spatiotemporal
 * box
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_tmax()
 */
bool
stbox_tmax(const STBox *bbox, TimestampTz *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;
  *result = DatumGetTimestampTz(bbox->period.upper);
  return true;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return in the last argument whether the maximum T value of a
 * spatiotemporal box is inclusive
 * @param[in] bbox Spatiotemporal box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Stbox_tmax_inc()
 */
bool
stbox_tmax_inc(const STBox *bbox, bool *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;
  *result = bbox->period.upper_inc;
  return true;
}

/**
 * @brief Set @p s to the ellipsoid of the SRID of a geodetic box, as
 * #spheroid_init_from_srid reads it, and return false with an error where the
 * SRID states none
 */
static bool
geodstbox_spheroid(const STBox *box, SPHEROID *s)
{
  if (spheroid_init_from_srid(box->srid, s) == LW_SUCCESS)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The SRID %d of a geodetic box states no ellipsoid", box->srid);
  return false;
}

/**
 * @brief Return the area of the region of a geodetic box, the positions
 * whose longitude and latitude lie between its bounds
 * @details The region is bounded by two meridians and two parallels, so its
 * area is a zone area: on the sphere of radius R, R^2 dlon (sin lat2 -
 * sin lat1); on a spheroid of semi-minor axis b and eccentricity e,
 * (b^2 / 2) dlon (q(lat2) - q(lat1)) with q(lat) = sin lat / (1 - e^2 sin^2
 * lat) + atanh(e sin lat) / e, the authalic form that liblwgeom's
 * `spheroid_boundingbox_area` reads (Bagratuni 1967), static there and
 * compiled only without `PROJ_GEODESIC`. The differences are taken in forms
 * that do not cancel, where that function subtracts the two q: sin lat2 - sin lat1 as 2 cos((lat1 + lat2) / 2)
 * sin((lat2 - lat1) / 2), the sines and cosines of the degrees read by
 * #sind_nearest and #cosd_nearest, and the difference of the two atanh as
 * one atanh. It is the one zone area of the tree: #stbox_area reads it on
 * the ellipsoid of the SRID of a box, and #quadbin_cell_area on the
 * authalic sphere of a cell
 * @param[in] xmin,xmax,ymin,ymax The bounds in degrees, xmin <= xmax and
 * ymin <= ymax
 * @param[in] s The ellipsoid, or a sphere where its two semi-axes are equal
 * @param[in] spheroid True for the ellipsoid, false for the sphere of its
 * mean radius
 */
double
geodstbox_area(double xmin, double xmax, double ymin, double ymax,
  const SPHEROID *sph, bool spheroid)
{
  const SPHEROID s = *sph;
  double dlon = (xmax - xmin) * (M_PI / 180.0);
  double u1 = sind_nearest(ymin), u2 = sind_nearest(ymax);
  double du = 2.0 * cosd_nearest((ymin + ymax) / 2.0) *
    sind_nearest((ymax - ymin) / 2.0);
  if (! spheroid || s.a == s.b)
  {
    double r = spheroid ? s.a : s.radius;
    return r * r * dlon * du;
  }
  /* #spheroid_init sets the square of the eccentricity, not the
   * eccentricity */
  double e2 = s.e_sq, e = sqrt(s.e_sq);
  double d1 = du * (1.0 + e2 * u1 * u2) /
    ((1.0 - e2 * u1 * u1) * (1.0 - e2 * u2 * u2));
  double d2 = atanh(e * du / (1.0 - e2 * u1 * u2)) / e;
  return s.b * s.b / 2.0 * dlon * (d1 + d2);
}

/**
 * @brief Return the perimeter of the region of a geodetic box, the
 * positions whose longitude and latitude lie between its bounds
 * @details The boundary is the two meridian arcs and the two parallel arcs
 * of the region; a box of every longitude is a band, whose two meridian
 * edges are one meridian inside it, so its boundary is its two parallels. On
 * the sphere of radius R a meridian arc is R dlat and a parallel R cos lat
 * dlon; on a spheroid a meridian arc is the geodesic between its ends, as
 * #spheroid_distance measures it, and a parallel N(lat) cos lat dlon, N = a /
 * sqrt(1 - e^2 sin^2 lat) being the radius of curvature in the prime
 * vertical, as liblwgeom's `spheroid_parallel_arc_length` reads it. The
 * ellipsoid is that of the SRID of the box, read by #spheroid_init_from_srid
 * as #geog_area reads it, and its sphere the one of its mean radius
 * @param[in] box Geodetic box
 * @param[in] spheroid True for the spheroid, false for the sphere
 */
static double
geodstbox_perimeter(const STBox *box, const SPHEROID *sph, bool spheroid)
{
  const SPHEROID s = *sph;
  double dlon = (box->xmax - box->xmin) * (M_PI / 180.0);
  bool band = (box->xmax - box->xmin == 360.0);
  double c1 = cosd_nearest(box->ymin), c2 = cosd_nearest(box->ymax);
  if (! spheroid || s.a == s.b)
  {
    double r = spheroid ? s.a : s.radius;
    double meridians = band ? 0.0 :
      2.0 * r * (box->ymax - box->ymin) * (M_PI / 180.0);
    return meridians + r * dlon * (c1 + c2);
  }
  double meridians = 0.0;
  if (! band)
  {
    GEOGRAPHIC_POINT g1, g2;
    geographic_point_init(box->xmin, box->ymin, &g1);
    geographic_point_init(box->xmin, box->ymax, &g2);
    meridians = 2.0 * spheroid_distance(&g1, &g2, &s);
  }
  double u1 = sind_nearest(box->ymin), u2 = sind_nearest(box->ymax);
  double n1 = prime_vertical_radius(s.a, s.e_sq, u1);
  double n2 = prime_vertical_radius(s.a, s.e_sq, u2);
  return meridians + dlon * (n1 * c1 + n2 * c2);
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return the area of a spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @details A geodetic box is measured on the region its bounds state, on the
 * ellipsoid of its SRID or the sphere of its mean radius (#geodstbox_area)
 * @param[in] spheroid True for the ellipsoid of the SRID of a geodetic box,
 * false for its sphere, read for geodetic boxes only
 * @note An area is never negative, so -1.0 states an error
 * @errval -1.0
 * @csqlfn #Stbox_area()
 */
double
stbox_area(const STBox *bbox, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, -1.0); 
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return -1.0;

  if (! MEOS_FLAGS_GET_GEODETIC(bbox->flags))
  {
    /* An extent of finite bounds can exceed the largest double while the
     * area does not, so the area is then read from the halves of the bounds,
     * which halving keeps exact as #floatsegm_interpolate keeps its weights;
     * an area beyond the largest double raises (#ensure_finite_result) */
    double dx = bbox->xmax - bbox->xmin, dy = bbox->ymax - bbox->ymin;
    double result = (isfinite(dx) && isfinite(dy)) ? dx * dy :
      4.0 * ((bbox->xmax / 2.0 - bbox->xmin / 2.0) *
        (bbox->ymax / 2.0 - bbox->ymin / 2.0));
    return ensure_finite_result(result) ? result : -1.0;
  }

  SPHEROID s;
  if (! geodstbox_spheroid(bbox, &s))
    return -1.0;
  return geodstbox_area(bbox->xmin, bbox->xmax, bbox->ymin, bbox->ymax, &s,
    spheroid);
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return the volume of a 3D spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @note A volume is never negative, so -1.0 states an error
 * @errval -1.0
 * @csqlfn #Stbox_volume()
 */
double
stbox_volume(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, -1.0); 
  if (! ensure_has_X(T_STBOX, bbox->flags) ||
      ! ensure_has_Z(T_STBOX, bbox->flags) || ! ensure_not_geodetic(bbox->flags))
    return -1.0;
  /* The halves of the bounds where an extent exceeds the largest double, as
   * #stbox_area reads them */
  double dx = bbox->xmax - bbox->xmin, dy = bbox->ymax - bbox->ymin,
    dz = bbox->zmax - bbox->zmin;
  double result = (isfinite(dx) && isfinite(dy) && isfinite(dz)) ?
    dx * dy * dz :
    8.0 * ((bbox->xmax / 2.0 - bbox->xmin / 2.0) *
      (bbox->ymax / 2.0 - bbox->ymin / 2.0) *
      (bbox->zmax / 2.0 - bbox->zmin / 2.0));
  return ensure_finite_result(result) ? result : -1.0;
}

/**
 * @ingroup meos_geo_box_accessor
 * @brief Return the permieter of the spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @param[in] spheroid When true, the calculation uses the WGS 84 spheroid,
 * otherwise it uses a faster spherical calculation
 * @note A perimeter is never negative, so -1.0 states an error
 * @errval -1.0
 * @csqlfn #Stbox_perimeter()
 */
double
stbox_perimeter(const STBox *bbox, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, -1.0); 
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return -1.0;

  if (MEOS_FLAGS_GET_GEODETIC(bbox->flags))
  {
    SPHEROID s;
    if (! geodstbox_spheroid(bbox, &s))
      return -1.0;
    return geodstbox_perimeter(bbox, &s, spheroid);
  }
  GSERIALIZED *geo = stbox_geo(bbox);
  double result = geom_perimeter(geo);
  pfree(geo);
  return result;
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_box_transf
 * @brief Return in the last argument a spatiotemporal box with the precision
 * set to a number of decimal places
 * @param[in] box Spatiotemporal box
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] result Result box
 */
void
stbox_round_set(const STBox *box, int maxdd, STBox *result)
{
  assert(box); assert(result); assert(MEOS_FLAGS_GET_X(box->flags));
  assert(maxdd >=0);

  result->xmin = float8_round(box->xmin, maxdd);
  result->xmax = float8_round(box->xmax, maxdd);
  result->ymin = float8_round(box->ymin, maxdd);
  result->ymax = float8_round(box->ymax, maxdd);
  if (MEOS_FLAGS_GET_Z(box->flags) || MEOS_FLAGS_GET_GEODETIC(box->flags))
  {
    result->zmin = float8_round(box->zmin, maxdd);
    result->zmax = float8_round(box->zmax, maxdd);
  }
  return;
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box with the precision of the coordinates set
 * to a number of decimal places
 * @param[in] bbox Spatiotemporal box
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Stbox_round()
 */
STBox *
stbox_round(const STBox *bbox, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); 
  if (! ensure_has_X(T_STBOX, bbox->flags) || ! ensure_not_negative(maxdd))
    return NULL;

  STBox *result = stbox_copy(bbox);
  stbox_round_set(bbox, maxdd, result);
  return result;
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return an array of spatiotemporal boxes with the precision of the
 * coordinates set to a number of decimal places
 * @param[in] boxarr Array of spatiotemporal boxes
 * @param[in] count Number of elements in the array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Stboxarr_round()
 */
STBox *
stboxarr_round(const STBox *boxarr, int count, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(boxarr, NULL); 
  if (! ensure_positive(count) || ! ensure_not_negative(maxdd))
    return NULL;

  STBox *result = palloc(sizeof(STBox) * count);
  memcpy(result, boxarr, sizeof(STBox) * count);
  for (int i = 0; i < count; i++)
    stbox_round_set(&boxarr[i], maxdd, &result[i]);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_box_transf
 * @brief Return a spatiotemporal box with the time span shifted and/or scaled
 * by two intervals
 * @param[in] bbox Spatiotemporal box
 * @param[in] shift Interval to shift the time span, NULL for none
 * @param[in] duration Duration of the result, NULL for none
 * @pre The box has a time dimension and at least one of the two intervals is
 * given
 * @csqlfn #Stbox_shift_time(), #Stbox_scale_time(), #Stbox_shift_scale_time()
 */
STBox *
stbox_shift_scale_time_intl(const STBox *bbox, const Interval *shift,
  const Interval *duration)
{
  assert(bbox); assert(MEOS_FLAGS_GET_T(bbox->flags)); assert(shift || duration);
  assert(! duration || positive_duration(duration));
  assert(! shift || ! INTERVAL_NOT_FINITE(shift));
  /* Shift and/or scale the period */
  TimestampTz lower = DatumGetTimestampTz(bbox->period.lower);
  TimestampTz upper = DatumGetTimestampTz(bbox->period.upper);
  if (! span_bounds_shift_scale_time(shift, duration, &lower, &upper))
    return NULL;
  STBox *result = stbox_copy(bbox);
  result->period.lower = TimestampTzGetDatum(lower);
  result->period.upper = TimestampTzGetDatum(upper);
  return result;
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box with the time span shifted by an interval
 * @param[in] bbox Spatiotemporal box
 * @param[in] shift Interval to shift the time span
 * @csqlfn #Stbox_shift_time()
 */
STBox *
stbox_shift_time(const STBox *bbox, const Interval *shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(shift, NULL);
  if (! ensure_finite_interval(shift))
    return NULL;
  if (! ensure_has_T(T_STBOX, bbox->flags))
    return NULL;
  return stbox_shift_scale_time_intl(bbox, shift, NULL);
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box with the time span scaled by an interval
 * @param[in] bbox Spatiotemporal box
 * @param[in] duration Duration of the result
 * @csqlfn #Stbox_scale_time()
 */
STBox *
stbox_scale_time(const STBox *bbox, const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_has_T(T_STBOX, bbox->flags) ||
      ! ensure_positive_duration(duration))
    return NULL;
  return stbox_shift_scale_time_intl(bbox, NULL, duration);
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box with the time span shifted and scaled by
 * two intervals
 * @param[in] bbox Spatiotemporal box
 * @param[in] shift Interval to shift the time span
 * @param[in] duration Duration of the result
 * @csqlfn #Stbox_shift_scale_time()
 */
STBox *
stbox_shift_scale_time(const STBox *bbox, const Interval *shift,
  const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(shift, NULL);
  VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_finite_interval(shift))
    return NULL;
  if (! ensure_has_T(T_STBOX, bbox->flags) ||
      ! ensure_positive_duration(duration))
    return NULL;
  return stbox_shift_scale_time_intl(bbox, shift, duration);
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box with only the space dimension
 * @csqlfn #Stbox_get_space()
 * @param[in] bbox Spatiotemporal box
 */
STBox *
stbox_get_space(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); 
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return NULL;

  STBox *result = palloc(sizeof(STBox));
  stbox_set(true, MEOS_FLAGS_GET_Z(bbox->flags),
    MEOS_FLAGS_GET_GEODETIC(bbox->flags), bbox->srid, bbox->xmin, bbox->xmax,
    bbox->ymin, bbox->ymax, bbox->zmin, bbox->zmax, NULL, result);
  return result;
}

/**
 * @brief Return the difference of longitude, in degrees, that a distance
 * reaches from a latitude, or 360 when it reaches a pole
 * @details On the sphere, the positions at an angle @p delta of a position of
 * latitude phi have their longitudes within asin(sin(delta) / cos(phi)) of its
 * own. The cosine is read as the sine of the angle to the nearest pole, which
 * keeps its relative accuracy near the pole. The angles are below a right angle,
 * where the sine increases, and the mathematical library answers within the
 * step by which #ival_out moves its result
 * @param[in] lat Latitude in degrees
 * @param[in] delta Interval of the angle in radians, not negative
 * @return No less than the exact difference
 */
static double
lonlat_reach(double lat, Ival delta)
{
  Ival colat = ival_div(ival_mul(ival_sub(ival(90.0), ival(fabs(lat))),
    ival_pi()), ival(180.0));
  if (delta.hi >= colat.lo)
    return 360.0;
  double num = sin(delta.hi), den = sin(colat.lo);
  double ratio = ival_div(ival_out(num, num), ival_out(den, den)).hi;
  if (ratio >= 1.0)
    return 360.0;
  double reach = asin(ratio);
  return ival_div(ival_mul(ival_out(reach, reach), ival(180.0)), ival_pi()).hi;
}

/**
 * @brief Set a geodetic box to another one with the longitudes, the latitudes
 * and the altitudes, when it has them, expanded/decreased by a distance in
 * metres
 * @details The expanded box holds every position within the distance of a
 * position of the box. The radii of curvature of an ellipsoid of semi-axes a
 * and b, along the meridian and across it, are nowhere less than b^2 / a, so
 * a distance d on the ellipsoid is never less than the one of the same
 * longitudes and latitudes on the sphere of that radius, where it is the angle
 * d / (b^2 / a). The latitudes move by that angle and the longitudes by
 * #lonlat_reach at the latitude nearest a pole. The bounds are rounded
 * outward. A box reaching a pole holds every longitude, and so does a box
 * reaching the antimeridian, since the longitudes of a box are one interval:
 * -180 and 180 state one meridian, whatever the distance.
 *
 * The decreased box holds positions that are at least the distance away from
 * every position outside the box: the latitudes decrease by the distance, and
 * the longitudes by its reach at the latitude left that is nearest a pole. A
 * box of every longitude has no side to the east or the west, and none at a
 * pole that it reaches. The two sides of any other box that reaches a pole meet
 * there, so the longitudes left at a distance of the pole are few or none.
 * @return False with an error where the SRID states no ellipsoid, and false
 * without one where the decreased box holds no longitude, no latitude or no
 * altitude
 */
static bool
geodstbox_expand_space(const STBox *bbox, double d, STBox *result)
{
  bool hasz = MEOS_FLAGS_GET_Z(bbox->flags);
  if (d < 0 && hasz && fabs(d) >= (bbox->zmax - bbox->zmin))
    return false;

  memcpy(result, bbox, sizeof(STBox));
  SPHEROID s;
  if (! geodstbox_spheroid(bbox, &s))
    return false;
  if (hasz)
  {
    result->zmin -= d;
    result->zmax += d;
  }
  Ival radius = ival_div(ival_mul(ival(s.b), ival(s.b)), ival(s.a));
  Ival delta = ival_div(ival(fabs(d)), radius);
  Ival dlat = ival_div(ival_mul(delta, ival(180.0)), ival_pi());
  bool all = bbox->xmin <= -180.0 && bbox->xmax >= 180.0;

  if (d < 0)
  {
    if (! all || bbox->ymin > -90.0)
      result->ymin = ival_add(ival(bbox->ymin), dlat).hi;
    if (! all || bbox->ymax < 90.0)
      result->ymax = ival_sub(ival(bbox->ymax), dlat).lo;
    if (result->ymin >= result->ymax)
      return false;
    if (! all)
    {
      double dlon = lonlat_reach(fmax(fabs(result->ymin), fabs(result->ymax)),
        delta);
      result->xmin = ival_add(ival(bbox->xmin), ival(dlon)).hi;
      result->xmax = ival_sub(ival(bbox->xmax), ival(dlon)).lo;
      if (result->xmin >= result->xmax)
        return false;
    }
    return true;
  }

  if (d > 0)
  {
    double dlon = lonlat_reach(fmax(fabs(bbox->ymin), fabs(bbox->ymax)),
      delta);
    result->xmin = ival_sub(ival(bbox->xmin), ival(dlon)).lo;
    result->xmax = ival_add(ival(bbox->xmax), ival(dlon)).hi;
    /* A box stated with latitudes beyond a pole keeps them */
    result->ymin = fmin(bbox->ymin,
      fmax(ival_sub(ival(bbox->ymin), dlat).lo, -90.0));
    result->ymax = fmax(bbox->ymax,
      fmin(ival_add(ival(bbox->ymax), dlat).hi, 90.0));
  }
  if (result->xmin <= -180.0 || result->xmax >= 180.0 ||
      result->ymin <= -90.0 || result->ymax >= 90.0)
  {
    result->xmin = -180.0;
    result->xmax = 180.0;
  }
  return true;
}

/**
 * @ingroup meos_internal_box_transf
 * @brief Set a spatiotemporal box to another one with the space bounds
 * expanded/decreased by a double
 * @param[in] bbox Spatiotemporal box
 * @param[in] d Value for expanding, in metres when the box is geodetic
 * @param[out] result Spatiotemporal box
 * @errval false
 */
bool
stbox_expand_space_set(const STBox *bbox, double d, STBox *result)
{
  assert(bbox); assert(result);
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return false;
  if (MEOS_FLAGS_GET_GEODETIC(bbox->flags))
    return geodstbox_expand_space(bbox, d, result);

  /* When the value is negative, ensure that its absolute value is less than
   * the size of all spatial dimensions */
  bool hasz = MEOS_FLAGS_GET_Z(bbox->flags) ||
    MEOS_FLAGS_GET_GEODETIC(bbox->flags);
  if (d < 0 && (
       fabs(d) >= (bbox->xmax - bbox->xmin) ||
       fabs(d) >= (bbox->ymax - bbox->ymin) ||
       (hasz && (fabs(d) >= (bbox->zmax - bbox->zmin)))))
    return false;

  memcpy(result, bbox, sizeof(STBox));
  result->xmin -= d;
  result->ymin -= d;
  result->xmax += d;
  result->ymax += d;
  if (hasz)
  {
    result->zmin -= d;
    result->zmax += d;
  }
  return true;
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box with the space bounds expanded/decreased
 * by a double
 * @param[in] bbox Spatiotemporal box
 * @param[in] d Value for expanding, in the units of the coordinates, or in
 * metres when the box is geodetic
 * @note A geodetic box expanded by a distance holds the longitude and the
 * latitude of every position within that distance of a position of the box.
 * Its altitudes, when it has them, expand by the same distance
 * @csqlfn #Stbox_expand_space()
 */
STBox *
stbox_expand_space(const STBox *bbox, double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_finite(d))
    return NULL;
  STBox *result = palloc(sizeof(STBox));
  if (! stbox_expand_space_set(bbox, d, result))
  {
    pfree(result);
    return NULL;
  }
  /* A bound beyond the largest double raises an error, as #tfloatbox_expand
   * raises it. The filters calling #stbox_expand_space_set read the box alone,
   * where an infinite bound excludes nothing. */
  if (! ensure_finite_result(result->xmin) ||
      ! ensure_finite_result(result->xmax) ||
      ! ensure_finite_result(result->ymin) ||
      ! ensure_finite_result(result->ymax) ||
      ! ensure_finite_result(result->zmin) ||
      ! ensure_finite_result(result->zmax))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box with the time span expanded/decreased by
 * an interval
 * @param[in] bbox Spatiotemporal box
 * @param[in] interv Interval for expanding
 * @csqlfn #Stbox_expand_time()
 */
STBox *
stbox_expand_time(const STBox *bbox, const Interval *interv)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(interv, NULL);
  if (! ensure_finite_interval(interv))
    return NULL;
  if (! ensure_has_T(T_STBOX, bbox->flags))
    return NULL;
  Span *s = tstzspan_expand(&bbox->period, interv);
  if (! s)
    return NULL;
  STBox *result = stbox_copy(bbox);
  memcpy(&result->period, s, sizeof(Span));
  pfree(s);
  return result;
}

/*****************************************************************************
 * SRID functions
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_srid
 * @brief Return the SRID of a spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @errval SRID_INVALID
 * @csqlfn #Stbox_srid()
 */
int32
stbox_srid(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, SRID_INVALID);
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return SRID_INVALID;
  return bbox->srid;
}

/**
 * @ingroup meos_geo_box_srid
 * @brief Return a spatiotemporal box with the coordinates set to an SRID
 * @details The invalid SRID is refused and any other SRID is clamped as
 * #geo_set_srid clamps it
 * @param[in] bbox Spatiotemporal box
 * @param[in] srid SRID
 * @csqlfn #Stbox_set_srid()
 */
STBox *
stbox_set_srid(const STBox *bbox, int32 srid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_STBOX, bbox->flags) || ! ensure_srid_valid(srid))
    return NULL;
  STBox *result = stbox_copy(bbox);
  result->srid = clamp_srid(srid);
  return result;
}

/**
 * @brief Return a spatiotemporal box that holds the transform of every position
 * of a box that has one, NULL for the box of a position and when no position of
 * the box has a transform
 * @param[in] box Spatiotemporal box
 * @param[in] srid_to Target SRID
 * @param[in] pj Information about the transformation
 * @note The corners of the box, which #stbox_transf_pj transforms, state the
 * box of a position alone
 */
static STBox *
stbox_region_transf_pj(const STBox *box, int32_t srid_to, const LWPROJ *pj)
{
  assert(box); assert(pj);
  bool hasz = MEOS_FLAGS_GET_Z(box->flags);
  /* A box without a spatial extent takes the SRID alone */
  bool hasx = MEOS_FLAGS_GET_X(box->flags);
  GBOX in, out;
  if (hasx)
  {
    if (box->xmin == box->xmax && box->ymin == box->ymax &&
        (! hasz || box->zmin == box->zmax))
      return NULL;
    stbox_set_gbox(box, &in);
    if (! pj_region_box(pj_region_lookup(pj), pj, hasz, &in, &out))
      return NULL;
  }
  STBox *result = stbox_copy(box);
  result->srid = srid_to;
  if (! hasx)
    return result;
  result->xmin = double_zero_canon(out.xmin);
  result->ymin = double_zero_canon(out.ymin);
  result->xmax = double_zero_canon(out.xmax);
  result->ymax = double_zero_canon(out.ymax);
  if (hasz)
  {
    result->zmin = double_zero_canon(out.zmin);
    result->zmax = double_zero_canon(out.zmax);
  }
  return result;
}

/**
 * @brief Return a spatiotemporal box transformed to another SRID using a
 * pipeline
 * @param[in] box Spatiotemporal box
 * @param[in] srid_to Target SRID, may be `SRID_UNKNOWN` for pipeline
 * transformation
 * @param[in] pj Information about the transformation
 * @note The result holds the transform of every position of the box that has
 * one, as #pj_region_box states it
 */
static STBox *
stbox_transf_pj(const STBox *box, int32_t srid_to, const LWPROJ *pj)
{
  assert(box); assert(pj);
  /* Create the points corresponding to the bounds */
  bool hasz = MEOS_FLAGS_GET_Z(box->flags);
  STBox *moved = stbox_region_transf_pj(box, srid_to, pj);
  if (moved)
    return moved;
  LWPOINT *min = hasz ?
    lwpoint_make3dz(box->srid, box->xmin, box->ymin, box->zmin) : 
    lwpoint_make2d(box->srid, box->xmin, box->ymin);
  LWPOINT *max = hasz ?
    lwpoint_make3dz(box->srid, box->xmax, box->ymax, box->zmax) : 
    lwpoint_make2d(box->srid, box->xmax, box->ymax);

  if (! lwgeom_transform((LWGEOM *) min, (LWPROJ *) pj) || 
      ! lwgeom_transform((LWGEOM *) max, (LWPROJ *) pj))
  {
    lwpoint_free(min); lwpoint_free(max);
    return NULL;
  }

  STBox *result = stbox_copy(box);
  /* Set the bounds of the box from the transformed points */
  result->srid = srid_to;
  POINT4D p1, p2;
  getPoint4d_p(min->point, 0, &p1);
  getPoint4d_p(max->point, 0, &p2);
  if (hasz)
  {
    result->xmin = double_zero_canon(p1.x);
    result->ymin = double_zero_canon(p1.y);
    result->zmin = double_zero_canon(p1.z);
    result->xmax = double_zero_canon(p2.x);
    result->ymax = double_zero_canon(p2.y);
    result->zmax = double_zero_canon(p2.z);
  }
  else
  {
    result->xmin = double_zero_canon(p1.x);
    result->ymin = double_zero_canon(p1.y);
    result->xmax = double_zero_canon(p2.x);
    result->ymax = double_zero_canon(p2.y);
  }

  lwpoint_free(min); lwpoint_free(max);

  /* PROJ answers no number for the position, or for any one of the box */
  if (! isfinite(result->xmin) || ! isfinite(result->ymin) ||
      ! isfinite(result->xmax) || ! isfinite(result->ymax))
  {
    pfree(result);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG,
      "Transform: no position of the box can be transformed");
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_geo_box_srid
 * @brief Return a spatiotemporal box transformed to another SRID
 * @details The result holds the transform of every position of the box that
 * has one
 * @param[in] bbox Spatiotemporal box
 * @param[in] srid_to Target SRID
 * @csqlfn #Stbox_transform()
 */
STBox *
stbox_transform(const STBox *bbox, int32 srid_to)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_srid_known(bbox->srid) || ! ensure_srid_known(srid_to))
    return NULL;

  /* Input and output SRIDs are equal, noop */
  if (bbox->srid == srid_to)
    return stbox_copy(bbox);

  /* Get the structure with information about the projection */
  LWPROJ *pj;
  if (! lwproj_lookup(bbox->srid, srid_to, &pj))
    return NULL;

  /* Transform the spatiotemporal box */
  return stbox_transf_pj(bbox, srid_to, pj);
}

/**
 * @ingroup meos_geo_box_srid
 * @brief Return a spatiotemporal box transformed to another SRID using a
 * pipeline
 * @details The result holds the transform of every position of the box that
 * has one
 * @param[in] bbox Spatiotemporal box
 * @param[in] pipelinestr Pipeline string
 * @param[in] srid Target SRID, may be `SRID_UNKNOWN`
 * @param[in] is_forward True when the transformation is forward
 * @csqlfn #Stbox_transform_pipeline()
 */
STBox *
stbox_transform_pipeline(const STBox *bbox, const char *pipelinestr,
  int32 srid, bool is_forward)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(pipelinestr, NULL);
  if (! ensure_srid_known(bbox->srid))
    return NULL;

  /* There is NO test verifying whether the input and output SRIDs are equal */

  /* Get the structure with information about the projection */
  LWPROJ *pj = lwproj_from_str_pipeline(pipelinestr, is_forward);
  if (! pj)
    return NULL;

  /* Transform the spatiotemporal box */
  STBox *result = stbox_transf_pj(bbox, srid, pj);

  /* Clean up and return */
  proj_destroy(pj->pj); pfree(pj);
  return result;
}

/*****************************************************************************
 * Topological functions
 *****************************************************************************/

/**
 * @brief Return the ouput variables initialized with the flag values of two
 * boxes
 * @param[in] box1,box2 Input boxes
 * @param[out] hasx,hasz,hast,geodetic Boolean variables
 */
static void
stbox_stbox_flags(const STBox *box1, const STBox *box2, bool *hasx,
  bool *hasz, bool *hast, bool *geodetic)
{
  *hasx = MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags);
  *hasz = MEOS_FLAGS_GET_Z(box1->flags) && MEOS_FLAGS_GET_Z(box2->flags);
  *hast = MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags);
  *geodetic = MEOS_FLAGS_GET_GEODETIC(box1->flags) &&
    MEOS_FLAGS_GET_GEODETIC(box2->flags);
  return;
}

/**
 * @ingroup meos_internal_geo_box_topo
 * @brief Return true if the first spatiotemporal box contains the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_contains(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hasz, hast, geodetic;
  stbox_stbox_flags(box1, box2, &hasx, &hasz, &hast, &geodetic);
  if (hasx && (box2->xmin < box1->xmin || box2->xmax > box1->xmax ||
    box2->ymin < box1->ymin || box2->ymax > box1->ymax))
      return false;
  if (hasz && (box2->zmin < box1->zmin || box2->zmax > box1->zmax))
      return false;
  if (hast && ! span_contains(&box1->period, &box2->period))
    return false;
  return true;
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the first spatiotemporal box contains the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Contains_stbox_stbox()
 */
bool
contains_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return stbox_contains(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_topo
 * @brief Return true if the first spatiotemporal box is contained in the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_contained(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  return stbox_contains(box2, box1);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the first spatiotemporal box is contained in the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Contained_stbox_stbox()
 */
bool
contained_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return stbox_contained(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_topo
 * @brief Return true if the spatiotemporal boxes overlap
 */
bool
stbox_overlaps(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hasz, hast, geodetic;
  stbox_stbox_flags(box1, box2, &hasx, &hasz, &hast, &geodetic);
  if (hasx && (box1->xmax < box2->xmin || box1->xmin > box2->xmax ||
    box1->ymax < box2->ymin || box1->ymin > box2->ymax))
    return false;
  if (hasz && (box1->zmax < box2->zmin || box1->zmin > box2->zmax))
    return false;
  if (hast && ! span_overlaps(&box1->period, &box2->period))
    return false;
  return true;
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the spatiotemporal boxes overlap
 * @csqlfn #Overlaps_stbox_stbox()
 */
bool
overlaps_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return stbox_overlaps(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_topo
 * @brief Return true if the spatiotemporal boxes are equal in the common
 * dimensions
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_same(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hasz, hast, geodetic;
  stbox_stbox_flags(box1, box2, &hasx, &hasz, &hast, &geodetic);
  if (hasx && (box1->xmin != box2->xmin || box1->xmax != box2->xmax ||
    box1->ymin != box2->ymin || box1->ymax != box2->ymax))
    return false;
  if (hasz && (box1->zmin != box2->zmin || box1->zmax != box2->zmax))
    return false;
  if (hast && ! span_eq(&box1->period, &box2->period))
    return false;
  return true;
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the spatiotemporal boxes are equal in the common
 * dimensions
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Same_stbox_stbox()
 */
bool
same_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return stbox_same(box1, box2);
}


/**
 * @brief Return true if two spatial extents meet, that is, if they overlap or
 * touch at a single coordinate, reporting the latter case
 * @param[in] min1,max1 Bounds of the first extent
 * @param[in] min2,max2 Bounds of the second extent
 * @param[in,out] touch Set to true if the extents touch at a single coordinate
 */
static bool
meet_extent_extent(double min1, double max1, double min2, double max2,
  bool *touch)
{
  if (min1 > max2 || min2 > max1)
    return false;
  if (max1 == min2 || max2 == min1)
    *touch = true;
  return true;
}

/**
 * @ingroup meos_internal_geo_box_topo
 * @brief Return true if the spatiotemporal boxes are adjacent
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_adjacent(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hasz, hast, geodetic;
  stbox_stbox_flags(box1, box2, &hasx, &hasz, &hast, &geodetic);
  /* Boxes are adjacent if they meet in every common dimension and touch in at
   * least one of them. The test is made dimension by dimension so that periods
   * meeting at an excluded bound are kept: they are adjacent although they do
   * not intersect */
  bool touch = false;
  if (hasx)
  {
    if (! meet_extent_extent(box1->xmin, box1->xmax, box2->xmin, box2->xmax,
          &touch))
      return false;
    if (! meet_extent_extent(box1->ymin, box1->ymax, box2->ymin, box2->ymax,
          &touch))
      return false;
    if (hasz && ! meet_extent_extent(box1->zmin, box1->zmax, box2->zmin,
          box2->zmax, &touch))
      return false;
  }
  if (hast)
  {
    if (span_adjacent(&box1->period, &box2->period))
      touch = true;
    else if (! span_overlaps(&box1->period, &box2->period))
      return false;
  }
  return touch;
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the spatiotemporal boxes are adjacent
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Adjacent_stbox_stbox()
 */
bool
adjacent_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return stbox_adjacent(box1, box2);
}

/**
 * @ingroup meos_internal_geo_box_topo
 * @brief Return true if the union of two spatiotemporal boxes is contiguous
 * @param[in] box1,box2 Spatiotemporal boxes
 * @note The boxes must overlap in space, where their bounds are always
 * inclusive, and in time overlap or meet at an instant that at least one of them
 * includes. The second case is not the one of #stbox_adjacent, which does not
 * read the inclusive flags, as #tbox_contiguous states
 */
bool
stbox_contiguous(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hasz, hast, geodetic;
  stbox_stbox_flags(box1, box2, &hasx, &hasz, &hast, &geodetic);
  if (hasx && (box1->xmax < box2->xmin || box1->xmin > box2->xmax ||
    box1->ymax < box2->ymin || box1->ymin > box2->ymax))
    return false;
  if (hasz && (box1->zmax < box2->zmin || box1->zmin > box2->zmax))
    return false;
  if (hast && ! span_contiguous(&box1->period, &box2->period))
    return false;
  return true;
}


/*****************************************************************************
 * Position operators
 *****************************************************************************/

/**
 * @brief Return true if two spatiotemporal boxes are valid for operations
 * @details The boxes are comparable when they state the same spatial
 * reference system, which for a spatiotemporal box is its SRID together with
 * whether its coordinates are geodetic. A box carrying no X states neither,
 * so the pair is comparable whatever the other box holds. Which dimensions an
 * operation needs is the operation's own question, asked after this one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_stbox_is_valid(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  /* Both boxes carry X here, so reading the SRID through the validating
   * accessor would only repeat the test the condition has just made */
  return ! MEOS_FLAGS_GET_X(box1->flags) || ! MEOS_FLAGS_GET_X(box2->flags) ||
    (srid_is_same(box1->srid, box2->srid) &&
     geodetic_is_same(box1->flags, box2->flags));
}

/**
 * @brief Ensure that two spatiotemporal boxes are valid for operations
 * @details As #stbox_stbox_is_valid states
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
ensure_valid_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (stbox_stbox_is_valid(box1, box2))
    return true;
  /* The reference systems differ, which the first failing test reports */
  return ensure_same_srid(box1->srid, box2->srid) &&
    ensure_same_geodetic(box1->flags, box2->flags);
}

/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is to the left of the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_left(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  assert(! MEOS_FLAGS_GET_GEODETIC(box1->flags));
  return (box1->xmax < box2->xmin);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is to the left of the
 * second one
 * @details Longitudes wrap at the antimeridian, so no box of geodetic
 * coordinates lies to the left or the right of another: the function raises
 * an error on a geodetic box
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Left_stbox_stbox()
 */
bool
left_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags) ||
      ! ensure_not_geodetic(box1->flags))
    return false;
  return stbox_left(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * right of the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overleft(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  assert(! MEOS_FLAGS_GET_GEODETIC(box1->flags));
  return (box1->xmax <= box2->xmax);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * right of the second one
 * @details Longitudes wrap at the antimeridian, so no box of geodetic
 * coordinates lies to the left or the right of another: the function raises
 * an error on a geodetic box
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overleft_stbox_stbox()
 */
bool
overleft_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags) ||
      ! ensure_not_geodetic(box1->flags))
    return false;
  return stbox_overleft(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is to the right of the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_right(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  assert(! MEOS_FLAGS_GET_GEODETIC(box1->flags));
  return (box1->xmin > box2->xmax);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is to the right of the
 * second one
 * @details Longitudes wrap at the antimeridian, so no box of geodetic
 * coordinates lies to the left or the right of another: the function raises
 * an error on a geodetic box
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Right_stbox_stbox()
 */
bool
right_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags) ||
      ! ensure_not_geodetic(box1->flags))
    return false;
  return stbox_right(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * left of the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overright(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  assert(! MEOS_FLAGS_GET_GEODETIC(box1->flags));
  return (box1->xmin >= box2->xmin);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * left of the second one
 * @details Longitudes wrap at the antimeridian, so no box of geodetic
 * coordinates lies to the left or the right of another: the function raises
 * an error on a geodetic box
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overright_stbox_stbox()
 */
bool
overright_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags) ||
      ! ensure_not_geodetic(box1->flags))
    return false;
  return stbox_overright(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is below the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_below(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  return (box1->ymax < box2->ymin);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is below the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Below_stbox_stbox()
 */
bool
below_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags))
    return false;
  return stbox_below(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend above the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overbelow(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  return (box1->ymax <= box2->ymax);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend above the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overbelow_stbox_stbox()
 */
bool
overbelow_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags))
    return false;
  return stbox_overbelow(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is above the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_above(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  return (box1->ymin > box2->ymax);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is above the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Above_stbox_stbox()
 */
bool
above_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags))
    return false;
  return stbox_above(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend below the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overabove(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  return (box1->ymin >= box2->ymin);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend below the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overabove_stbox_stbox()
 */
bool
overabove_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags))
    return false;
  return stbox_overabove(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is in front of the
 * the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_front(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_Z(T_STBOX, box1->flags));
  assert(ensure_has_Z(T_STBOX, box2->flags));
  return (box1->zmax < box2->zmin);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is in front of the
 * the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Front_stbox_stbox()
 */
bool
front_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_Z(T_STBOX, box1->flags) ||
      ! ensure_has_Z(T_STBOX, box2->flags))
    return false;
  return stbox_front(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * back of the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overfront(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_Z(T_STBOX, box1->flags));
  assert(ensure_has_Z(T_STBOX, box2->flags));
  return (box1->zmax <= box2->zmax);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * back of the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overfront_stbox_stbox()
 */
bool
overfront_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_Z(T_STBOX, box1->flags) ||
      ! ensure_has_Z(T_STBOX, box2->flags))
    return false;
  return stbox_overfront(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is at the back of the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_back(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_Z(T_STBOX, box1->flags));
  assert(ensure_has_Z(T_STBOX, box2->flags));
  return (box1->zmin > box2->zmax);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is at the back of the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Back_stbox_stbox()
 */
bool
back_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_Z(T_STBOX, box1->flags) ||
      ! ensure_has_Z(T_STBOX, box2->flags))
    return false;
  return stbox_back(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * front of the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overback(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_Z(T_STBOX, box1->flags));
  assert(ensure_has_Z(T_STBOX, box2->flags));
  return (box1->zmin >= box2->zmin);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box does not extend to the
 * front of the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overback_stbox_stbox()
 */
bool
overback_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_Z(T_STBOX, box1->flags) ||
      ! ensure_has_Z(T_STBOX, box2->flags))
    return false;
  return stbox_overback(box1, box2);
}


/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is before the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_before(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_STBOX, box1->flags));
  assert(ensure_has_T(T_STBOX, box2->flags));
  return span_left(&box1->period, &box2->period);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is before the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Before_stbox_stbox()
 */
bool
before_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_STBOX, box1->flags) ||
      ! ensure_has_T(T_STBOX, box2->flags))
    return false;
  return stbox_before(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is not after the second
 * one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overbefore(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_STBOX, box1->flags));
  assert(ensure_has_T(T_STBOX, box2->flags));
  return span_overleft(&box1->period, &box2->period);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is not after the second
 * one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overbefore_stbox_stbox()
 */
bool
overbefore_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_STBOX, box1->flags) ||
      ! ensure_has_T(T_STBOX, box2->flags))
    return false;
  return stbox_overbefore(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is after the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_after(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_STBOX, box1->flags));
  assert(ensure_has_T(T_STBOX, box2->flags));
  return span_right(&box1->period, &box2->period);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is after the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #After_stbox_stbox()
 */
bool
after_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_STBOX, box1->flags) ||
      ! ensure_has_T(T_STBOX, box2->flags))
    return false;
  return stbox_after(box1, box2);
}


/**
 * @ingroup meos_internal_geo_box_pos
 * @brief Return true if the first spatiotemporal box is not before the second
 * one
 * @param[in] box1,box2 Spatiotemporal boxes
 */
bool
stbox_overafter(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_STBOX, box1->flags));
  assert(ensure_has_T(T_STBOX, box2->flags));
  return span_overright(&box1->period, &box2->period);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the first spatiotemporal box is not before the second
 * one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Overafter_stbox_stbox()
 */
bool
overafter_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_STBOX, box1->flags) ||
      ! ensure_has_T(T_STBOX, box2->flags))
    return false;
  return stbox_overafter(box1, box2);
}


/*****************************************************************************
 * Bounding box functions for a span and a spatiotemporal box
 *****************************************************************************/

/**
 * @brief Generic bounding box function for a timestamptz span and a
 * spatiotemporal box, which applies a function on spatiotemporal boxes to the
 * box of the span, as #boxop_span_tbox applies a function on temporal boxes to
 * the box of a span
 * @param[in] s Span
 * @param[in] box Spatiotemporal box
 * @param[in] func Bounding box function on spatiotemporal boxes
 * @param[in] invert True if the spatiotemporal box is the first argument of
 * the function
 */
static bool
boxop_span_stbox(const Span *s, const STBox *box,
  bool (*func)(const STBox *, const STBox *), bool invert)
{
  assert(s); assert(box); assert(func); assert(s->spantype == T_TSTZSPAN);
  STBox box1;
  tstzspan_set_stbox(s, &box1);
  return invert ? func(box, &box1) : func(&box1, box);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span and a spatiotemporal box
 * are adjacent
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Adjacent_tstzspan_stbox()
 */
bool
adjacent_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &adjacent_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box and the box of a timestamptz span
 * are adjacent
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Adjacent_stbox_tstzspan()
 */
bool
adjacent_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &adjacent_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span is contained in a
 * spatiotemporal box
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Contained_tstzspan_stbox()
 */
bool
contained_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &contained_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box is contained in the box of a
 * timestamptz span
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Contained_stbox_tstzspan()
 */
bool
contained_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &contained_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span contains a
 * spatiotemporal box
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Contains_tstzspan_stbox()
 */
bool
contains_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &contains_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box contains the box of a timestamptz
 * span
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Contains_stbox_tstzspan()
 */
bool
contains_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &contains_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span and a spatiotemporal box
 * overlap
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Overlaps_tstzspan_stbox()
 */
bool
overlaps_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &overlaps_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box and the box of a timestamptz span
 * overlap
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Overlaps_stbox_tstzspan()
 */
bool
overlaps_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &overlaps_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span and a spatiotemporal box
 * are equal in the common dimensions
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Same_tstzspan_stbox()
 */
bool
same_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &same_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box and the box of a timestamptz span
 * are equal in the common dimensions
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Same_stbox_tstzspan()
 */
bool
same_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &same_stbox_stbox, INVERT);
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span is after a
 * spatiotemporal box
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #After_tstzspan_stbox()
 */
bool
after_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &after_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is after the box of a timestamptz
 * span
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #After_stbox_tstzspan()
 */
bool
after_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &after_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span is before a
 * spatiotemporal box
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Before_tstzspan_stbox()
 */
bool
before_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &before_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is before the box of a
 * timestamptz span
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Before_stbox_tstzspan()
 */
bool
before_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &before_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span is not before a temporal
 * box
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Overafter_tstzspan_stbox()
 */
bool
overafter_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &overafter_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is not before the box of a
 * timestamptz span
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Overafter_stbox_tstzspan()
 */
bool
overafter_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &overafter_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span is not after a temporal
 * box
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Overbefore_tstzspan_stbox()
 */
bool
overbefore_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &overbefore_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is not after the box of a
 * timestamptz span
 * @param[in] bbox Spatiotemporal box
 * @param[in] s Span
 * @csqlfn #Overbefore_stbox_tstzspan()
 */
bool
overbefore_stbox_tstzspan(const STBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_stbox(s, bbox, &overbefore_stbox_stbox, INVERT);
}


/*****************************************************************************
 * Bounding box functions for a span set and a spatiotemporal box
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span set and a spatiotemporal
 * box are adjacent
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Adjacent_tstzspanset_stbox()
 */
bool
adjacent_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &adjacent_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box and the box of a timestamptz span
 * set are adjacent
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Adjacent_stbox_tstzspanset()
 */
bool
adjacent_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &adjacent_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span set is contained in a
 * spatiotemporal box
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Contained_tstzspanset_stbox()
 */
bool
contained_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &contained_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box is contained in the box of a
 * timestamptz span set
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Contained_stbox_tstzspanset()
 */
bool
contained_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &contained_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span set contains a
 * spatiotemporal box
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Contains_tstzspanset_stbox()
 */
bool
contains_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &contains_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box contains the box of a timestamptz
 * span
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Contains_stbox_tstzspanset()
 */
bool
contains_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &contains_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span set and a spatiotemporal
 * box overlap
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Overlaps_tstzspanset_stbox()
 */
bool
overlaps_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &overlaps_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box and the box of a timestamptz span
 * set overlap
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Overlaps_stbox_tstzspanset()
 */
bool
overlaps_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &overlaps_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if the box of a timestamptz span set and a spatiotemporal
 * box are equal in the common dimensions
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Same_tstzspanset_stbox()
 */
bool
same_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &same_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_topo
 * @brief Return true if a spatiotemporal box and the box of a timestamptz span
 * set are equal in the common dimensions
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Same_stbox_tstzspanset()
 */
bool
same_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &same_stbox_stbox, INVERT);
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span set is after a
 * spatiotemporal box
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #After_tstzspanset_stbox()
 */
bool
after_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &after_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is after the box of a timestamptz
 * span
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #After_stbox_tstzspanset()
 */
bool
after_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &after_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span set is before a
 * spatiotemporal box
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Before_tstzspanset_stbox()
 */
bool
before_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &before_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is before the box of a
 * timestamptz span set
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Before_stbox_tstzspanset()
 */
bool
before_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &before_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span set is not before a
 * temporal box
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Overafter_tstzspanset_stbox()
 */
bool
overafter_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &overafter_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is not before the box of a
 * timestamptz span set
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Overafter_stbox_tstzspanset()
 */
bool
overafter_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &overafter_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if the box of a timestamptz span set is not after a
 * temporal box
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Overbefore_tstzspanset_stbox()
 */
bool
overbefore_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &overbefore_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_box_pos
 * @brief Return true if a spatiotemporal box is not after the box of a
 * timestamptz span set
 * @param[in] bbox Spatiotemporal box
 * @param[in] ss Span set
 * @csqlfn #Overbefore_stbox_tstzspanset()
 */
bool
overbefore_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_stbox(&ss->span, bbox, &overbefore_stbox_stbox, INVERT);
}


/*****************************************************************************
 * Set operators
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_set
 * @brief Return the union of the spatiotemporal boxes
 * @param[in] box1,box2 Spatiotemporal boxes
 * @param[in] strict True when the union must be contiguous
 * @csqlfn #Union_stbox_stbox()
 */
STBox *
union_stbox_stbox(const STBox *box1, const STBox *box2, bool strict)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_same_dimensionality(box1->flags, box2->flags))
    return NULL;
  /* A union that is not contiguous cannot be represented by a box */
  if (strict && ! stbox_contiguous(box1, box2))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Result of box union would not be contiguous");
    return NULL;
  }

  STBox *result = stbox_copy(box1);
  stbox_expand(box2, result);
  return result;
}

/**
 * @ingroup meos_internal_box_set
 * @brief Return in the last argument the intersection of two
 * spatiotemporal boxes
 * @param[in] box1,box2 Spatiotemporal boxes
 * @param[out] result Result
 * @note This function is equivalent to @ref intersection_stbox_stbox without
 * memory allocation
 * @csqlfn #Intersection_stbox_stbox()
 */
bool
inter_stbox_stbox(const STBox *box1, const STBox *box2, STBox *result)
{
  assert(box1); assert(box2);
  bool hasx = MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags);
  bool hasz = MEOS_FLAGS_GET_Z(box1->flags) && MEOS_FLAGS_GET_Z(box2->flags);
  bool hast = MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(box1->flags) && MEOS_FLAGS_GET_GEODETIC(box2->flags);
  /* If there is no common dimension */
  if ((! hasx && ! hast) ||
    /* If they do no intersect in one common dimension */
    (hasx && (box1->xmin > box2->xmax || box2->xmin > box1->xmax ||
      box1->ymin > box2->ymax || box2->ymin > box1->ymax)) ||
    (hasz && (box1->zmin > box2->zmax || box2->zmin > box1->zmax)) ||
    (hast && ! overlaps_span_span(&box1->period, &box2->period)))
    return false;

  if (hasx)
  {
    assert(MEOS_FLAGS_GET_GEODETIC(box1->flags) ==
      MEOS_FLAGS_GET_GEODETIC(box2->flags));
    assert(stbox_srid(box1) == stbox_srid(box2));
  }
  double xmin = 0, xmax = 0, ymin = 0, ymax = 0, zmin = 0, zmax = 0;
  Span period;
  if (hasx)
  {
    xmin = Max(box1->xmin, box2->xmin);
    xmax = Min(box1->xmax, box2->xmax);
    ymin = Max(box1->ymin, box2->ymin);
    ymax = Min(box1->ymax, box2->ymax);
    if (hasz)
    {
      zmin = Max(box1->zmin, box2->zmin);
      zmax = Min(box1->zmax, box2->zmax);
    }
  }
  /* We are sure that the intersection is not NULL */
  if (hast)
    inter_span_span(&box1->period, &box2->period, &period);

  stbox_set(hasx, hasz, geodetic, box1->srid, xmin, xmax, ymin, ymax,
     zmin, zmax, hast ? &period : NULL, result);
  return true;
}

/**
 * @ingroup meos_geo_box_set
 * @brief Return the intersection of the spatiotemporal boxes
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Intersection_stbox_stbox()
 */
STBox *
intersection_stbox_stbox(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  // ! ensure_same_dimensionality(box1->flags, box2->flags) is not asked here
  if (! ensure_valid_stbox_stbox(box1, box2))
    return NULL;

  STBox *result = palloc(sizeof(STBox));
  if (! inter_stbox_stbox(box1, box2, result))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/*****************************************************************************
 * Split functions
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_transf
 * @brief Return a spatiotemporal box split with respect to its space bounds
 * in four quadrants (2D) or eight octants (3D)
 * @details
 * The quadrants/octants are numbered as follows
 * @code
 *   (front)        (back if has Z dimension)
 * -------------   -------------
 * |  2  |  3  |   |  6  |  7  |
 * ------------- + -------------
 * |  0  |  1  |   |  4  |  5  |
 * -------------   -------------
 * @endcode
 * @param[in] bbox Spatiotemporal box
 * @param[out] count Number of elements in the output array
 * @csqlfn #Stbox_quad_split()
 */
STBox *
stbox_quad_split(const STBox *bbox, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL); 
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_STBOX, bbox->flags))
    return NULL;

  bool hasz = MEOS_FLAGS_GET_Z(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(bbox->flags);
  const Span *period = hast ? &bbox->period : NULL;
  *count = hasz ? 8 : 4;
  STBox *result = palloc(sizeof(STBox) * (*count));
  double deltax = (bbox->xmax - bbox->xmin) / 2.0;
  double deltay = (bbox->ymax - bbox->ymin) / 2.0;
  double deltaz = hasz ? (bbox->zmax - bbox->zmin) / 2.0 : 0.0;
  if (hasz)
  {
    /* Front */
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin, bbox->xmin + deltax,
      bbox->ymin, bbox->ymin + deltay, bbox->zmin, bbox->zmin + deltaz,
      period, &result[0]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin + deltax,
      bbox->xmax, bbox->ymin, bbox->ymin + deltay, bbox->zmin, bbox->zmin + deltaz,
      period, &result[1]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin, bbox->xmin + deltax,
      bbox->ymin + deltay, bbox->ymax, bbox->zmin, bbox->zmin + deltaz,
      period, &result[2]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin + deltax, bbox->xmax,
      bbox->ymin + deltay, bbox->ymax, bbox->zmin, bbox->zmin + deltaz,
      period, &result[3]);
    /* Back */
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin, bbox->xmin + deltax,
      bbox->ymin, bbox->ymin + deltay, bbox->zmin + deltaz, bbox->zmax,
      period, &result[4]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin + deltax,
      bbox->xmax, bbox->ymin, bbox->ymin + deltay, bbox->zmin + deltaz, bbox->zmax,
      period, &result[5]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin, bbox->xmin + deltax,
      bbox->ymin + deltay, bbox->ymax, bbox->zmin + deltaz, bbox->zmax,
      period, &result[6]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin + deltax, bbox->xmax,
      bbox->ymin + deltay, bbox->ymax, bbox->zmin + deltaz, bbox->zmax,
      period , &result[7]);
  }
  else
  {
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin, bbox->xmin + deltax,
      bbox->ymin, bbox->ymin + deltay, 0.0, 0.0, period, &result[0]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin + deltax,
      bbox->xmax, bbox->ymin, bbox->ymin + deltay, 0.0, 0.0, period, &result[1]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin, bbox->xmin + deltax,
      bbox->ymin + deltay, bbox->ymax, 0.0, 0.0, period, &result[2]);
    stbox_set(true, hasz, geodetic, bbox->srid, bbox->xmin + deltax, bbox->xmax,
      bbox->ymin + deltay, bbox->ymax, 0.0, 0.0, period , &result[3]);
  }
  return result;
}

/*****************************************************************************
 * Comparison functions for defining B-tree indexes
 *****************************************************************************/

/**
 * @ingroup meos_geo_box_comp
 * @brief Return true if the spatiotemporal boxes are equal
 * @param[in] box1,box2 Spatiotemporal boxes
 * @note The function #stbox_cmp is not used to increase efficiency
 * @csqlfn #Stbox_eq()
 */
bool
stbox_eq(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (box1->flags != box2->flags ||
      box1->xmin != box2->xmin || box1->ymin != box2->ymin ||
      box1->zmin != box2->zmin || box1->xmax != box2->xmax ||
      box1->ymax != box2->ymax || box1->zmax != box2->zmax ||
      box1->srid != box2->srid ||
      /* A box without a time dimension holds no period to compare */
      (MEOS_FLAGS_GET_T(box1->flags) &&
        ! span_eq(&box1->period, &box2->period)))
    return false;
  /* The two boxes are equal */
  return true;
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return true if the spatiotemporal boxes are different
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Stbox_ne()
 */
bool
stbox_ne(const STBox *box1, const STBox *box2)
{
  return ! stbox_eq(box1, box2);
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return -1, 0, or 1 depending on whether the first spatiotemporal
 * box is less than, equal to, or greater than the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @errval INT_MAX
 * @note The SRID is compared first, then the flags stating the dimensions
 * and whether the box is geodetic, then the time dimension, and finally the
 * space dimension, so that boxes of different dimensions are totally ordered
 * @csqlfn #Stbox_cmp()
 */
int
stbox_cmp(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, INT_MAX); VALIDATE_NOT_NULL(box2, INT_MAX);

  /* Compare the SRID */
  if (box1->srid < box2->srid)
    return -1;
  if (box1->srid > box2->srid)
    return 1;

  /* Compare the flags, so that the dimensions read below are those of both
   * boxes */
  if (box1->flags < box2->flags)
    return -1;
  if (box1->flags > box2->flags)
    return 1;

  bool hasx = MEOS_FLAGS_GET_X(box1->flags);
  bool hasz = MEOS_FLAGS_GET_Z(box1->flags);
  if (MEOS_FLAGS_GET_T(box1->flags))
  {
    int cmp = span_cmp(&box1->period, &box2->period);
    /* Compare the box minima */
    if (cmp != 0)
      return cmp;
  }
  if (hasx)
  {
    /* Compare the box minima */
    if (box1->xmin < box2->xmin)
      return -1;
    if (box1->xmin > box2->xmin)
      return 1;
    if (box1->ymin < box2->ymin)
      return -1;
    if (box1->ymin > box2->ymin)
      return 1;
    if (hasz)
    {
      if (box1->zmin < box2->zmin)
        return -1;
      if (box1->zmin > box2->zmin)
        return 1;
    }
    /* Compare the box maxima */
    if (box1->xmax < box2->xmax)
      return -1;
    if (box1->xmax > box2->xmax)
      return 1;
    if (box1->ymax < box2->ymax)
      return -1;
    if (box1->ymax > box2->ymax)
      return 1;
    if (hasz)
    {
      if (box1->zmax < box2->zmax)
        return -1;
      if (box1->zmax > box2->zmax)
        return 1;
    }
  }
  /* The two boxes are equal */
  return 0;
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return true if the first spatiotemporal box is less than the second
 * one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Stbox_lt()
 */
bool
stbox_lt(const STBox *box1, const STBox *box2)
{
  return stbox_cmp(box1, box2) < 0;
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return true if the first spatiotemporal box is less than or equal to
 * the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Stbox_le()
 */
bool
stbox_le(const STBox *box1, const STBox *box2)
{
  return stbox_cmp(box1, box2) <= 0;
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return true if the first spatiotemporal box is greater than or equal
 * to the second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Stbox_ge()
 */
bool
stbox_ge(const STBox *box1, const STBox *box2)
{
  return stbox_cmp(box1, box2) >= 0;
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return true if the first spatiotemporal box is greater than the
 * second one
 * @param[in] box1,box2 Spatiotemporal boxes
 * @csqlfn #Stbox_gt()
 */
bool
stbox_gt(const STBox *box1, const STBox *box2)
{
  return stbox_cmp(box1, box2) > 0;
}

/*****************************************************************************
 * Sort keys
 *****************************************************************************/

/**
 * @brief Return the number of bytes of the sort key of a spatiotemporal box
 * @param[in] box Spatiotemporal box
 */
size_t
stbox_sortkey_size(const STBox *box)
{
  size_t result = 2 * datum_sortkey_size(T_INT4);
  if (MEOS_FLAGS_GET_T(box->flags))
    result += span_sortkey_body_size(box->period.basetype);
  if (MEOS_FLAGS_GET_X(box->flags))
    result += (MEOS_FLAGS_GET_Z(box->flags) ? 6 : 4) *
      datum_sortkey_size(T_FLOAT8);
  return result;
}

/**
 * @brief Write the sort key of a spatiotemporal box
 * @details The fields are written in the order #stbox_cmp compares them: the
 * SRID, the flags, the bounds of the period when the box has a time
 * dimension, then the minima and the maxima of the coordinates the box
 * carries
 * @param[in] box Spatiotemporal box
 * @param[out] out Buffer of #stbox_sortkey_size bytes
 * @return The first byte after the key
 */
uint8_t *
stbox_sortkey_put(const STBox *box, uint8_t *out)
{
  size_t n = datum_sortkey_size(T_INT4);
  datum_sortkey_put(Int32GetDatum(box->srid), T_INT4, out);
  out += n;
  datum_sortkey_put(Int32GetDatum(box->flags), T_INT4, out);
  out += n;
  if (MEOS_FLAGS_GET_T(box->flags))
    out = span_sortkey_body(&box->period, out);
  if (MEOS_FLAGS_GET_X(box->flags))
  {
    bool hasz = MEOS_FLAGS_GET_Z(box->flags);
    double coords[6] = {box->xmin, box->ymin, box->zmin, box->xmax,
      box->ymax, box->zmax};
    size_t d = datum_sortkey_size(T_FLOAT8);
    for (int i = 0; i < 6; i++)
    {
      /* The z coordinates are read only when the box has a z dimension */
      if (! hasz && (i == 2 || i == 5))
        continue;
      datum_sortkey_put(Float8GetDatum(coords[i]), T_FLOAT8, out);
      out += d;
    }
  }
  return out;
}

/**
 * @ingroup meos_internal_geo_box_comp
 * @brief Return the sort key of a spatiotemporal box
 * @details The key is the SRID and the flags, written as integers, the bounds
 * of the period when the box has a time dimension, as #span_sortkey_intl
 * writes them, then the minima and the maxima of the coordinates the box
 * carries, so that comparing two keys byte by byte as unsigned values orders
 * the boxes as #stbox_cmp does and two boxes have the same key when
 * #stbox_eq holds
 * @param[in] bbox Spatiotemporal box
 * @param[out] size Number of bytes of the key
 * @see #stbox_sortkey
 */
uint8 *
stbox_sortkey_intl(const STBox *bbox, size_t *size)
{
  assert(bbox); assert(size);
  *size = stbox_sortkey_size(bbox);
  uint8_t *result = palloc(*size);
  stbox_sortkey_put(bbox, result);
  return result;
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return the sort key of a spatiotemporal box, the bytes whose unsigned
 * byte order is the order of #stbox_cmp and whose byte equality is #stbox_eq
 * @param[in] bbox Spatiotemporal box
 * @param[out] size Number of bytes of the key
 * @errval NULL
 */
uint8 *
stbox_sortkey(const STBox *bbox, size_t *size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(size, NULL);
  return stbox_sortkey_intl(bbox, size);
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_box_comp
 * @brief Return the 32-bit hash value of a spatiotemporal box
 * @param[in] bbox Spatiotemporal box
 * @errval UINT32_MAX
 * @sqlfn hash()
 * @csqlfn #Stbox_hash()
 */
uint32
stbox_hash(const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, UINT32_MAX);

  /* Determine the dimensions of the spatiotemporal box */
  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  bool hasz = MEOS_FLAGS_GET_Z(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);

  /* Merge hashes of period and remaining values */
  uint32 result = 0;
  if (hast)
    result = span_hash(&bbox->period);
  if (hasx)
  {
    result ^= float8_hash(bbox->xmin);
    result = pg_rotate_left32(result, 1);
    result ^= float8_hash(bbox->ymin);
    result = pg_rotate_left32(result, 1);
    if (hasz)
    {
      result ^= float8_hash(bbox->zmin);
      result = pg_rotate_left32(result, 1);
    }
    result ^= float8_hash(bbox->xmax);
    result = pg_rotate_left32(result, 1);
    result ^= float8_hash(bbox->ymax);
    result = pg_rotate_left32(result, 1);
    if (hasz)
    {
      result ^= float8_hash(bbox->zmax);
      result = pg_rotate_left32(result, 1);
    }
    result ^= hash_uint32(bbox->srid);
    result = pg_rotate_left32(result, 1);
  }
  result ^= hash_uint32((uint32) bbox->flags);
    result = pg_rotate_left32(result, 1);
  return result;
}

/**
 * @ingroup meos_geo_box_comp
 * @brief Return the 64-bit hash of a spatiotemporal box using a seed
 * @param[in] bbox Spatiotemporal box
 * @param[in] seed Seed
 * @errval UINT64_MAX
 * @csqlfn #Stbox_hash_extended()
 */
uint64
stbox_hash_extended(const STBox *bbox, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, UINT64_MAX);

  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  bool hasz = MEOS_FLAGS_GET_Z(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);

  /* Merge hashes of period and remaining values */
  uint64 result = 0;
  if (hast)
    result = span_hash_extended(&bbox->period, seed);
  if (hasx)
  {
    result ^= float8_hash_extended(bbox->xmin, seed);
    result = ROTATE_HIGH_AND_LOW_32BITS(result);
    result ^= float8_hash_extended(bbox->ymin, seed);
    result = ROTATE_HIGH_AND_LOW_32BITS(result);
    if (hasz)
    {
      result ^= float8_hash_extended(bbox->zmin, seed);
      result = ROTATE_HIGH_AND_LOW_32BITS(result);
    }
    result ^= float8_hash_extended(bbox->xmax, seed);
    result = ROTATE_HIGH_AND_LOW_32BITS(result);
    result ^= float8_hash_extended(bbox->ymax, seed);
    result = ROTATE_HIGH_AND_LOW_32BITS(result);
    if (hasz)
    {
      result ^= float8_hash_extended(bbox->zmax, seed);
      result = ROTATE_HIGH_AND_LOW_32BITS(result);
    }
    result ^= hash_uint32_extended(bbox->srid, seed);
    result = ROTATE_HIGH_AND_LOW_32BITS(result);
    result ^= hash_uint32_extended((uint32) bbox->flags, seed);
    result = ROTATE_HIGH_AND_LOW_32BITS(result);
  }

  return result;
}

/*****************************************************************************
 * Distance of a timestamptz span or span set and the time span of a
 * spatiotemporal box
 *****************************************************************************/

/**
 * @ingroup meos_temporal_dist
 * @brief Return the distance between a timestamptz span and the time span of
 * a spatiotemporal box, as #distance_tstzspan_tstzspan answers for two spans
 * @param[in] s Span
 * @param[in] bbox Spatiotemporal box
 * @errval NULL
 * @csqlfn #Distance_tstzspan_stbox(), #Distance_stbox_tstzspan()
 */
Interval *
distance_tstzspan_stbox(const Span *s, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL); VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_T(T_STBOX, bbox->flags))
    return NULL;
  return DatumGetIntervalP(distance_span_span(s, &bbox->period));
}

/**
 * @ingroup meos_temporal_dist
 * @brief Return the distance between a timestamptz span set and the time span
 * of a spatiotemporal box, the distance of the span bounding the span set, as
 * #distance_tstzspanset_tstzspan answers for a span
 * @param[in] ss Span set
 * @param[in] bbox Spatiotemporal box
 * @errval NULL
 * @csqlfn #Distance_tstzspanset_stbox(), #Distance_stbox_tstzspanset()
 */
Interval *
distance_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL); VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_T(T_STBOX, bbox->flags))
    return NULL;
  return DatumGetIntervalP(distance_spanset_span(ss, &bbox->period));
}

/*****************************************************************************/
