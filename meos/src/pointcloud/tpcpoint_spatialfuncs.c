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
 * @brief Per-point spatial predicates for the tpcpoint temporal type
 * @details Provides the two per-event streaming entry-points (e.g.
 * MobilityNebula NES
 * operators): @ref nad_tpcpoint_geo and @ref eintersects_tpcpoint_geo. The
 * instant constructor @ref tpcpointinst_make lives with the rest of the
 * Temporal<T> value surface in @ref tpcpoint.c.
 */

/* C */
#include <assert.h>
#include <float.h>
#include <string.h>  /* memset */
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
/* pgPointCloud */
#include <pc_api.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include <meos_pointcloud.h>
#include <meos_internal_geo.h>
#include "temporal/temporal.h"  /* Temporal, TInstant */
#include "temporal/meos_catalog.h"  /* T_TPCPOINT */
#include "temporal/type_util.h"  /* pfree_array */
#include "geo/tgeo_spatialfuncs.h"  /* tpointinst_make_coords */
#include "pointcloud/pcpoint.h" /* struct Pcpoint body (.pcid field) */
#include "pointcloud/pcpatch.h"  /* pcpatch_transf_pj */
#include "temporal/lifting.h"  /* tfunc_temporal */
#include "pointcloud/tpc_boxops.h"  /* tpcpoint_restrict_tpcbox */

/*****************************************************************************
 * Projection to tgeompoint
 *
 * Per-instant mapper: pcpoint -> POINT gserialized with the schema's SRID
 * and Z-presence, read through the schema-aware public accessors
 * (pcpoint_get_x/y/z). The schema is resolved once from the value's
 * common pcid (enforced at construction time by set_make_exp's
 * same-pcid check) and shared across every instant.
 *****************************************************************************/

/**
 * @brief Return the temporal geometry point instant equivalent to a
 * temporal pointcloud instant, or NULL when a coordinate leaves the doubles
 * @details A coordinate is the stored value of its dimension scaled and
 * offset by the schema, so it is computed and tested as every computed
 * result is (#ensure_finite_result), and the point is made from the
 * coordinates by #tpointinst_make_coords without testing them again
 */
static TInstant *
tpcpointinst_to_tgeompointinst(const TInstant *inst, PCSCHEMA *schema)
{
  const Pcpoint *pt =
    (const Pcpoint *) DatumGetPointer(tinstant_value_p(inst));
  double x, y, z = 0.0;
  if (! pcpoint_schema_get_x(pt, schema, &x) || ! pcpoint_schema_get_y(pt, schema, &y))
    return NULL;
  bool hasz = (schema->zdim != NULL);
  if (hasz && ! pcpoint_schema_get_z(pt, schema, &z))
    return NULL;
  if (! ensure_finite_result(x) || ! ensure_finite_result(y) ||
      (hasz && ! ensure_finite_result(z)))
    return NULL;
  return tpointinst_make_coords(x, y, z, hasz, /* geodetic */ false,
    (int32_t) schema->srid, inst->t);
}

/**
 * @brief Return the temporal geometry point sequence equivalent to a
 * temporal pointcloud sequence
 */
static TSequence *
tpcpointseq_to_tgeompointseq(const TSequence *seq, PCSCHEMA *schema)
{
  TInstant **insts = palloc(sizeof(TInstant *) * seq->count);
  int n = 0;
  for (int i = 0; i < seq->count; i++)
  {
    TInstant *out = tpcpointinst_to_tgeompointinst(
      TSEQUENCE_INST_N(seq, i), schema);
    /* An instant that is not converted fails the conversion */
    if (! out)
    {
      pfree_array((void **) insts, n);
      return NULL;
    }
    insts[n++] = out;
  }
  /* The position moves as the point cloud point does, so the sequence keeps
   * its interpolation */
  return tsequence_make_free(insts, n, seq->period.lower_inc,
    seq->period.upper_inc, MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE);
}

/**
 * @brief Return the temporal geometry point sequence set equivalent to a
 * temporal pointcloud sequence set
 */
static TSequenceSet *
tpcpointseqset_to_tgeompointseqset(const TSequenceSet *ss, PCSCHEMA *schema)
{
  TSequence **seqs = palloc(sizeof(TSequence *) * ss->count);
  int n = 0;
  for (int i = 0; i < ss->count; i++)
  {
    TSequence *out = tpcpointseq_to_tgeompointseq(
      TSEQUENCESET_SEQ_N(ss, i), schema);
    /* A sequence that is not converted fails the conversion */
    if (! out)
    {
      pfree_array((void **) seqs, n);
      return NULL;
    }
    seqs[n++] = out;
  }
  return tsequenceset_make_free(seqs, n, NORMALIZE);
}

/**
 * @brief Return the position of a point cloud point as a geometry point, or
 * NULL when its schema is not registered or a coordinate leaves the doubles
 * @details The point is the value of the temporal point an instant of the
 * point cloud point is equivalent to, which reads the coordinates
 * (#tpcpointinst_to_tgeompointinst)
 * @param[in] pt Point cloud point
 */
GSERIALIZED *
pcpoint_to_geompoint(const Pcpoint *pt)
{
  assert(pt);
  PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return NULL;
  TInstant *inst = tinstant_make(PointerGetDatum(pt), T_TPCPOINT, 0);
  if (! inst)
    return NULL;
  TInstant *point = tpcpointinst_to_tgeompointinst(inst, schema);
  pfree(inst);
  if (! point)
    return NULL;
  GSERIALIZED *result = geo_copy(DatumGetGserializedP(tinstant_value_p(point)));
  pfree(point);
  return result;
}

/**
 * @ingroup meos_pointcloud_conversion
 * @brief Return a temporal pointcloud value projected onto a temporal
 * geometry point
 * @details The X/Y/[Z] coordinates are extracted from each instant's pcpoint
 * via the schema cache.
 * @param[in] temp Temporal pointcloud value
 * @return NULL if the pcid schema cannot be resolved
 * @csqlfn #Tpcpoint_to_tgeompoint()
 */
Temporal *
tpcpoint_to_tgeompoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, NULL);
  /* The schema is the one of the first value, read in place */
  const Pcpoint *first = (const Pcpoint *) DatumGetPointer(
    tinstant_value_p(temporal_start_inst(temp)));
  PCSCHEMA *schema = meos_pc_schema(first->pcid);
  if (! schema)
    return NULL;
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tpcpointinst_to_tgeompointinst(
        (const TInstant *) temp, schema);
    case TSEQUENCE:
      return (Temporal *) tpcpointseq_to_tgeompointseq(
        (const TSequence *) temp, schema);
    default: /* TSEQUENCESET */
      return (Temporal *) tpcpointseqset_to_tgeompointseqset(
        (const TSequenceSet *) temp, schema);
  }
}

/**
 * @ingroup meos_pointcloud_conversion
 * @brief Convert a temporal point cloud point into a temporal geography point
 * @details The value converts through #tpcpoint_to_tgeompoint and #tgeompoint_to_tgeogpoint, as every spatial type
 * does
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tpcpoint_to_tgeogpoint()
 */
Temporal *
tpcpoint_to_tgeogpoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, NULL);
  Temporal *value = tpcpoint_to_tgeompoint(temp);
  if (! value)
    return NULL;
  Temporal *result = tgeompoint_to_tgeogpoint(value);
  pfree(value);
  return result;
}

/*****************************************************************************
 * Projection to a temporal float of one dimension
 *
 * The value of one dimension of each instant, read in the schema of the pcid
 * the instants share, as #tpcpoint_to_tgeompoint reads its coordinates
 *****************************************************************************/

/**
 * @brief Return in the last argument the value of the dimension of a pcpoint
 * a request states: X, Y, Z, or the dimension of a name
 */
static bool
pcpoint_schema_get_which(const Pcpoint *pt, PCSCHEMA *schema, char which,
  const char *name, double *out)
{
  switch (which)
  {
    case 'x': return pcpoint_schema_get_x(pt, schema, out);
    case 'y': return pcpoint_schema_get_y(pt, schema, out);
    case 'z': return pcpoint_schema_get_z(pt, schema, out);
    default:  return pcpoint_schema_get_dim(pt, schema, name, out);
  }
}

/**
 * @brief Return the temporal float instant of a dimension of a temporal
 * pointcloud instant
 */
static TInstant *
tpcpointinst_get_which(const TInstant *inst, PCSCHEMA *schema, char which,
  const char *name)
{
  double v;
  if (! pcpoint_schema_get_which(DatumGetPcpointP(tinstant_value_p(inst)),
      schema, which, name, &v))
    return NULL;
  return tinstant_make(Float8GetDatum(v), T_TFLOAT, inst->t);
}

/**
 * @brief Return the temporal float sequence of a dimension of a temporal
 * pointcloud sequence, which keeps its interpolation
 */
static TSequence *
tpcpointseq_get_which(const TSequence *seq, PCSCHEMA *schema, char which,
  const char *name)
{
  TInstant **insts = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    insts[i] = tpcpointinst_get_which(TSEQUENCE_INST_N(seq, i), schema,
      which, name);
    /* An instant that is not read fails the projection */
    if (! insts[i])
    {
      pfree_array((void **) insts, i);
      return NULL;
    }
  }
  return tsequence_make_free(insts, seq->count, seq->period.lower_inc,
    seq->period.upper_inc, MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE);
}

/**
 * @brief Return the temporal float sequence set of a dimension of a temporal
 * pointcloud sequence set
 */
static TSequenceSet *
tpcpointseqset_get_which(const TSequenceSet *ss, PCSCHEMA *schema,
  char which, const char *name)
{
  TSequence **seqs = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    seqs[i] = tpcpointseq_get_which(TSEQUENCESET_SEQ_N(ss, i), schema, which,
      name);
    /* A sequence that is not read fails the projection */
    if (! seqs[i])
    {
      pfree_array((void **) seqs, i);
      return NULL;
    }
  }
  return tsequenceset_make_free(seqs, ss->count, NORMALIZE);
}

/**
 * @brief Return the temporal float of a dimension of a temporal pointcloud
 * value: X, Y, Z, or the dimension a name states
 * @details A schema without a Z dimension answers no Z, as #pcpoint_get_z
 * answers it for one point, and a name the schema does not state is an
 * error, as pgPointCloud's `PC_Get` raises it
 */
static Temporal *
tpcpoint_get_which(const Temporal *temp, char which, const char *name)
{
  /* The schema is the one of the first value, read in place */
  const Pcpoint *first = DatumGetPcpointP(
    tinstant_value_p(temporal_start_inst(temp)));
  PCSCHEMA *schema = meos_pc_schema(first->pcid);
  if (! schema)
    return NULL;
  if (which == 'z' && ! schema->zdim)
    return NULL;
  if (which == 'd' && ! pc_schema_get_dimension_by_name(schema, name))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "dimension \"%s\" does not exist in schema", name);
    return NULL;
  }
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tpcpointinst_get_which((const TInstant *) temp,
        schema, which, name);
    case TSEQUENCE:
      return (Temporal *) tpcpointseq_get_which((const TSequence *) temp,
        schema, which, name);
    default: /* TSEQUENCESET */
      return (Temporal *) tpcpointseqset_get_which(
        (const TSequenceSet *) temp, schema, which, name);
  }
}

/**
 * @ingroup meos_pointcloud_accessor
 * @brief Return the X coordinate of a temporal pointcloud value as a temporal
 * float
 * @param[in] temp Temporal pointcloud value
 * @errval NULL
 * @csqlfn #Tpcpoint_get_x()
 */
Temporal *
tpcpoint_get_x(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, NULL);
  return tpcpoint_get_which(temp, 'x', NULL);
}

/**
 * @ingroup meos_pointcloud_accessor
 * @brief Return the Y coordinate of a temporal pointcloud value as a temporal
 * float
 * @param[in] temp Temporal pointcloud value
 * @errval NULL
 * @csqlfn #Tpcpoint_get_y()
 */
Temporal *
tpcpoint_get_y(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, NULL);
  return tpcpoint_get_which(temp, 'y', NULL);
}

/**
 * @ingroup meos_pointcloud_accessor
 * @brief Return the Z coordinate of a temporal pointcloud value as a temporal
 * float
 * @param[in] temp Temporal pointcloud value
 * @return NULL where the schema of the value has no Z dimension
 * @errval NULL
 * @csqlfn #Tpcpoint_get_z()
 */
Temporal *
tpcpoint_get_z(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, NULL);
  return tpcpoint_get_which(temp, 'z', NULL);
}

/**
 * @ingroup meos_pointcloud_accessor
 * @brief Return a named dimension of a temporal pointcloud value as a
 * temporal float
 * @param[in] temp Temporal pointcloud value
 * @param[in] name Name of the dimension, read as pgPointCloud's `PC_Get` reads
 * it
 * @errval NULL
 * @csqlfn #Tpcpoint_get_dim()
 */
Temporal *
tpcpoint_get_dim(const Temporal *temp, const char *name)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, NULL); VALIDATE_NOT_NULL(name, NULL);
  return tpcpoint_get_which(temp, 'd', name);
}

/*****************************************************************************
 * Spatial predicates and nearest-approach distance
 *****************************************************************************/

/**
 * @ingroup meos_pointcloud_ever
 * @brief Return true if a temporal point cloud point ever intersects a
 * geometry
 * @details The answer is the one of its temporal geometry point, the
 * positions of its points under the schema of its pcid
 * (#tpcpoint_to_tgeompoint), over every instant of the value, so the SRID,
 * the geodetic flag and the Z dimension are validated and read as for a
 * temporal geometry point (#eintersects_tgeo_geo)
 * @param[in] temp Temporal point cloud point
 * @param[in] gs Geometry
 * @csqlfn #Eintersects_tpcpoint_geo()
 */
bool
eintersects_tpcpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, false); VALIDATE_NOT_NULL(gs, false);
  Temporal *tpoint = tpcpoint_to_tgeompoint(temp);
  if (! tpoint)
    return false;
  int result = eintersects_tgeo_geo(tpoint, gs);
  pfree(tpoint);
  return result == 1;
}

/**
 * @ingroup meos_pointcloud_dist
 * @brief Return the nearest-approach distance between a temporal point cloud
 * point and a geometry
 * @details The distance is the one of its temporal geometry point
 * (#tpcpoint_to_tgeompoint) over every instant of the value, so the SRID, the
 * geodetic flag and the Z dimension are validated and read as for a temporal
 * geometry point (#nad_tgeo_geo)
 * @param[in] temp Temporal point cloud point
 * @param[in] gs Geometry
 * @csqlfn #NAD_tpcpoint_geo(), #NAD_geo_tpcpoint()
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tpcpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPCPOINT(temp, -1.0); VALIDATE_NOT_NULL(gs, -1.0);
  Temporal *tpoint = tpcpoint_to_tgeompoint(temp);
  if (! tpoint)
    return -1.0;
  double result = nad_tgeo_geo(tpoint, gs, false);
  pfree(tpoint);
  return result;
}

/*****************************************************************************
 * Bbox-based restrictions — at_tpcbox / minus_tpcbox
 *
 * Strategy: project the tpcpoint onto a tgeompoint via the schema
 * cache, restrict the projection by the equivalent stbox (TPCBox shares
 * the STBox prefix layout — copy the first 80 bytes), extract the time
 * span of the result, and restrict the ORIGINAL tpcpoint by that time
 * span.  Restricting the original (not the projected tgeompoint and
 * casting back) preserves the full pcpoint values, including
 * non-spatial dimensions like Intensity / Classification.
 *****************************************************************************/

/**
 * @brief Restrict (or remove) a tpcpoint by a TPCBox
 * @details A box of another schema or reference system raises an error
 * @return Newly-palloc'd Temporal, or @p NULL when the result is empty.
 */
Temporal *
tpcpoint_restrict_tpcbox(const Temporal *temp, const TPCBox *box,
  bool border_inc, bool atfunc)
{
  /* Ensure the validity of the arguments: a box of another schema or
   * reference system raises, as the overlaps of their boxes raises */
  VALIDATE_TPCPOINT(temp, NULL);
  if (! ensure_valid_tpointcloud_tpcbox(temp, box))
    return NULL;

  /* Project tpcpoint -> tgeompoint via the shared MEOS conversion. */
  Temporal *tpoint = tpcpoint_to_tgeompoint(temp);
  if (! tpoint)
    return atfunc ? NULL : temporal_copy(temp);

  /* TPCBox shares the period + xyz + srid prefix of STBox, but inserts
   * pcid before flags, so the flags byte offsets differ.  Build the
   * STBox explicitly, mirroring the box's own dimension flags, with
   * GEODETIC cleared. */
  STBox sbox;
  memset(&sbox, 0, sizeof(STBox));
  bool hast = MEOS_FLAGS_GET_T(box->flags);
  if (hast)
    sbox.period = box->period;
  sbox.xmin = box->xmin; sbox.ymin = box->ymin; sbox.zmin = box->zmin;
  sbox.xmax = box->xmax; sbox.ymax = box->ymax; sbox.zmax = box->zmax;
  sbox.srid = box->srid;
  MEOS_FLAGS_SET_X(sbox.flags, MEOS_FLAGS_GET_X(box->flags));
  MEOS_FLAGS_SET_Z(sbox.flags, MEOS_FLAGS_GET_Z(box->flags));
  MEOS_FLAGS_SET_T(sbox.flags, hast);
  MEOS_FLAGS_SET_GEODETIC(sbox.flags, false);

  /* Restrict projection by the equivalent stbox.  An empty restriction
   * of the pcid-matched projection is an empty result for at and minus
   * alike: a NULL minus means no part of the value lies outside the
   * box. */
  Temporal *tpoint_rest = tgeo_restrict_stbox(tpoint, &sbox, border_inc, atfunc);
  pfree(tpoint);
  if (! tpoint_rest)
    return NULL;

  /* Lift the result's time span back onto the ORIGINAL tpcpoint to
   * recover the full pcpoint values at each surviving instant. */
  SpanSet *ss = temporal_time(tpoint_rest);
  Temporal *result = temporal_restrict_tstzspanset(temp, ss, REST_AT);
  pfree(ss);
  pfree(tpoint_rest);
  return result;
}

/**
 * @ingroup meos_pointcloud_restrict
 * @brief Return a temporal point cloud point restricted to a point cloud box
 * @param[in] temp Temporal point cloud point
 * @param[in] bbox Point cloud box
 * @param[in] border_inc True when the box contains the upper border
 * @csqlfn #Tpcpoint_at_tpcbox()
 */
Temporal *
tpcpoint_at_tpcbox(const Temporal *temp, const TPCBox *bbox, bool border_inc)
{
  return tpcpoint_restrict_tpcbox(temp, bbox, border_inc, REST_AT);
}

/**
 * @ingroup meos_pointcloud_restrict
 * @brief Return a temporal point cloud point restricted to the complement of a point cloud box
 * @param[in] temp Temporal point cloud point
 * @param[in] bbox Point cloud box
 * @param[in] border_inc True when the box contains the upper border
 * @csqlfn #Tpcpoint_minus_tpcbox()
 */
Temporal *
tpcpoint_minus_tpcbox(const Temporal *temp, const TPCBox *bbox, bool border_inc)
{
  return tpcpoint_restrict_tpcbox(temp, bbox, border_inc, REST_MINUS);
}

/*****************************************************************************/

/*****************************************************************************
 * Transformation into the schema of another pcid
 *****************************************************************************/

/**
 * @brief Return a pcpoint transformed into the schema of another pcid, the
 * function #tpointcloud_transform lifts
 * @param[in] value Point
 * @param[in] pcid Target pcid
 * @param[in] to Schema of the target pcid
 * @param[in] pj Transformation, @p NULL when the SRIDs are equal
 */
static Datum
datum_pcpoint_transf_pj(Datum value, Datum pcid, Datum to, Datum pj)
{
  return PointerGetDatum(pcpoint_transf_pj(
    (const Pcpoint *) DatumGetPointer(value), DatumGetUInt32(pcid),
    (const PCSCHEMA *) DatumGetPointer(to),
    (const LWPROJ *) DatumGetPointer(pj)));
}

/**
 * @brief Return a pcpatch transformed into the schema of another pcid, the
 * function #tpointcloud_transform lifts
 * @param[in] value Patch
 * @param[in] pcid Target pcid
 * @param[in] to Schema of the target pcid
 * @param[in] pj Transformation, @p NULL when the SRIDs are equal
 */
static Datum
datum_pcpatch_transf_pj(Datum value, Datum pcid, Datum to, Datum pj)
{
  return PointerGetDatum(pcpatch_transf_pj(
    (const Pcpatch *) DatumGetPointer(value), DatumGetUInt32(pcid),
    (const PCSCHEMA *) DatumGetPointer(to),
    (const LWPROJ *) DatumGetPointer(pj)));
}

/**
 * @ingroup meos_pointcloud_transf
 * @brief Return a temporal point cloud value transformed into the schema of
 * another pcid, which states the target SRID
 * @details The value of each instant is transformed by #pcpoint_transf_pj or
 * #pcpatch_transf_pj, as #tspatial_transform transforms each value of a
 * spatiotemporal value
 * @param[in] temp Temporal pcpoint or pcpatch
 * @param[in] pcid Target pcid
 * @csqlfn #Tpointcloud_transform()
 */
Temporal *
tpointcloud_transform(const Temporal *temp, uint32 pcid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINTCLOUD(temp, NULL);
  bool point = (temp->temptype == T_TPCPOINT);
  Datum first = temporal_start_value(temp);
  uint32_t pcid_from = point ?
    pcpoint_get_pcid((const Pcpoint *) DatumGetPointer(first)) :
    pcpatch_get_pcid((const Pcpatch *) DatumGetPointer(first));
  /* The start value is a copy */
  pfree(DatumGetPointer(first));
  const PCSCHEMA *to;
  LWPROJ *pj;
  if (! pc_transform_lookup(pcid_from, pcid, &to, &pj))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = point ? (varfunc) datum_pcpoint_transf_pj :
    (varfunc) datum_pcpatch_transf_pj;
  lfinfo.numparam = 3;
  lfinfo.param[0] = UInt32GetDatum(pcid);
  lfinfo.param[1] = PointerGetDatum(to);
  lfinfo.param[2] = PointerGetDatum(pj);
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.restype = temp->temptype;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}
