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
 * @brief Input of temporal types in WKT, MF-JSON, WKB, EWKB, and HexWKB
 * representation
 */

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include "utils/timestamp.h"
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/doublen.h"
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/tcellindex.h"
#include "temporal/tbox.h"
#include "temporal/temporal.h"
#include "temporal/type_inout.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"
#include "geo/stbox.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/meos_transform.h"
#if CBUFFER
  #include "cbuffer/cbuffer.h"
#endif
#if H3
  #include <h3api.h>
  #include "h3/h3index.h"
#endif
#if JSON
#include <meos_json.h>
  #include <utils/jsonb.h>
#endif
#if NPOINT
  #include "npoint/tnpoint.h"
  #include "npoint/tnpoint_parser.h"
#endif
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/meos_schema_hook.h"
  #include "pointcloud/pcpoint.h"
  #include "pointcloud/pcpatch.h"
  #include "pointcloud/tpcbox.h"
#endif
#if POSE
  #include <meos_pose.h>
  #include "pose/pose.h"
  #include "pose/posechain.h"
#endif
#if QUADBIN
  #include <meos_quadbin.h>
  #include "quadbin/quadbin.h"
#endif
#if RASTER
  #include <meos_raster.h>
#endif
#if S2CELL
  #include <meos_s2cell.h>
  #include "s2cell/s2cell.h"
#endif
#if RGEO
  #include <meos_rgeo.h>
  #include "rgeo/trgeo.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>
#include <pg_int.h>

/*****************************************************************************/

extern LWGEOM *parse_geojson(json_object *geojson, int *hasz);

/*****************************************************************************
 * Input of base types
 *****************************************************************************/

/**
 * @brief Return a base value from its string representation
 * @param[in] str String
 * @param[in] basetype Base type of the value
 * @param[in] end True when the string must end where the value ends, which
 * the types parsing a value out of a larger string read
 * @param[out] result Value read
 * @errval false
 */
bool
#if CBUFFER || NPOINT || POSE
basetype_in(const char *str, MeosType basetype, bool end, Datum *result)
#else
basetype_in(const char *str, MeosType basetype, bool end UNUSED, Datum *result)
#endif
{
  assert(meos_basetype(basetype));
  switch (basetype)
  {
    case T_TIMESTAMPTZ:
    {
      /* A failed parse is told by the error number, as for T_BOOL, and the
       * value read must be finite, since a set, a span and a temporal value
       * hold finite timestamps only */
      int last_errno = meos_errno_reset();
      TimestampTz t = pg_timestamptz_in((char *) str, -1);
      if (meos_errno())
        return false;
      meos_errno_restore(last_errno);
      if (! ensure_finite_timestamptz(t))
        return false;
      *result = TimestampTzGetDatum(t);
      return true;
    }
    case T_DATE:
    {
      int last_errno = meos_errno_reset();
      DateADT d = pg_date_in((char *) str);
      if (meos_errno())
        return false;
      meos_errno_restore(last_errno);
      if (! ensure_finite_date(d))
        return false;
      *result = DateADTGetDatum(d);
      return true;
    }
    case T_BOOL:
    {
      /* A failed parse is told by the error number, which #meos_errno_reset
       * clears first, as for T_INT4 */
      int last_errno = meos_errno_reset();
      bool b = bool_in(str);
      if (meos_errno())
        return false;
      meos_errno_restore(last_errno);
      *result = BoolGetDatum(b);
      return true;
    }
    case T_INT4:
    {
      /* The type maximum is a value of the domain, so a failed parse is
       * told by the error number, which #meos_errno_reset clears first */
      int last_errno = meos_errno_reset();
      int i = int32_in(str);
      if (meos_errno())
        return false;
      meos_errno_restore(last_errno);
      *result = Int32GetDatum(i);
      return true;
    }
    case T_INT8:
    {
      int last_errno = meos_errno_reset();
      int64 i = int64_in(str);
      if (meos_errno())
        return false;
      meos_errno_restore(last_errno);
      *result = Int64GetDatum(i);
      return true;
    }
    case T_FLOAT8:
    {
      /* The largest double is a value of the domain, as the type maximum of
       * an integer is, so a failed parse is told by the error number */
      int last_errno = meos_errno_reset();
      double d = float8_in(str);
      if (meos_errno() || ! ensure_finite(d))
        return false;
      meos_errno_restore(last_errno);
      *result = Float8GetDatum(d);
      return true;
    }
    case T_TEXT:
    {
      text *txt = cstring_to_text(str);
      if (! txt)
        return false;
      *result = PointerGetDatum(txt);
      return true;
    }
    case T_GEOMETRY:
    {
      GSERIALIZED *gs = geom_in(str, -1);
      if (! gs)
        return false;
      *result = PointerGetDatum(gs);
      return true;
    }
    case T_GEOGRAPHY:
    {
      GSERIALIZED *gs = geog_in(str, -1);
      if (! gs)
        return false;
      *result = PointerGetDatum(gs);
      return true;
    }
#if CBUFFER
    case T_CBUFFER:
    {
      Cbuffer *cb = cbuffer_parse(&str, end);
      if (! cb)
        return false;
      *result = PointerGetDatum(cb);
      return true;
    }
#endif
#if H3
    case T_H3INDEX:
    {
      /* A failed parse is told by the error number, which #meos_errno_reset
       * clears first, as for T_INT4 */
      int last_errno = meos_errno_reset();
      H3Index cell = h3index_in(str);
      if (meos_errno())
        return false;
      meos_errno_restore(last_errno);
      *result = Int64GetDatum((int64) cell);
      return true;
    }
#endif
#if JSON
    case T_JSONB:
    {
      Jsonb *jb = pg_jsonb_in(str);
      if (! jb)
        return false;
      *result = PointerGetDatum(jb);
      return true;
    }
#endif /* JSON */
#if NPOINT
    case T_NPOINT:
    {
      Npoint *np = npoint_parse(&str, end);
      if (! np)
        return false;
      *result = PointerGetDatum(np);
      return true;
    }
#endif
#if POINTCLOUD
    case T_PCPOINT:
    {
      Pcpoint *pt = pcpoint_parse(&str, end);
      if (! pt)
        return false;
      *result = PointerGetDatum(pt);
      return true;
    }
    case T_PCPATCH:
    {
      Pcpatch *pa = pcpatch_parse(&str, end);
      if (! pa)
        return false;
      *result = PointerGetDatum(pa);
      return true;
    }
#endif
#if POSE
    case T_POSE:
    {
      Pose *pose = pose_parse(&str, end);
      if (! pose)
        return false;
      *result = PointerGetDatum(pose);
      return true;
    }
    case T_POSECHAIN:
    {
      PoseChain *pc = posechain_parse(&str, end);
      if (! pc)
        return false;
      *result = PointerGetDatum(pc);
      return true;
    }
#endif
#if QUADBIN
    case T_QUADBIN:
    {
      Quadbin cell = quadbin_parse(str);
      if (cell == (Quadbin) 0)
        return false;
      *result = Int64GetDatum((int64) cell);
      return true;
    }
#endif
#if S2CELL
    case T_S2CELL:
    {
      S2CellId cell = s2cell_parse(str);
      if (cell == (S2CellId) 0)
        return false;
      *result = Int64GetDatum((int64) cell);
      return true;
    }
#endif
#if RASTER
    case T_RAQUET:
    {
      Raquet *rq = raquet_in(str);
      if (! rq)
        return false;
      *result = PointerGetDatum(rq);
      return true;
    }
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown input function for type: %s", meostype_name(basetype));
      return false;
  }
}

/*****************************************************************************
 * Input in MF-JSON representation
 *****************************************************************************/

/**
 * @brief Return the JSON member corresponding to the name
 * @note Function taken from PostGIS file lwin_geojson.c
 */
static json_object *
findMemberByName(json_object *poObj, const char *pszName)
{
  json_object *poTmp = poObj;

  if (pszName == NULL || poObj == NULL)
    return NULL;

  if (json_object_get_object(poTmp))
  {
    if (! json_object_get_object(poTmp)->head)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT, "Invalid MFJSON string");
      return NULL;
    }
    for (const struct lh_entry *entry = json_object_get_object(poTmp)->head;
        entry; entry = entry->next)
    {
      if (pg_strcasecmp((const char *) entry->k, pszName) == 0)
        return (json_object *) entry->v;
    }
  }
  return NULL;
}

/**
 * @brief Return a single point from its MF-JSON coordinates
 * @details In this case the coordinate array is a single array of cordinations
 * such as `"coordinates":[1,1]`.
 */
static Datum
parse_mfjson_coord(json_object *poObj, int32_t srid, bool geodetic)
{
  if (json_type_array != json_object_get_type(poObj))
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of the 'coordinates' array in MFJSON string");
    return 0;
  }
  int ncoord = (int) json_object_array_length(poObj);
  if (ncoord < 2)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Too few elements in 'coordinates' values in MFJSON string");
    return 0;
  }
  if (ncoord > 3)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Too many elements in 'coordinates' values in MFJSON string");
    return 0;
  }

  double x, y;
  json_object *poObjCoord = NULL;

  /* Read X coordinate */
  poObjCoord = json_object_array_get_idx(poObj, 0);
  x = json_object_get_double(poObjCoord);

  /* Read Y coordinate */
  poObjCoord = json_object_array_get_idx(poObj, 1);
  y = json_object_get_double(poObjCoord);

  LWPOINT *point;
  if (ncoord == 3)
  {
    /* Read Z coordinate */
    poObjCoord = json_object_array_get_idx(poObj, 2);
    double z = json_object_get_double(poObjCoord);
    point = lwpoint_make3dz(srid, x, y, z);
  }
  else
    point = lwpoint_make2d(srid, x, y);
  FLAGS_SET_GEODETIC(point->flags, geodetic);

  Datum result = PointerGetDatum(geo_serialize((LWGEOM *) point));
  lwpoint_free(point);
  return result;
}

/**
 * @brief Return an array of values from its MF-JSON representation
 */
static Datum *
parse_mfjson_values(json_object *mfjson, MeosType temptype, int *count)
{
  json_object *mfjsonTmp = mfjson;
  json_object *jvalues = NULL;
  jvalues = findMemberByName(mfjsonTmp, "values");
  if (jvalues == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'values' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(jvalues) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'values' array in MFJSON string");
    return NULL;
  }
  int nvalues = (int) json_object_array_length(jvalues);
  if (nvalues < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'values' array in MFJSON string");
    return NULL;
  }
  Datum *values = palloc(sizeof(Datum) * nvalues);
  for (int i = 0; i < nvalues; ++i)
  {
    json_object *jvalue = NULL;
    jvalue = json_object_array_get_idx(jvalues, i);
    switch (temptype)
    {
      case T_TBOOL:
        if (json_object_get_type(jvalue) != json_type_boolean)
        {
          meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
            "Invalid boolean value in 'values' array in MFJSON string");
          return NULL;
        }
        values[i] = BoolGetDatum(json_object_get_boolean(jvalue));
        break;
      case T_TINT:
        if (json_object_get_type(jvalue) != json_type_int)
        {
          meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
            "Invalid integer value in 'values' array in MFJSON string");
          return NULL;
        }
        values[i] = Int32GetDatum(json_object_get_int(jvalue));
        break;
      case T_TBIGINT:
        if (json_object_get_type(jvalue) != json_type_int)
        {
          meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
            "Invalid integer value in 'values' array in MFJSON string");
          return NULL;
        }
        values[i] = Int64GetDatum(json_object_get_int64(jvalue));
        break;
#if H3
      case T_TH3INDEX:
#endif
#if QUADBIN
      case T_TQUADBIN:
#endif
#if S2CELL
      case T_TS2CELL:
#endif
#if H3 || QUADBIN || S2CELL
        /* A cell is written as its text form in a JSON string and read by
         * the text input of its type; an integer is read as the cell it
         * encodes, since not every integer is a value of a cell-index type */
        if (json_object_get_type(jvalue) == json_type_string)
        {
          if (! basetype_in(json_object_get_string(jvalue),
                temptype_basetype(temptype), true, &values[i]))
            return NULL;
        }
        else if (json_object_get_type(jvalue) == json_type_int)
        {
          values[i] = Int64GetDatum(json_object_get_int64(jvalue));
          if (! ensure_valid_cell(values[i], temptype))
            return NULL;
        }
        else
        {
          meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
            "Invalid cell value in 'values' array in MFJSON string");
          return NULL;
        }
        break;
#endif /* H3 || QUADBIN || S2CELL */
      case T_TFLOAT:
        values[i] = Float8GetDatum(json_object_get_double(jvalue));
        break;
      case T_TTEXT:
        if (json_object_get_type(jvalue) != json_type_string)
        {
          meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
            "Invalid string value in 'values' array in MFJSON string");
          return NULL;
        }
        values[i] = PointerGetDatum(cstring_to_text(
          json_object_get_string(jvalue)));
        break;
#if JSON
      case T_TJSONB:
      {
        /* Accept any JSON value for temporal-JSONB */
        const char *jstr = json_object_to_json_string(jvalue);
        Jsonb *jb = pg_jsonb_in(jstr);
        if (! jb)
        {
          meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
            "Invalid JSON value in 'values' array in MFJSON string");
          return NULL;
        }
        values[i] = PointerGetDatum(jb);
        break;
      }
#endif /* JSON */
      default: /* Error! */
        meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
          "Unknown temporal type in MFJSON string: %s",
          meostype_name(temptype));
        return NULL;
    }
  }
  *count = nvalues;
  return values;
}

/* TODO MAKE POSSIBLE TO CALL THIS FUNCTION */
/**
 * @brief Return an array of points from its MF-JSON coordinates
 * @details In this case the coordinate array is an array of arrays of
 * cordinates such as `"values":[1.5,2.5]`.
 */
static Datum *
parse_mfjson_points(json_object *mfjson, int32_t srid, bool geodetic, int *count)
{
  json_object *mfjsonTmp = mfjson;
  json_object *coordinates = NULL;
  coordinates = findMemberByName(mfjsonTmp, "coordinates");
  if (coordinates == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'coordinates' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(coordinates) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'coordinates' array in MFJSON string");
    return NULL;
  }

  int npoints = (int) json_object_array_length(coordinates);
  if (npoints < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'coordinates' array in MFJSON string");
    return NULL;
  }

  Datum *values = palloc(sizeof(Datum) * npoints);
  for (int i = 0; i < npoints; ++i)
  {
    json_object *coords = json_object_array_get_idx(coordinates, i);
    values[i] = parse_mfjson_coord(coords, srid, geodetic);
    /* A value its constructor refuses, such as one holding a NaN, ends the
     * parse, as in #parse_mfjson_pcpoints */
    if (! values[i])
    {
      pfree_array((void **) values, i);
      return NULL;
    }
  }
  *count = npoints;
  return values;
}

/**
 * @brief Return an array of geometries/geographies from their MF-JSON
 * representation
 */
static Datum *
parse_mfjson_geos(json_object *mfjson, int32_t srid, bool geodetic, int *count)
{
  json_object *mfjsonTmp = mfjson;
  json_object *values_json = NULL;
  values_json = findMemberByName(mfjsonTmp, "values");
  if (values_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'values' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(values_json) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'values' array in MFJSON string");
    return NULL;
  }

  int ngeos = (int) json_object_array_length(values_json);
  if (ngeos < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'values' array in MFJSON string");
    return NULL;
  }

  Datum *values = palloc(sizeof(Datum) * ngeos);
  for (int i = 0; i < ngeos; ++i)
  {
    json_object *geo_json = json_object_array_get_idx(values_json, i);
    int hasz = LW_FALSE;
    LWGEOM *geo = parse_geojson(geo_json, &hasz);
    if (! geo)
    {
      pfree(values);
      return NULL;
    }
    if (! hasz)
    {
      LWGEOM *tmp = lwgeom_force_2d(geo);
      lwgeom_free(geo);
      geo = tmp;
    }
    lwgeom_add_bbox(geo);
    lwgeom_set_srid(geo, srid);
    lwgeom_set_geodetic(geo, geodetic);
    values[i] = PointerGetDatum(geo_serialize(geo));
    lwgeom_free(geo);
  }
  *count = ngeos;
  return values;
}

#if CBUFFER
/**
 * @brief Return a circular buffer from its MF-JSON representation
 * @details A circular buffer value is a JSON object with a `point` member
 * (a planar 2D `[x, y]` coordinate array, as for a temporal point) and a
 * numeric `radius` member, e.g. `{"point":[1,2],"radius":3}`. The member
 * names mirror the @p point and @p radius accessors. Circular buffers are
 * always planar 2D, so there is no Z/geodetic handling as for poses.
 */
static Cbuffer *
parse_mfjson_cbuffer(json_object *mfjson, int32_t srid)
{
  assert(mfjson);
  json_object *point = findMemberByName(mfjson, "point");
  if (point == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'point' in MFJSON string");
    return NULL;
  }
  json_object *radius = findMemberByName(mfjson, "radius");
  if (radius == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'radius' in MFJSON string");
    return NULL;
  }
  Datum ptdatum = parse_mfjson_coord(point, srid, false);
  if (! ptdatum)
    return NULL;
  GSERIALIZED *gs = DatumGetGserializedP(ptdatum);
  Cbuffer *result = cbuffer_make(gs, json_object_get_double(radius));
  pfree(gs);
  return result;
}

/**
 * @brief Return an array of circular buffers from its MF-JSON values
 */
static Datum *
parse_mfjson_cbuffers(json_object *mfjson, int32_t srid, int *count)
{
  json_object *mfjsonTmp = mfjson;
  json_object *values_json = findMemberByName(mfjsonTmp, "values");
  if (values_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'values' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(values_json) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'values' array in MFJSON string");
    return NULL;
  }
  int nvalues = (int) json_object_array_length(values_json);
  if (nvalues < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'values' array in MFJSON string");
    return NULL;
  }
  Datum *values = palloc(sizeof(Datum) * nvalues);
  for (int i = 0; i < nvalues; ++i)
  {
    json_object *cb = json_object_array_get_idx(values_json, i);
    values[i] = PointerGetDatum(parse_mfjson_cbuffer(cb, srid));
    /* A value its constructor refuses, such as one holding a NaN, ends the
     * parse, as in #parse_mfjson_pcpoints */
    if (! values[i])
    {
      pfree_array((void **) values, i);
      return NULL;
    }
  }
  *count = nvalues;
  return values;
}
#endif /* CBUFFER */

/*****************************************************************************/

#if NPOINT
/**
 * @brief Return a network point from its MF-JSON value
 * @details The expected payload shape (matching the asMFJSON output side) is
 * @code {"route":<route>,"position":<position>} @endcode.  The position
 * must be in [0, 1] and the route id must be present in the loaded ways
 * cache; both are validated by @c npoint_make.  The @p srid argument is
 * ignored: a network point inherits its SRID from its route, so the
 * caller-supplied SRID has no effect on the resulting Npoint.
 */
static Npoint *
parse_mfjson_npoint(json_object *mfjson, int32_t srid __attribute__((unused)))
{
  assert(mfjson);
  /* Get the route id */
  json_object *rid_json = findMemberByName(mfjson, "route");
  if (rid_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'route' in MFJSON string");
    return NULL;
  }
  int64 rid = (int64) json_object_get_int64(rid_json);

  /* Get the position */
  json_object *pos_json = findMemberByName(mfjson, "position");
  if (pos_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'position' in MFJSON string");
    return NULL;
  }
  double pos = json_object_get_double(pos_json);

  /* npoint_make validates route registration and pos in [0, 1] */
  return npoint_make(rid, pos);
}

/**
 * @brief Return an array of network points from its MF-JSON values
 */
static Datum *
parse_mfjson_npoints(json_object *mfjson, int32_t srid, int *count)
{
  json_object *values_json = findMemberByName(mfjson, "values");
  if (values_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'values' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(values_json) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'values' array in MFJSON string");
    return NULL;
  }
  int nnpoints = (int) json_object_array_length(values_json);
  if (nnpoints < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'values' array in MFJSON string");
    return NULL;
  }

  Datum *values = palloc(sizeof(Datum) * nnpoints);
  for (int i = 0; i < nnpoints; ++i)
  {
    json_object *np = json_object_array_get_idx(values_json, i);
    values[i] = PointerGetDatum(parse_mfjson_npoint(np, srid));
    /* A value its constructor refuses, such as one holding a NaN, ends the
     * parse, as in #parse_mfjson_pcpoints */
    if (! values[i])
    {
      pfree_array((void **) values, i);
      return NULL;
    }
  }
  *count = nnpoints;
  return values;
}
#endif /* NPOINT */

#if POINTCLOUD
/**
 * @brief Return in the last argument the dimensions a JSON array states, as
 * doubles appended to an array growing by the number read
 * @return @p false when an element is not a number
 */
static bool
parse_mfjson_pc_dims(json_object *dims_json, double *out, int *count)
{
  if (json_object_get_type(dims_json) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid array of dimensions in MFJSON string");
    return false;
  }
  int ndims = (int) json_object_array_length(dims_json);
  for (int i = 0; i < ndims; i++)
  {
    json_object *d = json_object_array_get_idx(dims_json, i);
    if (json_object_get_type(d) != json_type_double &&
        json_object_get_type(d) != json_type_int)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Invalid dimension value in MFJSON string");
      return false;
    }
    out[(*count)++] = json_object_get_double(d);
  }
  return true;
}

/**
 * @brief Return the pcid a JSON object states in its "pcid" member
 * @return @p false when the member is absent or not an integer
 */
static bool
parse_mfjson_pcid(json_object *obj, uint32_t *pcid)
{
  json_object *pcid_json = findMemberByName(obj, "pcid");
  if (! pcid_json || json_object_get_type(pcid_json) != json_type_int)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find an integer 'pcid' in MFJSON string");
    return false;
  }
  *pcid = (uint32_t) json_object_get_int64(pcid_json);
  return true;
}

/**
 * @brief Return the array of the values a JSON object states in its "values"
 * member, checked to hold at least one element
 */
static json_object *
parse_mfjson_values_array(json_object *mfjson, int *count)
{
  json_object *values_json = findMemberByName(mfjson, "values");
  if (values_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'values' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(values_json) != json_type_array ||
      json_object_array_length(values_json) < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'values' array in MFJSON string");
    return NULL;
  }
  *count = (int) json_object_array_length(values_json);
  return values_json;
}

/**
 * @brief Return the pcpoints the "values" array of an MF-JSON object states,
 * each as pgpointcloud's text form writes it, `{"pcid":1,"pt":[...]}`
 * @details Each point is rebuilt with #pcpoint_make from every dimension its
 * schema states, which recovers the bytes #temporal_as_mfjson writes; the
 * schema of the pcid must be registered, as for any value decoded through it
 */
static Datum *
parse_mfjson_pcpoints(json_object *mfjson, int *count)
{
  int n;
  json_object *values_json = parse_mfjson_values_array(mfjson, &n);
  if (! values_json)
    return NULL;
  Datum *values = palloc(sizeof(Datum) * n);
  for (int i = 0; i < n; i++)
  {
    json_object *v = json_object_array_get_idx(values_json, i);
    uint32_t pcid;
    json_object *pt_json = findMemberByName(v, "pt");
    if (! parse_mfjson_pcid(v, &pcid) || ! pt_json)
    {
      pfree_array((void **) values, i);
      if (pt_json == NULL)
        meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
          "Unable to find 'pt' in MFJSON string");
      return NULL;
    }
    int ndims = json_object_get_type(pt_json) == json_type_array ?
      (int) json_object_array_length(pt_json) : 0;
    double *dims = palloc(sizeof(double) * (ndims > 0 ? ndims : 1));
    int k = 0;
    Pcpoint *pt = parse_mfjson_pc_dims(pt_json, dims, &k) ?
      pcpoint_make(pcid, dims, k) : NULL;
    pfree(dims);
    if (! pt)
    {
      pfree_array((void **) values, i);
      return NULL;
    }
    values[i] = PointerGetDatum(pt);
  }
  *count = n;
  return values;
}

/**
 * @brief Return the pcpatches the "values" array of an MF-JSON object states,
 * each carrying its points as pgpointcloud's text form writes them,
 * `{"pcid":1,...,"pts":[[...],...]}`
 * @details Each point is rebuilt with #pcpoint_make and the patch with
 * #pcpatch_make, in the compression its schema states; the schema of the pcid
 * must be registered, as for any value decoded through it
 */
static Datum *
parse_mfjson_pcpatches(json_object *mfjson, int *count)
{
  int n;
  json_object *values_json = parse_mfjson_values_array(mfjson, &n);
  if (! values_json)
    return NULL;
  Datum *values = palloc(sizeof(Datum) * n);
  for (int i = 0; i < n; i++)
  {
    json_object *v = json_object_array_get_idx(values_json, i);
    uint32_t pcid;
    json_object *pts_json = findMemberByName(v, "pts");
    if (! parse_mfjson_pcid(v, &pcid) || ! pts_json ||
        json_object_get_type(pts_json) != json_type_array)
    {
      pfree_array((void **) values, i);
      if (! pts_json || json_object_get_type(pts_json) != json_type_array)
        meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
          "Unable to find a 'pts' array in MFJSON string");
      return NULL;
    }
    int npts = (int) json_object_array_length(pts_json);
    if (npts == 0)
    {
      pfree_array((void **) values, i);
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "A patch in MFJSON string states no points");
      return NULL;
    }
    /* Each point is built as a pcpoint of the pcid, which checks that it
     * states every dimension of the schema, no more and no less */
    Pcpoint **points = palloc(sizeof(Pcpoint *) * npts);
    int j = 0;
    for (; j < npts; j++)
    {
      json_object *pt_json = json_object_array_get_idx(pts_json, j);
      int ndims = json_object_get_type(pt_json) == json_type_array ?
        (int) json_object_array_length(pt_json) : 0;
      double *dims = palloc(sizeof(double) * (ndims > 0 ? ndims : 1));
      int k = 0;
      points[j] = parse_mfjson_pc_dims(pt_json, dims, &k) ?
        pcpoint_make(pcid, dims, k) : NULL;
      pfree(dims);
      if (! points[j])
        break;
    }
    Pcpatch *pa = j == npts ?
      pcpatch_make((const Pcpoint **) points, npts) : NULL;
    pfree_array((void **) points, j);
    if (! pa)
    {
      pfree_array((void **) values, i);
      return NULL;
    }
    values[i] = PointerGetDatum(pa);
  }
  *count = n;
  return values;
}
#endif /* POINTCLOUD */

/*****************************************************************************/

#if POSE
/**
 * @brief Return a pose from its GeoJSON representation
 */
Pose *
parse_mfjson_pose(json_object *mfjson, int32_t srid)
{
  assert(mfjson);
  /* Determine if the pose is 2D or 3D depending on whether there is an 
   * member "quaternion" which implies 3D */
  json_object *quaternion = NULL;
  quaternion = findMemberByName(mfjson, "quaternion");
  bool hasZ = (quaternion == NULL) ? false : true;

  /* Get position */
  json_object *position = NULL;
  position = findMemberByName(mfjson, "position");
  if (position == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'position' in MFJSON string");
    return NULL;
  }
  double x, y, z, w_q, x_q, y_q, z_q;
  json_object *lat = NULL;
  lat = findMemberByName(position, "lat");
  if (lat == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'lat' in MFJSON string");
    return NULL;
  }
  y = json_object_get_double(lat);
  json_object *lon = NULL;
  lon = findMemberByName(position, "lon");
  if (lon == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'lon' in MFJSON string");
    return NULL;
  }
  x = json_object_get_double(lon);
  json_object *h = NULL;
  if (hasZ)
  {
    h = findMemberByName(position, "h");
    if (h == NULL)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unable to find 'h' in MFJSON string");
      return NULL;
    }
    z = json_object_get_double(h);
    /* Get the quaternion, whose member has been already found when
     * determining 2D/3D */
    json_object *x_mfjson = NULL;
    x_mfjson = findMemberByName(quaternion, "x");
    if (x_mfjson == NULL)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unable to find 'x' in MFJSON string");
      return NULL;
    }
    x_q = json_object_get_double(x_mfjson);
    json_object *y_mfjson = NULL;
    y_mfjson = findMemberByName(quaternion, "y");
    if (y_mfjson == NULL)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unable to find 'y' in MFJSON string");
      return NULL;
    }
    y_q = json_object_get_double(y_mfjson);
    json_object *z_mfjson = NULL;
    z_mfjson = findMemberByName(quaternion, "z");
    if (z_mfjson == NULL)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unable to find 'z' in MFJSON string");
      return NULL;
    }
    z_q = json_object_get_double(z_mfjson);
    json_object *w_mfjson = NULL;
    w_mfjson = findMemberByName(quaternion, "w");
    if (w_mfjson == NULL)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unable to find 'w' in MFJSON string");
      return NULL;
    }
    w_q = json_object_get_double(w_mfjson);
  }
  else
  {
    /* The angle of a 2D pose is its yaw. Documents written by MobilityDB
     * 1.3 name it 'rotation', so both names are read. */
    json_object *yaw = findMemberByName(mfjson, "yaw");
    if (yaw == NULL)
      yaw = findMemberByName(mfjson, "rotation");
    if (yaw == NULL)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unable to find 'yaw' in MFJSON string");
      return NULL;
    }
    z = json_object_get_double(yaw);
  }
  Pose *result = hasZ ? pose_make3d(x, y, z, w_q, x_q, y_q, z_q, false, srid) :
    pose_make2d(x, y, z, false, srid);
  return result;
}

/**
 * @brief Return an array of poses from its GeoJSON pose values
 */
static Datum *
parse_mfjson_poses(json_object *mfjson, int32_t srid, int *count)
{
  json_object *mfjsonTmp = mfjson;
  json_object *values_json = NULL;
  values_json = findMemberByName(mfjsonTmp, "values");
  if (values_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'values' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(values_json) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'values' array in MFJSON string");
    return NULL;
  }

  int nposes = (int) json_object_array_length(values_json);
  if (nposes < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'values' array in MFJSON string");
    return NULL;
  }

  Datum *values = palloc(sizeof(Datum) * nposes);
  for (int i = 0; i < nposes; ++i)
  {
    json_object *pose = json_object_array_get_idx(values_json, i);
    values[i] = PointerGetDatum(parse_mfjson_pose(pose, srid));
    /* A value its constructor refuses, such as one holding a NaN, ends the
     * parse, as in #parse_mfjson_pcpoints */
    if (! values[i])
    {
      pfree_array((void **) values, i);
      return NULL;
    }
  }
  *count = nposes;
  return values;
}

/**
 * @brief Return a pose chain from its GeoJSON representation
 * @details A chain is written as the array of its links, each of them a pose
 * object, which is what @p posechain_as_json_sb emits
 */
static PoseChain *
parse_mfjson_posechain(json_object *mfjson, int32_t srid)
{
  if (json_object_get_type(mfjson) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid pose chain in the 'values' array of the MFJSON string");
    return NULL;
  }
  int nposes = (int) json_object_array_length(mfjson);
  if (nposes < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "A pose chain in the MFJSON string carries no link");
    return NULL;
  }

  const Pose **poses = palloc(sizeof(Pose *) * nposes);
  for (int i = 0; i < nposes; i++)
    poses[i] = parse_mfjson_pose(json_object_array_get_idx(mfjson, i), srid);
  PoseChain *result = posechain_make(poses, nposes);
  for (int i = 0; i < nposes; i++)
    if (poses[i])
      pfree((void *) poses[i]);
  pfree(poses);
  return result;
}

/**
 * @brief Return an array of pose chains from its GeoJSON pose chain values
 */
static Datum *
parse_mfjson_posechains(json_object *mfjson, int32_t srid, int *count)
{
  json_object *mfjsonTmp = mfjson;
  json_object *values_json = NULL;
  values_json = findMemberByName(mfjsonTmp, "values");
  if (values_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'values' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(values_json) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'values' array in MFJSON string");
    return NULL;
  }

  int nchains = (int) json_object_array_length(values_json);
  if (nchains < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'values' array in MFJSON string");
    return NULL;
  }

  Datum *values = palloc(sizeof(Datum) * nchains);
  for (int i = 0; i < nchains; ++i)
  {
    json_object *chain = json_object_array_get_idx(values_json, i);
    values[i] = PointerGetDatum(parse_mfjson_posechain(chain, srid));
    /* A value its constructor refuses, such as one holding a NaN, ends the
     * parse, as in #parse_mfjson_pcpoints */
    if (! values[i])
    {
      pfree_array((void **) values, i);
      return NULL;
    }
  }
  *count = nchains;
  return values;
}
#endif /* POSE */

/*****************************************************************************/

#if RGEO
/**
 * @brief Return a reference geometry of a temporal rigid geometry from its
 * MF-JSON representation
 */
static GSERIALIZED *
parse_mfjson_ref_geo(json_object *mfjson, int32_t srid, bool geodetic)
{
  json_object *mfjsonTmp = mfjson;
  json_object *geo_json = NULL;
  geo_json = findMemberByName(mfjsonTmp, "geometry");
  if (geo_json == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'geometry' in MFJSON string");
    return NULL;
  }
  int hasz = LW_FALSE;
  LWGEOM *geo = parse_geojson(geo_json, &hasz);
  if (! geo)
    return NULL;
  if (! hasz)
  {
    LWGEOM *tmp = lwgeom_force_2d(geo);
    lwgeom_free(geo);
    geo = tmp;
  }
  lwgeom_set_srid(geo, srid);
  lwgeom_set_geodetic(geo, geodetic);
  /* GeoJSON states no polyhedral surface, so a surface is written as the
   * multipolygon of its faces, which is read back as the surface. The flags
   * are set on the multipolygon, since liblwgeom function lwgeom_set_geodetic
   * does not read a polyhedral surface. */
  if (geo->type == MULTIPOLYGONTYPE)
  {
    LWMPOLY *mpoly = lwgeom_as_lwmpoly(geo);
    LWPSURFACE *psurf = (LWPSURFACE *) lwcollection_construct_empty(
      POLYHEDRALSURFACETYPE, mpoly->srid, FLAGS_GET_Z(mpoly->flags),
      FLAGS_GET_M(mpoly->flags));
    for (uint32_t i = 0; i < mpoly->ngeoms; i++)
      psurf = lwpsurface_add_lwpoly(psurf, mpoly->geoms[i]);
    /* The faces now belong to the surface, so only the multipolygon is
     * freed */
    if (mpoly->bbox)
      lwfree(mpoly->bbox);
    if (mpoly->geoms)
      lwfree(mpoly->geoms);
    lwfree(mpoly);
    FLAGS_SET_GEODETIC(psurf->flags, geodetic);
    geo = (LWGEOM *) psurf;
  }
  lwgeom_add_bbox(geo);
  GSERIALIZED *result = geo_serialize(geo);
  lwgeom_free(geo);
  return result;
}
#endif /* RGEO */

/*****************************************************************************/

/**
 * @brief Return an array of timestamps from their MF-JSON datetimes values
 */
static TimestampTz *
parse_mfjson_datetimes(json_object *mfjson, int *count)
{
  json_object *datetimes = NULL;
  datetimes = findMemberByName(mfjson, "datetimes");
  if (datetimes == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'datetimes' in MFJSON string");
    return NULL;
  }
  if (json_object_get_type(datetimes) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'datetimes' array in MFJSON string");
    return NULL;
  }

  int ndates = (int) json_object_array_length(datetimes);
  if (ndates < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'datetimes' array in MFJSON string");
    return NULL;
  }

  TimestampTz *times = palloc(sizeof(TimestampTz) * ndates);
  for (int i = 0; i < ndates; i++)
  {
    json_object *datevalue = json_object_array_get_idx(datetimes, i);
    if (json_object_get_type(datevalue) != json_type_string)
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Invalid value of 'datetimes' array in MFJSON string");
      pfree(times);
      return NULL;
    }
    /* The last argument is for an unused typmod */
    times[i] = pg_timestamptz_in(json_object_get_string(datevalue), -1);
  }
  *count = ndates;
  return times;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal instant from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @param[in] spatial True when the input value is a geometry/geography
 * @param[in] srid SRID
 * @param[in] temptype Temporal type
 */
TInstant *
tinstant_from_mfjson(json_object *mfjson, bool spatial, int32 srid,
  MeosType temptype)
{
  assert(mfjson); assert(temporal_type(temptype));
  bool geodetic = tgeodetic_type(temptype);
  /* Get coordinates and datetimes */
  int nvalues = 0, ndates = 0;
  Datum *values;
  if (! spatial)
    values = parse_mfjson_values(mfjson, temptype, &nvalues);
  else
  {
    if (tpoint_type(temptype))
      values = parse_mfjson_points(mfjson, srid, geodetic, &nvalues);
    else if (tgeo_type(temptype))
      values = parse_mfjson_geos(mfjson, srid, geodetic, &nvalues);
#if CBUFFER
    else if (temptype == T_TCBUFFER)
      values = parse_mfjson_cbuffers(mfjson, srid, &nvalues);
#endif /* CBUFFER */
#if H3
    /* An h3index is a scalar cell carried with a geodetic bbox: the crs/SRID
     * is parsed as for a spatial type, while the 'values' array holds the
     * text form of each cell, parsed as base values (mirrors the MF-JSON
     * output in type_out.c). */
    else if (temptype == T_TH3INDEX)
      values = parse_mfjson_values(mfjson, temptype, &nvalues);
#endif /* H3 */
#if NPOINT
    else if (temptype == T_TNPOINT)
      values = parse_mfjson_npoints(mfjson, srid, &nvalues);
#endif /* NPOINT */
#if POINTCLOUD
    else if (temptype == T_TPCPOINT)
      values = parse_mfjson_pcpoints(mfjson, &nvalues);
    else if (temptype == T_TPCPATCH)
      values = parse_mfjson_pcpatches(mfjson, &nvalues);
#endif /* POINTCLOUD */
#if POSE
    else if (temptype == T_TPOSE || temptype == T_TRGEOMETRY)
      values = parse_mfjson_poses(mfjson, srid, &nvalues);
    else if (temptype == T_TPOSECHAIN)
      values = parse_mfjson_posechains(mfjson, srid, &nvalues);
#endif /* POSE */
#if QUADBIN
    /* A quadbin, like an h3index, is a scalar cell carried with a bbox: the
     * 'values' array holds the text form of each cell, parsed as base values */
    else if (temptype == T_TQUADBIN)
      values = parse_mfjson_values(mfjson, temptype, &nvalues);
#endif /* QUADBIN */
#if S2CELL
    /* an s2cell is the third scalar cell id, read as h3index and quadbin are */
    else if (temptype == T_TS2CELL)
      values = parse_mfjson_values(mfjson, temptype, &nvalues);
#endif /* S2CELL */
    else
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unknown spatial type for MF-JSON input function: %s",
        meostype_name(temptype));
      return NULL;
    }
  }
  /* The parser of the values raised the error */
  if (! values)
    return NULL;
  TimestampTz *times = parse_mfjson_datetimes(mfjson, &ndates);
  /* The parser of the datetimes raised the error */
  if (! times)
  {
    for (int i = 0; i < nvalues; i++)
      DATUM_FREE(values[i], temptype_basetype(temptype));
    pfree(values);
    return NULL;
  }
  if (nvalues != 1 || ndates != 1)
  {
    for (int i = 0; i < nvalues; i++)
      DATUM_FREE(values[i], temptype_basetype(temptype));
    pfree(values); pfree(times);
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid number of elements in '%s' and/or 'datetimes' arrays",
      ! tpoint_type(temptype) ? "values" : "coordinates");
    return NULL;
  }
  TInstant *result = tinstant_make_free(values[0], temptype, times[0]);
  pfree(values); pfree(times);
  return result;
}

/**
 * @brief Return an array of temporal instants from their MF-JSON
 * representation
 */
static TInstant **
tinstarr_from_mfjson(json_object *mfjson, bool isgeo, int32_t srid,
  MeosType temptype, int *count)
{
  assert(mfjson); assert(count);
  bool geodetic = tgeodetic_type(temptype);
  /* Get coordinates and datetimes */
  int nvalues = 0, ndates = 0;
  Datum *values;
  if (! isgeo)
    values = parse_mfjson_values(mfjson, temptype, &nvalues);
  else
  {
    if (tpoint_type(temptype))
      values = parse_mfjson_points(mfjson, srid, geodetic, &nvalues);
    else if (tgeo_type(temptype))
      values = parse_mfjson_geos(mfjson, srid, geodetic, &nvalues);
#if CBUFFER
    else if (temptype == T_TCBUFFER)
      values = parse_mfjson_cbuffers(mfjson, srid, &nvalues);
#endif /* CBUFFER */
#if H3
    /* An h3index is a scalar cell carried with a geodetic bbox: the crs/SRID
     * is parsed as for a spatial type, while the 'values' array holds the
     * text form of each cell, parsed as base values (mirrors the MF-JSON
     * output in type_out.c). */
    else if (temptype == T_TH3INDEX)
      values = parse_mfjson_values(mfjson, temptype, &nvalues);
#endif /* H3 */
#if NPOINT
    else if (temptype == T_TNPOINT)
      values = parse_mfjson_npoints(mfjson, srid, &nvalues);
#endif /* NPOINT */
#if POINTCLOUD
    else if (temptype == T_TPCPOINT)
      values = parse_mfjson_pcpoints(mfjson, &nvalues);
    else if (temptype == T_TPCPATCH)
      values = parse_mfjson_pcpatches(mfjson, &nvalues);
#endif /* POINTCLOUD */
#if POSE
    else if (temptype == T_TPOSE || temptype == T_TRGEOMETRY)
      values = parse_mfjson_poses(mfjson, srid, &nvalues);
    else if (temptype == T_TPOSECHAIN)
      values = parse_mfjson_posechains(mfjson, srid, &nvalues);
#endif /* POSE */
#if QUADBIN
    /* A quadbin, like an h3index, is a scalar cell carried with a bbox: the
     * 'values' array holds the text form of each cell, parsed as base values */
    else if (temptype == T_TQUADBIN)
      values = parse_mfjson_values(mfjson, temptype, &nvalues);
#endif /* QUADBIN */
#if S2CELL
    /* an s2cell is the third scalar cell id, read as h3index and quadbin are */
    else if (temptype == T_TS2CELL)
      values = parse_mfjson_values(mfjson, temptype, &nvalues);
#endif /* S2CELL */
   else
    {
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Unknown spatial type for MF-JSON input function: %s",
        meostype_name(temptype));
      return NULL;
    }
  }
  /* The parser of the values raised the error */
  if (! values)
    return NULL;
  TimestampTz *times = parse_mfjson_datetimes(mfjson, &ndates);
  /* The parser of the datetimes raised the error */
  if (! times)
  {
    for (int i = 0; i < nvalues; i++)
      DATUM_FREE(values[i], temptype_basetype(temptype));
    pfree(values);
    return NULL;
  }
  if (nvalues != ndates)
  {
    for (int i = 0; i < nvalues; i++)
      DATUM_FREE(values[i], temptype_basetype(temptype));
    pfree(values); pfree(times);
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Distinct number of elements in '%s' and 'datetimes' arrays",
      ! isgeo ? "values" : "coordinates");
    return NULL;
  }

  /* Construct the array of temporal point instants */
  TInstant **result = palloc(sizeof(TInstant *) * nvalues);
  for (int i = 0; i < nvalues; i++)
    result[i] = tinstant_make_free(values[i], temptype, times[i]);

  pfree(values); pfree(times);
  *count = nvalues;
  return result;
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal sequence from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @param[in] spatial True when the input value is a spatial value
 * @param[in] srid SRID
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 */
TSequence *
tsequence_from_mfjson(json_object *mfjson, bool spatial, int32 srid,
  MeosType temptype, interpType interp)
{
  assert(mfjson);
  /* Get the array of temporal point instants */
  int count = 0;
  TInstant **instants = tinstarr_from_mfjson(mfjson, spatial, srid, temptype,
    &count);
  /* The instants are what the sequence is made of, so a document the array
   * reader refuses leaves nothing to construct */
  if (! instants)
    return NULL;

  /* Get lower bound flag, default to true if not specified */
  bool lower_inc = true;
  json_object *lowerinc = findMemberByName(mfjson, "lower_inc");
  if (lowerinc)
  {
    if (json_object_get_type(lowerinc) != json_type_boolean)
      meos_error(WARNING, MEOS_ERR_MFJSON_INPUT,
        "Type of 'lower_inc' value in MFJSON string is not boolean, defaulting to true");
    else
      lower_inc = (bool) json_object_get_boolean(lowerinc);
  }

  /* Get upper bound flag, default to true if not specified */
  bool upper_inc = true;
  json_object *upperinc = findMemberByName(mfjson, "upper_inc");
  if (upperinc)
  {
    if (json_object_get_type(upperinc) != json_type_boolean)
      meos_error(WARNING, MEOS_ERR_MFJSON_INPUT,
        "Type of 'upper_inc' value in MFJSON string is not boolean, defaulting to true");
    else
      upper_inc = (bool) json_object_get_boolean(upperinc);
  }

  /* Construct the temporal sequence */
  return tsequence_make_free(instants, count, lower_inc, upper_inc, interp,
    NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal sequence set from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @param[in] spatial True when the input value is a geometry/geography
 * @param[in] srid SRID
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 */
TSequenceSet *
tsequenceset_from_mfjson(json_object *mfjson, bool spatial, int32 srid,
  MeosType temptype, interpType interp)
{
  assert(mfjson);
  json_object *seqs = NULL;
  seqs = findMemberByName(mfjson, "sequences");
  /* We don't need to test that seqs is NULL since to differentiate between
   * a sequence and a sequence set we look for the "sequences" member and
   * then call this function */
  if (json_object_get_type(seqs) != json_type_array)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'sequences' array in MFJSON string");
    return NULL;
  }
  int nseqs = (int) json_object_array_length(seqs);
  if (nseqs < 1)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid value of 'sequences' array in MFJSON string");
    return NULL;
  }

  /* Construct the temporal point */
  TSequence **sequences = palloc(sizeof(TSequence *) * nseqs);
  for (int i = 0; i < nseqs; i++)
  {
    json_object* seqvalue = NULL;
    seqvalue = json_object_array_get_idx(seqs, i);
    sequences[i] = tsequence_from_mfjson(seqvalue, spatial, srid, temptype,
      interp);
    /* A sequence set is every one of its sequences, so a member the sequence
     * reader refuses leaves nothing to construct: release the ones already
     * read and report the refusal the member reader states */
    if (! sequences[i])
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/*****************************************************************************/

/**
 * @brief Return true if a string containts an MF-JSON type
 * @param[in] typestr MFJSON type string
 */

pg_nodiscard static bool
ensure_temptype_mfjson(const char *typestr)
{
  if (strcmp(typestr, "MovingBoolean") != 0 &&
      strcmp(typestr, "MovingInteger") != 0 &&
      strcmp(typestr, "MovingBigInteger") != 0 &&
      strcmp(typestr, "MovingFloat") != 0 &&
      strcmp(typestr, "MovingText") != 0 &&
      strcmp(typestr, "MovingPoint") != 0 &&
      strcmp(typestr, "MovingGeometry") != 0
#if CBUFFER
      && strcmp(typestr, "MovingCircularBuffer") != 0
#endif /* CBUFFER */
#if H3
      && strcmp(typestr, "MovingH3Index") != 0
#endif /* H3 */
#if JSON
      && strcmp(typestr, "MovingJsonb") != 0
#endif /* JSON */
#if NPOINT
      && strcmp(typestr, "MovingNetworkPoint") != 0
#endif /* NPOINT */
#if POINTCLOUD
      && strcmp(typestr, "MovingPCPoint") != 0
      && strcmp(typestr, "MovingPCPatch") != 0
#endif /* POINTCLOUD */
#if POSE
      && strcmp(typestr, "MovingPose") != 0
      && strcmp(typestr, "MovingPoseChain") != 0
#endif /* POSE */
#if QUADBIN
      && strcmp(typestr, "MovingQuadbin") != 0
#endif /* QUADBIN */
#if S2CELL
      && strcmp(typestr, "MovingS2Cell") != 0
#endif /* S2CELL */
#if RGEO
      && strcmp(typestr, "MovingRigidGeometry") != 0
#endif /* RGEO */
      )
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'type' value in MFJSON string: %s", typestr);
    return false;
  }
  return true;
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal object from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @param[in] temptype expected temporal type
 * @errval NULL
 * @see #tinstant_from_mfjson()
 * @see #tsequence_from_mfjson()
 * @see #tsequenceset_from_mfjson()
 * @csqlfn #Temporal_from_mfjson()
 */
Temporal *
temporal_from_mfjson(const char *mfjson, MeosType temptype)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(mfjson, NULL);

  /* Begin to parse json */
  json_tokener *jstok = json_tokener_new();
  json_object *poObj = json_tokener_parse_ex(jstok, mfjson, -1);
  if (jstok->err != json_tokener_success)
  {
    char err[256];
    snprintf(err, sizeof(err), "%s (at offset %d)",
      json_tokener_error_desc(jstok->err), jstok->char_offset);
    json_tokener_free(jstok);
    json_object_put(poObj);
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Error while processing MFJSON string %s", err);
    return NULL;
  }
  json_tokener_free(jstok);

  /*
   * Ensure that it is a moving type
   */
  json_object *poObjType = findMemberByName(poObj, "type");
  if (poObjType == NULL)
  {
    json_object_put(poObj);
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'type' in MFJSON string");
    return NULL;
  }

  /* Determine the type of temporal type */
  const char *typestr = json_object_get_string(poObjType);
  MeosType jtemptype = T_UNKNOWN;
  if (! ensure_temptype_mfjson(typestr))
    return NULL;
  if (strcmp(typestr, "MovingBoolean") == 0)
    jtemptype = T_TBOOL;
  else if (strcmp(typestr, "MovingInteger") == 0)
    jtemptype = T_TINT;
  else if (strcmp(typestr, "MovingBigInteger") == 0)
    jtemptype = T_TBIGINT;
  else if (strcmp(typestr, "MovingFloat") == 0)
    jtemptype = T_TFLOAT;
  else if (strcmp(typestr, "MovingText") == 0)
    jtemptype = T_TTEXT;
  else if (strcmp(typestr, "MovingPoint") == 0)
  {
    if (temptype == T_TGEOGPOINT)
      jtemptype = T_TGEOGPOINT;
    else /* Default to T_TGEOMPOINT */
      jtemptype = T_TGEOMPOINT;
  }
  else if (strcmp(typestr, "MovingGeometry") == 0)
  {
    if (temptype == T_TGEOGRAPHY)
      jtemptype = T_TGEOGRAPHY;
    else /* Default to T_TGEOMETRY */
      jtemptype = T_TGEOMETRY;
  }
#if CBUFFER
  else if (strcmp(typestr, "MovingCircularBuffer") == 0)
    jtemptype = T_TCBUFFER;
#endif /* CBUFFER */
#if H3
  else if (strcmp(typestr, "MovingH3Index") == 0)
    jtemptype = T_TH3INDEX;
#endif /* H3 */
#if JSON
  else if (strcmp(typestr, "MovingJsonb") == 0)
    jtemptype = T_TJSONB;
#endif /* JSON */
#if NPOINT
  else if (strcmp(typestr, "MovingNetworkPoint") == 0)
    jtemptype = T_TNPOINT;
#endif /* NPOINT */
#if POINTCLOUD
  else if (strcmp(typestr, "MovingPCPoint") == 0)
    jtemptype = T_TPCPOINT;
  else if (strcmp(typestr, "MovingPCPatch") == 0)
    jtemptype = T_TPCPATCH;
#endif /* POINTCLOUD */
#if POSE
  else if (strcmp(typestr, "MovingPose") == 0)
    jtemptype = T_TPOSE;
  else if (strcmp(typestr, "MovingPoseChain") == 0)
    jtemptype = T_TPOSECHAIN;
#endif /* POSE */
#if QUADBIN
  else if (strcmp(typestr, "MovingQuadbin") == 0)
    jtemptype = T_TQUADBIN;
#endif /* QUADBIN */
#if S2CELL
  else if (strcmp(typestr, "MovingS2Cell") == 0)
    jtemptype = T_TS2CELL;
#endif /* S2CELL */
#if RGEO
  else if (strcmp(typestr, "MovingRigidGeometry") == 0)
    jtemptype = T_TRGEOMETRY;
#endif /* RGEO */
  if (temptype != T_UNKNOWN && jtemptype != temptype)
  {
    json_object_put(poObj);
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Invalid 'type' value in MFJSON string, expected: %s, received: %s",
      meostype_name(temptype), meostype_name(jtemptype));
    return NULL;
  }

  if (temptype == T_UNKNOWN)
    temptype = jtemptype;

  /*
   * Determine interpolation type
   */
  json_object *poObjInterp = findMemberByName(poObj, "interpolation");
  if (poObjInterp == NULL)
  {
    meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
      "Unable to find 'interpolation' in MFJSON string");
    return NULL;
  }

  const char *pszName = NULL;
  int32_t srid = 0;
  bool spatial = tspatial_type(temptype);
  if (spatial)
  {
    /* Parse crs and set SRID of spatiotemporal value */
    json_object *poObjSrs = findMemberByName(poObj, "crs");
    if (poObjSrs)
    {
      const json_object *poObjSrsType = findMemberByName(poObjSrs, "type");
      if (poObjSrsType)
      {
        json_object *poObjSrsProps = findMemberByName(poObjSrs, "properties");
        if (poObjSrsProps)
        {
          json_object *poNameURL = findMemberByName(poObjSrsProps, "name");
          if (poNameURL)
          {
            pszName = json_object_get_string(poNameURL);
          }
        }
      }
    }
    if (pszName)
    {
      srid = srs_srid(pszName);
      if (srid == SRID_INVALID)
      {
        json_object_put(poObj);
        return NULL;
      }
    }
    else if (tgeodetic_type(temptype))
      srid = WGS84_SRID;
  }

  /* Read interpolation value and parse the temporal value */
  const char *pszInterp = json_object_get_string(poObjInterp);
  Temporal *result = NULL;
#if RGEO
  /* We change the temptype to T_TPose to read a temporal pose and construct
   * the temporal rigid geometry from the geometry and the temporal pose */
  MeosType temptype_orig = temptype;
  GSERIALIZED *gs = NULL;
#endif /* RGEO */
  if (pszInterp)
  {
#if RGEO
    /* Read the reference geometry of a temporal rigid geometry */
    if (temptype == T_TRGEOMETRY)
    {
      gs = parse_mfjson_ref_geo(poObj, srid, false);
      if (! gs)
      {
        meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
          "Invalid 'geometry' value in MFJSON string");
        return NULL;
      }
      /* We change the temptype to T_POSE */
      temptype = T_TPOSE;
    }
#endif /* RGEO */
    if (strcmp(pszInterp, "None") == 0)
      result = (Temporal *) tinstant_from_mfjson(poObj, spatial, srid,
        temptype);
    else if (strcmp(pszInterp, "Discrete") == 0)
      result = (Temporal *) tsequence_from_mfjson(poObj, spatial, srid,
        temptype, DISCRETE);
    else if (strcmp(pszInterp, "Step") == 0 ||
      strcmp(pszInterp, "Linear") == 0)
    {
      interpType interp = (strcmp(pszInterp, "Linear") == 0) ? LINEAR : STEP;
      const json_object *poObjSeqs = findMemberByName(poObj, "sequences");
      if (poObjSeqs)
        result = (Temporal *) tsequenceset_from_mfjson(poObj, spatial, srid,
          temptype, interp);
      else
        result = (Temporal *) tsequence_from_mfjson(poObj, spatial, srid,
          temptype, interp);
    }
    else
    {
      json_object_put(poObj);
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "Invalid 'interpolation' value in MFJSON string");
      return NULL;
    }
  }
  /* A crs that states an SRID states the one of the value. The values of the
   * network points, the cell indexes and the point clouds take no SRID from
   * the crs, so a crs stating another one contradicts the value, as a WKB
   * header does in #temporal_from_wkb_state */
  if (result && pszName && spatial && srid != SRID_UNKNOWN)
  {
    int32_t srid_value = tspatial_srid(result);
    if (srid_value != SRID_UNKNOWN && srid_value != srid)
    {
      json_object_put(poObj);
      pfree(result);
#if RGEO
      if (gs)
        pfree(gs);
#endif /* RGEO */
      meos_error(ERROR, MEOS_ERR_MFJSON_INPUT,
        "The SRID of the MFJSON (%d) does not match the SRID of the %s (%d)",
        srid, meostype_name(temptype), srid_value);
      return NULL;
    }
  }
  json_object_put(poObj);
#if RGEO
  if (temptype_orig == T_TRGEOMETRY && temptype == T_TPOSE)
  {
    if (! result)
    {
      pfree(gs);
      return NULL;
    }
    Temporal *trgeo = geometry_tpose_to_trgeometry(gs, result);
    pfree(gs); pfree(result);
    return trgeo;
  }
#endif /* RGEO */
  return result;
}

/*****************************************************************************
 * Input in Well-Known Binary (WKB) representation
 * The file type_in.c explains the binary representation
 *****************************************************************************/

/**
 * @brief Return true if the next bytes to read lie inside the WKB array,
 * raise an error and return false otherwise
 * @details The request is compared with the bytes left, so a request as large
 * as the address space is refused instead of wrapping the end pointer
 */
static inline bool
wkb_parse_state_check(meos_wkb_parse_state *s, size_t next)
{
  if (next > wkb_bytes_left(s))
  {
    s->error = true;
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "WKB structure does not match expected size!");
    return false;
  }
  return true;
}

/**
 * @brief Return true if a length or a count read from the WKB array is not
 * negative and announces no more bytes than the ones left, raise an error and
 * return false otherwise
 * @details The counterpart of #wkb_parse_state_check for a length read from
 * the array. Every element counted takes at least one byte, so a count is
 * bounded by the bytes left as a length is.
 * @param[in] s Parse state
 * @param[in] len Length or count read from the array
 * @param[in] minlen Minimum value of the length or count
 */
static inline bool
wkb_length_check(meos_wkb_parse_state *s, int64 len, int64 minlen)
{
  if (len < minlen || (uint64) len > wkb_bytes_left(s))
  {
    s->error = true;
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "WKB structure does not match expected size!");
    return false;
  }
  return true;
}

/**
 * @brief Read a byte and advance the parse state forward
 */
uint8_t
byte_from_wkb_state(meos_wkb_parse_state *s)
{
  uint8_t byte_value = 0;
  /* Does the data we want to read exist? */
  if (! wkb_parse_state_check(s, MEOS_WKB_BYTE_SIZE))
    return byte_value;
  /* Get the data */
  byte_value = s->pos[0];
  /* Advance position */
  s->pos += MEOS_WKB_BYTE_SIZE;
  return byte_value;
}

/**
 * @brief Return true if a flags byte read from the WKB array states one of the
 * given dimensions, raise an error and return false otherwise
 * @param[in] s Parse state
 * @param[in] wkb_flags Flags byte read from the array
 * @param[in] dims Flags of the dimensions, one of which must be stated
 * @note A byte missing in the array has reported its own error
 */
static bool
wkb_dimension_check(meos_wkb_parse_state *s, uint8_t wkb_flags, uint8_t dims)
{
  if (s->error)
    return false;
  if (wkb_flags & dims)
    return true;
  s->error = true;
  meos_error(ERROR, MEOS_ERR_WKB_INPUT,
    "The flags of the WKB state no dimension: %u", wkb_flags);
  return false;
}

/**
 * @brief Start reading a WKB array: initialize the parse state and read the
 * endian flag
 * @details An invalid endian flag raises no error, which is left to the
 * caller, while an empty array raises the one of #wkb_parse_state_check
 * @param[out] s Parse state
 * @param[in] wkb WKB array
 * @param[in] size Size of the array
 * @return False if the array is empty or its endian flag is invalid
 */
bool
wkb_parse_state_start(meos_wkb_parse_state *s, const uint8_t *wkb, size_t size)
{
  memset(s, 0, sizeof(meos_wkb_parse_state));
  s->wkb = s->pos = wkb;
  s->wkb_size = size;
  uint8_t wkb_little_endian = byte_from_wkb_state(s);
  if (s->error || (wkb_little_endian != 1 && wkb_little_endian != 0))
    return false;
  /* The bytes are swapped when their order is not the one of the machine */
  s->swap_bytes = (wkb_little_endian == MEOS_IS_BIG_ENDIAN);
  return true;
}

/**
 * @brief Swap bytes in-place for endian conversion
 */
static inline void
swap_bytes(void *data, size_t size)
{
  uint8_t *bytes = (uint8_t*)data;
  for (size_t i = 0; i < size/2; i++)
  {
    uint8_t tmp = bytes[i];
    bytes[i] = bytes[size - i - 1];
    bytes[size - i - 1] = tmp;
  }
}

/**
 * @brief Generic function to read and parse basic types from WKB state
 */
static inline void
read_wkb_value(meos_wkb_parse_state *s, void *dest, size_t size)
{
  /* Does the data we want to read exist? */
  if (! wkb_parse_state_check(s, size))
    return;
  /* Get the data */
  memcpy(dest, s->pos, size);
  /* Swap bytes if needed */
  if (s->swap_bytes)
    swap_bytes(dest, size);
  /* Advance position */
  s->pos += size;
}

/**
 * @brief Read a 2-byte integer and advance the parse state forward
 */
int16_t
int16_from_wkb_state(meos_wkb_parse_state *s)
{
  int16_t i = 0;
  read_wkb_value(s, &i, MEOS_WKB_INT2_SIZE);
  return i;
}

/**
 * @brief Read a 4-byte integer and advance the parse state forward
 */
int32_t
int32_from_wkb_state(meos_wkb_parse_state *s)
{
  int32_t i = 0;
  read_wkb_value(s, &i, MEOS_WKB_INT4_SIZE);
  return i;
}

/**
 * @brief Read an 8-byte integer and advance the parse state forward
 */
int64_t
int64_from_wkb_state(meos_wkb_parse_state *s)
{
  int64_t i = 0;
  read_wkb_value(s, &i, MEOS_WKB_INT8_SIZE);
  return i;
}

/**
 * @brief Read an 8-byte double and advance the parse state forward
 */
double
double_from_wkb_state(meos_wkb_parse_state *s)
{
  double d = 0;
  read_wkb_value(s, &d, MEOS_WKB_DOUBLE_SIZE);
  /* A number that is not finite is refused as #wkb_parse_state_check
   * refuses a short buffer: the error is raised and the state is marked */
  if (! ensure_finite(d))
    s->error = true;
  return double_zero_canon(d);
}

/**
 * @brief Read a 4-byte date and advance the parse state forward
 */
DateADT
date_from_wkb_state(meos_wkb_parse_state *s)
{
  int32_t d = 0;
  read_wkb_value(s, &d, MEOS_WKB_DATE_SIZE);
  /* A date that is not finite is refused, since a set, a span and a temporal
   * value hold finite dates only, and the reader stops as for a short
   * buffer */
  if (! ensure_finite_date((DateADT) d))
    s->error = true;
  return (DateADT) d;
}

/**
 * @brief Read an 8-byte timestamp and advance the parse state forward
 */
TimestampTz
timestamp_from_wkb_state(meos_wkb_parse_state *s)
{
  int64_t t = 0;
  read_wkb_value(s, &t, MEOS_WKB_TIMESTAMP_SIZE);
  /* A timestamp that is not finite is refused, since a set, a span and a
   * temporal value hold finite timestamps only, and the reader stops as for
   * a short buffer */
  if (! ensure_finite_timestamptz((TimestampTz) t))
    s->error = true;
  return (TimestampTz) t;
}

/**
 * @brief Read a text and advance the parse state forward
 */
text *
text_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Get the size of the text value, which is zero for an empty text */
  int64 len = int64_from_wkb_state(s);
  /* Does the data we want to read exist? */
  if (! wkb_length_check(s, len, 0))
    return NULL;
  size_t size = (size_t) len;
  /* Get the data */
  char *str = palloc(size + 1);
  memcpy(str, s->pos, size);
  str[size] = '\0';
  /* Advance the state and return */
  s->pos += size;
  text *result = cstring_to_text(str);
  pfree(str);
  return result;
}

#if POINTCLOUD
/**
 * @brief Read a pcpoint or a pcpatch component and advance the parse state
 * @details Read as #cbuffer_from_wkb_state reads a circular buffer component,
 * except that the WKB is the one of pgPointCloud, whose own reader reads it in
 * either byte order under the schema of its pcid; the component is preceded
 * by its size (@p int32), which the reader passes over
 * @param[in] s Parse state
 * @param[in] type Type of the value, @c T_PCPOINT or @c T_PCPATCH
 */
static void *
pcvalue_from_wkb_state(meos_wkb_parse_state *s, MeosType type)
{
  int32_t size = int32_from_wkb_state(s);
  /* The WKB holds at least the endian flag and the pcid */
  if (! wkb_length_check(s, size, 1 + sizeof(uint32_t)))
    return NULL;
  void *result = (type == T_PCPOINT) ?
    (void *) pcpoint_from_wkb(s->pos, (size_t) size) :
    (void *) pcpatch_from_wkb(s->pos, (size_t) size);
  if (! result)
  {
    s->error = true;
    return NULL;
  }
  s->pos += size;
  return result;
}
#endif /* POINTCLOUD */

/*****************************************************************************/

/**
 * @brief Structure used in PostGIS for passing the parse state between the
 * parsing functions
 */
typedef struct
{
  const uint8_t *wkb; /* Points to start of WKB */
  int32_t srid;    /* Current SRID we are handling */
  size_t wkb_size; /* Expected size of WKB */
  int8_t swap_bytes;  /* Do an endian flip? */
  int8_t check;       /* Simple validity checks on geometries */
  int8_t lwtype;      /* Current type we are handling */
  int8_t has_z;       /* Z? */
  int8_t has_m;       /* M? */
  int8_t has_srid;    /* SRID? */
  int8_t error;       /* An error was found (not enough bytes to read) */
  uint8_t depth;      /* Current recursion level (to prevent stack overflows). 
                         Maxes at LW_PARSER_MAX_DEPTH */
  const uint8_t *pos; /* Current parse position */
} wkb_parse_state;

extern LWGEOM* lwgeom_from_wkb_state(wkb_parse_state *s);

/**
 * @brief Read a geo value from its WKB representation
 * @note We cannot call directly lwgeom_from_wkb since we need to know
 * the number of bytes read from the buffer after decoding a geometry
 */
GSERIALIZED *
geo_from_wkb_state(meos_wkb_parse_state *s)
{
  /* PostGIS parse structure, which is different from the MEOS one */
  wkb_parse_state s1;
  /* Initialize the state appropriately */
  s1.wkb = s1.pos = s->pos;
  s1.wkb_size = wkb_bytes_left(s);
  s1.swap_bytes = s->swap_bytes;
  s1.check = LW_PARSER_CHECK_ALL;
  s1.lwtype = 0;
  s1.srid = s->srid;
  s1.has_z = s->hasz;
  s1.has_m = LW_FALSE;
  s1.has_srid = s->has_srid;
  s1.error = LW_FALSE;
  s1.depth = 1;

  /* Read for the geometry */
  LWGEOM *geo = lwgeom_from_wkb_state(&s1);
  if (! geo)
  {
    s->error = true;
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Unable to parse geometry from WKB");
    return NULL;
  }
  /* Advance the state by the number of bytes read for the geometry */
  s->pos += (s1.pos - s1.wkb);
  /* A geography holds the types #ensure_valid_geography accepts, as #geog_in
   * reads them */
  if (s->geodetic && ! ensure_valid_geography(geo))
  {
    s->error = true;
    lwgeom_free(geo);
    return NULL;
  }
  /* A geography is geodetic and in WGS84 (EPSG:4326) by definition, so its
   * SRID defaults to 4326 when the Well-Known Binary carries none */
  geo->srid = srid_geodetic_default(geo->srid, s->geodetic);
  /* Create the geometry. We cannot call gserialized_from_lwgeom since it does
   * not set the geodetic flag. Therefore we need to call the corresponding
   * MEOS function for doing this */
  GSERIALIZED *result = s->geodetic ?
    geog_serialize(geo) : geom_serialize(geo);
  lwgeom_free(geo);
  /* A geometry whose members have other dimensions than its own has no
   * serialized form, which liblwgeom reports */
  if (! result)
  {
    s->error = true;
    return NULL;
  }
  /* A coordinate that is not finite is refused, as #geo_from_ewkb refuses
   * it, so that the reference geometry of a temporal rigid geometry holds
   * none */
  if (! ensure_finite_geo(result))
  {
    s->error = true;
    pfree(result);
    return NULL;
  }
  return result;
}

#if CBUFFER
/**
 * @brief Read a circular buffer and advance the parse state forward
 */
Cbuffer *
cbuffer_from_wkb_state(meos_wkb_parse_state *s, bool component)
{
  int32_t srid = SRID_UNKNOWN;
  if (! component)
  {
    /* We have already consumed the endian flag in #type_from_wkb_state.
     * We need to consume the SRID flag and the optional SRID before
     * continuing below */
    uint8_t flags = byte_from_wkb_state(s);
    if (flags & MEOS_WKB_SRIDFLAG)
      srid = int32_from_wkb_state(s);
  }
  else
  {
    /* We have already consumed the endian flag, the SRID flag, and the
     * optional SRID in #temporal_from_wkb_state. What remains to be read are
     * the x and y coordinates and the radius */
    srid = s->srid;
  }

  double x = double_from_wkb_state(s);
  double y = double_from_wkb_state(s);
  double radius = double_from_wkb_state(s);
  return cbuffer_make_coords(srid, x, y, radius);
}
#endif /* CBUFFER */

#if JSON
/**
 * @brief Read a JSONB value and advance the parse state forward
 */
Jsonb *
jsonb_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Get the size of the JSONB payload (without VARHDRSZ) */
  int64 len = int64_from_wkb_state(s);

  /* Check that there is enough data to read */
  if (! wkb_length_check(s, len, 1))
    return NULL;
  size_t size = (size_t) len;

  /* Allocate space for a full varlena (VARSIZE = header + payload) */
  Jsonb *jb = (Jsonb *) palloc(size + VARHDRSZ);
  SET_VARSIZE(jb, size + VARHDRSZ);

  /* Copy raw payload into VARDATA() */
  memcpy(VARDATA(jb), s->pos, size);

  /* Advance position */
  s->pos += size;

  return jb;
}
#endif /* JSON */

#if NPOINT
/**
 * @brief Return the state flags initialized with a byte flag read from the
 * buffer
 */
static bool
npoint_flags_from_wkb_state(meos_wkb_parse_state *s, uint8_t wkb_flags)
{
  if (! wkb_dimension_check(s, wkb_flags, MEOS_WKB_XFLAG))
    return false;
  s->hasx = true;
  s->hasz = false;
  s->hast = false;
  s->geodetic = false;
  s->has_srid = false;
  if (wkb_flags & MEOS_WKB_SRIDFLAG)
    s->has_srid = true;
  return true;
}

/**
 * @brief Read a network point and advance the parse state forward
 */
Npoint *
npoint_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Does the data we want to read exist? 
   * Flags + */
  if (! wkb_parse_state_check(s, MEOS_WKB_BYTE_SIZE + MEOS_WKB_INT8_SIZE + 
      MEOS_WKB_DOUBLE_SIZE))
    return NULL;
  /* Read the flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  if (! npoint_flags_from_wkb_state(s, wkb_flags))
    return NULL;
  /* Read the SRID, if necessary; a component takes the one of its container,
   * as #cbuffer_from_wkb_state reads it */
  int32_t srid = s->has_srid ? int32_from_wkb_state(s) : s->srid;
  int64 rid = int64_from_wkb_state(s);
  double pos = double_from_wkb_state(s);
  Npoint *result = npoint_make(rid, pos);
  if (! result)
    return NULL;
  /* A stated SRID must be the one of the network (#srid_matches_ways) */
  if (srid != SRID_UNKNOWN && ! srid_matches_ways(srid))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "The SRID of the WKB (%d) does not match the SRID of the network (%d)",
      srid, npoint_srid(result));
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @brief Read a network segment and advance the parse state forward
 * @details Mirrors #npoint_from_wkb_state: the flags of a network point, the
 * optional SRID, then the route identifier and the two positions, validated
 * by #nsegment_make as #nsegment_parse validates them
 */
static Nsegment *
nsegment_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Does the data we want to read exist? Flags + rid + the two positions */
  if (! wkb_parse_state_check(s, MEOS_WKB_BYTE_SIZE + MEOS_WKB_INT8_SIZE +
      MEOS_WKB_DOUBLE_SIZE * 2))
    return NULL;
  /* Read the flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  if (! npoint_flags_from_wkb_state(s, wkb_flags))
    return NULL;
  /* Read the SRID, if necessary; a component takes the one of its container,
   * as #cbuffer_from_wkb_state reads it */
  int32_t srid = s->has_srid ? int32_from_wkb_state(s) : s->srid;
  int64 rid = int64_from_wkb_state(s);
  double pos1 = double_from_wkb_state(s);
  double pos2 = double_from_wkb_state(s);
  Nsegment *result = nsegment_make(rid, pos1, pos2);
  if (! result)
    return NULL;
  /* A stated SRID must be the one of the network (#srid_matches_ways) */
  if (srid != SRID_UNKNOWN && ! srid_matches_ways(srid))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "The SRID of the WKB (%d) does not match the SRID of the network (%d)",
      srid, nsegment_srid(result));
    pfree(result);
    return NULL;
  }
  return result;
}
#endif /* NPOINT */

#if POSE
/**
 * @brief Return the state flags initialized with a byte flag read from the
 * buffer
 */
static bool
pose_flags_from_wkb_state(meos_wkb_parse_state *s, uint8_t wkb_flags)
{
  if (! wkb_dimension_check(s, wkb_flags, MEOS_WKB_XFLAG))
    return false;
  s->hasx = true;
  s->hasz = false;
  s->hast = false;
  s->geodetic = false;
  s->has_srid = false;
  if (wkb_flags & MEOS_WKB_ZFLAG)
    s->hasz = true;
  if (wkb_flags & MEOS_WKB_GEODETICFLAG)
    s->geodetic = true;
  if (wkb_flags & MEOS_WKB_SRIDFLAG)
    s->has_srid = true;
  return true;
}

/**
 * @brief Read a pose and advance the parse state forward
 */
Pose *
pose_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Does the data we want to read exist? */
  // wkb_parse_state_check(s, MEOS_WKB_INT8_SIZE + MEOS_WKB_DOUBLE_SIZE);
  /* Read the flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  if (! pose_flags_from_wkb_state(s, wkb_flags))
    return NULL;
  /* Read the SRID, if necessary; a component takes the one of its container,
   * as #cbuffer_from_wkb_state reads it */
  int32_t srid = s->has_srid ? int32_from_wkb_state(s) : s->srid;
  Pose *result;
  if (s->hasz)
  {
    double x = double_from_wkb_state(s);
    double y = double_from_wkb_state(s);
    double z = double_from_wkb_state(s);
    double W = double_from_wkb_state(s);
    double X = double_from_wkb_state(s);
    double Y = double_from_wkb_state(s);
    double Z = double_from_wkb_state(s);
    result = pose_make3d(x, y, z, W, X, Y, Z, s->geodetic, srid);
  }
  else
  {
    double x = double_from_wkb_state(s);
    double y = double_from_wkb_state(s);
    double theta = double_from_wkb_state(s);
    result = pose_make2d(x, y, theta, s->geodetic, srid);
  }
  return result;
}
#endif /* POSE */

#if POSE
/**
 * @brief Read a pose chain and advance the parse state forward
 * @details The chain writes its flags and its one SRID once, then the number
 * of links, then the values of every link in order. An inner link names no
 * frame of its own, so none of them repeats the SRID
 */
PoseChain *
posechain_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  if (! pose_flags_from_wkb_state(s, wkb_flags))
    return NULL;
  /* Read the SRID, if necessary; a component takes the one of its container,
   * as #cbuffer_from_wkb_state reads it */
  int32_t srid = s->has_srid ? int32_from_wkb_state(s) : s->srid;
  int count = int32_from_wkb_state(s);
  if (count < 1)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Pose chains require at least one link");
    return NULL;
  }
  if (! wkb_length_check(s, count, 1))
    return NULL;
  Pose **poses = palloc(sizeof(Pose *) * count);
  for (int i = 0; i < count; i++)
  {
    /* Only the outer link carries the frame of the chain */
    bool geodetic = (i == 0) ? s->geodetic : false;
    int32_t link_srid = (i == 0) ? srid : SRID_UNKNOWN;
    if (s->hasz)
    {
      double x = double_from_wkb_state(s);
      double y = double_from_wkb_state(s);
      double z = double_from_wkb_state(s);
      double W = double_from_wkb_state(s);
      double X = double_from_wkb_state(s);
      double Y = double_from_wkb_state(s);
      double Z = double_from_wkb_state(s);
      poses[i] = pose_make3d(x, y, z, W, X, Y, Z, geodetic, link_srid);
    }
    else
    {
      double x = double_from_wkb_state(s);
      double y = double_from_wkb_state(s);
      double theta = double_from_wkb_state(s);
      poses[i] = pose_make2d(x, y, theta, geodetic, link_srid);
    }
  }
  PoseChain *result = posechain_make((const Pose **) poses, count);
  pfree_array((void **) poses, count);
  return result;
}
#endif /* POSE */

#if RASTER
/**
 * @brief Read a Raquet raster tile and advance the parse state forward
 * @details The endian flag has already been consumed in
 * #type_from_wkb_state. What remains are the tile header fields followed by
 * the row-major packed pixel bytes, whose length is derived from the width,
 * height and pixel type.
 */
Datum
raquet_from_wkb_state(meos_wkb_parse_state *s)
{
  uint64 quadbin = (uint64) int64_from_wkb_state(s);
  uint8_t pixtype = byte_from_wkb_state(s);
  int32 width = int32_from_wkb_state(s);
  int32 height = int32_from_wkb_state(s);
  bool has_nodata = (bool) byte_from_wkb_state(s);
  double nodata = double_from_wkb_state(s);
  /* The dimensions are read in the type the WKB writes them and tested before
   * they size the payload, since a tile holds at most UINT16_MAX pixels a side */
  if (width <= 0 || height <= 0 || width > UINT16_MAX || height > UINT16_MAX)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "The width and height of a raquet tile in WKB must be between 1 and %d: "
      "%d x %d", UINT16_MAX, width, height);
    return PointerGetDatum(NULL);
  }
  /* A zero size is the unknown-pixel-type signal of #raquet_pixtype_size */
  size_t pixsize = raquet_pixtype_size((MeosPixType) pixtype);
  if (pixsize == 0)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Unknown raquet pixel type in WKB: %u", pixtype);
    return (Datum) 0;
  }
  size_t npixels = (size_t) width * height * pixsize;
  /* Check that there is enough data to read the pixel payload */
  if (! wkb_parse_state_check(s, npixels))
    return (Datum) 0;
  Raquet *result = raquet_make(quadbin, width, height, (MeosPixType) pixtype,
    nodata, has_nodata, s->pos, npixels);
  s->pos += npixels;
  return PointerGetDatum(result);
}
#endif /* RASTER */

/*****************************************************************************/

#if H3 || QUADBIN || S2CELL
/**
 * @brief Return a cell read as a 64-bit integer and advance the parse state
 * @details An error is raised when the integer encodes no cell of the grid of
 * a temporal cell-index type.
 */
static Datum
base_cell_from_wkb_state(meos_wkb_parse_state *s, MeosType temptype)
{
  Datum cell = Int64GetDatum(int64_from_wkb_state(s));
  if (! ensure_valid_cell(cell, temptype))
    return (Datum) 0;
  return cell;
}

/**
 * @brief Read a cell (an h3index, a quadbin or an S2 cell) and advance the
 * parse state forward
 * @details The endian flag was consumed by #type_from_wkb. Consume the SRID
 * flag and the optional SRID — which, if present, must be WGS84 (EPSG:4326),
 * the one the grid of the cell fixes — then read the cell id (int8) with
 * #base_cell_from_wkb_state, as a temporal cell reads its values, returning
 * its error value on an error
 */
static Datum
cell_from_wkb_state(meos_wkb_parse_state *s, MeosType temptype)
{
  /* Read the flags; consume the SRID only when it is present */
  uint8_t wkb_flags = byte_from_wkb_state(s);
  if (wkb_flags & MEOS_WKB_SRIDFLAG)
  {
    int32_t srid = int32_from_wkb_state(s);
    if (srid != SRID_DEFAULT)
    {
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "Only SRID %d (WGS84) is accepted for the type %s, received %d",
        SRID_DEFAULT, meostype_name(temptype_basetype(temptype)), srid);
      return (Datum) 0;
    }
  }
  return base_cell_from_wkb_state(s, temptype);
}
#endif /* H3 || QUADBIN || S2CELL */

/**
 * @brief Return a base value from its WKB representation
 */
static Datum
base_from_wkb_state(meos_wkb_parse_state *s)
{
  Datum result;
  switch (s->basetype)
  {
    case T_BOOL:
      result = BoolGetDatum(byte_from_wkb_state(s));
      break;
    case T_INT4:
      result = Int32GetDatum(int32_from_wkb_state(s));
      break;
    case T_INT8:
      result = Int64GetDatum(int64_from_wkb_state(s));
      break;
    case T_FLOAT8:
      result = Float8GetDatum(double_from_wkb_state(s));
      break;
    case T_DOUBLE2:
    {
      double2 *d = palloc(sizeof(double2));
      d->a = double_from_wkb_state(s);
      d->b = double_from_wkb_state(s);
      result = Double2PGetDatum(d);
      break;
    }
    case T_DOUBLE3:
    {
      double3 *d = palloc(sizeof(double3));
      d->a = double_from_wkb_state(s);
      d->b = double_from_wkb_state(s);
      d->c = double_from_wkb_state(s);
      result = Double3PGetDatum(d);
      break;
    }
    case T_DOUBLE4:
    {
      double4 *d = palloc(sizeof(double4));
      d->a = double_from_wkb_state(s);
      d->b = double_from_wkb_state(s);
      d->c = double_from_wkb_state(s);
      d->d = double_from_wkb_state(s);
      result = Double4PGetDatum(d);
      break;
    }
    case T_DATE:
      result = DateADTGetDatum(date_from_wkb_state(s));
      break;
    case T_TIMESTAMPTZ:
      result = TimestampTzGetDatum(timestamp_from_wkb_state(s));
      break;
    case T_TEXT:
      result = PointerGetDatum(text_from_wkb_state(s));
      break;
    case T_GEOMETRY:
    case T_GEOGRAPHY:
      result = PointerGetDatum(geo_from_wkb_state(s));
      break;
#if CBUFFER
    case T_CBUFFER:
      result = PointerGetDatum(cbuffer_from_wkb_state(s, true));
      break;
#endif /* CBUFFER */
#if H3
    case T_H3INDEX:
      /* h3index is a uint64 cell id, wire-format identical to int8. */
      result = base_cell_from_wkb_state(s, T_TH3INDEX);
      break;
#endif /* H3 */
#if JSON
    case T_JSONB:
      result = PointerGetDatum(jsonb_from_wkb_state(s));
      break;
#endif /* JSON */
#if NPOINT
    case T_NPOINT:
      result = PointerGetDatum(npoint_from_wkb_state(s));
      break;
#endif /* NPOINT */
#if POINTCLOUD
    case T_PCPOINT:
    case T_PCPATCH:
      result = PointerGetDatum(pcvalue_from_wkb_state(s, s->basetype));
      break;
#endif /* POINTCLOUD */
#if POSE
    case T_POSE:
      result = PointerGetDatum(pose_from_wkb_state(s));
      break;
    case T_POSECHAIN:
      result = PointerGetDatum(posechain_from_wkb_state(s));
      break;
#endif /* POSE */
#if QUADBIN
    case T_QUADBIN:
      /* quadbin is a uint64 cell id, wire-format identical to int8. */
      result = base_cell_from_wkb_state(s, T_TQUADBIN);
      break;
#endif /* QUADBIN */
#if S2CELL
    case T_S2CELL:
      /* an S2 cell is a uint64 cell id, wire-format identical to int8 */
      result = base_cell_from_wkb_state(s, T_TS2CELL);
      break;
#endif /* S2CELL */
    default: /* Error! */
      s->error = true;
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "Unknown base type in WKB string: %s", meostype_name(s->basetype));
      return (Datum) 0;
  }
  /* A reader that fails returns no value of a type passed by reference */
  if (! result && ! basetype_byvalue(s->basetype))
    s->error = true;
  return result;
}

/**
 * @brief Return the size of a span base value from its WKB representation
 */
static size_t
span_basevalue_from_wkb_size(const meos_wkb_parse_state *s)
{
  assert(span_basetype(s->basetype));
  switch (s->basetype)
  {
    case T_INT4:
      return sizeof(int);
    case T_INT8:
      return sizeof(int64);
    case T_FLOAT8:
      return sizeof(double);
    case T_TIMESTAMPTZ:
      return sizeof(TimestampTz);
  }
  return 0; /* Error */
}

/**
 * @brief Return the bound flags initialized from their WKB representation
 */
static void
bounds_from_wkb_state(uint8_t wkb_bounds, bool *lower_inc, bool *upper_inc)
{
  if (wkb_bounds & MEOS_WKB_LOWER_INC)
    *lower_inc = true;
  else
    *lower_inc = false;
  if (wkb_bounds & MEOS_WKB_UPPER_INC)
    *upper_inc = true;
  else
    *upper_inc = false;
  return;
}

/**
 * @brief Return a span from its WKB representation when reading the component
 * spans of a span set (iterator function)
 * @details A span set does not repeat the span type for every component.
 */
static void
span_from_wkb_state_iter(meos_wkb_parse_state *s, Span *result)
{
  /* Read the span bounds */
  uint8_t wkb_bounds = (uint8_t) byte_from_wkb_state(s);
  bool lower_inc, upper_inc;
  bounds_from_wkb_state(wkb_bounds, &lower_inc, &upper_inc);

  /* Does the data we want to read exist? */
  size_t size = 2 * span_basevalue_from_wkb_size(s);
  wkb_parse_state_check(s, size);

  /* Read the values and create the span, which #span_set fills only when
   * the bounds make a valid span */
  Datum lower = base_from_wkb_state(s);
  Datum upper = base_from_wkb_state(s);
  memset(result, 0, sizeof(Span));
  if (s->error)
    return;
  span_set(lower, upper, lower_inc, upper_inc, s->basetype, s->spantype,
    result);
  if (result->spantype != s->spantype)
    s->error = true;
  return;
}

/**
 * @brief Return a span from its WKB representation
 */
Span
span_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the span type */
  uint16_t wkb_spantype = int16_from_wkb_state(s);
  Span result;
  /* Ensure the WKB type code belongs to the span family before trusting it;
   * a valid-hex buffer of another family would otherwise corrupt memory */
  if (! span_type(wkb_spantype))
  {
    s->error = true;
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid span type code in WKB string: %d", wkb_spantype);
    memset(&result, 0, sizeof(Span));
    return result;
  }
  s->spantype = (uint8_t) wkb_spantype;
  s->basetype = spantype_basetype(wkb_spantype);
  span_from_wkb_state_iter(s, &result);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return a span set from its WKB representation
 */
static SpanSet *
spanset_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the span type */
  uint16_t wkb_spansettype = int16_from_wkb_state(s);
  /* Ensure the WKB type code belongs to the span set family before trusting it */
  if (! spanset_type(wkb_spansettype))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid span set type code in WKB string: %d", wkb_spansettype);
    return NULL;
  }
  /* For template classes it is necessary to store the specific type */
  s->type = (uint8_t) wkb_spansettype;
  s->spantype = spansettype_spantype(s->type);
  s->basetype = spantype_basetype(s->spantype);

  /* Read the number of spans and allocate space for them */
  int count = int32_from_wkb_state(s);
  if (! wkb_length_check(s, count, 1))
    return NULL;
  Span *spans = palloc(sizeof(Span) * count);

  /* Read and create the span set */
  for (int i = 0; i < count; i++)
  {
    span_from_wkb_state_iter(s, &spans[i]);
    if (s->error)
    {
      pfree(spans);
      return NULL;
    }
  }
  return spanset_make_free(spans, count, NORMALIZE, ORDER_NO);
}

/*****************************************************************************/

/**
 * @brief Parse the WKB flags
 */
void
set_flags_from_wkb_state(meos_wkb_parse_state *s, uint8_t wkb_flags)
{
  s->hasz = false;
  s->geodetic = false;
  s->has_srid = false;
  if (wkb_flags & MEOS_WKB_ORDERED)
    s->ordered = true;
  /* The Z and geodetic bits state what a base type derives from its own flags */
  if (spatial_basetype(s->basetype))
  {
    if (wkb_flags & MEOS_WKB_ZFLAG)
      s->hasz = true;
    if (wkb_flags & MEOS_WKB_GEODETICFLAG)
      s->geodetic = true;
  }
  /* The SRID bit states whether the writer put an SRID on the wire, which the
   * form is self-describing about: a set of a base type deriving no flags of
   * its own still carries one when its elements have an SRID. Deciding it here
   * from anything but the bit desynchronises the reader from
   * #set_flags_to_wkb_buf and the count is then read from the SRID's bytes. */
  if (wkb_flags & MEOS_WKB_SRIDFLAG)
    s->has_srid = true;
  return;
}

/**
 * @brief Return a set from its WKB representation
 */
static Set *
set_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the set type */
  uint16_t wkb_settype = int16_from_wkb_state(s);
  /* Ensure the WKB type code belongs to the set family before trusting it */
  if (! set_type(wkb_settype))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid set type code in WKB string: %d", wkb_settype);
    return NULL;
  }
  /* For template classes it is necessary to store the specific type */
  s->type = (uint8_t) wkb_settype;
  s->basetype = settype_basetype(s->type);
  /* Read the flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  set_flags_from_wkb_state(s, wkb_flags);
  /* Read the SRID, if necessary */
  if (s->has_srid)
    s->srid = int32_from_wkb_state(s);

  /* Read the number of values and allocate space for them */
  int count = int32_from_wkb_state(s);
  if (! wkb_length_check(s, count, 1))
    return NULL;
  Datum *values = palloc(sizeof(Datum) * count);

  /* Read and create the set */
  for (int i = 0; i < count; i++)
  {
    values[i] = base_from_wkb_state(s);
    if (s->error)
    {
      /* A refused value may be read already */
      if (values[i])
        DATUM_FREE(values[i], s->basetype);
      for (int j = 0; j < i; j++)
        DATUM_FREE(values[j], s->basetype);
      pfree(values);
      return NULL;
    }
  }
  /* The set copies the values read */
  Set *result = set_make(values, count, s->basetype, ORDER_NO);
  for (int i = 0; i < count; i++)
    DATUM_FREE(values[i], s->basetype);
  pfree(values);
  /* A spatial set whose elements carry no SRID of their own (a cell, a network
   * point, a point cloud value) has the one its type fixes, not the one read
   * from the header, so a header stating another one contradicts the value */
  if (result && s->has_srid && spatialset_type(s->type))
  {
    int32_t srid = spatialset_srid(result);
    if (srid != SRID_UNKNOWN && srid != s->srid)
    {
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "The SRID of the WKB (%d) does not match the SRID of the %s (%d)",
        s->srid, meostype_name(s->type), srid);
      pfree(result);
      return NULL;
    }
  }
  return result;
}

/*****************************************************************************/

/**
 * @brief Return the state flags initialized according to a box byte flag read
 * from the buffer
 */
static bool
tbox_flags_from_wkb_state(meos_wkb_parse_state *s, uint8_t wkb_flags)
{
  if (! wkb_dimension_check(s, wkb_flags, MEOS_WKB_XFLAG | MEOS_WKB_TFLAG))
    return false;
  s->hasx = false;
  s->hast = false;
  if (wkb_flags & MEOS_WKB_XFLAG)
    s->hasx = true;
  if (wkb_flags & MEOS_WKB_TFLAG)
    s->hast = true;
  return true;
}

/**
 * @brief Return a temporal box from its WKB representation
 */
static TBox *
tbox_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the temporal flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  if (! tbox_flags_from_wkb_state(s, wkb_flags))
    return NULL;

  /* Read and create the box */
  Span span, period;
  /* Read the temporal dimension if any */
  if (s->hast)
    period = span_from_wkb_state(s);
  /* Read the value dimension if any */
  if (s->hasx)
    span = span_from_wkb_state(s);
  /* Create the temporal box */
  return tbox_make(s->hasx ? &span : NULL, s->hast ? &period : NULL);
}

/*****************************************************************************/

/**
 * @brief Return the state flags initialized with a byte flag read from the
 * buffer
 */
static bool
stbox_flags_from_wkb_state(meos_wkb_parse_state *s, uint8_t wkb_flags)
{
  if (! wkb_dimension_check(s, wkb_flags, MEOS_WKB_XFLAG | MEOS_WKB_TFLAG))
    return false;
  s->hasx = false;
  s->hasz = false;
  s->hast = false;
  s->geodetic = false;
  s->has_srid = false;
  if (wkb_flags & MEOS_WKB_XFLAG)
    s->hasx = true;
  if (wkb_flags & MEOS_WKB_ZFLAG)
    s->hasz = true;
  if (wkb_flags & MEOS_WKB_TFLAG)
    s->hast = true;
  if (wkb_flags & MEOS_WKB_GEODETICFLAG)
    s->geodetic = true;
  if (wkb_flags & MEOS_WKB_SRIDFLAG)
    s->has_srid = true;
  return true;
}

/**
 * @brief Return a spatiotemporal box from its WKB representation
 */
static STBox *
stbox_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the temporal flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  if (! stbox_flags_from_wkb_state(s, wkb_flags))
    return NULL;

  /* Read the SRID, if necessary; a geodetic box writing none is in WGS84
   * (EPSG:4326), as #temporal_from_wkb_state reads a geodetic value and
   * #stbox_parse a geodetic box */
  if (s->has_srid)
    s->srid = int32_from_wkb_state(s);
  s->srid = srid_geodetic_default(s->srid, s->geodetic);

  /* Read and create the box */
  double xmin = 0, xmax = 0, ymin = 0, ymax = 0, zmin = 0, zmax = 0;
  Span period;
  if (s->hast)
    period = span_from_wkb_state(s);
  if (s->hasx)
  {
    xmin = double_from_wkb_state(s);
    xmax = double_from_wkb_state(s);
    ymin = double_from_wkb_state(s);
    ymax = double_from_wkb_state(s);
    if (s->hasz)
    {
      zmin = double_from_wkb_state(s);
      zmax = double_from_wkb_state(s);
    }
  }
  return stbox_make(s->hasx, s->hasz, s->geodetic, s->srid,
    xmin, xmax, ymin, ymax, zmin, zmax, s->hast ? &period : NULL);
}

#if POINTCLOUD
/**
 * @brief Return a point cloud box from its WKB representation
 * @details A TPCBox begins with a whole STBox, so its WKB is the one of that
 * STBox, read by #stbox_from_wkb_state, followed by the pcid; the SRID the
 * value states is reconciled with the schema of the pcid by
 * #tpcbox_resolve_srid, as #tpcbox_parse reconciles it
 */
static TPCBox *
tpcbox_from_wkb_state(meos_wkb_parse_state *s)
{
  STBox *box = stbox_from_wkb_state(s);
  if (! box)
    return NULL;
  uint32_t pcid = (uint32_t) int32_from_wkb_state(s);
  int32_t srid;
  if (! tpcbox_resolve_srid(box->srid, pcid, MEOS_ERR_WKB_INPUT, &srid))
  {
    pfree(box);
    return NULL;
  }
  TPCBox *result = tpcbox_srid_make(MEOS_FLAGS_GET_X(box->flags),
    MEOS_FLAGS_GET_Z(box->flags), MEOS_FLAGS_GET_T(box->flags),
    MEOS_FLAGS_GET_GEODETIC(box->flags), srid, pcid, box->xmin, box->xmax,
    box->ymin, box->ymax, box->zmin, box->zmax,
    MEOS_FLAGS_GET_T(box->flags) ? &box->period : NULL);
  pfree(box);
  return result;
}
#endif /* POINTCLOUD */

/*****************************************************************************/

/**
 * @brief Set the flags of a WKB parse state from a WKB type number
 * @details The function takes in an unknown kind of WKB type number and
 * ensures it comes out as an extended WKB type number with the
 * `Z/GEODETIC/SRID/LINEAR_INTERP` flags masked onto the high bits.
 */
void
temporal_flags_from_wkb_state(meos_wkb_parse_state *s, uint8_t wkb_flags)
{
  s->hasx = true;
  s->hast = true;
  s->hasz = false;
  s->geodetic = false;
  s->has_srid = false;
  /* Get the interpolation */
  s->interp = MEOS_WKB_GET_INTERP(wkb_flags);
  /* Get the flags */
  if (tspatial_type(s->temptype))
  {
    if (wkb_flags & MEOS_WKB_ZFLAG)
      s->hasz = true;
    if (wkb_flags & MEOS_WKB_GEODETICFLAG)
      s->geodetic = true;
    if (wkb_flags & MEOS_WKB_SRIDFLAG)
      s->has_srid = true;
  }
  /* Mask off the upper flags to get the subtype */
  uint8 subtype = wkb_flags & (uint8_t) 0x03;
  switch (subtype)
  {
    case TINSTANT:
      s->subtype = TINSTANT;
      break;
    case TSEQUENCE:
      s->subtype = TSEQUENCE;
      break;
    case TSEQUENCESET:
      s->subtype = TSEQUENCESET;
      break;
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "Unknown WKB flags: %d", wkb_flags);
      break;
  }
  return;
}

/**
 * @brief Return a temporal instant from its WKB representation
 * @details The function reads the base type value and the timestamp and
 * advances the parse state forward appropriately. It starts reading it just
 * after the endian byte, the temporal type (an @p int16), and the temporal
 * flags byte.
 */
static inline TInstant *
tinstant_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the values from the buffer and create the instant */
  Datum value = base_from_wkb_state(s);
  TimestampTz t = timestamp_from_wkb_state(s);
  if (s->error)
  {
    if (value)
      DATUM_FREE(value, s->basetype);
    return NULL;
  }
  return tinstant_make_free(value, s->temptype, t);
}

/**
 * @brief Return a temporal instant array from its WKB representation
 */
static TInstant **
tinstarr_from_wkb_state(meos_wkb_parse_state *s, int count)
{
  TInstant **result = palloc(sizeof(TInstant *) * count);
  for (int i = 0; i < count; i++)
  {
    result[i] = tinstant_from_wkb_state(s);
    if (! result[i])
    {
      pfree_array((void **) result, i);
      return NULL;
    }
  }
  return result;
}

/**
 * @brief Return a temporal sequence value from its WKB representation
 */
static TSequence *
tsequence_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Get the number of instants */
  int count = int32_from_wkb_state(s);
  if (! wkb_length_check(s, count, 1))
    return NULL;
  /* Get the period bounds */
  uint8_t wkb_bounds = (uint8_t) byte_from_wkb_state(s);
  bool lower_inc, upper_inc;
  bounds_from_wkb_state(wkb_bounds, &lower_inc, &upper_inc);
  /* Parse the instants */
  TInstant **instants = tinstarr_from_wkb_state(s, count);
  if (! instants)
    return NULL;
  return tsequence_make_free(instants, count, lower_inc, upper_inc, s->interp,
    NORMALIZE);
}

/**
 * @brief Return a temporal sequence set from its WKB representation
 */
static TSequenceSet *
tsequenceset_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Get the number of sequences */
  int count = int32_from_wkb_state(s);
  if (! wkb_length_check(s, count, 1))
    return NULL;
  /* Parse the sequences */
  TSequence **sequences = palloc(sizeof(TSequence *) * count);
  for (int i = 0; i < count; i++)
  {
    /* Get the number of instants */
    int ninst = int32_from_wkb_state(s);
    if (! wkb_length_check(s, ninst, 1))
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
    /* Get the period bounds */
    uint8_t wkb_bounds = (uint8_t) byte_from_wkb_state(s);
    bool lower_inc, upper_inc;
    bounds_from_wkb_state(wkb_bounds, &lower_inc, &upper_inc);
    /* Parse the instants */
    TInstant **instants = tinstarr_from_wkb_state(s, ninst);
    if (! instants)
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
    sequences[i] = tsequence_make_free(instants, ninst, lower_inc, upper_inc,
      s->interp, NORMALIZE);
    if (! sequences[i])
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
  }
  return tsequenceset_make_free(sequences, count, NORMALIZE);
}

/**
 * @brief Return a temporal value from its WKB representation
 */
static Temporal *
temporal_from_wkb_state(meos_wkb_parse_state *s)
{
  /* Read the temporal type */
  uint16_t wkb_temptype = int16_from_wkb_state(s);
  /* Ensure the WKB type code is a temporal type before trusting it; a valid-hex
   * buffer of another family (e.g. a tstzspan) would otherwise be parsed as a
   * temporal structure and corrupt memory */
  if (! temporal_type(wkb_temptype))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid temporal type code in WKB string: %d", wkb_temptype);
    return NULL;
  }
  s->temptype = (uint8_t) wkb_temptype;
  s->basetype = temptype_basetype(s->temptype);

  /* Read the temporal and interpolation flags */
  uint8_t wkb_flags = (uint8_t) byte_from_wkb_state(s);
  temporal_flags_from_wkb_state(s, wkb_flags);

  /* Read the SRID, if necessary; a geodetic value writing none is in WGS84
   * (EPSG:4326) */
  if (s->has_srid)
    s->srid = int32_from_wkb_state(s);
  s->srid = srid_geodetic_default(s->srid, s->geodetic);

#if RGEO
  GSERIALIZED *gs = NULL;
  MeosType temptype_orig = SRID_UNKNOWN;
  if (s->temptype == T_TRGEOMETRY)
  {
    gs = geo_from_wkb_state(s);
    if (! gs)
      return NULL;
    /* We change the temptype to T_TPose to read a temporal pose and construct
    * the temporal rigid geometry from the geometry and the temporal pose */
    temptype_orig = T_TRGEOMETRY;
    s->temptype = T_TPOSE;
  }
#endif /* RGEO */

#if POINTCLOUD
  /* Absorb an embedded pgPointCloud schema (option-b WKB blobs).
   * Layout: pcid (int32) + xml_len (int32) + xml_bytes.  When the
   * receiving backend doesn't already know this pcid, register the
   * parsed schema + XML so subsequent meos_pc_schema(pcid) lookups
   * succeed without needing the pointcloud_formats catalog row. */
  if ((s->temptype == T_TPCPOINT || s->temptype == T_TPCPATCH) &&
      (wkb_flags & MEOS_WKB_PCSCHEMAFLAG))
  {
    int32_t pcid_in = int32_from_wkb_state(s);
    int32_t xml_len = int32_from_wkb_state(s);
    if (! wkb_length_check(s, xml_len, 0))
      return NULL;
    /* Only parse + register if we don't already have it cached. Asking
     * through the resolution that answers a miss is what makes the blob's own
     * schema reach the parse below: the reader is here precisely because the
     * pcid may be one this process does not know. */
    if (meos_pc_schema_lookup((uint32_t) pcid_in) == NULL)
    {
      char *xml = palloc((size_t) xml_len + 1);
      memcpy(xml, s->pos, (size_t) xml_len);
      xml[xml_len] = '\0';
      if (meos_pc_parse_xml_fn == NULL)
      {
        pfree(xml);
        meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
          "WKB blob carries an embedded pgPointCloud schema for pcid=%u "
          "but no XML-parse hook is installed (call mobilitydb_init)",
          (uint32) pcid_in);
        return NULL;
      }
      PCSCHEMA *parsed = meos_pc_parse_xml_fn((uint32_t) pcid_in, xml);
      if (! parsed)
      {
        pfree(xml);
        meos_error(ERROR, MEOS_ERR_WKB_INPUT,
          "Failed to parse embedded pgPointCloud schema XML for pcid=%u",
          (uint32) pcid_in);
        return NULL;
      }
      meos_pc_schema_register_embedded((uint32_t) pcid_in, parsed, xml);
      pfree(xml);
    }
    s->pos += xml_len;
  }
#endif /* POINTCLOUD */

  /* Read the temporal value */
  Temporal *res;
  assert(temptype_subtype(s->subtype));
  switch (s->subtype)
  {
    case TINSTANT:
      res = (Temporal *) tinstant_from_wkb_state(s);
      break;
    case TSEQUENCE:
      res = (Temporal *) tsequence_from_wkb_state(s);
      break;
    default: /* TSEQUENCESET */
      res = (Temporal *) tsequenceset_from_wkb_state(s);
  }

  /* A header that states an SRID states the one of the value. The values of
   * the network points, the cell indexes and the point clouds take no SRID
   * from the header, so a header stating another one contradicts the value */
  if (res && s->has_srid && tspatial_type(s->temptype))
  {
    int32_t srid = tspatial_srid(res);
    if (srid != SRID_UNKNOWN && srid != s->srid)
    {
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "The SRID of the WKB (%d) does not match the SRID of the %s (%d)",
        s->srid, meostype_name(s->temptype), srid);
      pfree(res);
      return NULL;
    }
  }

#if RGEO
  if (s->temptype == T_TPOSE && temptype_orig == T_TRGEOMETRY)
  {
    if (! res)
    {
      pfree(gs);
      return NULL;
    }
    Temporal *result = geometry_tpose_to_trgeometry(gs, res);
    pfree(gs); pfree(res);
    return result;
  }
#endif /* RGEO */
  return res;
}

/*****************************************************************************/

/**
 * @brief Read a value from its Well-Known Binary (WKB) representation
 * @details The reader of each type goes on past an error it raises, as
 * #double_from_wkb_state refuses a NaN and #wkb_parse_state_check a short
 * buffer, so the value it returns may hold what it refused; #type_from_wkb
 * drops that value
 */
static Datum
type_from_wkb_read(const uint8_t *wkb, size_t size, MeosType type)
{
  meos_wkb_parse_state s;
  if (! wkb_parse_state_start(&s, wkb, size))
  {
    /* An empty string has no starting byte, which raised the error */
    if (! s.error)
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "Invalid endian flag value in WKB string.");
    return 0;
  }

  /* After consuming the endian flag, set the component flag a true so when
   * reading the base types there is no endian flag */

  /* A value whose body does not state its type carries it in its header,
   * which must be the type asked for, as #span_from_wkb_state refuses a
   * foreign span type */
  if (wkb_header_states_type(type))
  {
    int16_t wkb_type = int16_from_wkb_state(&s);
    if (s.error)
      return 0;
    if (wkb_type != (int16_t) type)
    {
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "Invalid type code in WKB string: %d, the WKB of a %s states %d",
        wkb_type, meostype_name(type), (int) type);
      return 0;
    }
  }

  /* Call the type-specific function */
  s.type = type;
  if (set_type(type))
    return PointerGetDatum(set_from_wkb_state(&s));
  if (span_type(type))
  {
    Span *span = palloc(sizeof(Span));
    /* Unlike the pointer-returning readers, span_from_wkb_state returns a
     * Span by value, so on a foreign type code it can only return a zeroed
     * struct (non-NULL once wrapped). Honour the same NULL contract as the
     * other families: reset the error state, parse, and fail if the reader
     * raised an error (the type-code guard in span_from_wkb_state). In the
     * PostgreSQL extension a foreign type code ends the statement where it
     * is raised, so meos_errno() stays 0. */
    meos_errno_reset();
    *span = span_from_wkb_state(&s);
    if (s.error || meos_errno() != 0)
    {
      pfree(span);
      return (Datum) 0;
    }
    return PointerGetDatum(span);
  }
  if (spanset_type(type))
    return PointerGetDatum(spanset_from_wkb_state(&s));
  if (type == T_TBOX)
    return PointerGetDatum(tbox_from_wkb_state(&s));
  if (type == T_STBOX)
    return PointerGetDatum(stbox_from_wkb_state(&s));
#if POINTCLOUD
  if (type == T_TPCBOX)
    return PointerGetDatum(tpcbox_from_wkb_state(&s));
#endif /* POINTCLOUD */
#if CBUFFER
  if (type == T_CBUFFER)
    return PointerGetDatum(cbuffer_from_wkb_state(&s, false));
#endif /* CBUFFER */
#if H3
  if (type == T_H3INDEX)
    return cell_from_wkb_state(&s, T_TH3INDEX);
#endif /* H3 */
#if JSON
  if (type == T_JSONB)
    return PointerGetDatum(jsonb_from_wkb_state(&s));
#endif /* JSON */
#if NPOINT
  if (type == T_NPOINT)
    return PointerGetDatum(npoint_from_wkb_state(&s));
  if (type == T_NSEGMENT)
    return PointerGetDatum(nsegment_from_wkb_state(&s));
#endif /* NPOINT */
#if POSE
  if (type == T_POSE)
    return PointerGetDatum(pose_from_wkb_state(&s));
  if (type == T_POSECHAIN)
    return PointerGetDatum(posechain_from_wkb_state(&s));
#endif /* POSE */
#if QUADBIN
  if (type == T_QUADBIN)
    return cell_from_wkb_state(&s, T_TQUADBIN);
#endif /* QUADBIN */
#if RASTER
  if (type == T_RAQUET)
    return raquet_from_wkb_state(&s);
#endif /* RASTER */
#if S2CELL
  if (type == T_S2CELL)
    return cell_from_wkb_state(&s, T_TS2CELL);
#endif /* S2CELL */
  if (temporal_type(type))
    return PointerGetDatum(temporal_from_wkb_state(&s));
  /* Error! */
  meos_error(ERROR, MEOS_ERR_WKB_INPUT,
    "Unknown type in WKB string: %s", meostype_name(type));
  return 0;
}

/**
 * @brief Return a value from its Well-Known Binary (WKB) representation
 * @details A value whose reading raised an error, such as a NaN refused by
 * #double_from_wkb_state, is dropped, so that the caller receives no value
 * holding what the reader refused: the rule the span arm of
 * #type_from_wkb_read applies, applied to every type
 */
Datum
type_from_wkb(const uint8_t *wkb, size_t size, MeosType type)
{
  int last_errno = meos_errno_reset();
  Datum result = type_from_wkb_read(wkb, size, type);
  if (meos_errno())
  {
    if (result && ! basetype_byvalue(type))
      pfree(DatumGetPointer(result));
    return 0;
  }
  meos_errno_restore(last_errno);
  return result;
}

/**
 * @brief Return a value from its HexEWKB representation
 */
Datum
type_from_hexwkb(const char *hexwkb, size_t size, MeosType type)
{
  uint8_t *wkb = bytes_from_hexbytes(hexwkb, size);
  /* A string of an odd length, or one carrying a character that is not a
   * hexadecimal digit, encodes nothing */
  if (! wkb)
    return (Datum) 0;
  Datum result = type_from_wkb(wkb, size / 2, type);
  pfree(wkb);
  return result;
}

/**
 * @ingroup meos_internal_setspan_inout
 * @brief Return the MEOS type tag encoded in the header of a hex-encoded
 * Well-Known Binary (WKB) string, without parsing the whole value
 * @details Every value of MEOS writes its concrete @p MeosType as a 16-bit
 * tag immediately after the endian flag, the point cloud values and the
 * Raquet tiles excepted, whose WKB is that of their own format; this function
 * peeks that tag so a caller can dispatch on the concrete type at runtime.
 * @param[in] hexwkb HexWKB string
 * @return The concrete @p MeosType, or @p T_UNKNOWN when @p hexwkb is null,
 * shorter than a header, not a string of hexadecimal digit pairs, has an
 * invalid endian flag, or encodes a value out of the known type range
 */
MeosType
meos_typeof_hexwkb(const char *hexwkb)
{
  /* This is a non-throwing discriminator: a null, short, or malformed input
   * yields T_UNKNOWN rather than raising, so it can be called speculatively */
  if (! hexwkb)
    return T_UNKNOWN;
  size_t size = strlen(hexwkb);
  /* A header needs at least the endian flag (1 byte = 2 hex digits) and the
   * 16-bit type tag (2 bytes = 4 hex digits) */
  if (size < 6 || size % 2)
    return T_UNKNOWN;
  uint8_t *wkb = bytes_from_hexbytes(hexwkb, size);
  /* A character that is not a hexadecimal digit encodes nothing */
  if (! wkb)
    return T_UNKNOWN;
  meos_wkb_parse_state s;
  if (! wkb_parse_state_start(&s, wkb, size / 2))
  {
    pfree(wkb);
    return T_UNKNOWN;
  }
  /* Read the 16-bit type tag */
  uint16_t wkb_type = (uint16_t) int16_from_wkb_state(&s);
  pfree(wkb);
  /* Validate against the known type range */
  if (wkb_type == T_UNKNOWN || wkb_type >= NUM_MEOS_TYPES)
    return T_UNKNOWN;
  return (MeosType) wkb_type;
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal boolean instant from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TInstant *
tboolinst_from_mfjson(json_object *mfjson)
{
  return tinstant_from_mfjson(mfjson, false, 0, T_TBOOL);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal integer instant from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TInstant *
tintinst_from_mfjson(json_object *mfjson)
{
  return tinstant_from_mfjson(mfjson, false, 0, T_TINT);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal big integer instant from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TInstant *
tbigintinst_from_mfjson(json_object *mfjson)
{
  return tinstant_from_mfjson(mfjson, false, 0, T_TBIGINT);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal float instant from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TInstant *
tfloatinst_from_mfjson(json_object *mfjson)
{
  return tinstant_from_mfjson(mfjson, false, 0, T_TFLOAT);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal text instant from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TInstant *
ttextinst_from_mfjson(json_object *mfjson)
{
  return tinstant_from_mfjson(mfjson, false, 0, T_TTEXT);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal boolean sequence from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequence *
tboolseq_from_mfjson(json_object *mfjson)
{
  return tsequence_from_mfjson(mfjson, false, 0, T_TBOOL, STEP);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal integer sequence from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequence *
tintseq_from_mfjson(json_object *mfjson)
{
  return tsequence_from_mfjson(mfjson, false, 0, T_TINT, STEP);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal big integer sequence from its MF-JSON
 * representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequence *
tbigintseq_from_mfjson(json_object *mfjson)
{
  return tsequence_from_mfjson(mfjson, false, 0, T_TBIGINT, STEP);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal float sequence from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequence *
tfloatseq_from_mfjson(json_object *mfjson, interpType interp)
{
  return tsequence_from_mfjson(mfjson, false, 0, T_TFLOAT, interp);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal text sequence from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequence *
ttextseq_from_mfjson(json_object *mfjson)
{
  return tsequence_from_mfjson(mfjson, false, 0, T_TTEXT, STEP);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal boolean sequence set from its MF-JSON
 * representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequenceSet *
tboolseqset_from_mfjson(json_object *mfjson)
{
  return tsequenceset_from_mfjson(mfjson, false, 0, T_TBOOL, STEP);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal integer sequence set from its MF-JSON
 * representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequenceSet *
tintseqset_from_mfjson(json_object *mfjson)
{
  return tsequenceset_from_mfjson(mfjson, false, 0, T_TINT, STEP);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal big integer sequence set from its MF-JSON
 * representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequenceSet *
tbigintseqset_from_mfjson(json_object *mfjson)
{
  return tsequenceset_from_mfjson(mfjson, false, 0, T_TBIGINT, STEP);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal float sequence set from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequenceSet *
tfloatseqset_from_mfjson(json_object *mfjson, interpType interp)
{
  return tsequenceset_from_mfjson(mfjson, false, 0, T_TFLOAT, interp);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal text sequence set from its MF-JSON representation
 * @param[in] mfjson MFJSON object
 * @csqlfn #Temporal_from_mfjson()
 */
inline TSequenceSet *
ttextseqset_from_mfjson(json_object *mfjson)
{
  return tsequenceset_from_mfjson(mfjson, false, 0, T_TTEXT, STEP);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal boolean from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
tbool_from_mfjson(const char *mfjson)
{
  return temporal_from_mfjson(mfjson, T_TBOOL);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal integer from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
tint_from_mfjson(const char *mfjson)
{
  return temporal_from_mfjson(mfjson, T_TINT);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal big integer from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
tbigint_from_mfjson(const char *mfjson)
{
  return temporal_from_mfjson(mfjson, T_TBIGINT);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal float from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
tfloat_from_mfjson(const char *mfjson)
{
  return temporal_from_mfjson(mfjson, T_TFLOAT);
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal text from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
ttext_from_mfjson(const char *mfjson)
{
  return temporal_from_mfjson(mfjson, T_TTEXT);
}

/*****************************************************************************
 * WKB and HexWKB input functions for set and span types
 *****************************************************************************/

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its Well-Known Binary (WKB) representation
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Set_recv(), #Set_from_wkb()
 */
Set *
set_from_wkb(const uint8 *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  /* We pass ANY set type, the actual type is read from the byte string */
  return DatumGetSetP(type_from_wkb(wkb, size, T_INTSET));
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a set from its ASCII hex-encoded Well-Known Binary (WKB)
 * representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Set_from_hexwkb()
 */
Set *
set_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  size_t size = strlen(hexwkb);
  /* We pass ANY set type, the actual type is read from the byte string */
  return DatumGetSetP(type_from_hexwkb(hexwkb, size, T_INTSET));
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a span from its Well-Known Binary (WKB) representation
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Span_recv(), #Span_from_wkb()
 */
Span *
span_from_wkb(const uint8 *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  /* We pass ANY span type, the actual type is read from the byte string */
  return DatumGetSpanP(type_from_wkb(wkb, size, T_INTSPAN));
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a span from its ASCII hex-encoded Well-Known Binary (WKB)
 * representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Span_from_hexwkb()
 */
Span *
span_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  size_t size = strlen(hexwkb);
  /* We pass ANY span type, the actual type is read from the byte string */
  return DatumGetSpanP(type_from_hexwkb(hexwkb, size, T_INTSPAN));
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a span set from its Well-Known Binary (WKB) representation
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Spanset_recv(), #Spanset_from_wkb()
 */
SpanSet *
spanset_from_wkb(const uint8 *wkb, size_t size)
{
  VALIDATE_NOT_NULL(wkb, NULL);
  /* We pass ANY span set type, the actual type is read from the byte string */
  return DatumGetSpanSetP(type_from_wkb(wkb, size, T_INTSPANSET));
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a span set from its ASCII hex-encoded Well-Known Binary (WKB)
 * representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Spanset_from_hexwkb()
 */
SpanSet *
spanset_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  size_t size = strlen(hexwkb);
  /* We pass ANY span set type, the actual type is read from the byte string */
  return DatumGetSpanSetP(type_from_hexwkb(hexwkb, size, T_INTSPANSET));
}

/*****************************************************************************
 * WKB and HexWKB input functions for bounding box types
 *****************************************************************************/

/**
 * @ingroup meos_box_inout
 * @brief Return a temporal box from its Well-Known Binary (WKB) representation
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Tbox_recv(), #Tbox_from_wkb()
 */
TBox *
tbox_from_wkb(const uint8 *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  return DatumGetTboxP(type_from_wkb(wkb, size, T_TBOX));
}

/**
 * @ingroup meos_box_inout
 * @brief Return a temporal box from its ASCII hex-encoded Well-Known Binary
 * (WKB) representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Tbox_from_hexwkb()
 */
TBox *
tbox_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  size_t size = strlen(hexwkb);
  return DatumGetTboxP(type_from_hexwkb(hexwkb, size, T_TBOX));
}

/*****************************************************************************
 * WKB and HexWKB input functions for temporal types
 *****************************************************************************/

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal value from its Well-Known Binary (WKB)
 * representation
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @errval NULL
 * @csqlfn #Temporal_recv(), #Temporal_from_wkb()
 */
Temporal *
temporal_from_wkb(const uint8 *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  /* We pass ANY temporal type, the actual type is read from the byte string */
  return DatumGetTemporalP(type_from_wkb(wkb, size, T_TINT));
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return a temporal value from its ASCII hex-encoded Extended
 * Well-Known Binary (EWKB) representation
 * @param[in] hexwkb HexWKB string
 * @errval NULL
 * @csqlfn #Temporal_from_hexwkb()
 */
Temporal *
temporal_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  size_t size = strlen(hexwkb);
  /* We pass ANY temporal type, the actual type is read from the byte string */
  return DatumGetTemporalP(type_from_hexwkb(hexwkb, size, T_TINT));
}

/*****************************************************************************/
