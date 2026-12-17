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
 * @brief PG wrappers for per-type pcpoint / pcpatch accessors
 * @details Set-level SQL bindings for @p pcpointset / @p pcpatchset delegate
 * to
 * the generic @p Set_* wrappers in @p mobilitydb/src/temporal/set.c
 * (dispatch happens via the Oid-MeosType cache). This file hosts the
 * type-specific accessors: the trivial @p pcid reads and the
 * schema-aware dimension getters (@c getX, @c getY, @c getZ,
 * @c getDim) that build on top of the PCSCHEMA cache.
 */

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
#include <utils/array.h>
#include <catalog/pg_type_d.h>  /* FLOAT8OID, without the fmgrprotos of utils/builtins.h */
/* pgpointcloud */
#include "pc_api.h"
/* MEOS */
#include <meos.h>
#include <pgtypes.h>  /* text_to_cstring — NOT utils/builtins.h, whose
                       * fmgrprotos.h json_object collides with json-c */
#include <meos_pointcloud.h>
#include "temporal/set.h"  /* PG_GETARG_SET_P, PG_RETURN_SET_P */
#include "pointcloud/pcpoint.h"
#include "pointcloud/pcpatch.h"
#include "pointcloud/meos_schema_hook.h"
/* MobilityDB */
#include "pg_geo/postgis.h"  /* PG_RETURN_GSERIALIZED_P */
#include "pg_temporal/temporal.h"  /* Datum_as_wkb, Datum_as_hexwkb */
#include "pg_temporal/type_util.h"  /* datumarr_extract */
#include "pg_pointcloud/schema_cache.h"

/*****************************************************************************
 * Input and output
 *
 * The text of a pcpoint and of a pcpatch is the hex of its pgPointCloud
 * Well-Known Binary, the text the type input and output functions of
 * pgPointCloud read and write.
 *****************************************************************************/

PGDLLEXPORT Datum Pcpoint_from_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_from_hexwkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return a pcpoint from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) representation
 * @details Read as #H3index_from_hexwkb reads an h3index, the WKB being the
 * one of pgPointCloud
 * @sqlfn pcpointFromHexWKB()
 */
Datum
Pcpoint_from_hexwkb(PG_FUNCTION_ARGS)
{
  text *hexwkb_text = PG_GETARG_TEXT_P(0);
  char *hexwkb = text_to_cstring(hexwkb_text);
  Pcpoint *result = pcpoint_from_hexwkb(hexwkb);
  pfree(hexwkb);
  PG_FREE_IF_COPY(hexwkb_text, 0);
  PG_RETURN_PCPOINT_P(result);
}

PGDLLEXPORT Datum Pcpoint_from_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_from_wkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return a pcpoint from its Well-Known Binary (WKB) representation
 * @details Read as #Cbuffer_from_wkb reads a circular buffer, the WKB being
 * the one of pgPointCloud
 * @sqlfn pcpointFromBinary()
 */
Datum
Pcpoint_from_wkb(PG_FUNCTION_ARGS)
{
  bytea *bytea_wkb = PG_GETARG_BYTEA_P(0);
  uint8_t *wkb = (uint8_t *) VARDATA(bytea_wkb);
  Pcpoint *result = pcpoint_from_wkb(wkb, VARSIZE(bytea_wkb) - VARHDRSZ);
  PG_FREE_IF_COPY(bytea_wkb, 0);
  PG_RETURN_PCPOINT_P(result);
}

PGDLLEXPORT Datum Pcpoint_as_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_as_wkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return the Well-Known Binary (WKB) representation of a pcpoint
 * @details Written as #Cbuffer_as_wkb writes a circular buffer, the WKB being
 * the one of pgPointCloud
 * @sqlfn asBinary()
 */
Datum
Pcpoint_as_wkb(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  PG_RETURN_BYTEA_P(Datum_as_wkb(fcinfo, PointerGetDatum(pt), T_PCPOINT,
    false));
}

PGDLLEXPORT Datum Pcpoint_as_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_as_hexwkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a pcpoint
 * @details Written as #Cbuffer_as_hexwkb writes a circular buffer, the WKB
 * being the one of pgPointCloud
 * @sqlfn asHexWKB()
 */
Datum
Pcpoint_as_hexwkb(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  PG_RETURN_TEXT_P(Datum_as_hexwkb(fcinfo, PointerGetDatum(pt), T_PCPOINT,
    false));
}

PGDLLEXPORT Datum Pcpatch_from_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_from_hexwkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return a pcpatch from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) representation
 * @details Read as #Pcpoint_from_hexwkb reads a pcpoint
 * @sqlfn pcpatchFromHexWKB()
 */
Datum
Pcpatch_from_hexwkb(PG_FUNCTION_ARGS)
{
  text *hexwkb_text = PG_GETARG_TEXT_P(0);
  char *hexwkb = text_to_cstring(hexwkb_text);
  Pcpatch *result = pcpatch_from_hexwkb(hexwkb);
  pfree(hexwkb);
  PG_FREE_IF_COPY(hexwkb_text, 0);
  PG_RETURN_PCPATCH_P(result);
}

PGDLLEXPORT Datum Pcpatch_from_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_from_wkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return a pcpatch from its Well-Known Binary (WKB) representation
 * @details Read as #Pcpoint_from_wkb reads a pcpoint
 * @sqlfn pcpatchFromBinary()
 */
Datum
Pcpatch_from_wkb(PG_FUNCTION_ARGS)
{
  bytea *bytea_wkb = PG_GETARG_BYTEA_P(0);
  uint8_t *wkb = (uint8_t *) VARDATA(bytea_wkb);
  Pcpatch *result = pcpatch_from_wkb(wkb, VARSIZE(bytea_wkb) - VARHDRSZ);
  PG_FREE_IF_COPY(bytea_wkb, 0);
  PG_RETURN_PCPATCH_P(result);
}

PGDLLEXPORT Datum Pcpatch_as_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_as_wkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return the Well-Known Binary (WKB) representation of a pcpatch
 * @details Written as #Pcpoint_as_wkb writes a pcpoint
 * @sqlfn asBinary()
 */
Datum
Pcpatch_as_wkb(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  PG_RETURN_BYTEA_P(Datum_as_wkb(fcinfo, PointerGetDatum(pa), T_PCPATCH,
    false));
}

PGDLLEXPORT Datum Pcpatch_as_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_as_hexwkb);
/**
 * @ingroup mobilitydb_pointcloud_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a pcpatch
 * @details Written as #Pcpoint_as_hexwkb writes a pcpoint
 * @sqlfn asHexWKB()
 */
Datum
Pcpatch_as_hexwkb(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  PG_RETURN_TEXT_P(Datum_as_hexwkb(fcinfo, PointerGetDatum(pa), T_PCPATCH,
    false));
}

/*****************************************************************************
 * Constructors
 *****************************************************************************/

/**
 * @brief Maximum number of coordinates a pcpoint constructor call carries,
 *   which is the number of arguments of its widest SQL signature
 */
#define PCPOINT_MAX_COORDS 3

PGDLLEXPORT Datum Pcpoint_make(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_make);
/**
 * @ingroup mobilitydb_pointcloud_base_constructor
 * @brief Return a pcpoint from a point cloud identifier and the coordinates
 *   of the dimensions of the schema it names
 * @sqlfn pcpoint()
 */
Datum
Pcpoint_make(PG_FUNCTION_ARGS)
{
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(0);
  int count = PG_NARGS() - 1;
  assert(count > 0 && count <= PCPOINT_MAX_COORDS);
  double values[PCPOINT_MAX_COORDS];
  for (int i = 0; i < count; i++)
    values[i] = PG_GETARG_FLOAT8(i + 1);
  PG_RETURN_PCPOINT_P(pcpoint_make(pcid, values, count));
}

/**
 * @brief Return the coordinates a float8 array holds
 */
static const double *
float8arr_extract(ArrayType *array, int *count)
{
  if (ARR_ELEMTYPE(array) != FLOAT8OID)
    ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
      errmsg("The array must be of float8 values")));
  if (ARR_NDIM(array) != 1)
    ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
      errmsg("The array must have one dimension")));
  if (ARR_HASNULL(array))
    ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
      errmsg("The array must have no null value")));
  *count = ARR_DIMS(array)[0];
  return (double *) ARR_DATA_PTR(array);
}

PGDLLEXPORT Datum Pcpoint_make_coords(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_make_coords);
/**
 * @ingroup mobilitydb_pointcloud_base_constructor
 * @brief Return a pcpoint from a point cloud identifier and the coordinates
 *   of the dimensions of the schema it names
 * @sqlfn pcpoint()
 */
Datum
Pcpoint_make_coords(PG_FUNCTION_ARGS)
{
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(0);
  ArrayType *array = PG_GETARG_ARRAYTYPE_P(1);
  int count;
  const double *values = float8arr_extract(array, &count);
  Pcpoint *result = pcpoint_make(pcid, values, count);
  PG_FREE_IF_COPY(array, 1);
  PG_RETURN_PCPOINT_P(result);
}

PGDLLEXPORT Datum Pcpatch_make_coords(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_make_coords);
/**
 * @ingroup mobilitydb_pointcloud_base_constructor
 * @brief Return a pcpatch from a point cloud identifier and the coordinates
 *   of the points of the schema it names
 * @sqlfn pcpatch()
 */
Datum
Pcpatch_make_coords(PG_FUNCTION_ARGS)
{
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(0);
  ArrayType *array = PG_GETARG_ARRAYTYPE_P(1);
  int count;
  const double *values = float8arr_extract(array, &count);
  Pcpatch *result = pcpatch_make_coords(pcid, values, count);
  PG_FREE_IF_COPY(array, 1);
  PG_RETURN_PCPATCH_P(result);
}

PGDLLEXPORT Datum Pcpatch_make(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_make);
/**
 * @ingroup mobilitydb_pointcloud_base_constructor
 * @brief Return a pcpatch from an array of pcpoints
 * @details The points state the schema of the patch they form, so the patch
 *   takes no identifier of its own
 * @sqlfn pcpatch()
 */
Datum
Pcpatch_make(PG_FUNCTION_ARGS)
{
  ArrayType *array = PG_GETARG_ARRAYTYPE_P(0);
  int count;
  Pcpoint **points = (Pcpoint **) datumarr_extract(array, &count);
  Pcpatch *result = pcpatch_make((const Pcpoint **) points, count);
  pfree(points);
  PG_FREE_IF_COPY(array, 0);
  PG_RETURN_PCPATCH_P(result);
}

/*****************************************************************************
 * pcid accessors
 *****************************************************************************/

PGDLLEXPORT Datum Pcpoint_pcid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_pcid);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the schema id (pcid) of a pcpoint
 * @sqlfn pcid()
 */
Datum
Pcpoint_pcid(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  uint32_t pcid = pcpoint_get_pcid(pt);
  PG_FREE_IF_COPY(pt, 0);
  PG_RETURN_INT32((int32) pcid);
}

PGDLLEXPORT Datum Pcpatch_pcid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_pcid);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the schema id (pcid) of a pcpatch
 * @sqlfn pcid()
 */
Datum
Pcpatch_pcid(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  uint32_t pcid = pcpatch_get_pcid(pa);
  PG_FREE_IF_COPY(pa, 0);
  PG_RETURN_INT32((int32) pcid);
}

PGDLLEXPORT Datum Pcpatch_num_points(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_num_points);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the number of points of a pcpatch
 * @details The accessor the pointcloud extension calls `PC_NumPoints`, the
 * value of each instant of #Tpcpatch_num_points
 * @sqlfn numPoints()
 */
Datum
Pcpatch_num_points(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  uint32_t result = pcpatch_num_points(pa);
  PG_FREE_IF_COPY(pa, 0);
  PG_RETURN_UINT32(result);
}

PGDLLEXPORT Datum Pcpatch_point_n(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_point_n);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the n-th point of a pcpatch, counting from the end when n is
 * negative, NULL when n addresses no point
 * @details The accessor the pointcloud extension calls `PC_PointN`, beside
 * #Pcpatch_num_points
 * @sqlfn pointN()
 */
Datum
Pcpatch_point_n(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  int n = PG_GETARG_INT32(1);
  Pcpoint *result = pcpatch_point_n(pa, n);
  PG_FREE_IF_COPY(pa, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * Schema-aware pcpoint dimension getters
 *
 * Schema-aware dimension accessors are now in MEOS
 * (`meos/src/pointcloud/pcpoint.c::pcpoint_get_x/y/z/dim`).  The PG
 * wrappers below just unpack PG arguments, resolve the schema via the
 * MEOS cache, dispatch, and convert the boolean result to NULL/float8.
 *****************************************************************************/

PGDLLEXPORT Datum Pcpoint_get_x(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_get_x);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the X dimension of a pcpoint (schema-aware)
 * @sqlfn getX()
 */
Datum
Pcpoint_get_x(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  double x;
  bool ok = pcpoint_get_x(pt, &x);
  PG_FREE_IF_COPY(pt, 0);
  if (! ok)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(x);
}

PGDLLEXPORT Datum Pcpoint_get_y(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_get_y);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the Y dimension of a pcpoint (schema-aware)
 * @sqlfn getY()
 */
Datum
Pcpoint_get_y(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  double y;
  bool ok = pcpoint_get_y(pt, &y);
  PG_FREE_IF_COPY(pt, 0);
  if (! ok)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(y);
}

PGDLLEXPORT Datum Pcpoint_get_z(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_get_z);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the Z dimension of a pcpoint (NULL if schema has no Z)
 * @sqlfn getZ()
 */
Datum
Pcpoint_get_z(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  double z;
  bool ok = pcpoint_get_z(pt, &z);
  PG_FREE_IF_COPY(pt, 0);
  if (! ok)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(z);
}

PGDLLEXPORT Datum Pcpoint_get_dim(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_get_dim);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return an arbitrary dimension of a pcpoint by name
 * @sqlfn getDim()
 */
Datum
Pcpoint_get_dim(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  text *name_txt = PG_GETARG_TEXT_P(1);
  char *name = text_to_cstring(name_txt);
  double v;
  bool ok = pcpoint_get_dim(pt, name, &v);
  pfree(name);
  PG_FREE_IF_COPY(pt, 0);
  PG_FREE_IF_COPY(name_txt, 1);
  if (! ok)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(v);
}

/*****************************************************************************
 * SRID functions
 *****************************************************************************/

PGDLLEXPORT Datum Pcpoint_srid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_srid);
/**
 * @ingroup mobilitydb_pointcloud_base_srid
 * @brief Return the SRID of a pcpoint
 * @sqlfn SRID()
 */
Datum
Pcpoint_srid(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  int32_t srid = meos_pc_schema_srid(pcpoint_get_pcid(pt));
  PG_FREE_IF_COPY(pt, 0);
  PG_RETURN_INT32(srid);
}

PGDLLEXPORT Datum Pcpatch_srid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_srid);
/**
 * @ingroup mobilitydb_pointcloud_base_srid
 * @brief Return the SRID of a pcpatch
 * @sqlfn SRID()
 */
Datum
Pcpatch_srid(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  int32_t srid = meos_pc_schema_srid(pcpatch_get_pcid(pa));
  PG_FREE_IF_COPY(pa, 0);
  PG_RETURN_INT32(srid);
}

/*****************************************************************************
 * Comparison functions for pcpoint
 *****************************************************************************/

PGDLLEXPORT Datum Pcpoint_eq(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_eq);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpoint is equal to the second one
 * @sqlfn eq()
 * @sqlop @p =
 */
Datum
Pcpoint_eq(PG_FUNCTION_ARGS)
{
  Pcpoint *pt1 = PG_GETARG_PCPOINT_P(0);
  Pcpoint *pt2 = PG_GETARG_PCPOINT_P(1);
  bool result = pcpoint_eq(pt1, pt2);
  PG_FREE_IF_COPY(pt1, 0);
  PG_FREE_IF_COPY(pt2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpoint_ne(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_ne);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpoint is different from the second one
 * @sqlfn ne()
 * @sqlop @p <>
 */
Datum
Pcpoint_ne(PG_FUNCTION_ARGS)
{
  Pcpoint *pt1 = PG_GETARG_PCPOINT_P(0);
  Pcpoint *pt2 = PG_GETARG_PCPOINT_P(1);
  bool result = pcpoint_ne(pt1, pt2);
  PG_FREE_IF_COPY(pt1, 0);
  PG_FREE_IF_COPY(pt2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpoint_cmp(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_cmp);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return -1, 0, or 1 depending on whether the first pcpoint is less
 * than, equal to, or greater than the second one
 * @note Function used for B-tree comparison
 * @sqlfn cmp()
 */
Datum
Pcpoint_cmp(PG_FUNCTION_ARGS)
{
  Pcpoint *pt1 = PG_GETARG_PCPOINT_P(0);
  Pcpoint *pt2 = PG_GETARG_PCPOINT_P(1);
  int result = pcpoint_cmp(pt1, pt2);
  PG_FREE_IF_COPY(pt1, 0);
  PG_FREE_IF_COPY(pt2, 1);
  PG_RETURN_INT32(result);
}

PGDLLEXPORT Datum Pcpoint_lt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_lt);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpoint is less than the second one
 * @sqlfn lt()
 * @sqlop @p <
 */
Datum
Pcpoint_lt(PG_FUNCTION_ARGS)
{
  Pcpoint *pt1 = PG_GETARG_PCPOINT_P(0);
  Pcpoint *pt2 = PG_GETARG_PCPOINT_P(1);
  bool result = pcpoint_lt(pt1, pt2);
  PG_FREE_IF_COPY(pt1, 0);
  PG_FREE_IF_COPY(pt2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpoint_le(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_le);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpoint is less than or equal to the
 * second one
 * @sqlfn le()
 * @sqlop @p <=
 */
Datum
Pcpoint_le(PG_FUNCTION_ARGS)
{
  Pcpoint *pt1 = PG_GETARG_PCPOINT_P(0);
  Pcpoint *pt2 = PG_GETARG_PCPOINT_P(1);
  bool result = pcpoint_le(pt1, pt2);
  PG_FREE_IF_COPY(pt1, 0);
  PG_FREE_IF_COPY(pt2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpoint_ge(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_ge);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpoint is greater than or equal to the
 * second one
 * @sqlfn ge()
 * @sqlop @p >=
 */
Datum
Pcpoint_ge(PG_FUNCTION_ARGS)
{
  Pcpoint *pt1 = PG_GETARG_PCPOINT_P(0);
  Pcpoint *pt2 = PG_GETARG_PCPOINT_P(1);
  bool result = pcpoint_ge(pt1, pt2);
  PG_FREE_IF_COPY(pt1, 0);
  PG_FREE_IF_COPY(pt2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpoint_gt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_gt);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpoint is greater than the second one
 * @sqlfn gt()
 * @sqlop @p >
 */
Datum
Pcpoint_gt(PG_FUNCTION_ARGS)
{
  Pcpoint *pt1 = PG_GETARG_PCPOINT_P(0);
  Pcpoint *pt2 = PG_GETARG_PCPOINT_P(1);
  bool result = pcpoint_gt(pt1, pt2);
  PG_FREE_IF_COPY(pt1, 0);
  PG_FREE_IF_COPY(pt2, 1);
  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * Functions for defining hash indexes on pcpoint
 *****************************************************************************/

PGDLLEXPORT Datum Pcpoint_hash(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_hash);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return the 32-bit hash value of a pcpoint
 * @sqlfn hash()
 * @altsqlfn pcpointHash()
 */
Datum
Pcpoint_hash(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  uint32 result = pcpoint_hash(pt);
  PG_FREE_IF_COPY(pt, 0);
  PG_RETURN_UINT32(result);
}

PGDLLEXPORT Datum Pcpoint_hash_extended(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_hash_extended);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return the 64-bit hash value of a pcpoint using a seed
 * @sqlfn hashExtended()
 * @altsqlfn pcpointHashExtended()
 */
Datum
Pcpoint_hash_extended(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  uint64 seed = PG_GETARG_INT64(1);
  uint64 result = pcpoint_hash_extended(pt, seed);
  PG_FREE_IF_COPY(pt, 0);
  PG_RETURN_UINT64(result);
}

/*****************************************************************************
 * Comparison functions for pcpatch
 *****************************************************************************/

/*****************************************************************************
 * Conversion of a patch into its geometry
 *****************************************************************************/

PGDLLEXPORT Datum Pcpatch_to_geom(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_to_geom);
/**
 * @ingroup mobilitydb_pointcloud_base_conversion
 * @brief Convert a pcpatch into the multipoint of the positions its points
 * occupy
 * @sqlfn geometry()
 */
Datum
Pcpatch_to_geom(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  GSERIALIZED *result = pcpatch_to_geom(pa);
  PG_FREE_IF_COPY(pa, 0);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Pcpatch_to_geog(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_to_geog);
/**
 * @ingroup mobilitydb_pointcloud_base_conversion
 * @brief Convert a pcpatch into the geography of the positions its points occupy
 * @sqlfn geography()
 * @sqlop @p ::
 */
Datum
Pcpatch_to_geog(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  GSERIALIZED *result = pcpatch_to_geog(pa);
  PG_FREE_IF_COPY(pa, 0);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Pcpatch_eq(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_eq);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpatch is equal to the second one
 * @sqlfn eq()
 * @sqlop @p =
 */
Datum
Pcpatch_eq(PG_FUNCTION_ARGS)
{
  Pcpatch *pa1 = PG_GETARG_PCPATCH_P(0);
  Pcpatch *pa2 = PG_GETARG_PCPATCH_P(1);
  bool result = pcpatch_eq(pa1, pa2);
  PG_FREE_IF_COPY(pa1, 0);
  PG_FREE_IF_COPY(pa2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpatch_ne(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_ne);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpatch is different from the second one
 * @sqlfn ne()
 * @sqlop @p <>
 */
Datum
Pcpatch_ne(PG_FUNCTION_ARGS)
{
  Pcpatch *pa1 = PG_GETARG_PCPATCH_P(0);
  Pcpatch *pa2 = PG_GETARG_PCPATCH_P(1);
  bool result = pcpatch_ne(pa1, pa2);
  PG_FREE_IF_COPY(pa1, 0);
  PG_FREE_IF_COPY(pa2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpatch_cmp(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_cmp);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return -1, 0, or 1 depending on whether the first pcpatch is less
 * than, equal to, or greater than the second one
 * @note Function used for B-tree comparison
 * @sqlfn cmp()
 */
Datum
Pcpatch_cmp(PG_FUNCTION_ARGS)
{
  Pcpatch *pa1 = PG_GETARG_PCPATCH_P(0);
  Pcpatch *pa2 = PG_GETARG_PCPATCH_P(1);
  int result = pcpatch_cmp(pa1, pa2);
  PG_FREE_IF_COPY(pa1, 0);
  PG_FREE_IF_COPY(pa2, 1);
  PG_RETURN_INT32(result);
}

PGDLLEXPORT Datum Pcpatch_lt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_lt);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpatch is less than the second one
 * @sqlfn lt()
 * @sqlop @p <
 */
Datum
Pcpatch_lt(PG_FUNCTION_ARGS)
{
  Pcpatch *pa1 = PG_GETARG_PCPATCH_P(0);
  Pcpatch *pa2 = PG_GETARG_PCPATCH_P(1);
  bool result = pcpatch_lt(pa1, pa2);
  PG_FREE_IF_COPY(pa1, 0);
  PG_FREE_IF_COPY(pa2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpatch_le(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_le);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpatch is less than or equal to the
 * second one
 * @sqlfn le()
 * @sqlop @p <=
 */
Datum
Pcpatch_le(PG_FUNCTION_ARGS)
{
  Pcpatch *pa1 = PG_GETARG_PCPATCH_P(0);
  Pcpatch *pa2 = PG_GETARG_PCPATCH_P(1);
  bool result = pcpatch_le(pa1, pa2);
  PG_FREE_IF_COPY(pa1, 0);
  PG_FREE_IF_COPY(pa2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpatch_ge(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_ge);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpatch is greater than or equal to the
 * second one
 * @sqlfn ge()
 * @sqlop @p >=
 */
Datum
Pcpatch_ge(PG_FUNCTION_ARGS)
{
  Pcpatch *pa1 = PG_GETARG_PCPATCH_P(0);
  Pcpatch *pa2 = PG_GETARG_PCPATCH_P(1);
  bool result = pcpatch_ge(pa1, pa2);
  PG_FREE_IF_COPY(pa1, 0);
  PG_FREE_IF_COPY(pa2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Pcpatch_gt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_gt);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return true if the first pcpatch is greater than the second one
 * @sqlfn gt()
 * @sqlop @p >
 */
Datum
Pcpatch_gt(PG_FUNCTION_ARGS)
{
  Pcpatch *pa1 = PG_GETARG_PCPATCH_P(0);
  Pcpatch *pa2 = PG_GETARG_PCPATCH_P(1);
  bool result = pcpatch_gt(pa1, pa2);
  PG_FREE_IF_COPY(pa1, 0);
  PG_FREE_IF_COPY(pa2, 1);
  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * Functions for defining hash indexes on pcpatch
 *****************************************************************************/

PGDLLEXPORT Datum Pcpatch_hash(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_hash);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return the 32-bit hash value of a pcpatch
 * @sqlfn hash()
 * @altsqlfn pcpatchHash()
 */
Datum
Pcpatch_hash(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  uint32 result = pcpatch_hash(pa);
  PG_FREE_IF_COPY(pa, 0);
  PG_RETURN_UINT32(result);
}

PGDLLEXPORT Datum Pcpatch_hash_extended(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_hash_extended);
/**
 * @ingroup mobilitydb_pointcloud_base_comp
 * @brief Return the 64-bit hash value of a pcpatch using a seed
 * @sqlfn hashExtended()
 * @altsqlfn pcpatchHashExtended()
 */
Datum
Pcpatch_hash_extended(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  uint64 seed = PG_GETARG_INT64(1);
  uint64 result = pcpatch_hash_extended(pa, seed);
  PG_FREE_IF_COPY(pa, 0);
  PG_RETURN_UINT64(result);
}


/*****************************************************************************
 * What a point cloud identifier names
 *****************************************************************************/

PGDLLEXPORT Datum Pointcloud_schema_srid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pointcloud_schema_srid);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the spatial reference system every value of the schema a
 *   point cloud identifier names is expressed in
 * @details The schema is resolved as a value of it is, through the rows
 *   @c pointcloud_schemas and @c pointcloud_dimensions state and else through
 *   pgPointCloud's @c pointcloud_formats, so a pcid no schema names answers
 *   NULL, and a schema stating no reference system answers 0
 * @sqlfn pointCloudSchemaSRID()
 */
Datum
Pointcloud_schema_srid(PG_FUNCTION_ARGS)
{
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(0);
  int32_t result = meos_pc_schema_srid(pcid);
  if (result == SRID_INVALID)
    PG_RETURN_NULL();
  PG_RETURN_INT32(result);
}

PGDLLEXPORT Datum Pointcloud_schema_compression(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pointcloud_schema_compression);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return how a patch of the schema a point cloud identifier names is
 *   stored: @p none, @p dimensional or @p laz
 * @details A pcid no schema names answers NULL
 * @sqlfn pointCloudSchemaCompression()
 */
Datum
Pointcloud_schema_compression(PG_FUNCTION_ARGS)
{
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(0);
  const char *result = meos_pc_schema_compression(pcid);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEXT_P(cstring_to_text(result));
}

PGDLLEXPORT Datum Pointcloud_schema_ndims(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pointcloud_schema_ndims);
/**
 * @ingroup mobilitydb_pointcloud_base_accessor
 * @brief Return the number of active dimensions of the schema a point cloud
 *   identifier names
 * @details A pcid no schema names answers NULL, and a schema every dimension
 *   of which is inactive answers 0
 * @sqlfn pointCloudSchemaNDims()
 */
Datum
Pointcloud_schema_ndims(PG_FUNCTION_ARGS)
{
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(0);
  int32_t result = meos_pc_schema_ndims(pcid);
  if (result < 0)
    PG_RETURN_NULL();
  PG_RETURN_INT32(result);
}

/*****************************************************************************/

/*****************************************************************************
 * Transformation into the schema of another pcid
 *****************************************************************************/

PGDLLEXPORT Datum Pcpoint_transform(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpoint_transform);
/**
 * @ingroup mobilitydb_pointcloud_base_srid
 * @brief Return a pcpoint transformed into the schema of another pcid, which
 * states the target SRID
 * @sqlfn transform()
 * @altsqlfn pcpointTransform()
 */
Datum
Pcpoint_transform(PG_FUNCTION_ARGS)
{
  Pcpoint *pt = PG_GETARG_PCPOINT_P(0);
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(1);
  Pcpoint *result = pcpoint_transform(pt, pcid);
  PG_FREE_IF_COPY(pt, 0);
  PG_RETURN_PCPOINT_P(result);
}

PGDLLEXPORT Datum Pcpatch_transform(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pcpatch_transform);
/**
 * @ingroup mobilitydb_pointcloud_base_srid
 * @brief Return a pcpatch transformed into the schema of another pcid, which
 * states the target SRID
 * @sqlfn transform()
 * @altsqlfn pcpatchTransform()
 */
Datum
Pcpatch_transform(PG_FUNCTION_ARGS)
{
  Pcpatch *pa = PG_GETARG_PCPATCH_P(0);
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(1);
  Pcpatch *result = pg_pcpatch_transform(pa, pcid);
  PG_FREE_IF_COPY(pa, 0);
  PG_RETURN_PCPATCH_P(result);
}

PGDLLEXPORT Datum Pointcloudset_transform(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Pointcloudset_transform);
/**
 * @ingroup mobilitydb_pointcloud_base_srid
 * @brief Return a set of pcpoints or pcpatches transformed into the schema of
 * another pcid, which states the target SRID
 * @sqlfn transform()
 * @altsqlfn pcpointTransform(), pcpatchTransform()
 */
Datum
Pointcloudset_transform(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  uint32_t pcid = (uint32_t) PG_GETARG_INT32(1);
  Set *result = pointcloudset_transform(s, pcid);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}
