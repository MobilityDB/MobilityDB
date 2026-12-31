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
 * @brief General functions for temporal rigid geometries
 */

#include "rgeo/trgeo.h"

/* C */
#include <assert.h>
/* PostGIS */
#include <liblwgeom.h>
#include <liblwgeom_internal.h>
/* MEOS */
#include <meos.h>
#include <meos_rgeo.h>
#include <meos_internal.h>
#include "temporal/lifting.h"
#include "temporal/meos_catalog.h"
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/temporal.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#include "pose/pose.h"
#include "pose/tpose.h"
#include "rgeo/trgeo_all.h"
#include "rgeo/trgeo_parser.h"
#include "rgeo/trgeo_utils.h"

/*****************************************************************************
 * Validity functions
 *****************************************************************************/

/**
 * @brief Ensure that a temporal rigid geometry has a reference geometry
 */
bool
ensure_has_geom(int16 flags)
{
  if (MEOS_FLAGS_GET_GEOM(flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Cannot access geometry from temporal rigid geometry");
  return false;
}

/**
 * @brief Ensure the validity of a temporal rigid geometry and a geometry
 */
bool
ensure_valid_trgeometry_stbox(const Temporal *temp, const STBox *box)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, false); VALIDATE_NOT_NULL(box, false);
  if (! ensure_has_X(T_STBOX, box->flags) ||
      ! ensure_same_srid(tspatial_srid(temp), stbox_srid(box)) ||
      ! ensure_same_spatial_dimensionality(temp->flags, box->flags))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a temporal rigid geometry and a geometry
 */
bool
ensure_valid_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, false); VALIDATE_NOT_NULL(gs, false);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)) ||
      ! ensure_same_dimensionality_tspatial_geo(temp, gs))
    return false;
  return true;
}

/**
 * @brief Return true if the shadow on the ground of a temporal rigid geometry
 * with Z moving in linear interpolation is its reference polygon moved by the
 * x, the y and the yaw of each pose: the reference geometry is a polygon in a
 * plane of constant z (#trgeometry_ref_is_flat) and every pose turns only
 * about the vertical (#tpose_turns_about_vertical)
 * @param[in] temp Temporal rigid geometry with Z
 */
bool
trgeometry_shadow_rigid(const Temporal *temp)
{
  return trgeometry_ref_is_flat(trgeometry_geom_p(temp)) &&
    tpose_turns_about_vertical(temp);
}

/**
 * @brief Return the shadow on the ground of a temporal rigid geometry in three
 * dimensions, the exact projection of the body at every instant, or NULL with
 * an error where no value states it
 * @details A body in step or discrete interpolation casts at each instant
 * the projection of the body placed at its pose, whatever its shape and its
 * rotation: the temporal geometry of its placed bodies with no Z
 * (#trgeometry_to_tgeometry, #tgeo_force2d_intl), whose faces the exact
 * distance reads as polygons. A flat body moving in linear interpolation whose
 * every pose turns only about the vertical (#trgeometry_shadow_rigid) casts
 * its reference polygon moved by the x, the y and the yaw of each pose
 * (#trgeometry_force2d). The shadow of a flat body that tilts in linear
 * interpolation changes its shape between its instants, so it is no rigid
 * body, and a body with a height has no reference polygon on the ground: no
 * value states either
 * @param[in] temp Temporal rigid geometry with Z
 */
Temporal *
trgeometry_shadow(const Temporal *temp)
{
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
  {
    Temporal *placed = trgeometry_to_tgeometry(temp);
    if (! placed)
      return NULL;
    Temporal *result = tgeo_force2d_intl(placed);
    pfree(placed);
    return result;
  }
  if (trgeometry_shadow_rigid(temp))
    return trgeometry_force2d(temp);
  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED, "%s",
    trgeometry_ref_is_flat(trgeometry_geom_p(temp)) ?
    "The shadow on the ground of a temporal rigid geometry that tilts in "
    "linear interpolation is not a rigid body" :
    "The projection of a temporal rigid geometry to the ground needs a "
    "reference geometry that is a polygon in a plane");
  return NULL;
}

/**
 * @brief Return 1 where a temporal rigid geometry and a geometry have
 * different dimensions, setting the operands to read on the dimensions both
 * have, 0 where they have the same, and -1 with an error where they cannot be
 * read
 * @details A geometry with Z facing a value with none is read with no Z, and a
 * geometry with an M with no M, both giving the result 1, as
 * #tgeo_geo_common_dims reads them for a temporal geo, and a temporal rigid
 * geometry with Z by its shadow on the ground (#trgeometry_shadow), a
 * temporal rigid geometry or a temporal geometry. An operand set differs from
 * the argument where it is a new value, which the caller frees
 * (#trgeometry_operand_free)
 * @param[in] temp Temporal rigid geometry, not NULL
 * @param[in] gs Geometry, not NULL
 * @param[out] outt,outg Operands to read
 */
int
trgeometry_geo_common_dims(const Temporal *temp, const GSERIALIZED *gs,
  const Temporal **outt, const GSERIALIZED **outg)
{
  *outt = temp; *outg = gs;
  if (! MEOS_FLAGS_GET_Z(temp->flags))
    return tgeo_geo_common_dims(temp, gs, outt, outg) ? 1 : 0;
  if (FLAGS_GET_Z(gs->gflags))
    return 0;
  const Temporal *shadow = trgeometry_shadow(temp);
  if (! shadow)
    return -1;
  *outt = shadow;
  return 1;
}

/**
 * @brief Return 1 where a temporal rigid geometry and a temporal point or
 * another temporal rigid geometry have different dimensions, setting the
 * operands to read on the dimensions both have, 0 where they have the same,
 * and -1 with an error where they cannot be read
 * @details A temporal point with Z facing a value with none is read with no
 * Z, as #tgeo_tgeo_common_dims reads it, and a temporal rigid geometry with Z
 * by its shadow on the ground (#trgeometry_shadow). A shadow that is a
 * temporal geometry is read against a temporal geometry, so a temporal rigid
 * geometry with no Z facing it is read as the body placed at each instant
 * (#trgeometry_to_tgeometry). An operand set differs from the argument where
 * it is a new value, which the caller frees (#trgeometry_operand_free)
 * @param[in] temp1 Temporal rigid geometry, not NULL
 * @param[in] temp2 Temporal point or temporal rigid geometry, not NULL
 * @param[out] out1,out2 Operands to read
 */
int
trgeometry_temporal_common_dims(const Temporal *temp1, const Temporal *temp2,
  const Temporal **out1, const Temporal **out2)
{
  *out1 = temp1; *out2 = temp2;
  bool hasz1 = MEOS_FLAGS_GET_Z(temp1->flags);
  if (hasz1 == MEOS_FLAGS_GET_Z(temp2->flags))
    return 0;
  const Temporal *high = hasz1 ? temp1 : temp2;
  const Temporal *low = hasz1 ? temp2 : temp1;
  if (high->temptype != T_TRGEOMETRY)
    return tgeo_tgeo_common_dims(temp1, temp2, out1, out2) ? 1 : 0;
  Temporal *shadow = trgeometry_shadow(high);
  if (! shadow)
    return -1;
  Temporal *other = NULL;
  if (shadow->temptype == T_TGEOMETRY && low->temptype == T_TRGEOMETRY)
  {
    other = trgeometry_to_tgeometry(low);
    if (! other)
    {
      pfree(shadow);
      return -1;
    }
  }
  *out1 = hasz1 ? shadow : (other ? other : temp1);
  *out2 = hasz1 ? (other ? other : temp2) : shadow;
  return 1;
}

/**
 * @brief Free an operand that #trgeometry_geo_common_dims or
 * #trgeometry_temporal_common_dims set where it differs from the argument
 * @param[in] arg Argument
 * @param[in] operand Operand read in its place
 */
void
trgeometry_operand_free(const void *arg, const void *operand)
{
  if (operand != arg)
    pfree((void *) operand);
}

/**
 * @brief Ensure the validity of two temporal rigid geometries
 */
bool
ensure_valid_trgeometry_tpoint(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp1, false); VALIDATE_TPOINT(temp2, false);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
      ! ensure_same_dimensionality(temp1->flags, temp2->flags))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of two temporal rigid geometries
 */
bool
ensure_valid_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp1, false); VALIDATE_TRGEOMETRY(temp2, false);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
      ! ensure_same_dimensionality(temp1->flags, temp2->flags))
    return false;
  return true;
}

/**
 * @brief Ensure that the distance of an operand of a temporal rigid geometry
 * can be computed, that is, that a value in three dimensions does not move
 * in linear interpolation
 * @details A value in step or discrete interpolation keeps its value between
 * its instants, so its distance in three dimensions is the static distance
 * at each instant (#geom_distance3d). The distance of a value in three
 * dimensions moving in linear interpolation is a case the type does not yet
 * answer, so it raises the error of a feature not supported, as the other
 * cases of the type not yet answered do
 * @param[in] temp Temporal rigid geometry or temporal point
 */
bool
ensure_trgeometry_not_linear_3d(const Temporal *temp)
{
  if (! MEOS_FLAGS_GET_Z(temp->flags) || temp->subtype == TINSTANT ||
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return true;
  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "The distance of a temporal value in three dimensions in linear "
    "interpolation is not yet supported");
  return false;
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_rgeo_inout
 * @brief Return a temporal rigid geometry from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @csqlfn #Trgeometry_in(), #Trgeometry_from_ewkt()
 */
Temporal *
trgeometry_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return trgeometry_parse(&str, T_TRGEOMETRY);
}

/**
 * @ingroup meos_rgeo_inout
 * @brief Return a temporal rigid geometry from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
trgeometry_from_mfjson(const char *mfjson)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(mfjson, NULL);
  return temporal_from_mfjson(mfjson, T_TRGEOMETRY);
}

/**
 * @brief Return the text of a temporal rigid geometry from the text of its
 * reference geometry and the one of its poses, in the order
 * #trgeometry_parse reads it: the SRID, the interpolation, the reference
 * geometry and the poses
 * @details The poses start with the interpolation prefix that
 * #tsequence_to_string and #tsequenceset_to_string write for a value in step
 * interpolation, which goes before the reference geometry; the SRID, where
 * one is given, precedes it as #tspatial_as_ewkt writes it, followed by a
 * comma when the interpolation follows and by a semicolon otherwise
 * @param[in] srid SRID written as a prefix, SRID_UNKNOWN for none
 * @param[in] geom Text of the reference geometry
 * @param[in] poses Text of the poses
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
static char *
trgeometry_text_join(int32_t srid, const char *geom, const char *poses,
  size_t *size_out)
{
  static const char step[] = "Interp=Step;";
  size_t steplen = sizeof(step) - 1;
  bool interp = strncmp(poses, step, steplen) == 0;
  /* SRID_MAXIMUM is defined by PostGIS as 999999 */
  char srid_str[18];
  if (srid > 0)
    snprintf(srid_str, sizeof(srid_str), "SRID=%d%c", srid,
      interp ? ',' : ';');
  else
    srid_str[0] = '\0';
  const char *rest = interp ? poses + steplen : poses;
  size_t len = strlen(srid_str) + (interp ? steplen : 0) + strlen(geom) +
    strlen(rest) + 2;
  char *result = palloc(len);
  int n = snprintf(result, len, "%s%s%s;%s", srid_str, interp ? step : "",
    geom, rest);
  if (size_out)
    *size_out = (size_t) n + 1;
  return result;
}

/**
 * @ingroup meos_rgeo_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal rigid
 * geometry
 * @param[in] temp Temporal rigid geometry
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Trgeometry_out()
 */
char *
trgeometry_out(const Temporal *temp, int maxdd, size_t *size_out)
{
  size_t str_size;
  size_t part_size;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  /* The hexadecimal EWKB of the reference geometry carries its SRID */
  char *geom = geo_out(trgeometry_geom_p(temp), &part_size);
  /* The poses are written by the temporal pose, since #temporal_out writes a
   * temporal rigid geometry through this function */
  Temporal *tpose = trgeometry_to_tpose(temp);
  char *pose = temporal_out(tpose, maxdd, &str_size);
  pfree(tpose);
  char *result = trgeometry_text_join(SRID_UNKNOWN, geom, pose, size_out);
  pfree(geom); pfree(pose);
  return result;
}

/**
 * @ingroup meos_internal_rgeo_inout
 * @brief Return the (Extended) Well-Known Text (WKT or EWKT) representation of
 * a temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] extended True when the leading SRID string is output
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
trgeometry_wkt_out(const Temporal *temp, int maxdd, bool extended,
  size_t *size_out)
{
  size_t part_size;
  assert(temp); assert(temp->temptype == T_TRGEOMETRY); assert(maxdd >= 0);

  /* Write the geometry, its SRID written as the prefix of the value, where
   * #trgeometry_parse reads it before the interpolation */
  LWGEOM *geom = lwgeom_from_gserialized(trgeometry_geom_p(temp));
  if (! geom)
    return NULL;
  int32_t srid = extended ? geom->srid : SRID_UNKNOWN;
  geom->srid = SRID_UNKNOWN;
  char *wkt_geom = lwgeom_to_wkt(geom, extended ? WKT_EXTENDED : WKT_ISO,
    maxdd, NULL);
  lwgeom_free(geom);
  /* Write the poses through the temporal pose, since #tspatial_as_text writes
   * a temporal rigid geometry through this function */
  Temporal *tpose = trgeometry_to_tpose(temp);
  char *wkt_pose = tspatial_as_text(tpose, maxdd, &part_size);
  pfree(tpose);
  char *result = trgeometry_text_join(srid, wkt_geom, wkt_pose, size_out);
  pfree(wkt_geom); pfree(wkt_pose);
  return result;
}

/**
 * @ingroup meos_rgeo_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal rigid
 * geometry
 * @param[in] temp Temporal rigid geometry
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Trgeometry_as_text()
 */
char *
trgeometry_as_text(const Temporal *temp, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return trgeometry_wkt_out(temp, maxdd, false, size_out);
}

/**
 * @ingroup meos_rgeo_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a
 * temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Trgeometry_as_ewkt()
 */
char *
trgeometry_as_ewkt(const Temporal *temp, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return trgeometry_wkt_out(temp, maxdd, true, size_out);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_rgeo_conversion
 * @brief Return a temporal pose obtained by removing the reference geometry
 * of a temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_to_tpose()
 */
Temporal *
trgeometry_to_tpose(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_has_geom(temp->flags))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
    return (Temporal *) trgeoinst_tposeinst((TInstant *) temp);
  else if (temp->subtype == TSEQUENCE)
    return (Temporal *) trgeoseq_tposeseq((TSequence *) temp);
  else /* temp->subtype == TSEQUENCESET */
    return (Temporal *) trgeoseqset_tposeseqset((TSequenceSet *) temp);
}

/**
 * @ingroup meos_rgeo_conversion
 * @brief Return a temporal geometry point obtained from the points of the
 * temporal pose of a temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_to_tgeompoint()
 */
Temporal *
trgeometry_to_tgeompoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_pose_point;
  lfinfo.argtype[0] = temptype_basetype(temp->temptype);
  lfinfo.restype = T_TGEOMPOINT;
  /* Extracting the anchor point of a rigid geometry is affine */
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  Temporal *result = tfunc_temporal(temp, &lfinfo);
  return result;
}

/**
 * @ingroup meos_rgeo_conversion
 * @brief Convert a temporal rigid geometry into a temporal geography point
 * @details The value converts through #trgeometry_to_tgeompoint and #tgeompoint_to_tgeogpoint, as every spatial type
 * does
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Trgeometry_to_tgeogpoint()
 */
Temporal *
trgeometry_to_tgeogpoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  Temporal *value = trgeometry_to_tgeompoint(temp);
  if (! value)
    return NULL;
  Temporal *result = tgeompoint_to_tgeogpoint(value);
  pfree(value);
  return result;
}

/**
 * @ingroup meos_internal_rgeo_conversion
 * @brief Return the reference geometry of a temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 */
const GSERIALIZED *
trgeometry_geom_p(const Temporal *temp)
{
  assert(temp);
  const GSERIALIZED *result;
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
    result = trgeoinst_geom_p((const TInstant *) temp);
  else if (temp->subtype == TSEQUENCE)
    result = trgeoseq_geom_p((const TSequence *) temp);
  else /* temp->subtype == TSEQUENCESET */
    result = trgeoseqset_geom_p((const TSequenceSet *) temp);
  return result;
}

/**
 * @ingroup meos_rgeo_conversion
 * @brief Return a copy of the reference geometry of a temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_to_geom()
 */
GSERIALIZED *
trgeometry_geom(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_has_geom(temp->flags))
    return NULL;
  return geo_copy(trgeometry_geom_p(temp));
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_rgeo_constructor
 * @brief Construct a temporal rigid geometry from a geometry and a temporal
 * pose
 * @param[in] gs Geometry
 * @param[in] inst Temporal pose
 */
TInstant *
geo_tposeinst_to_trgeometry(const GSERIALIZED *gs, const TInstant *inst)
{
  assert(inst); assert(gs);
  return trgeometryinst_make(gs, DatumGetPoseP(tinstant_value_p(inst)), inst->t);
}

/**
 * @ingroup meos_internal_rgeo_constructor
 * @brief Construct a temporal rigid geometry from a geometry and a temporal
 * pose
 * @param[in] gs Geometry
 * @param[in] seq Temporal pose
 */
TSequence *
geo_tposeseq_to_trgeometry(const GSERIALIZED *gs, const TSequence *seq)
{
  assert(seq); assert(gs);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    instants[i] = geo_tposeinst_to_trgeometry(gs, TSEQUENCE_INST_N(seq, i));
  return trgeoseq_make_free(gs, instants, seq->count,
    seq->period.lower_inc, seq->period.upper_inc,
    MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_rgeo_constructor
 * @brief Construct a temporal rigid geometry from a geometry and a temporal
 * pose
 * @param[in] gs Geometry
 * @param[in] ss Temporal pose
 */
TSequenceSet *
geo_tposeseqset_to_trgeometry(const GSERIALIZED *gs, const TSequenceSet *ss)
{
  assert(ss); assert(gs);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = geo_tposeseq_to_trgeometry(gs, TSEQUENCESET_SEQ_N(ss, i));
  return trgeoseqset_make_free(gs, sequences, ss->count, NORMALIZE_NO);
}

/**
 * @ingroup meos_rgeo_constructor
 * @brief Construct a temporal rigid geometry from a geometry and a temporal
 * pose
 * @param[in] gs Geometry
 * @param[in] temp Temporal pose
 * @csqlfn #Trgeometry_constructor()
 */
Temporal *
geometry_tpose_to_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL); VALIDATE_NOT_NULL(gs, NULL);

  /* Reconcile the SRID of the reference geometry and the temporal pose: copy the
   * known SRID onto the one that is unknown, and error if both are known and
   * differ. This mirrors the text parser (trgeometry_parse_geom) so that programmatic
   * and parsed construction agree, and guarantees that the resulting value is
   * SRID-consistent across its reference geometry and its pose. */
  int32_t srid_geom = gserialized_get_srid(gs);
  int32_t srid_temp = tspatial_srid(temp);
  int32_t srid;
  if (! ensure_srid_reconcile(srid_geom, srid_temp, &srid))
    return NULL;
  /* The poses of a temporal pose have the same dimensions, so the geometry is
   * tested once, against the first of them, before any instant is built */
  if (! trgeoinst_make_valid(gs,
      DatumGetPoseP(tinstant_value_p(temporal_start_inst(temp)))))
    return NULL;
  GSERIALIZED *gs1 = (GSERIALIZED *) gs;
  Temporal *temp1 = (Temporal *) temp;
  bool free_gs = false, free_temp = false;
  if (srid_geom == SRID_UNKNOWN && srid != SRID_UNKNOWN)
  {
    gs1 = geo_copy(gs);
    gserialized_set_srid(gs1, srid);
    free_gs = true;
  }
  else if (srid_temp == SRID_UNKNOWN && srid != SRID_UNKNOWN)
  {
    temp1 = tspatial_set_srid(temp, srid);
    free_temp = true;
  }

  Temporal *result;
  assert(temptype_subtype(temp1->subtype));
  if (temp1->subtype == TINSTANT)
    result = (Temporal *) geo_tposeinst_to_trgeometry(gs1, (TInstant *) temp1);
  else if (temp1->subtype == TSEQUENCE)
    result = (Temporal *) geo_tposeseq_to_trgeometry(gs1, (TSequence *) temp1);
  else /* temp1->subtype == TSEQUENCESET */
    result = (Temporal *) geo_tposeseqset_to_trgeometry(gs1, (TSequenceSet *) temp1);

  if (free_gs) pfree(gs1);
  if (free_temp) pfree(temp1);
  return result;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return a copy of the start value of a temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_start_value()
 */
GSERIALIZED *
trgeometry_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);

  Datum pose;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      pose = tinstant_value_p((TInstant *) temp);
      break;
    case TSEQUENCE:
      pose = tinstant_value_p(TSEQUENCE_INST_N((TSequence *) temp, 0));
      break;
    default: /* TSEQUENCESET */
      pose = tinstant_value_p(
        TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N((TSequenceSet *) temp, 0), 0));
  }
  /* pose is a borrowed pointer into temp (tinstant_value_p); pose_apply_geo
   * only reads it, so there is nothing to free here */
  return pose_apply_geo(DatumGetPoseP(pose), trgeometry_geom_p(temp));
}

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return the array of copies of base values of a temporal rigid geometry
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
Pose **
trgeometry_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  Pose **result = palloc(sizeof(Pose *) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = pose_copy(DatumGetPoseP(datumarr[i]));
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return the rows of a temporal rigid geometry, one per distinct pose
 * @details Each row pairs the reference geometry with that pose applied with
 * the span set on which the pose is taken. The pose is applied to the
 * reference geometry in every row: the geometry is rotated by the pose's
 * orientation, then translated to its position, the rigid-body transform
 * #trgeometry_start_value applies. A reference geometry that a rotation maps
 * onto itself yields rows with equal geometries, one per pose
 * @param[in] temp Temporal value
 * @param[out] values Array of the reference geometry with each distinct pose
 * applied
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th pose
 * @csqlfn #Trgeometry_unnest()
 */
SpanSet **
trgeometry_unnest(const Temporal *temp, GSERIALIZED ***values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *poses;
  SpanSet **result = temporal_unnest(temp, &poses, count);
  const GSERIALIZED *geom = trgeometry_geom_p(temp);
  GSERIALIZED **vals = palloc(sizeof(GSERIALIZED *) * *count);
  for (int i = 0; i < *count; i++)
  {
    /* The poses are copies, freed once they have placed the geometry */
    Pose *pose = DatumGetPoseP(poses[i]);
    vals[i] = pose_apply_geo(pose, geom);
    pfree(pose);
    if (! vals[i])
    {
      for (int j = i + 1; j < *count; j++)
        pfree(DatumGetPointer(poses[j]));
      pfree_array((void **) vals, i);
      pfree_array((void **) result, *count);
      pfree(poses);
      *count = 0;
      return NULL;
    }
  }
  *values = vals;
  pfree(poses);
  return result;
}

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return a copy of the end base value of a temporal rigid geometry
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_end_value()
 */
GSERIALIZED *
trgeometry_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);

  Datum pose;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      pose = tinstant_value_p((TInstant *) temp);
      break;
    case TSEQUENCE:
      pose = tinstant_value_p(TSEQUENCE_INST_N((TSequence *) temp,
        ((TSequence *) temp)->count - 1));
      break;
    default: /* TSEQUENCESET */
    {
      const TSequence *seq = TSEQUENCESET_SEQ_N((TSequenceSet *) temp,
        ((TSequenceSet *) temp)->count - 1);
      pose = tinstant_value_p(TSEQUENCE_INST_N(seq, seq->count - 1));
    }
  }
  /* pose is a borrowed pointer into temp (tinstant_value_p); pose_apply_geo
   * only reads it, so there is nothing to free here */
  return pose_apply_geo(DatumGetPoseP(pose), trgeometry_geom_p(temp));
}

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return in the last argument a copy of the n-th value of a temporal
 * value
 * @param[in] temp Temporal rigid geometry
 * @param[in] n Number (1-based)
 * @param[out] result Resulting timestamp
 * @errval false
 * @csqlfn #Trgeometry_value_n()
 */
bool
trgeometry_value_n(const Temporal *temp, int n, GSERIALIZED **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, false); VALIDATE_NOT_NULL(result, false);
  if (! ensure_positive(n))
    return false;

  Datum pose;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
    {
      if (n != 1)
        return false;
      pose = tinstant_value_p((TInstant *) temp);
      break;
    }
    case TSEQUENCE:
    {
      if (n < 1 || n > ((TSequence *) temp)->count)
        return false;
      pose = tinstant_value_p(TSEQUENCE_INST_N((TSequence *) temp, n - 1));
      break;
    }
    default: /* TSEQUENCESET */
      if (! tsequenceset_value_n_p((TSequenceSet *) temp, n, &pose))
        return false;
  }
  /* pose is a borrowed pointer into temp; pose_apply_geo only reads it, so
   * there is nothing to free here */
  *result = pose_apply_geo(DatumGetPoseP(pose), trgeometry_geom_p(temp));
  return *result != NULL;
}

/**
 * @ingroup meos_internal_rgeo_accessor
 * @brief Return the value of a temporal rigid geometry at a timestamptz
 */
bool
trgeometry_value_at_timestamptz_intl(const Temporal *temp, TimestampTz t, bool strict,
  Datum *result)
{
  assert(temp); assert(result); assert(temp->temptype == T_TRGEOMETRY);
  Datum pose;
  bool found = temporal_value_at_timestamptz(temp, t, strict, &pose);
  if (found)
  {
    /* Apply pose to reference geometry */
    GSERIALIZED *gs = pose_apply_geo(DatumGetPoseP(pose), trgeometry_geom_p(temp));
    if (! gs)
      found = false;
    *result = PointerGetDatum(gs);
    /* temporal_value_at_timestamptz returns a copy of the pose value (via
     * datum_copy); it is consumed by pose_apply_geo above and must be freed
     * here, otherwise every distance/comparison kernel that probes a trgeometry
     * value leaks one pose per timestamp. */
    pfree(DatumGetPointer(pose));
  }
  return found;
}

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return the value of a temporal rigid geometry at a timestamptz
 * @details The typed twin of #tpose_value_at_timestamptz for a temporal rigid
 * geometry: its value is the reference geometry placed by the pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] result Resulting geometry
 * @csqlfn #Trgeometry_value_at_timestamptz()
 */
bool
trgeometry_value_at_timestamptz(const Temporal *temp, TimestampTz t,
  bool strict, GSERIALIZED **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(result, false); VALIDATE_TRGEOMETRY(temp, false);

  Datum res;
  if (! trgeometry_value_at_timestamptz_intl(temp, t, strict, &res))
    return false;
  *result = DatumGetGserializedP(res);
  return true;
}

/*****************************************************************************/

/*****************************************************************************/

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return the set of distinct points seen along a temporal rigid
 * geometry's antenna trajectory
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_points()
 */
Set *
trgeometry_points(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  Temporal *tpose = trgeometry_to_tpose(temp);
  if (! tpose)
    return NULL;
  Set *result = tpose_points(tpose);
  pfree(tpose);
  return result;
}

/**
 * @brief Lift a temporal-pose accessor through a temporal rigid geometry
 * @details A rigid geometry carries its orientation in its poses, so every
 * orientation accessor answers by projecting onto the temporal pose and
 * asking it. Shared backend for the @p yaw / @p pitch / @p roll accessors
 * below.
 */
static Temporal *
trgeometry_lift_tpose_accessor(const Temporal *temp,
  Temporal *(*func)(const Temporal *))
{
  Temporal *tpose = trgeometry_to_tpose(temp);
  if (! tpose)
    return NULL;
  Temporal *result = func(tpose);
  pfree(tpose);
  return result;
}

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return the yaw angle of a temporal rigid geometry (radians) as a
 * temporal float, ZYX intrinsic Tait-Bryan convention
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_yaw()
 */
Temporal *
trgeometry_yaw(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  return trgeometry_lift_tpose_accessor(temp, &tpose_yaw);
}

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return the pitch angle of a temporal rigid geometry (radians) as a
 * temporal float, ZYX intrinsic Tait-Bryan convention
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_pitch()
 */
Temporal *
trgeometry_pitch(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  return trgeometry_lift_tpose_accessor(temp, &tpose_pitch);
}

/**
 * @ingroup meos_rgeo_accessor
 * @brief Return the roll angle of a temporal rigid geometry (radians) as a
 * temporal float, ZYX intrinsic Tait-Bryan convention
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_roll()
 */
Temporal *
trgeometry_roll(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  return trgeometry_lift_tpose_accessor(temp, &tpose_roll);
}

/*****************************************************************************
 * Modification functions
 *****************************************************************************/

/**
 * @brief Return the temporal rigid geometry a reference geometry and a
 * temporal pose make, whatever subtype the pose has
 * @param[in] gs Reference geometry
 * @param[in] temp Temporal pose
 */
Temporal *
geometry_tpose_to_trgeometry_intl(const GSERIALIZED *gs, const Temporal *temp)
{
  assert(gs); assert(temp);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) geo_tposeinst_to_trgeometry(gs, (const TInstant *) temp);
    case TSEQUENCE:
      return (Temporal *) geo_tposeseq_to_trgeometry(gs, (const TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) geo_tposeseqset_to_trgeometry(gs,
        (const TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_internal_rgeo_modif
 * @brief Return two temporal rigid geometries merged into one
 * @param[in] temp1,temp2 Temporal rigid geometries @nullable
 * @details A temporal rigid geometry is a temporal pose carrying a reference
 * geometry, and a merge rebuilds the temporal value from the poses of both.
 * The rebuilt value carries no reference geometry of its own, so the body the
 * operands share is attached to it: the merge of two rigid geometries is a
 * rigid geometry, and reading its body is what a caller does next.
 * @note #temporal_merge tests the arguments, which this function asserts
 */
Temporal *
trgeometry_merge(const Temporal *temp1, const Temporal *temp2)
{
  /* Where one argument is null the answer is a copy of the other */
  if (! temp1 && ! temp2)
    return NULL;
  if (! temp1)
    return temporal_copy(temp2);
  if (! temp2)
    return temporal_copy(temp1);

  assert(temp1->temptype == T_TRGEOMETRY);
  assert(temp2->temptype == T_TRGEOMETRY);
  /* #temporal_merge tested that the two are the same body */
  const GSERIALIZED *geo = trgeometry_geom_p(temp1);

  Temporal *tpose1 = trgeometry_to_tpose(temp1);
  Temporal *tpose2 = trgeometry_to_tpose(temp2);
  if (! tpose1 || ! tpose2)
  {
    if (tpose1) pfree(tpose1);
    if (tpose2) pfree(tpose2);
    return NULL;
  }
  Temporal *merged = temporal_merge(tpose1, tpose2);
  pfree(tpose1); pfree(tpose2);
  if (! merged)
    return NULL;
  Temporal *result = geometry_tpose_to_trgeometry_intl(geo, merged);
  pfree(merged);
  return result;
}

/**
 * @ingroup meos_internal_rgeo_modif
 * @brief Return the temporal rigid geometries of an array merged into one
 * @param[in] temparr Array of temporal rigid geometries
 * @param[in] count Number of elements in the array
 * @note #temporal_merge_array tests the arguments, which this function
 * asserts
 */
Temporal *
trgeometry_merge_array(Temporal **temparr, int count)
{
  assert(temparr); assert(count > 0);
  /* #temporal_merge_array tested that every value is the same body */
  const GSERIALIZED *geo = trgeometry_geom_p(temparr[0]);
  for (int i = 0; i < count; i++)
    assert(temparr[i]->temptype == T_TRGEOMETRY);

  Temporal **poses = palloc(sizeof(Temporal *) * count);
  for (int i = 0; i < count; i++)
  {
    poses[i] = trgeometry_to_tpose(temparr[i]);
    if (! poses[i])
    {
      for (int j = 0; j < i; j++)
        pfree(poses[j]);
      pfree(poses);
      return NULL;
    }
  }
  Temporal *merged = temporal_merge_array(poses, count);
  for (int i = 0; i < count; i++)
    pfree(poses[i]);
  pfree(poses);
  if (! merged)
    return NULL;
  Temporal *result = geometry_tpose_to_trgeometry_intl(geo, merged);
  pfree(merged);
  return result;
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @brief Return a temporal rigid geometry moved by the rigid motion a pose
 * states, which the function frees
 * @details The value is split into its pose and its reference geometry and
 * rebuilt from them, as #temporal_strip_geom splits it and #temporal_attach_geom
 * rebuilds it. The motion
 * moves the pose as #tpose_motion moves a temporal pose, and a pose it takes
 * out of the plane takes the reference geometry with it, read in the plane
 * z = 0, since a rigid geometry states its geometry and its pose in one
 * dimension
 * @param[in] temp Temporal rigid geometry
 * @param[in] frame Pose stating the motion
 */
static Temporal *
trgeometry_motion_free(const Temporal *temp, Pose *frame)
{
  Temporal *tpose = trgeometry_to_tpose(temp);
  Temporal *res_tpose = tpose_motion(tpose, frame);
  const GSERIALIZED *gs = trgeometry_geom_p(temp);
  GSERIALIZED *res_geo;
  if (MEOS_FLAGS_GET_Z(res_tpose->flags) && ! FLAGS_GET_Z(gs->gflags))
  {
    LWGEOM *geom = lwgeom_from_gserialized(gs);
    if (! geom)
    {
      pfree(tpose); pfree(res_tpose); pfree(frame);
      return NULL;
    }
    LWGEOM *geom3d = lwgeom_force_3dz(geom, 0.0);
    res_geo = geo_serialize(geom3d);
    lwgeom_free(geom); lwgeom_free(geom3d);
  }
  else
    res_geo = geo_copy(gs);
  Temporal *result = geometry_tpose_to_trgeometry(res_geo, res_tpose);
  pfree(tpose); pfree(res_tpose); pfree(res_geo); pfree(frame);
  return result;
}

/**
 * @brief Return true if a reference geometry is a polygon in a plane of
 * constant z
 */
bool
trgeometry_ref_is_flat(const GSERIALIZED *gs)
{
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return false;
  bool result = geom->type == POLYGONTYPE;
  if (result)
  {
    const LWPOLY *poly = lwgeom_as_lwpoly(geom);
    POINT3DZ first;
    getPoint3dz_p(poly->rings[0], 0, &first);
    for (uint32_t i = 0; result && i < poly->nrings; i++)
    {
      for (uint32_t j = 0; result && j < poly->rings[i]->npoints; j++)
      {
        POINT3DZ p;
        getPoint3dz_p(poly->rings[i], j, &p);
        result = p.z == first.z;
      }
    }
  }
  lwgeom_free(geom);
  return result;
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry projected to the ground, as
 * #tpose_force2d projects a temporal pose
 * @details A flat body in 3D becomes its reference polygon with no Z placed by
 * the x, the y and the yaw of each pose, so the 2D functions answer about the
 * ground. A body with a height has no such reference polygon and gives an error
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_force2d()
 */
Temporal *
trgeometry_force2d(const Temporal *temp)
{
  VALIDATE_TRGEOMETRY(temp, NULL);
  const GSERIALIZED *gs = trgeometry_geom_p(temp);
  if (! FLAGS_GET_Z(gs->gflags))
    return temporal_copy(temp);
  if (! trgeometry_ref_is_flat(gs))
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The projection of a temporal rigid geometry to the ground needs a "
      "reference geometry that is a polygon in a plane");
    return NULL;
  }
  Temporal *tpose = trgeometry_to_tpose(temp);
  Temporal *res_tpose = tpose_force2d(tpose);
  GSERIALIZED *res_geo = geo_force2d_intl(gs);
  if (! res_geo)
  {
    pfree(tpose); pfree(res_tpose);
    return NULL;
  }
  Temporal *result = geometry_tpose_to_trgeometry(res_geo, res_tpose);
  pfree(tpose); pfree(res_tpose); pfree(res_geo);
  return result;
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry translated by offsets, as
 * #tpose_translate translates a temporal pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] deltax,deltay,deltaz Offsets
 * @csqlfn #Trgeometry_translate()
 */
Temporal *
trgeometry_translate(const Temporal *temp, double deltax, double deltay,
  double deltaz)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_finite(deltax) || ! ensure_finite(deltay) ||
      ! ensure_finite(deltaz))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return trgeometry_motion_free(temp, pose_motion_translate(deltax, deltay,
    deltaz, tspatial_srid(temp)));
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry rotated counter-clockwise about the
 * vertical through a point, as #tpose_rotate rotates a temporal pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] angle Angle in radians
 * @param[in] x0,y0 Coordinates of the centre of the rotation
 * @csqlfn #Trgeometry_rotate()
 */
Temporal *
trgeometry_rotate(const Temporal *temp, double angle, double x0, double y0)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_finite(angle) || ! ensure_finite(x0) || ! ensure_finite(y0))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return trgeometry_motion_free(temp, pose_motion_rotate(angle, x0, y0,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry rotated counter-clockwise about the
 * x axis, as #tpose_rotate_x rotates a temporal pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] angle Angle in radians
 * @csqlfn #Trgeometry_rotate_x()
 */
Temporal *
trgeometry_rotate_x(const Temporal *temp, double angle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_finite(angle))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return trgeometry_motion_free(temp, pose_motion_rotate_x(angle,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry rotated counter-clockwise about the
 * y axis, as #tpose_rotate_y rotates a temporal pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] angle Angle in radians
 * @csqlfn #Trgeometry_rotate_y()
 */
Temporal *
trgeometry_rotate_y(const Temporal *temp, double angle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  if (! ensure_finite(angle))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return trgeometry_motion_free(temp, pose_motion_rotate_y(angle,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry rotated counter-clockwise about the
 * z axis, as #tpose_rotate_z rotates a temporal pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] angle Angle in radians
 * @csqlfn #Trgeometry_rotate_z()
 */
Temporal *
trgeometry_rotate_z(const Temporal *temp, double angle)
{
  if (! ensure_finite(angle))
    return NULL;
  return trgeometry_rotate(temp, angle, 0.0, 0.0);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry transformed to a temporal instant
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Trgeometry_as_tinstant()
 */
TInstant *
trgeometry_as_tinstant(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_copy((TInstant *) temp);
    case TSEQUENCE:
      return trgeoseq_as_tinstant((TSequence *) temp);
    default: /* TSEQUENCESET */
      return trgeoseqset_as_tinstant((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry transformed to a temporal sequence
 * @param[in] temp Temporal rigid geometry
 * @param[in] interp Interpolation, `INTERP_NONE` for that of the value
 * @csqlfn #Trgeometry_as_tsequence()
 */
TSequence *
trgeometry_as_tsequence(const Temporal *temp, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);

  /* If the interpolation was not given */
  if (interp == INTERP_NONE)
  {
    if (temp->subtype == TSEQUENCE)
      interp = MEOS_FLAGS_GET_INTERP(temp->flags);
    else
      interp = MEOS_FLAGS_GET_CONTINUOUS(temp->flags) ? LINEAR : STEP;
  }
  Temporal *tpose = trgeometry_to_tpose(temp);
  TSequence *res = temporal_tsequence(tpose, interp);
  pfree(tpose);
  if (! res)
    return NULL;
  TSequence *result = geo_tposeseq_to_trgeometry(trgeometry_geom_p(temp), res);
  pfree(res);
  return result;
}

/**
 * @ingroup meos_rgeo_transf
 * @brief Return a temporal rigid geometry transformed to a temporal sequence set
 * @param[in] temp Temporal rigid geometry
 * @param[in] interp Interpolation, `INTERP_NONE` for that of the value
 * @csqlfn #Trgeometry_as_tsequenceset()
 */
TSequenceSet *
trgeometry_as_tsequenceset(const Temporal *temp, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);

  /* If the interpolation was not given */
  if (interp == INTERP_NONE)
  {
    interp = MEOS_FLAGS_GET_INTERP(temp->flags);
    if (interp == INTERP_NONE || interp == DISCRETE)
      interp = MEOS_FLAGS_GET_CONTINUOUS(temp->flags) ? LINEAR : STEP;
  }
  Temporal *tpose = trgeometry_to_tpose(temp);
  TSequenceSet *res = temporal_tsequenceset(tpose, interp);
  pfree(tpose);
  if (! res)
    return NULL;
  TSequenceSet *result = geo_tposeseqset_to_trgeometry(trgeometry_geom_p(temp), res);
  pfree(res);
  return result;
}

/*****************************************************************************/

/*****************************************************************************
 * Restriction functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_rgeo_restrict
 * @brief Restrict a temporal rigid geometry to (the complement of) a pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] value Value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note The base values of a temporal rigid geometry are poses. As the other
 * restrictions do, the function strips the value to its temporal pose,
 * restricts that, and puts the reference geometry back on the result
 * @note This function does a bounding box test for the temporal types
 * different from instant. The singleton tests are done in the functions for
 * the specific temporal types.
 * @csqlfn #Temporal_at_value(), #Temporal_minus_value()
 */
Temporal *
trgeometry_restrict_value(const Temporal *temp, Datum value, bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TRGEOMETRY(temp, NULL);
  Temporal *tpose = trgeometry_to_tpose(temp);
  Temporal *res = temporal_restrict_value(tpose, value, atfunc);
  pfree(tpose);
  if (! res)
    return NULL;
  Temporal *result = geometry_tpose_to_trgeometry(trgeometry_geom_p(temp), res);
  pfree(res);
  return result;
}

/**
 * @ingroup meos_rgeo_restrict
 * @brief Restrict a temporal rigid geometry to a pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] pose Pose
 * @csqlfn #Temporal_at_value()
 */
Temporal *
trgeometry_at_value(const Temporal *temp, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  return trgeometry_restrict_value(temp, PointerGetDatum(pose), REST_AT);
}

/**
 * @ingroup meos_rgeo_restrict
 * @brief Restrict a temporal rigid geometry to the complement of a pose
 * @param[in] temp Temporal rigid geometry
 * @param[in] pose Pose
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
trgeometry_minus_value(const Temporal *temp, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  return trgeometry_restrict_value(temp, PointerGetDatum(pose), REST_MINUS);
}

/*****************************************************************************/

/*****************************************************************************/

/*****************************************************************************/

/*****************************************************************************/

/*****************************************************************************/

/*****************************************************************************/

/*****************************************************************************
 * Modification functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_rgeo_modif
 * @brief Append an instant to a temporal value
 * @param[in] temp Temporal rigid geometry
 * @param[in] inst Temporal instant
 * @param[in] interp Interpolation
 * @param[in] maxdist Maximum distance for defining a gap
 * @param[in] maxt Maximum time interval for defining a gap @nullable
 * @param[in] expand True when reserving space for additional instants
 * @return A NEW temporal value is always returned, the temporal value passed
 * as first argument is neither modified nor freed
 * @note The space reserved for additional instants cannot be kept in the
 * result, since the reference geometry is restored by constructing the
 * temporal rigid geometry anew. For this reason the instant is appended to
 * the temporal pose without expansion, which also ensures that the temporal
 * pose is not consumed by #temporal_append_tinstant and can be freed below
 */
Temporal *
trgeometry_append_tinstant(const Temporal *temp, const TInstant *inst,
  interpType interp, double maxdist, const Interval *maxt,
  bool expand UNUSED)
{
  /* #temporal_append_tinstant tests the arguments, the instant being the
   * same body since the answer carries a single reference geometry */
  assert(temp->temptype == T_TRGEOMETRY);
  assert(inst->temptype == T_TRGEOMETRY);

  Temporal *tpose = trgeometry_to_tpose(temp);
  TInstant *tpose_inst = trgeoinst_tposeinst(inst);
  Temporal *res = temporal_append_tinstant(tpose, tpose_inst, interp, maxdist,
    maxt, false);
  if (! res)
  {
    /* temporal_append_tinstant returns NULL without consuming its inputs
     * (e.g. when the appended instant violates the ordering); free them */
    pfree(tpose); pfree(tpose_inst);
    return NULL;
  }
  Temporal *result = geometry_tpose_to_trgeometry(trgeometry_geom_p(temp), res);
  pfree(res); pfree(tpose); pfree(tpose_inst);
  return result;
}

/**
 * @ingroup meos_internal_rgeo_modif
 * @brief Append a sequence to a temporal value
 * @param[in] temp Temporal rigid geometry
 * @param[in] seq Temporal sequence
 * @param[in] expand True when reserving space for additional sequences
 * @return A NEW temporal value is always returned, the temporal value passed
 * as first argument is neither modified nor freed
 * @note The space reserved for additional sequences cannot be kept in the
 * result, since the reference geometry is restored by constructing the
 * temporal rigid geometry anew. For this reason the sequence is appended to
 * the temporal pose without expansion, which also ensures that the temporal
 * pose is not consumed by #temporal_append_tsequence and can be freed below
 */
Temporal *
trgeometry_append_tsequence(const Temporal *temp, const TSequence *seq,
  bool expand UNUSED)
{
  /* #temporal_append_tsequence tests the arguments, the sequence being the
   * same body since the answer carries a single reference geometry */
  assert(temp->temptype == T_TRGEOMETRY);
  assert(seq->temptype == T_TRGEOMETRY);

  Temporal *tpose = trgeometry_to_tpose(temp);
  TSequence *tpose_seq = trgeoseq_tposeseq(seq);
  Temporal *res = temporal_append_tsequence(tpose, tpose_seq, false);
  if (! res)
  {
    /* temporal_append_tsequence returns NULL without consuming its inputs;
     * free them */
    pfree(tpose); pfree(tpose_seq);
    return NULL;
  }
  Temporal *result = geometry_tpose_to_trgeometry(trgeometry_geom_p(temp), res);
  pfree(res); pfree(tpose); pfree(tpose_seq);
  return result;
}

/*****************************************************************************/

/*****************************************************************************/
