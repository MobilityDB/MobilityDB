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
 * @brief General functions for temporal points
 */

#include "geo/tspatial.h"

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/lifting.h"
#include "temporal/temporal.h"
#include "temporal/tinstant.h"
#include "temporal/tsequence.h"
#include "temporal/tsequenceset.h"
#include "temporal/type_inout.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/tgeo_spatialfuncs.h"
#if CBUFFER
  #include "cbuffer/cbuffer.h"
  #include "cbuffer/tcbuffer_boxops.h"
#endif 
#if NPOINT
  #include "npoint/tnpoint_boxops.h"
#endif 
#if POSE
  #include "pose/pose.h"
  #include "pose/posechain.h"
  #include "pose/tpose_boxops.h"
  #include "pose/tposechain_boxops.h"
#endif
#if RGEO
  #include "pose/pose.h"
  #include "rgeo/trgeo.h"
  #include "rgeo/trgeo_inst.h"
  #include "rgeo/trgeo_boxops.h"
#endif
#if H3
  #include <h3api.h>
  #include "h3/h3index.h"
  #include "h3/th3index_boxops.h"
#endif
#if POINTCLOUD
  #include "pointcloud/pcpoint.h"
  #include "pointcloud/pcpatch.h"
  #include "pointcloud/tpc_boxops.h"
#endif
#if QUADBIN
  #include <meos_quadbin.h>
  #include "quadbin/quadbin.h"
  #include "quadbin/tquadbin_boxops.h"
#endif
#if S2CELL
  #include <meos_s2cell.h>
  #include "s2cell/s2cell.h"
  #include "s2cell/ts2cell_boxops.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @brief Return the string representation of a base value
 * @errval NULL
 */
char *
spatialbase_as_text(Datum value, MeosType type, int maxdd)
{
  size_t size_out;
  assert(spatial_basetype(type)); assert(maxdd >= 0);

  switch (type)
  {
    case T_GEOMETRY:
    case T_GEOGRAPHY:
      return geo_as_text(DatumGetGserializedP(value), maxdd, &size_out);
#if CBUFFER
    case T_CBUFFER:
      return cbuffer_as_text(DatumGetCbufferP(value), maxdd, &size_out);
#endif
#if H3
    case T_H3INDEX:
      return h3index_out((H3Index) DatumGetInt64(value), &size_out);
#endif
#if NPOINT
    case T_NPOINT:
      return npoint_as_text(DatumGetNpointP(value), maxdd, &size_out);
#endif
#if POINTCLOUD
    case T_PCPOINT:
      return pcpoint_hex_out((const Pcpoint *) DatumGetPointer(value), maxdd,
        &size_out);
    case T_PCPATCH:
      return pcpatch_hex_out((const Pcpatch *) DatumGetPointer(value), maxdd,
        &size_out);
#endif
#if POSE
    case T_POSE:
      return pose_as_text(DatumGetPoseP(value), maxdd, &size_out);
    case T_POSECHAIN:
      return posechain_as_text(DatumGetPoseChainP(value), maxdd, &size_out);
#endif
#if QUADBIN
    case T_QUADBIN:
      return quadbin_index_to_string((Quadbin) DatumGetInt64(value), &size_out);
#endif
#if S2CELL
    case T_S2CELL:
      return s2cell_out((S2CellId) DatumGetInt64(value), &size_out);
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown output function in WKT format for type: %s",
        meostype_name(type));
      return NULL;
  }
}

/**
 * @brief Return the string representation of a base value
 * @errval NULL
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
spatialbase_as_ewkt(Datum value, MeosType type, int maxdd, size_t *size_out)
{
  assert(spatial_basetype(type)); assert(maxdd >= 0);
  /* Get the text representation of the value */
  char *base_str = spatialbase_as_text(value, type, maxdd);
  /* Get the SRID */
  char srid_str[18];
  srid_str[0] = '\0';
  int32_t srid = spatial_srid(value, type);
  size_t base_len = strlen(base_str);
  if (srid <= 0)
  {
    if (size_out)
      *size_out = base_len + 1;
    return base_str;
  }

  /* SRID_MAXIMUM is defined by PostGIS as 999999 */
  size_t srid_len = (size_t) snprintf(srid_str, sizeof(srid_str), "SRID=%d;",
    srid);
  char *result = palloc(srid_len + base_len + 1);
  memcpy(result, srid_str, srid_len);
  memcpy(result + srid_len, base_str, base_len + 1);
  pfree(base_str);
  if (size_out)
    *size_out = srid_len + base_len + 1;
  return result;
}

/*****************************************************************************/

/**
 * @brief Return the output representation of a spatial set given by a function
 * @param[in] s Spatial set
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] wkt_out Well-Known Text (WKT) function to print the set elements
 * without leading SRID string
 * @param[in] extended True when the leading SRID string is output
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
spatialset_out_fn(const Set *s, int maxdd, outfunc wkt_out, bool extended,
  size_t *size_out)
{
  assert(s); assert(spatialset_type(s->settype)); assert(maxdd >= 0);

  size_t set_size;
  char *set_str = set_out_fn(s, maxdd, wkt_out, &set_size);
  if (size_out)
    *size_out = set_size;
  if (! extended)
    return set_str;

  /* Get the SRID if extended */
  char srid_str[18];
  srid_str[0] = '\0';
  int32_t srid = spatialset_srid(s);
  if (srid <= 0)
    return set_str;

  /* SRID_MAXIMUM is defined by PostGIS as 999999 */
  size_t srid_len = (size_t) snprintf(srid_str, sizeof(srid_str), "SRID=%d;",
    srid);
  char *result = palloc(srid_len + set_size);
  memcpy(result, srid_str, srid_len);
  memcpy(result + srid_len, set_str, set_size);
  pfree(set_str);
  if (size_out)
    *size_out = srid_len + set_size;
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_set_inout
 * @brief Return the Well-Known Text (WKT) representation of a spatial set
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Spatialset_as_text()
 */
char *
spatialset_as_text(const Set *s, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_SPATIALSET(s, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return spatialset_out_fn(s, maxdd, &spatialbase_as_text, false, size_out);
}

/**
 * @ingroup meos_geo_set_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a geo set
 * @param[in] s Set
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Spatialset_as_ewkt()
 */
char *
spatialset_as_ewkt(const Set *s, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_SPATIALSET(s, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  /* The SRID will be output as prefix, the elements will output the SRID */
  return spatialset_out_fn(s, maxdd, &spatialbase_as_text, true, size_out);
}

/**
 * @ingroup meos_geo_set_inout
 * @brief Return the Extended Well-Known Binary (EWKB) representation of a spatial set
 * @details It is the WKB representation carrying the SRID, whatever the
 * variant states, as #set_as_wkb writes the variant it is given
 * @param[in] s Set
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Spatialset_as_ewkb()
 */
uint8 *
spatialset_as_ewkb(const Set *s, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_SPATIALSET(s, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(s), s->settype,
    variant | (uint8_t) WKB_EXTENDED, size_out);
}

/**
 * @ingroup meos_geo_set_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB) representation of a spatial set
 * @details It is the HexWKB representation carrying the SRID, whatever the
 * variant states, as #set_as_hexwkb writes the variant it is given
 * @param[in] s Set
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Spatialset_as_hexewkb()
 */
char *
spatialset_as_hexewkb(const Set *s, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_SPATIALSET(s, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(s), s->settype,
    variant | (uint8_t) (WKB_EXTENDED | WKB_HEX), size_out);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_inout
 * @brief Return the Well-Known Text (WKT) representation of a spatiotemporal
 * instant
 * @param[in] inst Temporal instant
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tspatialinst_as_text(const TInstant *inst, int maxdd, size_t *size_out)
{
  assert(inst);
  return tinstant_to_string(inst, maxdd, &spatialbase_as_text, size_out);
}

/**
 * @ingroup meos_internal_geo_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal
 * spatial sequence
 * @param[in] seq Temporal sequence
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tspatialseq_as_text(const TSequence *seq, int maxdd, size_t *size_out)
{
  assert(seq);
  return tsequence_to_string(seq, maxdd, false, &spatialbase_as_text, size_out);
}

/**
 * @ingroup meos_internal_geo_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal
 * spatial sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tspatialseqset_as_text(const TSequenceSet *ss, int maxdd, size_t *size_out)
{
  assert(ss);
  return tsequenceset_to_string(ss, maxdd, &spatialbase_as_text, size_out);
}

/**
 * @ingroup meos_geo_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal
 * spatial value
 * @param[in] temp Spatiotemporal value
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Tspatial_as_text()
 */
char *
tspatial_as_text(const Temporal *temp, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_TSPATIAL(temp, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

#if RGEO
  /* A temporal rigid geometry writes its reference geometry before its poses */
  if (temp->temptype == T_TRGEOMETRY)
    return trgeometry_wkt_out(temp, maxdd, false, size_out);
#endif /* RGEO */
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tspatialinst_as_text((TInstant *) temp, maxdd, size_out);
    case TSEQUENCE:
      return tspatialseq_as_text((TSequence *) temp, maxdd, size_out);
    default: /* TSEQUENCESET */
      return tspatialseqset_as_text((TSequenceSet *) temp, maxdd, size_out);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a
 * spatiotemporal value
 * @param[in] temp Spatiotemporal value
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Tspatial_as_ewkt()
 */
char *
tspatial_as_ewkt(const Temporal *temp, int maxdd, size_t *size_out)
{
  size_t part_size;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_TSPATIAL(temp, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

#if RGEO
  /* A temporal rigid geometry writes its reference geometry before its poses,
   * the SRID before both */
  if (temp->temptype == T_TRGEOMETRY)
    return trgeometry_wkt_out(temp, maxdd, true, size_out);
#endif /* RGEO */
  int32_t srid = tspatial_srid(temp);
  char str1[18];
  /* Determine whether an interpolation prefix must follow the SRID prefix */
  interpType interp = MEOS_FLAGS_GET_INTERP(temp->flags);
  bool interp_prefix = temptype_supports_linear(temp->temptype) && interp == STEP;
  if (srid > 0)
    /* SRID_MAXIMUM is defined by PostGIS as 999999 */
    snprintf(str1, sizeof(str1), "SRID=%d%c", srid, interp_prefix ? ',' : ';');
  else
    str1[0] = '\0';
  char *str2 = tspatial_as_text(temp, maxdd, &part_size);
  size_t len1 = strlen(str1);
  char *result = palloc(len1 + part_size);
  memcpy(result, str1, len1);
  memcpy(result + len1, str2, part_size);
  pfree(str2);
  *size_out = len1 + part_size;
  return result;
}

/**
 * @ingroup meos_geo_inout
 * @brief Return the Extended Well-Known Binary (EWKB) representation of a spatiotemporal value
 * @details It is the WKB representation carrying the SRID, whatever the
 * variant states, as #temporal_as_wkb writes the variant it is given
 * @param[in] temp Spatiotemporal value
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Tspatial_as_ewkb()
 */
uint8 *
tspatial_as_ewkb(const Temporal *temp, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(temp), temp->temptype,
    variant | (uint8_t) WKB_EXTENDED, size_out);
}

/**
 * @ingroup meos_geo_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB) representation of a spatiotemporal value
 * @details It is the HexWKB representation carrying the SRID, whatever the
 * variant states, as #temporal_as_hexwkb writes the variant it is given
 * @param[in] temp Spatiotemporal value
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Tspatial_as_hexewkb()
 */
char *
tspatial_as_hexewkb(const Temporal *temp, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(temp), temp->temptype,
    variant | (uint8_t) (WKB_EXTENDED | WKB_HEX), size_out);
}

/*****************************************************************************/

#if MEOS
#endif /* MEOS */

/**
 * @brief Return the (Extended) Well-Known Text (WKT or EWKT) representation
 * of an array of spatiotemporal values, each written by #tspatial_as_text or
 * #tspatial_as_ewkt
 * @param[in] temparr Array of spatiotemporal values
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] extended True when the output is in EWKT
 */
static char **
tspatialarr_wkt_out(const Temporal **temparr, int count, int maxdd,
  bool extended)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temparr, NULL);
  if (! ensure_positive(count) || ! ensure_not_negative(maxdd))
    return NULL;

  char **result = palloc(sizeof(char *) * count);
  size_t size_out;
  for (int i = 0; i < count; i++)
    result[i] = extended ? tspatial_as_ewkt(temparr[i], maxdd, &size_out) :
      tspatial_as_text(temparr[i], maxdd, &size_out);
  return result;
}

/**
 * @ingroup meos_geo_inout
 * @brief Return the Well-Known Text (WKT) representation of an array of
 * spatiotemporal values
 * @param[in] temparr Array of spatiotemporal values
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Spatialarr_as_text()
 */
char **
tspatialarr_as_text(const Temporal **temparr, int count, int maxdd)
{
  return tspatialarr_wkt_out(temparr, count, maxdd, false);
}

/**
 * @ingroup meos_geo_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of an
 * array of spatiotemporal values
 * @param[in] temparr Array of spatiotemporal values
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Spatialarr_as_ewkt()
 */
char **
tspatialarr_as_ewkt(const Temporal **temparr, int count, int maxdd)
{
  return tspatialarr_wkt_out(temparr, count, maxdd, true);
}

/**
 * @brief Return the (Extended) Well-Known Text (WKT or EWKT) representation
 * of an array of geometries/geographies, each written by #spatialbase_as_text
 * or #spatialbase_as_ewkt as a spatial base value: its WKT, which
 * #geo_as_text writes, prefixed in EWKT with its SRID when it states one
 * @param[in] geoarr Array of geometries/geographies
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] extended True when the output is in EWKT
 */
static char **
geoarr_wkt_out(const GSERIALIZED **geoarr, int count, int maxdd,
  bool extended)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geoarr, NULL);
  if (! ensure_positive(count) || ! ensure_not_negative(maxdd))
    return NULL;

  char **result = palloc(sizeof(char *) * count);
  for (int i = 0; i < count; i++)
  {
    MeosType type = FLAGS_GET_GEODETIC(geoarr[i]->gflags) ?
      T_GEOGRAPHY : T_GEOMETRY;
    Datum value = PointerGetDatum(geoarr[i]);
    result[i] = extended ?
      spatialbase_as_ewkt(value, type, maxdd, NULL) :
      spatialbase_as_text(value, type, maxdd);
  }
  return result;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the Well-Known Text (WKT) representation of an array of
 * geometries/geographies
 * @param[in] geoarr Array of geometries/geographies
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Spatialarr_as_text()
 */
char **
geoarr_as_text(const GSERIALIZED **geoarr, int count, int maxdd)
{
  return geoarr_wkt_out(geoarr, count, maxdd, false);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of an
 * array of geometries/geographies
 * @param[in] geoarr Array of geometries/geographies
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Spatialarr_as_ewkt()
 */
char **
geoarr_as_ewkt(const GSERIALIZED **geoarr, int count, int maxdd)
{
  return geoarr_wkt_out(geoarr, count, maxdd, true);
}

/*****************************************************************************
 * Box functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument the bounding box of a spatial set
 * @param[in] s Set
 * @param[out] result Spatiotemporal box
 */
void
spatialset_set_stbox(const Set *s, STBox *result)
{
  /* A spatial set carries an SRID; the box it is asked for here is the
   * separate property the catalog answers, which a point cloud set lacks */
  assert(s); assert(result); assert(type_bboxtype(s->settype) == T_STBOX);
  memset(result, 0, sizeof(STBox));
  memcpy(result, SET_BBOX_PTR(s), sizeof(STBox));
  return;
}

/**
 * @ingroup meos_internal_setspan_dist
 * @brief Return the distance between a spatial set and a value
 * @param[in] s Spatial set
 * @param[in] value Value
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @details A set answers the distance of the extent that bounds it, which for
 * a spatial set is its spatiotemporal box where for a span set it is its
 * bounding span: the gaps between the elements are not boundaries of the set.
 * @errval -1.0
 */
Datum
distance_spatialset_value(const Set *s, Datum value, bool spheroid)
{
  assert(s); assert(type_bboxtype(s->settype) == T_STBOX);
  STBox box1, box2;
  spatialset_set_stbox(s, &box1);
  /* A value with no box, an empty geometry, has no distance */
  if (! spatial_set_stbox(value, s->basetype, &box2))
    return Float8GetDatum(-1.0);
  return Float8GetDatum(nad_stbox_stbox(&box1, &box2, spheroid));
}

/**
 * @ingroup meos_internal_setspan_dist
 * @brief Return the distance between two spatial sets
 * @param[in] s1,s2 Spatial sets
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @details Each set answers for the extent that bounds it, as above.
 * @errval -1.0
 */
Datum
distance_spatialset_spatialset(const Set *s1, const Set *s2, bool spheroid)
{
  assert(s1); assert(s2); assert(s1->settype == s2->settype);
  assert(type_bboxtype(s1->settype) == T_STBOX);
  STBox box1, box2;
  spatialset_set_stbox(s1, &box1);
  spatialset_set_stbox(s2, &box2);
  return Float8GetDatum(nad_stbox_stbox(&box1, &box2, spheroid));
}

/**
 * @ingroup meos_geo_set_dist
 * @brief Return the distance between a geo set and a geometry/geography,
 * as #distance_set_float does for a float set
 * @param[in] s Set
 * @param[in] gs Geometry/geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only, as in #stbox_area
 * @errval -1.0
 * @csqlfn #Distance_geoset_geo(), #Distance_geo_geoset()
 */
double
distance_set_geo(const Set *s, const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geoset_geo(s, gs))
    return -1.0;
  return DatumGetFloat8(distance_spatialset_value(s, PointerGetDatum(gs),
    spheroid));
}

/**
 * @ingroup meos_geo_set_dist
 * @brief Return the distance between two geo sets, as
 * #distance_floatset_floatset does for two float sets
 * @param[in] s1,s2 Sets
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only, as in #stbox_area
 * @errval -1.0
 * @csqlfn #Distance_geoset_geoset()
 */
double
distance_geoset_geoset(const Set *s1, const Set *s2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_GEOSET(s1, -1.0); VALIDATE_GEOSET(s2, -1.0);
  if (! ensure_valid_set_set(s1, s2) ||
      ! ensure_same_srid(spatialset_srid(s1), spatialset_srid(s2)))
    return -1.0;
  return DatumGetFloat8(distance_spatialset_spatialset(s1, s2, spheroid));
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_box_conversion
 * @brief Convert a spatiotemporal set into a spatiotemporal box
 * @param[in] s Set
 * @csqlfn #Spatialset_to_stbox()
 */
STBox *
spatialset_to_stbox(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_SPATIALSET(s, NULL);
  STBox *result = palloc(sizeof(STBox));
  spatialset_set_stbox(s, result);
  return result;
}

/**
 * @brief Return a geometry or geography as the one of the two asked for,
 * freeing the input when it is converted
 */
static GSERIALIZED *
geo_convert_free(GSERIALIZED *gs, bool geodetic)
{
  if (! gs || (bool) FLAGS_GET_GEODETIC(gs->gflags) == geodetic)
    return gs;
  GSERIALIZED *result = geodetic ? geom_to_geog(gs) : geog_to_geom(gs);
  pfree(gs);
  return result;
}

/**
 * @brief Return the geometry or the geography a value of a spatial set
 * converts to, as the conversion of its base type answers it
 * @param[in] value Value
 * @param[in] basetype Base type of the set
 * @param[in] geodetic True for a geography, false for a geometry
 */
static GSERIALIZED *
spatialbase_to_geo(Datum value, MeosType basetype, bool geodetic)
{
  switch (basetype)
  {
    case T_GEOMETRY:
      return geodetic ? geom_to_geog(DatumGetGserializedP(value)) :
        geo_copy(DatumGetGserializedP(value));
    case T_GEOGRAPHY:
      return geodetic ? geo_copy(DatumGetGserializedP(value)) :
        geog_to_geom(DatumGetGserializedP(value));
#if CBUFFER
    case T_CBUFFER:
      return geodetic ? cbuffer_to_geog(DatumGetCbufferP(value)) :
        cbuffer_to_geom(DatumGetCbufferP(value));
#endif
#if NPOINT
    case T_NPOINT:
      return geodetic ? npoint_to_geog(DatumGetNpointP(value)) :
        npoint_to_geompoint(DatumGetNpointP(value));
#endif
#if POINTCLOUD
    case T_PCPOINT:
      return geo_convert_free(
        pcpoint_to_geompoint((const Pcpoint *) DatumGetPointer(value)),
        geodetic);
    case T_PCPATCH:
      return geodetic ?
        pcpatch_to_geog((const Pcpatch *) DatumGetPointer(value)) :
        pcpatch_to_geom((const Pcpatch *) DatumGetPointer(value));
#endif
#if POSE
    case T_POSE:
      return geodetic ? pose_to_geog(DatumGetPoseP(value)) :
        pose_to_point(DatumGetPoseP(value));
    case T_POSECHAIN:
      return geodetic ? posechain_to_geog(DatumGetPoseChainP(value)) :
        posechain_to_point(DatumGetPoseChainP(value));
#endif
#if H3
    case T_H3INDEX:
      return geo_convert_free(h3index_cell_to_boundary(DatumGetH3Index(value)),
        geodetic);
#endif
#if QUADBIN
    case T_QUADBIN:
      return geo_convert_free(quadbin_cell_to_geom(DatumGetQuadbin(value)),
        geodetic);
#endif
#if S2CELL
    case T_S2CELL:
      return geo_convert_free(s2cell_cell_to_geog(DatumGetS2Cell(value)),
        geodetic);
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "The values of a set of type %s do not convert to a geometry",
        meostype_name(basetype_settype(basetype)));
      return NULL;
  }
}

/**
 * @brief Return the collection of the geometries or geographies the values of
 * a spatial set convert to
 */
static GSERIALIZED *
spatialset_collect(const Set *s, bool geodetic)
{
  GSERIALIZED **gsarr = palloc(sizeof(GSERIALIZED *) * s->count);
  for (int i = 0; i < s->count; i++)
  {
    gsarr[i] = spatialbase_to_geo(SET_VAL_N(s, i), s->basetype, geodetic);
    /* A value that is not converted fails the conversion */
    if (! gsarr[i])
    {
      pfree_array((void **) gsarr, i);
      return NULL;
    }
  }
  GSERIALIZED *result = geo_collect_garray(gsarr, s->count);
  pfree_array((void **) gsarr, s->count);
  return result;
}

/**
 * @ingroup meos_geo_set_conversion
 * @brief Convert a geo set into the collection of its values
 * @details The collection is the one #geo_collect_garray builds, whose type
 * follows from the types of the values alone, as PostGIS @p ST_Collect builds
 * it, so a set of points, a set of one point included, answers a multipoint
 * @param[in] s Set
 * @csqlfn #Geoset_to_geo()
 */
GSERIALIZED *
geoset_to_geo(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_GEOSET(s, NULL);
  return spatialset_collect(s, s->basetype == T_GEOGRAPHY);
}

/**
 * @ingroup meos_geo_set_conversion
 * @brief Convert a spatial set into the geometry collecting its values
 * @details Each value converts as its base type does and the collection is the
 * one #geoset_to_geo builds, so a set of poses answers a multipoint and a set
 * of circular buffers the collection of their circles. A cell converts to its
 * polygon
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Spatialset_to_geom()
 */
GSERIALIZED *
spatialset_to_geom(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_SPATIALSET(s, NULL);
  return spatialset_collect(s, false);
}

/**
 * @ingroup meos_geo_set_conversion
 * @brief Convert a spatial set into the geography collecting its values
 * @details Each value converts as its base type does, as #spatialset_to_geom
 * states for a geometry
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Spatialset_to_geog()
 */
GSERIALIZED *
spatialset_to_geog(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_SPATIALSET(s, NULL);
  return spatialset_collect(s, true);
}

/**
 * @ingroup meos_internal_geo_conversion
 * @brief Return the geometry or the geography collecting the shape of a
 * temporal spatial value at each of its instants, whose M coordinate is the
 * time of the instant as #timestamptz_to_measure states it
 * @details The value at each instant converts as its base type does
 * (#spatialbase_to_geo). The result has one shape per instant, in their order.
 * A value of a single instant answers its shape alone
 * @param[in] temp Temporal spatial value
 * @errval NULL
 */
GSERIALIZED *
tspatial_to_geomeas_intl(const Temporal *temp)
{
  assert(temp); assert(tspatial_type(temp->temptype));
  MeosType basetype = temptype_basetype(temp->temptype);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(temp->flags);
  int count;
  const TInstant **insts = temporal_insts_p(temp, &count);
  GSERIALIZED **gsarr = palloc(sizeof(GSERIALIZED *) * count);
  for (int i = 0; i < count; i++)
  {
    GSERIALIZED *gs = spatialbase_to_geo(tinstant_value_p(insts[i]), basetype,
      geodetic);
    /* A value that is not converted fails the conversion */
    if (! gs)
    {
      pfree_array((void **) gsarr, i);
      pfree(insts);
      return NULL;
    }
    gsarr[i] = geo_force_measure_intl(gs,
      timestamptz_to_measure(insts[i]->t));
    pfree(gs);
  }
  pfree(insts);
  GSERIALIZED *result = geoarr_collect(gsarr, count);
  pfree_array((void **) gsarr, count);
  return result;
}

/**
 * @ingroup meos_geo_set_conversion
 * @brief Convert a geometry set into a geography set
 * @details Each value converts through #geom_to_geog, as every spatial type does
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Geomset_to_geogset()
 */
Set *
geomset_to_geogset(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_GEOMSET(s, NULL);
  GSERIALIZED **values = palloc(sizeof(GSERIALIZED *) * s->count);
  int count = 0;
  for (int i = 0; i < s->count; i++)
  {
    values[count] = geom_to_geog(DatumGetGserializedP(SET_VAL_N(s, i)));
    if (! values[count])
      break;
    count++;
  }
  Set *result = (count == s->count) ? geoset_make(values, count) : NULL;
  for (int i = 0; i < count; i++)
    pfree(values[i]);
  pfree(values);
  return result;
}

/**
 * @ingroup meos_geo_set_conversion
 * @brief Convert a geography set into a geometry set
 * @details Each value converts through #geog_to_geom, as every spatial type does
 * @param[in] s Set
 * @errval NULL
 * @csqlfn #Geogset_to_geomset()
 */
Set *
geogset_to_geomset(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_GEOGSET(s, NULL);
  GSERIALIZED **values = palloc(sizeof(GSERIALIZED *) * s->count);
  int count = 0;
  for (int i = 0; i < s->count; i++)
  {
    values[count] = geog_to_geom(DatumGetGserializedP(SET_VAL_N(s, i)));
    if (! values[count])
      break;
    count++;
  }
  Set *result = (count == s->count) ? geoset_make(values, count) : NULL;
  for (int i = 0; i < count; i++)
    pfree(values[i]);
  pfree(values);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_box
 * @brief Return in the last argument the spatiotemporal box of a temporal
 * spatial value
 * @param[in] temp Spatiotemporal value
 * @param[out] result Spatiotemporal box
 */
void
tspatial_set_stbox(const Temporal *temp, STBox *result)
{
  assert(temp); assert(result); assert(tspatial_type(temp->temptype));
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      if (tgeo_type_all(temp->temptype))
        tgeoinst_set_stbox((TInstant *) temp, result);
#if CBUFFER
      else if (temp->temptype == T_TCBUFFER)
        tcbufferinst_set_stbox((TInstant *) temp, result);
#endif
#if H3
      else if (temp->temptype == T_TH3INDEX)
        th3indexinst_set_stbox((TInstant *) temp, result);
#endif
#if NPOINT
      else if (temp->temptype == T_TNPOINT)
        tnpointinst_set_stbox((TInstant *) temp, result);
#endif
#if POSE
      else if (temp->temptype == T_TPOSE)
        tposeinst_set_stbox((TInstant *) temp, result);
      else if (temp->temptype == T_TPOSECHAIN)
        tposechaininst_set_stbox((TInstant *) temp, result);
#endif
#if QUADBIN
      else if (temp->temptype == T_TQUADBIN)
        tquadbininst_set_stbox((TInstant *) temp, result);
#endif
#if S2CELL
      else if (temp->temptype == T_TS2CELL)
        ts2cellinst_set_stbox((TInstant *) temp, result);
#endif
#if RGEO
      else if (temp->temptype == T_TRGEOMETRY)
        trgeoinst_set_stbox(trgeoinst_geom_p((TInstant *) temp),
          (TInstant *) temp, result);
#endif
#if POINTCLOUD
      /* The box of a point cloud keeps the bounds of the spatiotemporal box
       * and adds the schema identifier, which the spatiotemporal box drops */
      else if (temp->temptype == T_TPCPOINT || temp->temptype == T_TPCPATCH)
      {
        TPCBox box;
        tpointcloudinst_set_tpcbox((TInstant *) temp, &box);
        tpcbox_set_stbox(&box, result);
      }
#endif
      else
        meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
          "Unknown spatiotemporal type: %s", meostype_name(temp->temptype));
      break;
    case TSEQUENCE:
      tspatialseq_set_stbox((TSequence *) temp, result);
      break;
    default: /* TSEQUENCESET */
      tspatialseqset_set_stbox((TSequenceSet *) temp, result);
  }
  return;
}

/**
 * @ingroup meos_geo_conversion
 * @brief Convert a spatiotemporal value into a spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @csqlfn #Tspatial_to_stbox()
 */
STBox *
tspatial_to_stbox(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL);
  STBox *result = palloc(sizeof(STBox));
  tspatial_set_stbox(temp, result);
  return result;
}

/*****************************************************************************/
