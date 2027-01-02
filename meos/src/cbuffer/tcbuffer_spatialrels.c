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
 * @brief Ever/always spatial relationships for temporal circular buffers
 * @details These relationships compute the ever/always spatial relationship
 * between the arguments and return a Boolean. These functions may be used for
 * filtering purposes before applying the corresponding spatiotemporal
 * relationship.
 *
 * The following relationships are supported: `econtains`, `acontains`,
 * `ecovers`, `acovers`, `edisjoint`, `adisjoint`, `eintersects`,
 * `aintersects`, `etouches`, atouches`,  `edwithin`, and `adwithin`.
 */

#include "cbuffer/tcbuffer_spatialrels.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal_geo.h>
#include "temporal/lifting.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tgeo_spatialrels.h"
#include "cbuffer/cbuffer.h"
#include "cbuffer/tcbuffer.h"
#include "cbuffer/tcbuffer_boxops.h"
#include "cbuffer/tcbuffer_spatialfuncs.h"
#include "cbuffer/tcbuffer_tempspatialrels.h"
#include <meos_cbuffer.h>

/*****************************************************************************
 * A spatial relationship between two geometries is applied to each member of
 * the collection(s) they are, with the quantifier each argument of the
 * relationship carries over its members (#spatialrel_quantifiers), and each
 * pair of members is answered by the native relationship of #geom_spatialrel
 *****************************************************************************/

/**
 * @brief Return 1 if two geometries satisfy a spatial relationship
 * @param[in] gs1,gs2 Geometry
 * @param[in] param Parameter
 * @param[in] func PostGIS function to be called
 * @param[in] numparam Number of parameters of the function
 * @param[in] invert True if the arguments should be inverted
 * @errval -1
 * @pre None of the two geometries is a geometry collection
 */
static int
spatialrel_geo_geo_simple(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  Datum param, varfunc func, int numparam, bool invert)
{  /* Call the relationship function when the geometries are not collections.
    * An empty geometry has no members to iterate, so it reaches here as it is */
  assert(geo_is_unitary(gs1) || gserialized_is_empty(gs1));
  assert(geo_is_unitary(gs2) || gserialized_is_empty(gs2));
  Datum geo1 = PointerGetDatum(gs1);
  Datum geo2 = PointerGetDatum(gs2);
  bool res;
  if (numparam == 2)
  {
    datum_func2 func2 = (datum_func2) func;
    res = invert ? func2(geo2, geo1) : func2(geo1, geo2);
  }
  else /* numparam == 3 */
  {
    datum_func3 func3 = (datum_func3) func;
    res = invert ? func3(geo2, geo1, param) : func3(geo1, geo2, param);
  }
  return res ? 1 : 0;
}

/**
 * @brief Set the quantifier each argument of a spatial relationship carries
 * over the members of a collection
 * @details A geometry covers or contains a collection only when it covers or
 * contains every one of its members, and two geometries are disjoint only
 * when every pair of their members is disjoint. The remaining relationships
 * are satisfied by a single member
 * @param[in] func Spatial relationship function
 * @param[out] all1,all2 True when the corresponding argument of the
 * relationship is universally quantified
 */
static void
spatialrel_quantifiers(varfunc func, bool *all1, bool *all2)
{
  *all1 = (func == (varfunc) (&datum_geom_disjoint2d));
  *all2 = *all1 || func == (varfunc) (&datum_geom_covers) ||
    func == (varfunc) (&datum_geom_contains);
}

/**
 * @brief Return 1 if two geometries satisfy a spatial relationship
 * @details The function iterates for every member of a collection if one or
 * the two geometries are collections, with the quantifier that the
 * relationship carries over each of its arguments
 * @param[in] gs1,gs2 Geometry
 * @param[in] param Parameter
 * @param[in] func PostGIS function to be called
 * @param[in] numparam Number of parameters of the functions
 * @param[in] invert True if the arguments should be inverted
 * @errval -1
 */
int
spatialrel_geo_geo(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  Datum param, varfunc func, int numparam, bool invert)
{
  /* An empty geometry decomposes into no elements, and a quantifier over none
   * of them answers vacuously: the universally quantified argument of covers,
   * contains and disjoint reads true where the point set is empty. The
   * relationship is asked of the geometries themselves instead, which is where
   * the library answers the empty point set */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return spatialrel_geo_geo_simple(gs1, gs2, param, func, numparam, invert);

  /* Extract the elements of the arguments, if they are collections */
  int count1, count2;
  GSERIALIZED **elems1 = geo_extract_elements(gs1, &count1);
  if (! elems1)
    return -1;
  GSERIALIZED **elems2 = geo_extract_elements(gs2, &count2);
  if (! elems2)
  {
    pfree_array((void *) elems1, count1);
    return -1;
  }
  /* The quantifiers apply to the arguments of the relationship, which are the
   * two geometries in the order they are passed to it */
  bool allarg1, allarg2;
  spatialrel_quantifiers(func, &allarg1, &allarg2);
  bool all1 = invert ? allarg2 : allarg1;
  bool all2 = invert ? allarg1 : allarg2;
  /* Perform the iterations for the elements in the collections if any */
  int result = all1 ? 1 : 0;
  for (int i = 0; i < count1; i++)
  {
    int res = all2 ? 1 : 0;
    for (int j = 0; j < count2; j++)
    {
      int res1 = spatialrel_geo_geo_simple(elems1[i], elems2[j], param, func,
        numparam, invert);
      if (all2 ? ! res1 : res1)
      {
        res = res1;
        break;
      }
    }
    if (all1 ? ! res : res)
    {
      result = res;
      break;
    }
  }
  /* Clean up and return */
  pfree_array((void *) elems1, count1);
  pfree_array((void *) elems2, count2);
  return result;
}

/*****************************************************************************
 * Generic ever/always spatial relationship functions
 * Functions that verify the relationship with the traversed area of EACH
 * SEGMENT of the temporal circular buffer
 *****************************************************************************/

/**
 * @brief Set the 2D bounding box of the circular buffer value of a temporal
 * instant (the buffer centre expanded by its radius)
 */
static void
tcbufferinst_xybox(const TInstant *inst, double *xmin, double *ymin,
  double *xmax, double *ymax)
{
  const Cbuffer *cb = DatumGetCbufferP(tinstant_value_p(inst));
  const POINT2D *p = cbuffer_point2d_p(cb);
  double r = cb->radius;
  *xmin = p->x - r; *xmax = p->x + r;
  *ymin = p->y - r; *ymax = p->y + r;
}

/**
 * @brief Return true when a temporal circular buffer holds a unit every point
 * of which is farther than @p dist from the box @p bxmin, @p bymin, @p bxmax,
 * @p bymax, which refutes an always relationship requiring the buffer to stay
 * within @p dist of what the box bounds
 *
 * A disk is within @p dist of a set exactly when its centre is within dist plus
 * its radius of it, the disk reaching exactly its radius beyond the centre. A
 * unit whose centre box stands farther than dist plus the larger of its two
 * radii from the box therefore holds no instant within the distance, and one
 * such unit refutes the always semantics. Reading the centre against a
 * radius-widened threshold, rather than reading a radius-widened box against
 * the distance, keeps the radius from being removed on both axes at once,
 * exactly as the nearest-approach prune does.
 *
 * The centre box and the radius maximum both over-approximate the unit, so a
 * value that is always within the distance is never refuted. Taking units
 * rather than instants keeps the test independent of which bounds the sequence
 * carries, the interior of a unit always belonging to the definition time.
 */
static bool
tcbuffer_escapes_box(const Temporal *temp, double bxmin, double bymin,
  double bxmax, double bymax, double dist)
{
  assert(temp); assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
  {
    const Cbuffer *cb = DatumGetCbufferP(tinstant_value_p((TInstant *) temp));
    const POINT2D *p = cbuffer_point2d_p(cb);
    double thr = dist + cb->radius;
    return box2d_distance_sqr(p->x, p->y, p->x, p->y, bxmin, bymin, bxmax,
      bymax) > thr * thr;
  }
  int nseqs = (temp->subtype == TSEQUENCE) ? 1 :
    ((TSequenceSet *) temp)->count;
  for (int s = 0; s < nseqs; s++)
  {
    const TSequence *seq = (temp->subtype == TSEQUENCE) ?
      (const TSequence *) temp :
      TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, s);
    const Cbuffer *cb1 = DatumGetCbufferP(
      tinstant_value_p(TSEQUENCE_INST_N(seq, 0)));
    const POINT2D *p1 = cbuffer_point2d_p(cb1);
    if (seq->count == 1)
    {
      double thr = dist + cb1->radius;
      if (box2d_distance_sqr(p1->x, p1->y, p1->x, p1->y, bxmin, bymin, bxmax,
          bymax) > thr * thr)
        return true;
      continue;
    }
    for (int i = 1; i < seq->count; i++)
    {
      const Cbuffer *cb2 = DatumGetCbufferP(
        tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
      const POINT2D *p2 = cbuffer_point2d_p(cb2);
      double thr = dist + fmax(cb1->radius, cb2->radius);
      if (box2d_distance_sqr(fmin(p1->x, p2->x), fmin(p1->y, p2->y),
          fmax(p1->x, p2->x), fmax(p1->y, p2->y), bxmin, bymin, bxmax,
          bymax) > thr * thr)
        return true;
      cb1 = cb2; p1 = p2;
    }
  }
  return false;
}

/**
 * @brief Decide a per-segment spatial relationship from bounding boxes alone
 * @details When the swept-capsule box of a segment is disjoint from the
 * geometry box, the two geometries are disjoint, so every supported
 * predicate has a constant result and the swept area need not be built. For
 * `dwithin` the result is only decided when the boxes are farther apart than
 * the distance. Returns true and sets @p result when the predicate is
 * decided, false when the segment must be evaluated exactly.
 */
static bool
tcbuffer_geo_box_decided(varfunc func, Datum param, int numparam,
  double sxmin, double symin, double sxmax, double symax,
  double gxmin, double gymin, double gxmax, double gymax, int *result)
{
  double bd = box2d_distance_sqr(sxmin, symin, sxmax, symax, gxmin, gymin,
    gxmax, gymax);
  if (func == (varfunc) (&datum_geom_dwithin2d) && numparam == 3)
  {
    /* The distance is validated as non-negative by the ever/always dwithin
     * functions, so comparing the squares decides the same way as comparing
     * the distances themselves */
    double d = DatumGetFloat8(param);
    if (bd > d * d)
    {
      *result = 0;
      return true;
    }
    return false;
  }
  if (bd <= 0.0)
    return false;
  /* The segment box and the geometry are disjoint */
  *result = (func == (varfunc) (&datum_geom_disjoint2d)) ? 1 : 0;
  return true;
}

/**
 * @brief Return 1 if a temporal circular buffer instant and a geometry 
 * ever/always satisfy a spatial relationship
 * @param[in] inst Temporal instant
 * @param[in] gs Geometry
 * @param[in] param Optional parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] invert True when the arguments of the function must be inverted
 * @note The `ever` parameter is not used since the result is the same for the
 * `ever` and the `always` semantics
 */
int
ea_spatialrel_tcbufferinst_geo(const TInstant *inst, const GSERIALIZED *gs,
  Datum param, varfunc func, int numparam, bool invert)
{
  assert(inst); assert(gs); assert(inst->temptype == T_TCBUFFER);
  /* An empty geometry has no bounding box, so the box test below cannot decide
   * and the relationship answers it; the zeroed box makes that test read the
   * absence rather than the stack */
  STBox gbox;
  memset(&gbox, 0, sizeof(STBox));
  bool hasbox = geo_set_stbox(gs, &gbox);
  double ixmin, iymin, ixmax, iymax;
  tcbufferinst_xybox(inst, &ixmin, &iymin, &ixmax, &iymax);
  int decided;
  if (hasbox && tcbuffer_geo_box_decided(func, param, numparam, ixmin, iymin,
      ixmax, iymax, gbox.xmin, gbox.ymin, gbox.xmax, gbox.ymax, &decided))
    return decided;
  const Cbuffer *cb = DatumGetCbufferP(tinstant_value_p(inst));
  /* The containment of a geometry by the disc is read from the distances of
   * the geometry to the centre, which are exact for a circular arc, where a
   * relationship of the rendered disc is read from a polygonal approximation
   * of it */
  if (! invert && numparam == 2)
  {
    int res = -1;
    if (func == (varfunc) &datum_geom_contains)
      res = cbuffer_contains_geo(cb, gs);
    else if (func == (varfunc) &datum_geom_covers)
      res = cbuffer_covers_geo(cb, gs);
    if (res >= 0)
      return res;
  }

  GSERIALIZED *trav = cbuffer_to_geom(cb);
  int result = spatialrel_geo_geo(trav, gs, param, func, numparam, invert);
  pfree(trav);
  if (result < 0)
    return -1;
  return result ? 1 : 0;
}

/**
 * @brief Return 1 if a temporal circular buffer sequence with discrete or 
 * step interpolation and a geometry ever/always satisfy a spatial relationship
 * @param[in] seq Temporal sequence
 * @param[in] gs Geometry
 * @param[in] param Optional parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the arguments of the function must be inverted
 */
int
ea_spatialrel_tcbufferseq_discstep_geo(const TSequence *seq,
  const GSERIALIZED *gs, Datum param, varfunc func, int numparam,
  bool ever, bool invert)
{
  assert(seq); assert(gs); assert(seq->temptype == T_TCBUFFER);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE ||
    MEOS_FLAGS_GET_INTERP(seq->flags) == STEP);
  /* An empty geometry has no bounding box, so the box test below cannot decide
   * and the relationship answers it; the zeroed box makes that test read the
   * absence rather than the stack */
  STBox gbox;
  memset(&gbox, 0, sizeof(STBox));
  bool hasbox = geo_set_stbox(gs, &gbox);
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    double ixmin, iymin, ixmax, iymax;
    tcbufferinst_xybox(inst, &ixmin, &iymin, &ixmax, &iymax);
    int result;
    if (! hasbox || ! tcbuffer_geo_box_decided(func, param, numparam, ixmin,
        iymin, ixmax, iymax, gbox.xmin, gbox.ymin, gbox.xmax, gbox.ymax,
        &result))
    {
      const Cbuffer *cb = DatumGetCbufferP(tinstant_value_p(inst));
      GSERIALIZED *trav = cbuffer_to_geom(cb);
      result = spatialrel_geo_geo(trav, gs, param, func, numparam, invert);
      pfree(trav);
      if (result < 0)
        return -1;
      result = result ? 1 : 0;
    }
    if (result == 1 && ever)
      return 1;
    else if (result != 1 && ! ever)
      return 0;
  }
  return ever ? 0 : 1;
}

/**
 * @brief Return 1 if a temporal circular buffer sequence with linear
 * interpolation and a geometry ever/always satisfy a spatial relationship
 * @param[in] seq Temporal sequence
 * @param[in] gs Geometry
 * @param[in] param Optional parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the arguments of the function must be inverted
 */
int
ea_spatialrel_tcbufferseq_linear_geo(const TSequence *seq,
  const GSERIALIZED *gs, Datum param, varfunc func, int numparam,
  bool ever, bool invert)
{
  assert(seq); assert(gs); assert(seq->temptype == T_TCBUFFER);
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Instantaneous sequence */
  if (seq->count == 1)
    return ea_spatialrel_tcbufferinst_geo(TSEQUENCE_INST_N(seq, 0), gs,
      param, func, numparam, invert);

  /* General case (segment from the first instant to each later instant,
   * matching the exact baseline traversal) */
  /* An empty geometry has no bounding box, so the box test below cannot decide
   * and the relationship answers it; the zeroed box makes that test read the
   * absence rather than the stack */
  STBox gbox;
  memset(&gbox, 0, sizeof(STBox));
  bool hasbox = geo_set_stbox(gs, &gbox);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  double b1xmin, b1ymin, b1xmax, b1ymax;
  tcbufferinst_xybox(inst1, &b1xmin, &b1ymin, &b1xmax, &b1ymax);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    double b2xmin, b2ymin, b2xmax, b2ymax;
    tcbufferinst_xybox(inst2, &b2xmin, &b2ymin, &b2xmax, &b2ymax);
    /* The swept capsule of a linearly moving, linearly resized disk is
     * contained in the union of the two endpoint disk boxes */
    double sxmin = fmin(b1xmin, b2xmin), symin = fmin(b1ymin, b2ymin);
    double sxmax = fmax(b1xmax, b2xmax), symax = fmax(b1ymax, b2ymax);
    int result;
    if (! hasbox || ! tcbuffer_geo_box_decided(func, param, numparam, sxmin,
        symin, sxmax, symax, gbox.xmin, gbox.ymin, gbox.xmax, gbox.ymax,
        &result))
    {
      GSERIALIZED *trav = tcbuffersegm_traversed_area(inst1, inst2);
      result = spatialrel_geo_geo(trav, gs, param, func, numparam, invert);
      pfree(trav);
      if (result < 0)
        return -1;
    }
    if (result == 1 && ever)
      return 1;
    else if (result != 1 && ! ever)
      return 0;
  }
  return ever ? 0 : 1;
}

/**
 * @brief Return 1 if a temporal circular buffer sequence and a geometry
 * ever/always satisfy a spatial relationship (dispatch function)
 * @param[in] seq Temporal sequence
 * @param[in] gs Geometry
 * @param[in] param Optional parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the arguments of the function must be inverted
 */
int
ea_spatialrel_tcbufferseq_geo(const TSequence *seq, const GSERIALIZED *gs,
  Datum param, varfunc func, int numparam, bool ever, bool invert)
{
  assert(seq); assert(gs); assert(seq->temptype == T_TCBUFFER);
  return MEOS_FLAGS_LINEAR_INTERP(seq->flags) ?
    ea_spatialrel_tcbufferseq_linear_geo(seq, gs, param, func, numparam,
      ever, invert) :
    ea_spatialrel_tcbufferseq_discstep_geo(seq, gs, param, func, numparam,
      ever, invert);
}

/**
 * @brief Return 1 if a temporal circular buffer sequence set and a geometry
 * ever/always satisfy a spatial relationship
 * @param[in] ss Temporal sequence set
 * @param[in] gs Geometry
 * @param[in] param Optional parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the arguments of the function must be inverted
 */
int
ea_spatialrel_tcbufferseqset_geo(const TSequenceSet *ss, const GSERIALIZED *gs,
  Datum param, varfunc func, int numparam, bool ever, bool invert)
{
  /* Singleton sequence set */
  if (ss->count == 1)
    return ea_spatialrel_tcbufferseq_geo(TSEQUENCESET_SEQ_N(ss, 0), gs, 
      param, func, numparam, ever, invert);

  for (int i = 0; i < ss->count; i++)
  {
    int result = ea_spatialrel_tcbufferseq_geo(TSEQUENCESET_SEQ_N(ss, i), gs,
      param, func, numparam, ever, invert);
    if (result == 1 && ever)
      return 1;
    else if (result != 1 && ! ever)
      return 0;
  }
  return ever ? 0 : 1;
}

/**
 * @brief Return true if a temporal circular buffer and a geometry ever/always
 * satisfy a spatial relationship
 * @details The function computes the traversed area of each segment and
 * verifies that the traversed area and the geometry satisfy the relationship
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] param Optional parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the arguments of the function must be inverted
 */
int
ea_spatialrel_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs,
  Datum param, varfunc func, int numparam, bool ever, bool invert)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs) )
    return -1;
  /* An empty geometry meets nothing, so disjoint is true and every other
   * relationship false, the answer of the bounding box test below and of
   * #ea_touches_tgeo_geo */
  if (gserialized_is_empty(gs))
    return (func == (varfunc) (&datum_geom_disjoint2d)) ? 1 : 0;

  /* Bounding box test. When the whole value box and the geometry box do
   * not overlap the temporal value is disjoint from the geometry at every
   * instant, so a non-disjoint relationship is always false and disjoint
   * is always true. */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (geo_set_stbox(gs, &box2) && ! overlaps_stbox_stbox(&box1, &box2))
    return (func == (varfunc) (&datum_geom_disjoint2d)) ? 1 : 0;

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      /* The result is the same for the `ever` and the `always` semantics */
      return ea_spatialrel_tcbufferinst_geo((TInstant *) temp, gs, param,
        func, numparam, invert);
    case TSEQUENCE:
      return ea_spatialrel_tcbufferseq_geo((TSequence *) temp, gs, param,
        func, numparam, ever, invert);
    default: /* TSEQUENCESET */
      return ea_spatialrel_tcbufferseqset_geo((TSequenceSet *) temp, gs,
        param, func, numparam, ever, invert);
  }
}

/*****************************************************************************/

/**
 * @brief Return true if a temporal circular buffer and a circular buffer
 * ever/always satisfy a spatial relationship
 * @param[in] temp Temporal geo
 * @param[in] cb Circular buffer
 * @param[in] param Optional parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the arguments of the function must be inverted
 */
int
ea_spatialrel_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  Datum param, varfunc func, int numparam, bool ever, bool invert)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return -1;

  GSERIALIZED *gs = cbuffer_to_geom(cb);
  int result = ea_spatialrel_tcbuffer_geo(temp, gs, param, func, numparam,
    ever, invert);
  pfree(gs);
  return result;
}
  
/*****************************************************************************
 * Generic spatial relationship
 *****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if two temporal circular buffers ever/always satisfy a
 * spatial relationship, 0 if not, and -1 on error
 * @details A relationship may hold only inside a segment, as when one disc
 * enters another between two instants at which it is outside it. The segment
 * function @p tpfn returns where the relationship changes inside a segment,
 * so the walk reads it there too, as it does for the within-distance
 * relationship; when it is NULL the walk reads the synchronized instants and
 * the crossings of the two values.
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] func Spatial relationship function to be called
 * @param[in] tpfn Segment function returning where the relationship changes,
 * or NULL @nullable
 * @param[in] param Parameter of the segment function
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] bbox_test True if a bounding text can be used for filtering
 * @csqlfn #Aintersects_tcbuffer_tcbuffer(), #Ecovers_tcbuffer_tcbuffer(), ...
 */
int
ea_spatialrel_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  datum_func2 func, tpfunc_temp tpfn, double param, bool ever, bool bbox_test)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2))
    return -1;

  /* Common-time gate: return -1 (SQL NULL) when the two temporal circular
   * buffers share no time, respecting the gaps of a sequence set so a pair
   * whose active periods fall in each other's gaps stays NULL rather than
   * becoming a spurious 0 in the bounding-box test below. */
  if (! temporal_time_overlaps(temp1, temp2))
    return -1;

  /* Bounding box test */
  if (bbox_test)
  {
    STBox box1, box2;
    tspatial_set_stbox(temp1, &box1);
    tspatial_set_stbox(temp2, &box2);
    if (! overlaps_stbox_stbox(&box1, &box2))
      return 0;
  }

  /* Fill the lifted structure */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) func;
  lfinfo.argtype[0] = lfinfo.argtype[1] = temp1->temptype;
  lfinfo.restype = T_TBOOL;
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = MEOS_FLAGS_LINEAR_INTERP(temp1->flags) ||
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
  lfinfo.ever = ever;
  lfinfo.param[0] = Float8GetDatum(param);
  lfinfo.tpfn_temp = tpfn;
  /* Containment is decided strictly inside a segment over continuous time */
  if (tpfn == &tcbuffersegm_contains_turnpt)
    lfinfo.tpfn_inside = &tcbuffersegm_contains_inside;
  return eafunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/*****************************************************************************
 * Ever/always contains
 *****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a geometry ever/always contains a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_contains_geo_tcbuffer ensures
 * @pre The geometry is not empty, as #ea_contains_geo_tcbuffer ensures
 */
int
ea_contains_geo_tcbuffer_intl(const GSERIALIZED *gs, const Temporal *temp,
  bool ever)
{
  assert(ensure_valid_tcbuffer_geo(temp, gs));
  assert(! gserialized_is_empty(gs));

  /* Native running ever/always contains, exactly consistent with the temporal
   * contains; a geometry that has no edge decomposition keeps the
   * traversed-area path. */
  int native = eacontains_tcbuffer_geo_native(temp, gs, ever, true);
  if (native >= 0)
    return native;
  return ea_spatialrel_tcbuffer_geo(temp, gs, (Datum) NULL,
      (varfunc) &datum_geom_contains, 2, ever, INVERT);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a geometry ever/always contains a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Econtains_geo_tcbuffer(), #Acontains_geo_tcbuffer()
 */
int
ea_contains_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return -1;
  /* An empty geometry contains nothing, answered here as
   * #ea_spatialrel_tcbuffer_geo answers it */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_contains_geo_tcbuffer_intl(gs, temp, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry ever contains a temporal circular buffer,
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Econtains_geo_tcbuffer()
 */
int
econtains_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_contains_geo_tcbuffer(gs, temp, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry always contains a temporal circular buffer,
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @note The function tests whether the traversed area is contained in the
 * geometry
 * @csqlfn #Acontains_geo_tcbuffer()
 */
int
acontains_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_contains_geo_tcbuffer(gs, temp, ALWAYS);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always contains a
 * geometry, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Econtains_tcbuffer_geo(), #Acontains_tcbuffer_geo()
 */
int
ea_contains_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  const char p[] = "T********";
  int result = ever ?
    ea_spatialrel_tcbuffer_geo(temp, gs, PointerGetDatum(p),
      (varfunc) &datum_geom_relate_pattern, 3, ever, INVERT_NO) :
    ea_spatialrel_tcbuffer_geo(temp, gs, (Datum) NULL,
      (varfunc) &datum_geom_contains, 2, ever, INVERT_NO);
  return result;
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever contains a geometry,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @note The function tests whether the traversed area is contained in the
 * geometry
 * @csqlfn #Econtains_tcbuffer_geo()
 */
int
econtains_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_contains_tcbuffer_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always contains a geometry,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @note The function tests whether the traversed area is contained in the
 * geometry
 * @csqlfn #Acontains_tcbuffer_geo()
 */
int
acontains_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_contains_tcbuffer_geo(temp, gs, ALWAYS);
}

/*****************************************************************************/

/**
 * @brief Return 1 if a circular buffer ever contains a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_contains_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp,
  bool ever)
{
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return -1;
  return eacontains_tcbuffer_cbuffer_native(temp, cb, ever, false, true);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer ever contains a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Econtains_cbuffer_tcbuffer()
 */
int
econtains_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return ea_contains_cbuffer_tcbuffer(cb, temp, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer always contains a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Acontains_cbuffer_tcbuffer()
 */
int
acontains_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return ea_contains_cbuffer_tcbuffer(cb, temp, ALWAYS);
}

/*****************************************************************************/

/**
 * @brief Return 1 if a temporal circular buffer ever/always contains a
 * circular buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_contains_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  bool ever)
{
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return -1;
  return eacontains_tcbuffer_cbuffer_native(temp, cb, ever, true, true);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever contains a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Econtains_tcbuffer_cbuffer()
 */
int
econtains_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_contains_tcbuffer_cbuffer(temp, cb, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always contains a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Acontains_tcbuffer_cbuffer()
 */
int
acontains_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_contains_tcbuffer_cbuffer(temp, cb, ALWAYS);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always contains another
 * one, 0 if not, and -1 on error
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Econtains_tcbuffer_tcbuffer(), #Acontains_tcbuffer_tcbuffer()
 */
int
ea_contains_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  return ea_spatialrel_tcbuffer_tcbuffer(temp1, temp2, &datum_cbuffer_contains,
    &tcbuffersegm_contains_turnpt, 1.0, ever, true);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever contains another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Econtains_tcbuffer_tcbuffer()
 */
int
econtains_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_contains_tcbuffer_tcbuffer(temp1, temp2, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always contains another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Acontains_tcbuffer_tcbuffer()
 */
int
acontains_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_contains_tcbuffer_tcbuffer(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always covers
 *****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a geometry ever/always covers a temporal circular buffer
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_covers_geo_tcbuffer ensures
 * @pre The geometry is not empty, as #ea_covers_geo_tcbuffer ensures
 */
int
ea_covers_geo_tcbuffer_intl(const GSERIALIZED *gs, const Temporal *temp,
  bool ever)
{
  assert(ensure_valid_tcbuffer_geo(temp, gs));
  assert(! gserialized_is_empty(gs));

  /* Native running ever/always covers (contains up to boundary tangency),
   * exactly consistent with the temporal covers; a geometry that has no edge
   * decomposition keeps the traversed-area path. */
  int native = eacontains_tcbuffer_geo_native(temp, gs, ever, false);
  if (native >= 0)
    return native;
  return ea_spatialrel_tcbuffer_geo(temp, gs, (Datum) NULL,
      (varfunc) &datum_geom_covers, 2, ever, INVERT);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a geometry ever/always covers a temporal circular buffer
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Ecovers_geo_tcbuffer(), #Acovers_geo_tcbuffer()
 */
int
ea_covers_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return -1;
  /* An empty geometry covers nothing, answered here as
   * #ea_spatialrel_tcbuffer_geo answers it */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_covers_geo_tcbuffer_intl(gs, temp, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry ever covers a temporal circular buffer,
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @note The function tests whether the traversed area is covered in the
 * geometry
 * @csqlfn #Ecovers_geo_tcbuffer()
 */
int
ecovers_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_covers_geo_tcbuffer(gs, temp, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry always covers a temporal circular buffer,
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @note The function tests whether the traversed area is covered in the
 * geometry
 * @csqlfn #Acovers_geo_tcbuffer()
 */
int
acovers_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_covers_geo_tcbuffer(gs, temp, ALWAYS);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always covers a
 * geometry, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @note The function tests whether the traversed area intersects the interior
 * of the geometry.
 * @csqlfn #Ecovers_tcbuffer_geo(), #Acovers_tcbuffer_geo()
 */
int
ea_covers_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  return ea_spatialrel_tcbuffer_geo(temp, gs, (Datum) NULL, 
    (varfunc) &datum_geom_covers, 2, ever, INVERT_NO);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever covers a geometry,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @note The function tests whether the traversed area is covered in the
 * geometry
 * @csqlfn #Ecovers_tcbuffer_geo()
 */
int
ecovers_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_covers_tcbuffer_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always covers a geometry,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @note The function tests whether the traversed area is covered in the
 * geometry
 * @csqlfn #Acovers_tcbuffer_geo()
 */
int
acovers_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_covers_tcbuffer_geo(temp, gs, ALWAYS);
}

/*****************************************************************************/

/**
 * @brief Return 1 if a circular buffer ever covers a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_covers_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp,
  bool ever)
{
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return -1;
  return eacontains_tcbuffer_cbuffer_native(temp, cb, ever, false, false);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer ever covers a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Ecovers_cbuffer_tcbuffer()
 */
int
ecovers_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return ea_covers_cbuffer_tcbuffer(cb, temp, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer always covers a temporal circular
 * buffer, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Acovers_cbuffer_tcbuffer()
 */
int
acovers_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return ea_covers_cbuffer_tcbuffer(cb, temp, ALWAYS);
}

/*****************************************************************************/

/**
 * @brief Return 1 if a temporal circular buffer ever/always covers a
 * circular buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_covers_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  bool ever)
{
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return -1;
  return eacontains_tcbuffer_cbuffer_native(temp, cb, ever, true, false);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever covers a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Ecovers_tcbuffer_cbuffer()
 */
int
ecovers_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_covers_tcbuffer_cbuffer(temp, cb, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always covers a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Acovers_tcbuffer_cbuffer()
 */
int
acovers_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_covers_tcbuffer_cbuffer(temp, cb, ALWAYS);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always covers another
 * one, 0 if not, and -1 on error
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Ecovers_tcbuffer_tcbuffer(), #Acovers_tcbuffer_tcbuffer()
 */
int
ea_covers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  return ea_spatialrel_tcbuffer_tcbuffer(temp1, temp2, &datum_cbuffer_covers,
    &tcbuffersegm_contains_turnpt, 0.0, ever, true);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever covers another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Ecovers_tcbuffer_tcbuffer()
 */
int
ecovers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_covers_tcbuffer_tcbuffer(temp1, temp2, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always covers another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Acovers_tcbuffer_tcbuffer()
 */
int
acovers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_covers_tcbuffer_tcbuffer(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always disjoint
 *****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry are ever
 * disjoint,0 if not, and -1 on error
 * @details The always semantics reduce exactly to the native nearest-approach
 * distance: aDisjoint(temp, gs) ⟺ ¬eIntersects(temp, gs) ⟺
 * min_t dist(disk(t), gs) > 0. The ever semantics are computed from the
 * native coverage of the intersecting sub-periods: eDisjoint(temp, gs) ⟺
 * ∃t disk(t) ∩ gs = ∅. A geometry that has no edge decomposition falls back
 * to the exact traversed-area path.
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_disjoint_tcbuffer_geo ensures
 * @pre The geometry is not empty, as #ea_disjoint_tcbuffer_geo ensures
 */
int
ea_disjoint_tcbuffer_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  assert(ensure_valid_tcbuffer_geo(temp, gs));
  assert(! gserialized_is_empty(gs));

  /* Bounding box test: a moving disk whose radius-aware bounding box is
   * disjoint from the geometry never reaches it, so it is disjoint at every
   * instant. This makes both the ever and the always quantifier true, and is a
   * constant-time reject that avoids the analytic nearest-approach distance and
   * the native coverage scan below for far-away pairs in a spatial join. */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  /* An empty geometry has no bounding box, so the prefilter cannot decide and
   * the relationship below answers it */
  if (geo_set_stbox(gs, &box2) && ! overlaps_stbox_stbox(&box1, &box2))
    return 1;
  if (! ever)
  {
    double d = nad_tcbuffer_geo(temp, gs);
    return d < 0.0 ? -1 : (d > 0.0 ? 1 : 0);
  }
  int native = edisjoint_tcbuffer_geo_native(temp, gs);
  if (native >= 0)
    return native;
  return ea_spatialrel_tcbuffer_geo(temp, gs, (Datum) NULL,
    (varfunc) &datum_geom_disjoint2d, 2, ever, INVERT_NO);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry are ever
 * disjoint,0 if not, and -1 on error
 * @details The always semantics reduce exactly to the native nearest-approach
 * distance: aDisjoint(temp, gs) ⟺ ¬eIntersects(temp, gs) ⟺
 * min_t dist(disk(t), gs) > 0. The ever semantics are computed from the
 * native coverage of the intersecting sub-periods: eDisjoint(temp, gs) ⟺
 * ∃t disk(t) ∩ gs = ∅. A geometry that has no edge decomposition falls back
 * to the exact traversed-area path.
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Edisjoint_tcbuffer_geo(), #Adisjoint_tcbuffer_geo()
 */
int
ea_disjoint_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs) )
    return -1;
  /* An empty geometry is disjoint from every value, answered here as
   * #ea_spatialrel_tcbuffer_geo answers it */
  if (gserialized_is_empty(gs))
    return 1;
  return ea_disjoint_tcbuffer_geo_intl(temp, gs, ever);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry are ever
 * disjoint,0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Edisjoint_geo_tcbuffer(), #Adisjoint_geo_tcbuffer()
 */
int
ea_disjoint_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp,
  bool ever)
{
  return ea_disjoint_tcbuffer_geo(temp, gs, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry are ever
 * disjoint, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Edisjoint_tcbuffer_geo()
 */
int
edisjoint_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_disjoint_tcbuffer_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry are always
 * disjoint,0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @note aDisjoint(a, b) is equivalent to NOT eIntersects(a, b)
 * @csqlfn #Adisjoint_tcbuffer_geo()
 */
int
adisjoint_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_disjoint_tcbuffer_geo(temp, gs, ALWAYS);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are ever
 * disjoint, 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Edisjoint_geo_tcbuffer()
 */
int
edisjoint_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return edisjoint_tcbuffer_geo(temp, gs);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are always
 * disjoint, 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Adisjoint_geo_tcbuffer()
 */
int
adisjoint_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return adisjoint_tcbuffer_geo(temp, gs);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a circular buffer are
 * ever/always disjoint, 0 if not, and -1 on error
 * @details Disjoint is the complement of intersects with the quantifier
 * swapped: aDisjoint = ¬eIntersects and eDisjoint = ¬aIntersects
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_disjoint_tcbuffer_cbuffer ensures
 */
int
ea_disjoint_tcbuffer_cbuffer_intl(const Temporal *temp, const Cbuffer *cb,
  bool ever)
{
  assert(ensure_valid_tcbuffer_cbuffer(temp, cb));
  return INVERT_RESULT(ea_intersects_tcbuffer_cbuffer_intl(temp, cb, ! ever));
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a circular buffer are
 * ever/always disjoint, 0 if not, and -1 on error
 * @details Disjoint is the complement of intersects with the quantifier
 * swapped: aDisjoint = ¬eIntersects and eDisjoint = ¬aIntersects
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Edisjoint_tcbuffer_cbuffer() #Adisjoint_tcbuffer_cbuffer()
 */
int
ea_disjoint_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return -1;
  return ea_disjoint_tcbuffer_cbuffer_intl(temp, cb, ever);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a circular buffer are ever
 * disjoint, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Edisjoint_cbuffer_tcbuffer(), #Adisjoint_cbuffer_tcbuffer()
 */
int
ea_disjoint_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp,
  bool ever)
{
  return ea_disjoint_tcbuffer_cbuffer(temp, cb, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a circular buffer are ever
 * disjoint, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Edisjoint_tcbuffer_cbuffer()
 */
int
edisjoint_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_disjoint_tcbuffer_cbuffer(temp, cb, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a circular buffer are
 * always disjoint, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @note aDisjoint(a, b) is equivalent to NOT eIntersects(a, b)
 * @csqlfn #Adisjoint_tcbuffer_cbuffer()
 */
int
adisjoint_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_disjoint_tcbuffer_cbuffer(temp, cb, ALWAYS);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer are ever
 * disjoint, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Edisjoint_cbuffer_tcbuffer()
 */
int
edisjoint_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return edisjoint_tcbuffer_cbuffer(temp, cb);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer are
 * always disjoint, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Adisjoint_cbuffer_tcbuffer()
 */
int
adisjoint_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return adisjoint_tcbuffer_cbuffer(temp, cb);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if the temporal circular buffers are ever/always disjoint,
 * 0 if not, and -1 on error or if they do not intersect in time
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_disjoint_tcbuffer_tcbuffer ensures
 */
int
ea_disjoint_tcbuffer_tcbuffer_intl(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  assert(ensure_valid_tcbuffer_tcbuffer(temp1, temp2));

  /* Common-time gate: return -1 (SQL NULL) when the two temporal circular
   * buffers share no time, respecting the gaps of a sequence set so a pair
   * whose active periods fall in each other's gaps stays NULL. */
  if (! temporal_time_overlaps(temp1, temp2))
    return -1;
  /* Disjoint is the boolean complement of intersects with the ever/always
   * quantifier swapped: aDisjoint = not eIntersects, eDisjoint = not
   * aIntersects. Delegating to the intersects kernel keeps a single algorithm
   * (no dedicated disjoint path to maintain), and its bounding-box
   * short-circuit maps through INVERT_RESULT to the correct disjoint value: a
   * box non-overlap makes intersects return 0, so disjoint returns 1 (both
   * radius-aware boxes spatially apart bound disks disjoint at every common
   * instant). The shared-time (-1) contract is preserved by the span test
   * above, and INVERT_RESULT(-1) = -1. */
  return INVERT_RESULT(
    ea_intersects_tcbuffer_tcbuffer(temp1, temp2, ! ever));
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if the temporal circular buffers are ever/always disjoint,
 * 0 if not, and -1 on error or if they do not intersect in time
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Edisjoint_tcbuffer_tcbuffer(), #Adisjoint_tcbuffer_tcbuffer()
 */
int
ea_disjoint_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2))
    return -1;
  return ea_disjoint_tcbuffer_tcbuffer_intl(temp1, temp2, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if the temporal circular buffers are ever disjoint, 0 if not,
 * and -1 on error or if the temporal circular buffers do not intersect in time
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Edisjoint_tcbuffer_tcbuffer()
 */
int
edisjoint_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_disjoint_tcbuffer_tcbuffer(temp1, temp2, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return whether two temporal circular buffers are always disjoint
 * @details The result is 1 if they are always disjoint, 0 if not, and -1 on
 * error or if the temporal circular buffers do not intersect in time.
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Adisjoint_tcbuffer_tcbuffer()
 */
int
adisjoint_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_disjoint_tcbuffer_tcbuffer(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always intersects
 *****************************************************************************/

/* Whether a temporal circular buffer whose nearest approach distance to a
 * geometry is @p nad is ever within @p dist of it: 1 or 0. Below the distance
 * it is so around the instant of the approach, whether or not a bound the value
 * excludes attains it. At the distance the segments decide
 * (#edwithin_tcbuffer_geo_held), unless the value holds its bounds and the
 * distance is 0, which the nearest approach states exactly */
static int
tcbuffer_geo_ever_within_nad(const Temporal *temp, const GSERIALIZED *gs,
  double nad, double dist)
{
  if (nad != dist)
    return nad < dist ? 1 : 0;
  if (dist == 0.0 && ! temporal_open_bound(temp))
    return 1;
  int result = edwithin_tcbuffer_geo_held(temp, gs, dist);
  return result < 0 ? 1 : result;
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always intersects a
 * geometry, 0 if not, and -1 on error
 * @details The ever semantics reduce exactly to the native nearest-approach
 * distance: eIntersects(temp, gs) ⟺ min_t dist(disk(t), gs) ≤ 0. The always
 * semantics are the complement of ever disjoint: aIntersects(temp, gs) ⟺
 * ¬eDisjoint(temp, gs), computed from the native coverage of the intersecting
 * sub-periods. Both read the round buffer as a disk, without linearizing it;
 * a geometry that has no edge decomposition falls back to the exact
 * traversed-area path.
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_intersects_tcbuffer_geo ensures
 * @pre The geometry is not empty, as #ea_intersects_tcbuffer_geo ensures
 */
int
ea_intersects_tcbuffer_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  assert(ensure_valid_tcbuffer_geo(temp, gs));
  assert(! gserialized_is_empty(gs));

  /* Bounding box test: a moving disk whose radius-aware bounding box is
   * disjoint from the geometry never reaches it, so it neither ever nor always
   * intersects. This is a constant-time reject that avoids the analytic
   * nearest-approach distance below for far-away pairs in a spatial join. */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  /* An empty geometry has no bounding box, so the prefilter cannot decide and
   * the relationship below answers it */
  if (geo_set_stbox(gs, &box2) && ! overlaps_stbox_stbox(&box1, &box2))
    return 0;
  if (ever)
  {
    double d = nad_tcbuffer_geo(temp, gs);
    return d < 0.0 ? -1 : tcbuffer_geo_ever_within_nad(temp, gs, d, 0.0);
  }
  int native = edisjoint_tcbuffer_geo_native(temp, gs);
  if (native >= 0)
    return native == 1 ? 0 : 1;
  return ea_spatialrel_tcbuffer_geo(temp, gs, (Datum) NULL,
    (varfunc) &datum_geom_intersects2d, 2, ever, INVERT_NO);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always intersects a
 * geometry, 0 if not, and -1 on error
 * @details The ever semantics reduce exactly to the native nearest-approach
 * distance: eIntersects(temp, gs) ⟺ min_t dist(disk(t), gs) ≤ 0. The always
 * semantics are the complement of ever disjoint: aIntersects(temp, gs) ⟺
 * ¬eDisjoint(temp, gs), computed from the native coverage of the intersecting
 * sub-periods. Both read the round buffer as a disk, without linearizing it;
 * a geometry that has no edge decomposition falls back to the exact
 * traversed-area path.
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_tcbuffer_geo(), #Aintersects_tcbuffer_geo()
 */
int
ea_intersects_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs) )
    return -1;
  /* An empty geometry meets nothing, answered here as
   * #ea_spatialrel_tcbuffer_geo answers it */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_intersects_tcbuffer_geo_intl(temp, gs, ever);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry intersect
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_geo_tcbuffer(), #Aintersects_geo_tcbuffer()
 */
int
ea_intersects_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp,
  bool ever)
{
  return ea_intersects_tcbuffer_geo(temp, gs, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer ever intersect,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Eintersects_tcbuffer_geo()
 */
int
eintersects_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_intersects_tcbuffer_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer always
 * intersect, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @note aIntersects(tcbuffer, geo) is equivalent to NOT eDisjoint(tcbuffer, geo)
 * @csqlfn #Aintersects_tcbuffer_geo()
 */
int
aintersects_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_intersects_tcbuffer_geo(temp, gs, ALWAYS);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer ever intersect,
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Eintersects_geo_tcbuffer()
 */
int
eintersects_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return eintersects_tcbuffer_geo(temp, gs);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer always
 * intersect, 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Aintersects_geo_tcbuffer()
 */
int
aintersects_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return aintersects_tcbuffer_geo(temp, gs);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always intersects a
 * circular buffer, 0 if not, and -1 on error
 * @details A static circular buffer is a constant temporal circular buffer
 * over the time of the temporal one, so both quantifiers are those of two
 * temporal circular buffers, which ever or always intersect where they are
 * ever or always within the distance zero, decided over continuous time
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_intersects_tcbuffer_cbuffer ensures
 */
int
ea_intersects_tcbuffer_cbuffer_intl(const Temporal *temp, const Cbuffer *cb,
  bool ever)
{
  assert(ensure_valid_tcbuffer_cbuffer(temp, cb));

  Temporal *ctemp = tcbuffer_from_base_temp(cb, temp);
  int result = ea_intersects_tcbuffer_tcbuffer(temp, ctemp, ever);
  pfree(ctemp);
  return result;
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always intersects a
 * circular buffer, 0 if not, and -1 on error
 * @details A static circular buffer is a constant temporal circular buffer
 * over the time of the temporal one, so both quantifiers are those of two
 * temporal circular buffers, which ever or always intersect where they are
 * ever or always within the distance zero, decided over continuous time
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_tcbuffer_cbuffer(), #Aintersects_tcbuffer_cbuffer()
 */
int
ea_intersects_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return -1;
  return ea_intersects_tcbuffer_cbuffer_intl(temp, cb, ever);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer ever/always intersects a temporal
 * circular buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_cbuffer_tcbuffer(), #Aintersects_cbuffer_tcbuffer()
 */
int
ea_intersects_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp,
  bool ever)
{
  return ea_intersects_tcbuffer_cbuffer(temp, cb, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer ever
 * intersect, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Eintersects_tcbuffer_cbuffer()
 */
int
eintersects_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_intersects_tcbuffer_cbuffer(temp, cb, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer always
 * intersect, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @note aIntersects(tcbuffer, cbuffer) is equivalent to
 * NOT eDisjoint(tcbuffer, cbuffer)
 * @csqlfn #Aintersects_tcbuffer_cbuffer()
 */
int
aintersects_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_intersects_tcbuffer_cbuffer(temp, cb, ALWAYS);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer ever
 * intersect, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Eintersects_cbuffer_tcbuffer()
 */
int
eintersects_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return eintersects_tcbuffer_cbuffer(temp, cb);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer always
 * intersect, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Aintersects_cbuffer_tcbuffer()
 */
int
aintersects_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return aintersects_tcbuffer_cbuffer(temp, cb);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always intersects another
 * one, 0 if not, and -1 on error
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_tcbuffer_tcbuffer(), #Aintersects_tcbuffer_tcbuffer()
 */
int
ea_intersects_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  /* Two disks intersect when the distance between them is zero, as
   * #cbuffer_intersects states it, so they ever or always intersect where they
   * are ever or always within the distance zero, decided over continuous time
   * as #tintersects_tcbuffer_tcbuffer reads the temporal within distance zero:
   * two disks may meet during less than a microsecond, at no instant at which
   * a walk could evaluate them */
  return ea_dwithin_tcbuffer_tcbuffer(temp1, temp2, 0.0, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if the temporal circular buffers ever intersect, 0 if not,
 * and -1 on error or if the temporal circular buffers do not intersect in time
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Eintersects_tcbuffer_tcbuffer()
 */
int
eintersects_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_intersects_tcbuffer_tcbuffer(temp1, temp2, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if the temporal circular buffers always intersect, 0 if not,
 * and -1 on error or if the temporal circular buffers do not intersect in time
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Aintersects_tcbuffer_tcbuffer()
 */
int
aintersects_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_intersects_tcbuffer_tcbuffer(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always touches
 *****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry ever touch,
 * 0 if not, and -1 on error
 * @details Touching is a contact of the two whose interiors stay disjoint. A
 * disc of a strictly positive radius carries an interior, and the paths below
 * read the disjointness from the position of its centre with respect to the
 * geometry. A disc of radius zero is a point, whose interior is the point
 * itself: it touches the geometry exactly where it lies on the boundary of the
 * geometry, and a value composed of such discs is a temporal point, which
 * reaches that relationship through its own conversion
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_touches_tcbuffer_geo ensures
 * @pre The geometry is not empty, as #ea_touches_tcbuffer_geo ensures
 */
int
ea_touches_tcbuffer_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  assert(ensure_valid_tcbuffer_geo(temp, gs));
  assert(! gserialized_is_empty(gs));

  /* A value composed of discs of a zero radius is a temporal point, whose
   * conversion is exact, and the temporal point relationship resolves the
   * contact with the boundary of the geometry that the paths below read from
   * a disc boundary */
  if (tcbuffer_is_tpoint(temp))
  {
    Temporal *tpoint = tcbuffer_to_tgeompoint(temp);
    int result = ea_touches_tpoint_geo_intl(tpoint, gs, ever);
    pfree(tpoint);
    return result;
  }

  /* Bounding box test: a moving disk whose radius-aware bounding box is
   * disjoint from the geometry never reaches it, so it cannot touch. This is a
   * constant-time reject that avoids the analytic nearest-approach distance
   * below for the common case of far-away pairs in a spatial join. */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  /* An empty geometry has no bounding box, so the prefilter cannot decide and
   * the relationship below answers it */
  if (geo_set_stbox(gs, &box2) && ! overlaps_stbox_stbox(&box1, &box2))
    return 0;

  /* Touch requires the temporal value and the geometry to be at distance zero,
   * so a strictly positive exact nearest-approach distance proves them disjoint
   * and unable to touch. That is the ever question -- whether contact happens
   * anywhere -- and a running minimum over the whole value is what answers it.
   * The always question is refuted by a single unit that fails to reach the
   * geometry, which the centre-against-radius test settles from the geometry
   * box alone, ahead of the edge decomposition the running scan builds. This is
   * applied only on the geometry path: the cbuffer path turns into a
   * many-vertex disk for which the analytic distance is not a win. */
  if (ever)
  {
    double d = nad_tcbuffer_geo(temp, gs);
    if (d < 0.0)
      return -1;
    if (d > 1e-6)
      return 0;
  }
  else if (tcbuffer_escapes_box(temp, box2.xmin, box2.ymin, box2.xmax,
      box2.ymax, 0.0))
    return 0;
  /* Native path: eTouches/aTouches derive from the exact boundary-contact
   * instants, consistent with ever/always(tTouches). A geometry that has no
   * edge decomposition keeps the traversed-area path. */
  int native = eatouches_tcbuffer_geo_native(temp, gs, ever);
  if (native >= 0)
    return native;
  return ea_spatialrel_tcbuffer_geo(temp, gs, (Datum) NULL,
    (varfunc) &datum_geom_touches, 2, ever, INVERT_NO);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry ever touch,
 * 0 if not, and -1 on error
 * @details Touching is a contact of the two whose interiors stay disjoint. A
 * disc of a strictly positive radius carries an interior, and the paths below
 * read the disjointness from the position of its centre with respect to the
 * geometry. A disc of radius zero is a point, whose interior is the point
 * itself: it touches the geometry exactly where it lies on the boundary of the
 * geometry, and a value composed of such discs is a temporal point, which
 * reaches that relationship through its own conversion
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_tcbuffer_geo(), #Atouches_tcbuffer_geo()
 */
int
ea_touches_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs) )
    return -1;
  /* An empty geometry touches nothing, answered here as
   * #ea_spatialrel_tcbuffer_geo answers it */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_touches_tcbuffer_geo_intl(temp, gs, ever);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry ever touch, 0
 * if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_geo_tcbuffer(), #Atouches_geo_tcbuffer()
 */
int
ea_touches_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, bool ever)
{
  return ea_touches_tcbuffer_geo(temp, gs, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever touches a geometry,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Etouches_tcbuffer_geo()
 */
int
etouches_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_touches_tcbuffer_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always touches a geometry,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Atouches_tcbuffer_geo()
 */
int
atouches_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_touches_tcbuffer_geo(temp, gs, ALWAYS);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer ever touch, 0 if
 * not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Etouches_geo_tcbuffer()
 */
int
etouches_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return etouches_tcbuffer_geo(temp, gs);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer always touch, 0
 * if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Atouches_geo_tcbuffer()
 */
int
atouches_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return atouches_tcbuffer_geo(temp, gs);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always touches a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_tcbuffer_cbuffer(), #Atouches_tcbuffer_cbuffer()
 */
int
ea_touches_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  bool ever)
{
  /* Bounding box test: a moving disk whose radius-aware bounding box is
   * disjoint from the static disk never reaches it, so it cannot touch. This
   * is a constant-time reject for far-away pairs in a spatial join. */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  cbuffer_set_stbox(cb, &box2);
  if (! overlaps_stbox_stbox(&box1, &box2))
    return 0;
  /* Touch requires the two disks to be at distance zero; a strictly positive
   * exact nearest-approach distance means they are disjoint, so they cannot
   * touch under either quantifier. The native disk-to-disk nearest-approach
   * distance is analytic and cheap, so this prunes far pairs before the
   * per-instant geometry touch predicate below. */
  double d = nad_tcbuffer_cbuffer(temp, cb);
  if (d < 0.0)
    return -1;
  if (d > 1e-6)
    return 0;
  return ea_spatialrel_tcbuffer_cbuffer(temp, cb, (Datum) NULL,
    (varfunc) &datum_geom_touches, 2, ever, INVERT_NO);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always touches a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_cbuffer_tcbuffer(), #Atouches_cbuffer_tcbuffer()
 */
int
ea_touches_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp, bool ever)
{
  return ea_touches_tcbuffer_cbuffer(temp, cb, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always touches a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Etouches_tcbuffer_cbuffer()
 */
int
etouches_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_touches_tcbuffer_cbuffer(temp, cb, EVER); 
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always touches a circular
 * buffer, 0 if not, and -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Atouches_tcbuffer_cbuffer()
 */
int
atouches_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return ea_touches_tcbuffer_cbuffer(temp, cb, ALWAYS); 
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer ever
 * touch, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Etouches_cbuffer_tcbuffer()
 */
int
etouches_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return etouches_tcbuffer_cbuffer(temp, cb);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer always
 * touch, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Atouches_cbuffer_tcbuffer()
 */
int
atouches_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return atouches_tcbuffer_cbuffer(temp, cb);
}

/*****************************************************************************/

static int ea_dwithin_touches_tcbuffer_tcbuffer(const Temporal *temp1,
  const Temporal *temp2, double dist, bool ever, bool touch);

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always touches another
 * one, 0 if not, and -1 on error or if they do not intersect in time
 * @details Two discs touch where they meet and their interiors are disjoint:
 * where the gap of their centres less the sum of their radii is zero and
 * they are not both points, a point having no boundary. The gap may be zero
 * only strictly inside a segment, as when one disc leaves another, so both
 * quantifiers are decided over continuous time by the walk of the within
 * distance (#ea_dwithin_touches_tcbuffer_tcbuffer), discs that touch being
 * within the distance 0
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_touches_tcbuffer_tcbuffer ensures
 */
int
ea_touches_tcbuffer_tcbuffer_intl(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  assert(ensure_valid_tcbuffer_tcbuffer(temp1, temp2));
  return ea_dwithin_touches_tcbuffer_tcbuffer(temp1, temp2, 0.0, ever, true);
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever/always touches another
 * one, 0 if not, and -1 on error or if they do not intersect in time
 * @details Two discs touch where they meet and their interiors are disjoint:
 * where the gap of their centres less the sum of their radii is zero and
 * they are not both points, a point having no boundary. The gap may be zero
 * only strictly inside a segment, as when one disc leaves another, so both
 * quantifiers are decided over continuous time by the walk of the within
 * distance (#ea_dwithin_touches_tcbuffer_tcbuffer), discs that touch being
 * within the distance 0
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_tcbuffer_tcbuffer(), #Atouches_tcbuffer_tcbuffer()
 */
int
ea_touches_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2))
    return -1;
  return ea_touches_tcbuffer_tcbuffer_intl(temp1, temp2, ever);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer ever touches another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Etouches_tcbuffer_tcbuffer()
 */
int
etouches_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_touches_tcbuffer_tcbuffer(temp1, temp2, EVER);
}


/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a temporal circular buffer always touches another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Atouches_tcbuffer_tcbuffer()
 */
int
atouches_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return ea_touches_tcbuffer_tcbuffer(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always dwithin
 * The function only accepts points and not arbitrary geometries
 *****************************************************************************/

/**
 * @ingroup meos_internal_cbuffer_spatial_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry are ever/always
 * within the given distance, 0 if not, -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True if the arguments should be inverted
 * @pre The arguments are valid, as #ea_dwithin_tcbuffer_geo ensures
 * @pre The geometry is not empty, as #ea_dwithin_tcbuffer_geo ensures
 */
int
ea_dwithin_tcbuffer_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  double dist, bool ever, bool invert)
{
  assert(ensure_valid_tcbuffer_geo(temp, gs));
  assert(! gserialized_is_empty(gs));
  assert(ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8));

  /* A point is the circular buffer of radius 0 at it, the same set, so the
   * point made constant over the time frame of the value turns the pair into
   * two temporal circular buffers, which #ea_dwithin_tcbuffer_tcbuffer
   * answers exactly over continuous time, as #ea_dwithin_tgeo_geo carries a
   * point to the exact pair of temporal points. The nearest approach distance
   * of the reduction below is the double nearest the exact one, which decides
   * every distance but itself */
  if (gserialized_get_type(gs) == POINTTYPE)
  {
    /* A circular buffer has no M, so that of the point is not read */
    GSERIALIZED *read = FLAGS_GET_M(gs->gflags) ?
      geo_drop_measure_intl(gs) : (GSERIALIZED *) gs;
    if (! read)
      return -1;
    Cbuffer *cb = cbuffer_make(read, 0.0);
    Temporal *ctemp = tcbuffer_from_base_temp(cb, temp);
    int result = ea_dwithin_tcbuffer_tcbuffer(temp, ctemp, dist, ever);
    pfree(ctemp); pfree(cb);
    if (read != gs)
      pfree(read);
    return result;
  }

  /* Bounding box test: if the moving disk's radius-aware bounding box does not
   * overlap the geometry's box expanded by the distance, every instant is
   * farther than the distance, so the buffer is neither ever nor always within
   * it. A constant-time reject that avoids the analytic nearest-approach
   * distance below for far-away pairs in a spatial join. The tcbuffer is planar
   * by construction, so no geodetic branch is needed. */
  STBox box_temp, box_geo, box_geo_exp;
  tspatial_set_stbox(temp, &box_temp);
  /* An empty geometry has no bounding box, so the prefilter cannot decide and
   * the relationship below answers it */
  if (geo_set_stbox(gs, &box_geo))
  {
    stbox_expand_space_set(&box_geo, dist, &box_geo_exp);
    if (! overlaps_stbox_stbox(&box_temp, &box_geo_exp))
      return 0;
  }

  /* The always semantics are refuted by a single unit that stays farther than
   * the distance from the geometry, which the centre-against-radius test reads
   * from the geometry box alone. The overlap test above cannot serve here: a
   * value always within the distance may still reach far outside the expanded
   * box, the distance being the one to the NEAREST point of the disk while the
   * rest of the disk is unconstrained. This reject spares the expanded copy and
   * the coverage kernel below for a pair that leaves the neighbourhood at any
   * point, the common case in a spatial join. */
  if (! ever && tcbuffer_escapes_box(temp, box_geo.xmin, box_geo.ymin,
      box_geo.xmax, box_geo.ymax, dist))
    return 0;

  /* The ever semantics reduce exactly to the native nearest-approach
   * distance: eDwithin(temp, gs, d) ⟺ min_t dist(disk(t), gs) ≤ d, which
   * reads the round buffer as a disk, without linearizing it. */
  if (ever)
  {
    double d = nad_tcbuffer_geo(temp, gs);
    return d < 0.0 ? -1 : tcbuffer_geo_ever_within_nad(temp, gs, d, dist);
  }
  /* The always semantics reduce to native coverage: being within d of the
   * geometry is the same as intersecting it once the disk radius is grown by d
   * (dist(disk, gs) ≤ d ⟺ dist(disk⊕d, gs) ≤ 0), so aDwithin(temp, gs, d) ⟺
   * the buffer expanded by d always intersects the geometry ⟺ it is never
   * disjoint from it. Reuse the ever-disjoint coverage kernel on the expanded
   * buffer; a geometry that has no edge decomposition returns -1 and keeps
   * the traversed-area path below. */
  Temporal *temp_exp = tcbuffer_expand_intl(temp, dist);
  int native = edisjoint_tcbuffer_geo_native(temp_exp, gs);
  pfree(temp_exp);
  if (native >= 0)
    return native == 0 ? 1 : 0;
  return ea_spatialrel_tcbuffer_geo(temp, gs, Float8GetDatum(dist),
    (varfunc) &datum_geom_dwithin2d, 3, ever, invert);
}

/**
 * @ingroup meos_internal_cbuffer_spatial_rel_ever
 * @brief Return 1 if a temporal circular buffer and a geometry are ever/always
 * within the given distance, 0 if not, -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True if the arguments should be inverted
 * @csqlfn #Edwithin_tcbuffer_geo(), #Adwithin_tcbuffer_geo()
 */
int
ea_dwithin_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs,
  double dist, bool ever, bool invert)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return -1;
  /* An empty geometry is within no distance of a value, answered here as
   * #ea_spatialrel_tcbuffer_geo answers it */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_dwithin_tcbuffer_geo_intl(temp, gs, dist, ever, invert);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are ever within
 * the given distance, 0 if not, -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @csqlfn #Edwithin_tcbuffer_geo()
 * @errval -1
 */
int
edwithin_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tcbuffer_geo(temp, gs, dist, EVER, INVERT_NO);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are always
 * within a distance, 0 if not, -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @csqlfn #Adwithin_tcbuffer_geo()
 * @errval -1
 */
int
adwithin_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tcbuffer_geo(temp, gs, dist, ALWAYS, INVERT_NO);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are ever within
 * the given distance, 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] dist Distance
 * @csqlfn #Edwithin_geo_tcbuffer()
 * @errval -1
 */
int
edwithin_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return edwithin_tcbuffer_geo(temp, gs, dist);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are always
 * within the given distance, 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] dist Distance
 * @csqlfn #Adwithin_geo_tcbuffer()
 * @errval -1
 */
int
adwithin_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return adwithin_tcbuffer_geo(temp, gs, dist);
}

/*****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are ever within
 * the given distance, 0 if not, -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] dist Distance
 * @csqlfn #Edwithin_tcbuffer_cbuffer()
 * @errval -1
 */
int
edwithin_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  double dist)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(dist))
    return -1;
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return -1;

  /* A static circular buffer is a degenerate constant temporal circular
   * buffer. Promote it and route through the native temporal circular buffer
   * dwithin engine. */
  Temporal *ctemp = tcbuffer_from_base_temp(cb, temp);
  int result = ea_dwithin_tcbuffer_tcbuffer(temp, ctemp, dist, EVER);
  pfree(ctemp);
  return result;
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a geometry and a temporal circular buffer are always
 * within a distance, 0 if not, -1 on error
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] dist Distance
 * @csqlfn #Adwithin_tcbuffer_cbuffer()
 * @errval -1
 */
int
adwithin_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  double dist)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(dist))
    return -1;
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return -1;

  /* A static circular buffer is a degenerate constant temporal circular
   * buffer. Promote it and route through the native temporal circular buffer
   * dwithin engine, mirroring the ever variant; that engine carries its own
   * radius-aware bounding-box and time-overlap prefilter. */
  Temporal *ctemp = tcbuffer_from_base_temp(cb, temp);
  int result = ea_dwithin_tcbuffer_tcbuffer(temp, ctemp, dist, ALWAYS);
  pfree(ctemp);
  return result;
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer are ever
 * within the given distance, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] dist Distance
 * @csqlfn #Edwithin_cbuffer_tcbuffer()
 * @errval -1
 */
int
edwithin_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp, double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return edwithin_tcbuffer_cbuffer(temp, cb, dist);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if a circular buffer and a temporal circular buffer are
 * always within the given distance, 0 if not, and -1 on error
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] dist Distance
 * @csqlfn #Adwithin_cbuffer_tcbuffer()
 * @errval -1
 */
int
adwithin_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp, double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return adwithin_tcbuffer_cbuffer(temp, cb, dist);
}

/*****************************************************************************/

/**
 * @brief Return true if two discs are within a distance, decided exactly as a
 * segment at rest (#point_motion_dwithin_period_exact)
 */
static bool
tcbuffer_discs_dwithin_exact(const double *c1, double r1, const double *c2,
  double r2, double dist)
{
  int64 n1, n2;
  return point_motion_dwithin_period_exact(c1, c1, c2, c2, 2, r1, r1, r2, r2,
    dist, 1, &n1, &n2) > 0;
}

/**
 * @brief Return true if two discs moving linearly over a segment, read by
 * #point_motion_dwithin_period_exact as @p result with the period from @p n1
 * to @p n2 of its @p D microseconds, are within a distance over the whole
 * segment
 * @details The gap between the discs is convex over the segment, so they are
 * within over the whole of it exactly where they are within at both its ends.
 * A period from the start to the end of the segment is the candidate, and the
 * exact sign at each end decides it: the period dates its bounds on whole
 * microseconds, so a bound inside the first microsecond of the segment is
 * dated at its start where the discs are not within
 */
static bool
tcbuffer_dwithin_whole(int result, int64 n1, int64 n2, int64 D,
  double seg[4][2], const double rad[4], double dist)
{
  return result == 2 && n1 == 0 && n2 == D &&
    tcbuffer_discs_dwithin_exact(seg[0], rad[0], seg[2], rad[2], dist) &&
    tcbuffer_discs_dwithin_exact(seg[1], rad[1], seg[3], rad[3], dist);
}

/**
 * @brief Set in @p seg and @p rad the discs of two synchronized circular
 * buffer sequences at the ends of their segment from instant @p i to
 * @p i + 1, a step value keeping the disc of instant @p i
 */
static void
tcbufferseq_segm_discs(const TSequence *seq1, const TSequence *seq2, int i,
  double seg[4][2], double rad[4])
{
  bool linear1 = MEOS_FLAGS_LINEAR_INTERP(seq1->flags);
  bool linear2 = MEOS_FLAGS_LINEAR_INTERP(seq2->flags);
  const TInstant *s1 = TSEQUENCE_INST_N(seq1, i);
  const TInstant *s2 = TSEQUENCE_INST_N(seq2, i);
  const TInstant *e1 = linear1 ? TSEQUENCE_INST_N(seq1, i + 1) : s1;
  const TInstant *e2 = linear2 ? TSEQUENCE_INST_N(seq2, i + 1) : s2;
  tcbuffersegm_discs(DatumGetCbufferP(tinstant_value_p(s1)),
    DatumGetCbufferP(tinstant_value_p(e1)),
    DatumGetCbufferP(tinstant_value_p(s2)),
    DatumGetCbufferP(tinstant_value_p(e2)), seg, rad);
  return;
}

/**
 * @brief Return 2, 1 or 0 as #point_motion_dwithin_period_exact does for the
 * discs of two synchronized circular buffer sequences from their instants
 * @p i to @p i + 1 (#tcbufferseq_segm_discs), writing in @p whole whether
 * they are within over the whole segment (#tcbuffer_dwithin_whole) and in
 * @p seg and @p rad the discs it reads
 */
static int
tcbufferseq_segm_dwithin(const TSequence *seq1, const TSequence *seq2, int i,
  double dist, bool *whole, double seg[4][2], double rad[4])
{
  tcbufferseq_segm_discs(seq1, seq2, i, seg, rad);
  int64 n1, n2, D = TSEQUENCE_INST_N(seq1, i + 1)->t -
    TSEQUENCE_INST_N(seq1, i)->t;
  int result = point_motion_dwithin_period_exact(seg[0], seg[1], seg[2],
    seg[3], 2, rad[0], rad[1], rad[2], rad[3], dist, D, &n1, &n2);
  *whole = tcbuffer_dwithin_whole(result, n1, n2, D, seg, rad, dist);
  return result;
}

/**
 * @brief Return true if the discs of two circular buffer instants are within
 * a distance, decided exactly as a segment at rest
 * (#point_motion_dwithin_period_exact)
 */
static bool
tcbufferinst_dwithin_exact(const TInstant *inst1, const TInstant *inst2,
  double dist)
{
  double c1[2], c2[2], r1, r2;
  tcbufferinst_disc(inst1, &c1[0], &c1[1], &r1);
  tcbufferinst_disc(inst2, &c2[0], &c2[1], &r2);
  return tcbuffer_discs_dwithin_exact(c1, r1, c2, r2, dist);
}

/**
 * @brief Return 1 if two synchronized circular buffer sequences are ever
 * (always) within a distance, 0 if not, decided exactly over continuous time
 * @details A running reduction with early exit, which builds no temporal
 * value. Over a segment the gap between the discs is convex
 * (#point_motion_dwithin_period_exact), so they are within at every instant
 * of it exactly where they are at both its ends, and always within holds
 * where every segment is within as a whole, an excluded end of the sequence
 * and the end of a step segment being read as the limit they are the closure
 * of. Ever within holds where a segment is within at some fraction, unless
 * that fraction is only an end the sequence excludes, or the end of a step
 * segment, at which the step value no longer holds
 * (#point_motion_dwithin_only_at_end), or at the last instant of a step
 * sequence that includes it. A discrete sequence reads its instants.
 */
static int
ea_dwithin_tcbufferseq_tcbufferseq(const TSequence *seq1,
  const TSequence *seq2, double dist, bool ever)
{
  if (seq1->count == 1 || MEOS_FLAGS_DISCRETE_INTERP(seq1->flags))
  {
    for (int i = 0; i < seq1->count; i++)
    {
      bool within = tcbufferinst_dwithin_exact(TSEQUENCE_INST_N(seq1, i),
        TSEQUENCE_INST_N(seq2, i), dist);
      if (ever && within)
        return 1;
      if (! ever && ! within)
        return 0;
    }
    return ever ? 0 : 1;
  }
  bool linear = MEOS_FLAGS_LINEAR_INTERP(seq1->flags) &&
    MEOS_FLAGS_LINEAR_INTERP(seq2->flags);
  double seg[4][2], rad[4];
  for (int i = 0; i < seq1->count - 1; i++)
  {
    bool whole;
    int result = tcbufferseq_segm_dwithin(seq1, seq2, i, dist, &whole, seg,
      rad);
    if (! ever)
    {
      if (! whole)
        return 0;
      continue;
    }
    if (result == 0)
      continue;
    /* A segment within at an end alone that no instant of the value reaches */
    bool start_out = i == 0 && ! seq1->period.lower_inc;
    bool end_out = ! linear ||
      (i == seq1->count - 2 && ! seq1->period.upper_inc);
    if ((start_out && point_motion_dwithin_only_at_end(seg[0], seg[1],
          seg[2], seg[3], 2, rad[0], rad[1], rad[2], rad[3], dist, true)) ||
        (end_out && point_motion_dwithin_only_at_end(seg[0], seg[1], seg[2],
          seg[3], 2, rad[0], rad[1], rad[2], rad[3], dist, false)))
      continue;
    return 1;
  }
  /* The last instant of a step value carries a disc of its own */
  if (! linear && seq1->period.upper_inc)
    return tcbufferinst_dwithin_exact(TSEQUENCE_INST_N(seq1, seq1->count - 1),
      TSEQUENCE_INST_N(seq2, seq2->count - 1), dist) ? 1 : 0;
  return ever ? 0 : 1;
}

/**
 * @brief Return 1 if two synchronized temporal circular buffers are ever
 * (always) within a distance, 0 if not, decided exactly over continuous time
 * (#ea_dwithin_tcbufferseq_tcbufferseq)
 */
static int
ea_dwithin_tcbuffer_tcbuffer_sync(const Temporal *sync1,
  const Temporal *sync2, double dist, bool ever)
{
  assert(sync1->subtype == sync2->subtype);
  if (sync1->subtype == TINSTANT)
    return tcbufferinst_dwithin_exact((const TInstant *) sync1,
      (const TInstant *) sync2, dist) ? 1 : 0;
  if (sync1->subtype == TSEQUENCE)
    return ea_dwithin_tcbufferseq_tcbufferseq((const TSequence *) sync1,
      (const TSequence *) sync2, dist, ever);
  const TSequenceSet *ss1 = (const TSequenceSet *) sync1;
  const TSequenceSet *ss2 = (const TSequenceSet *) sync2;
  for (int i = 0; i < ss1->count; i++)
  {
    int result = ea_dwithin_tcbufferseq_tcbufferseq(TSEQUENCESET_SEQ_N(ss1, i),
      TSEQUENCESET_SEQ_N(ss2, i), dist, ever);
    if (ever && result == 1)
      return 1;
    if (! ever && result == 0)
      return 0;
  }
  return ever ? 0 : 1;
}

/**
 * @brief Set the disc of a linear circular buffer sequence at a timestamp of
 * its segment that starts at its instant @p k, interpolated as
 * #tsegment_value_at_timestamptz interpolates it, a sequence of one instant
 * holding its disc
 */
static void
tcbufferseq_disc_at(const TSequence *seq, int k, TimestampTz t, double *c,
  double *r)
{
  const TInstant *inst0 = TSEQUENCE_INST_N(seq, k);
  if (seq->count == 1 || t == inst0->t)
  {
    tcbufferinst_disc(inst0, &c[0], &c[1], r);
    return;
  }
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, k + 1);
  if (t == inst1->t)
  {
    tcbufferinst_disc(inst1, &c[0], &c[1], r);
    return;
  }
  const Cbuffer *cb0 = DatumGetCbufferP(tinstant_value_p(inst0));
  const Cbuffer *cb1 = DatumGetCbufferP(tinstant_value_p(inst1));
  long double ratio = (long double) (t - inst0->t) /
    (long double) (inst1->t - inst0->t);
  c[0] = floatsegm_interpolate(cb0->x, cb1->x, ratio);
  c[1] = floatsegm_interpolate(cb0->y, cb1->y, ratio);
  *r = floatsegm_interpolate(cb0->radius, cb1->radius, ratio);
  return;
}

/*****************************************************************************/

/**
 * @brief Return true if two discs at rest touch: the gap of their centres
 * less the sum of their radii is zero, decided exactly
 * (#point_motion_gap_zero_exact), and they are not both points, a point
 * having no boundary
 * @details The sibling of #tcbuffer_discs_dwithin_exact
 */
static bool
tcbuffer_discs_touch_exact(const double *c1, double r1, const double *c2,
  double r2)
{
  int s0, s1;
  return (r1 > 0.0 || r2 > 0.0) &&
    point_motion_gap_zero_exact(c1, c1, c2, c2, 2, r1, r1, r2, r2, &s0,
      &s1) == 2;
}

/**
 * @brief Return true if the discs of two circular buffer instants touch
 * (#tcbuffer_discs_touch_exact), the sibling of #tcbufferinst_dwithin_exact
 */
static bool
tcbufferinst_touch_exact(const TInstant *inst1, const TInstant *inst2)
{
  double c1[2], c2[2], r1, r2;
  tcbufferinst_disc(inst1, &c1[0], &c1[1], &r1);
  tcbufferinst_disc(inst2, &c2[0], &c2[1], &r2);
  return tcbuffer_discs_touch_exact(c1, r1, c2, r2);
}

/**
 * @brief Return true if two discs moving linearly over a segment touch at
 * some instant of it (@p ever) or at every instant of it, its start and its
 * end belonging to it where @p inc0 and @p inc1 say so
 * @details The discs touch where the gap of their centres less the sum `L`
 * of their radii is zero and `L` is positive, decided exactly
 * (#point_motion_gap_zero_exact). `L` is affine and not negative over the
 * segment, so it is positive strictly inside unless it is zero throughout,
 * where both discs are points and touch nowhere. They touch at some instant
 * where the gap is zero strictly inside, or at an end that belongs to the
 * segment where it is zero and `L` is positive, and at every instant where
 * the gap is zero throughout and `L` is positive at each end that belongs to
 * it
 */
static bool
tcbuffer_segm_touch(double seg[4][2], const double rad[4], bool inc0,
  bool inc1, bool ever)
{
  bool pos0 = rad[0] > 0.0 || rad[2] > 0.0;
  bool pos1 = rad[1] > 0.0 || rad[3] > 0.0;
  if (! pos0 && ! pos1)
    return false;
  int s0, s1;
  int zero = point_motion_gap_zero_exact(seg[0], seg[1], seg[2], seg[3], 2,
    rad[0], rad[1], rad[2], rad[3], &s0, &s1);
  if (ever)
    return zero > 0 || (inc0 && pos0 && s0 == 0) || (inc1 && pos1 && s1 == 0);
  return zero == 2 && (pos0 || ! inc0) && (pos1 || ! inc1);
}

/**
 * @brief Return 1 if two synchronized circular buffer sequences ever
 * (always) touch, 0 if not, decided exactly over continuous time
 * @details The sibling of #ea_dwithin_tcbufferseq_tcbufferseq. A segment is
 * read by #tcbuffer_segm_touch, its start belonging to the sequence unless it
 * is the excluded lower bound, its end where the values are linear unless it
 * is the excluded upper bound: a step value no longer holds at the end of its
 * segment, and the last instant of a step sequence that includes it carries a
 * disc of its own. A discrete sequence reads its instants.
 */
static int
ea_touches_tcbufferseq_tcbufferseq(const TSequence *seq1,
  const TSequence *seq2, bool ever)
{
  if (seq1->count == 1 || MEOS_FLAGS_DISCRETE_INTERP(seq1->flags))
  {
    for (int i = 0; i < seq1->count; i++)
    {
      bool touch = tcbufferinst_touch_exact(TSEQUENCE_INST_N(seq1, i),
        TSEQUENCE_INST_N(seq2, i));
      if (touch == ever)
        return ever ? 1 : 0;
    }
    return ever ? 0 : 1;
  }
  bool linear = MEOS_FLAGS_LINEAR_INTERP(seq1->flags) &&
    MEOS_FLAGS_LINEAR_INTERP(seq2->flags);
  double seg[4][2], rad[4];
  for (int i = 0; i < seq1->count - 1; i++)
  {
    tcbufferseq_segm_discs(seq1, seq2, i, seg, rad);
    bool inc0 = i > 0 || seq1->period.lower_inc;
    bool inc1 = linear && (i < seq1->count - 2 || seq1->period.upper_inc);
    if (tcbuffer_segm_touch(seg, rad, inc0, inc1, ever) == ever)
      return ever ? 1 : 0;
  }
  /* The last instant of a step value carries a disc of its own */
  if (! linear && seq1->period.upper_inc)
    return tcbufferinst_touch_exact(TSEQUENCE_INST_N(seq1, seq1->count - 1),
      TSEQUENCE_INST_N(seq2, seq2->count - 1)) ? 1 : 0;
  return ever ? 0 : 1;
}

/**
 * @brief Return 1 if two synchronized temporal circular buffers ever
 * (always) touch, 0 if not, decided exactly over continuous time
 * (#ea_touches_tcbufferseq_tcbufferseq), the sibling of
 * #ea_dwithin_tcbuffer_tcbuffer_sync
 */
static int
ea_touches_tcbuffer_tcbuffer_sync(const Temporal *sync1,
  const Temporal *sync2, bool ever)
{
  assert(sync1->subtype == sync2->subtype);
  if (sync1->subtype == TINSTANT)
    return tcbufferinst_touch_exact((const TInstant *) sync1,
      (const TInstant *) sync2) ? 1 : 0;
  if (sync1->subtype == TSEQUENCE)
    return ea_touches_tcbufferseq_tcbufferseq((const TSequence *) sync1,
      (const TSequence *) sync2, ever);
  const TSequenceSet *ss1 = (const TSequenceSet *) sync1;
  const TSequenceSet *ss2 = (const TSequenceSet *) sync2;
  for (int i = 0; i < ss1->count; i++)
  {
    int result = ea_touches_tcbufferseq_tcbufferseq(TSEQUENCESET_SEQ_N(ss1, i),
      TSEQUENCESET_SEQ_N(ss2, i), ever);
    if (result == (ever ? 1 : 0))
      return result;
  }
  return ever ? 0 : 1;
}

/**
 * @brief Return true where the ever (always) touches of two linear circular
 * buffer sequences is decided on one interval of #tcont_tcont_merge_walk,
 * read by #tcbuffer_dwithin_interval for the touches
 * @details An interval of a single instant reads its discs, and an end of the
 * interval that one of the sequences excludes does not belong to the time
 * they share (#tcbuffer_segm_touch)
 */
static bool
tcbuffer_touch_interval(const TSequence *seq1, int k1, const TSequence *seq2,
  int k2, TimestampTz lower, TimestampTz upper, bool ever)
{
  double seg[4][2], rad[4];
  tcbufferseq_disc_at(seq1, k1, lower, seg[0], &rad[0]);
  tcbufferseq_disc_at(seq2, k2, lower, seg[2], &rad[2]);
  if (lower == upper)
    return tcbuffer_discs_touch_exact(seg[0], rad[0], seg[2], rad[2]) == ever;
  tcbufferseq_disc_at(seq1, k1, upper, seg[1], &rad[1]);
  tcbufferseq_disc_at(seq2, k2, upper, seg[3], &rad[3]);
  bool start_out, end_out;
  tcont_interval_ends_out(seq1, seq2, lower, upper, &start_out, &end_out);
  return tcbuffer_segm_touch(seg, rad, ! start_out, ! end_out, ever) == ever;
}

/*****************************************************************************/

/** State of #tcbuffer_dwithin_interval */
typedef struct
{
  double dist;   /**< Distance */
  bool ever;     /**< True for the ever semantics, false for the always one */
  bool touch;    /**< True for the touches, the distance being 0 */
} TcbufferDwithin;

/**
 * @brief Decide the ever or always within a distance, or the touches
 * (#tcbuffer_touch_interval), of two linear circular buffer sequences on one
 * interval of #tcont_tcont_merge_walk, returning true where the interval
 * decides it
 * @details The interval is the segment of the two values synchronized
 * (#synchronize_tsequence_tsequence), its discs those the synchronization
 * interpolates, read as #ea_dwithin_tcbufferseq_tcbufferseq reads a segment:
 * an interval of a single instant reads its discs, and an end of the interval
 * that one of the sequences excludes bounds the time they share exclusively
 */
static bool
tcbuffer_dwithin_interval(const TSequence *seq1, int k1, const TSequence *seq2,
  /* cppcheck-suppress constParameterCallback */
  int k2, TimestampTz lower, TimestampTz upper, void *state)
{
  const TcbufferDwithin *st = (const TcbufferDwithin *) state;
  if (st->touch)
    return tcbuffer_touch_interval(seq1, k1, seq2, k2, lower, upper,
      st->ever);
  double seg[4][2], rad[4];
  int64 n1, n2;
  tcbufferseq_disc_at(seq1, k1, lower, seg[0], &rad[0]);
  tcbufferseq_disc_at(seq2, k2, lower, seg[2], &rad[2]);
  if (lower == upper)
  {
    bool within = point_motion_dwithin_period_exact(seg[0], seg[0], seg[2],
      seg[2], 2, rad[0], rad[0], rad[2], rad[2], st->dist, 1, &n1, &n2) > 0;
    return within == st->ever;
  }
  tcbufferseq_disc_at(seq1, k1, upper, seg[1], &rad[1]);
  tcbufferseq_disc_at(seq2, k2, upper, seg[3], &rad[3]);
  int64 D = upper - lower;
  int result = point_motion_dwithin_period_exact(seg[0], seg[1], seg[2],
    seg[3], 2, rad[0], rad[1], rad[2], rad[3], st->dist, D, &n1, &n2);
  if (! st->ever)
    /* Not within over the whole interval */
    return ! tcbuffer_dwithin_whole(result, n1, n2, D, seg, rad, st->dist);
  if (result == 0)
    return false;
  /* Within at an end alone that no instant of the shared time reaches */
  bool start_out, end_out;
  tcont_interval_ends_out(seq1, seq2, lower, upper, &start_out, &end_out);
  if ((start_out && point_motion_dwithin_only_at_end(seg[0], seg[1],
        seg[2], seg[3], 2, rad[0], rad[1], rad[2], rad[3], st->dist, true)) ||
      (end_out && point_motion_dwithin_only_at_end(seg[0], seg[1], seg[2],
        seg[3], 2, rad[0], rad[1], rad[2], rad[3], st->dist, false)))
    return false;
  return true;
}

/**
 * @brief Return 1 if two temporal circular buffers are ever/always within a
 * distance, or touch where @p touch is true and the distance is 0, 0 if not,
 * and -1 on error or if they do not intersect on time
 * @details Discs that touch are within the distance 0, so both relationships
 * share the argument checks, the common time, the box test and the walk
 * over continuous time, which reads each segment for the one asked
 * (#tcbuffer_dwithin_interval, #ea_touches_tcbuffer_tcbuffer_sync)
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] dist Distance
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] touch True for the touches, false for the within distance
 */
static int
ea_dwithin_touches_tcbuffer_tcbuffer(const Temporal *temp1,
  const Temporal *temp2, double dist, bool ever, bool touch)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return -1;

  /* Common-time gate: return -1 (SQL NULL) when the two temporal circular
   * buffers share no time, respecting the gaps of a sequence set so a pair
   * whose active periods fall in each other's gaps stays NULL. */
  if (! temporal_time_overlaps(temp1, temp2))
    return -1;

  /* Bounding box test with distance expansion: the buffers share time, so if
   * the first's radius-aware box does not overlap the second's box expanded by
   * the distance, every common instant is farther than the distance and the
   * pair is neither ever nor always within it. Constant-time reject mirroring
   * ea_dwithin_tcbuffer_geo for the two-temporal case; it avoids the
   * per-segment turning-point distance below for far-away pairs in a spatial
   * join. The tcbuffer is planar by construction, so no geodetic branch is
   * needed.
   *
   * WARNING -- this reject is exact ONLY because dwithin is a FIXED-THRESHOLD
   * predicate. The stbox of a (temporal) circular buffer is radius-aware (it
   * bounds every disk over all instants, e.g. Cbuffer(Point(0 0),10) has box
   * X((-10,-10),(10,10))), and a subset is never closer than its bounding box,
   * so box-distance > d proves disk-distance > d at every common instant.
   * DO NOT copy this reject to a function that returns an exact DISTANCE VALUE
   * with no fixed threshold (nearestApproachDistance / minDistance / |=|): a
   * bbox prune there wrongly drops the pair whose nearest approach lies just
   * outside the box (the documented minDistance bbox-prune dead end). Verify
   * equivalence as index-on == index-off (the exact predicate rechecks), NEVER
   * against `nad <= d`: nad uses a different distance convention for circular
   * buffers and is NOT the oracle for eDwithin. */
  STBox box1, box2, box2_exp;
  tspatial_set_stbox(temp1, &box1);
  tspatial_set_stbox(temp2, &box2);
  stbox_expand_space_set(&box2, dist, &box2_exp);
  bool pass = overlaps_stbox_stbox(&box1, &box2_exp);
  if (! pass)
    return 0;

  /* Two linear values walked over the merged instants of their sequences,
   * building no temporal value */
  if (MEOS_FLAGS_LINEAR_INTERP(temp1->flags) &&
      MEOS_FLAGS_LINEAR_INTERP(temp2->flags))
  {
    TcbufferDwithin state = {dist, ever, touch};
    bool shared;
    bool decided = tcont_tcont_merge_walk(temp1, temp2,
      /* cppcheck-suppress constParameterCallback */
      &tcbuffer_dwithin_interval, &state, &shared);
    if (! shared)
      return -1;
    return (decided == ever) ? 1 : 0;
  }

  /* The two values synchronized without crossings, every segment of which
   * the exact walk reads over continuous time */
  Temporal *sync1, *sync2;
  if (! intersection_temporal_temporal(temp1, temp2, SYNCHRONIZE_NOCROSS,
      &sync1, &sync2))
    return -1;
  int result = touch ? ea_touches_tcbuffer_tcbuffer_sync(sync1, sync2, ever) :
    ea_dwithin_tcbuffer_tcbuffer_sync(sync1, sync2, dist, ever);
  pfree(sync1); pfree(sync2);
  return result;
}

/**
 * @ingroup meos_internal_cbuffer_spatial_rel_ever
 * @brief Return whether two temporal circular buffers are ever/always within
 * a distance
 * @details The function returns 1 if they are, 0 if not, and -1 on error or
 * if the temporal circular buffers do not intersect on time.
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] dist Distance
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Edwithin_tcbuffer_tcbuffer(), #Adwithin_tcbuffer_tcbuffer()
 */
int
ea_dwithin_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  double dist, bool ever)
{
  return ea_dwithin_touches_tcbuffer_tcbuffer(temp1, temp2, dist, ever,
    false);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return whether two temporal circular buffers are ever within a
 * distance
 * @details The result is 1 if they are, 0 if not, -1 on error or if the
 * temporal circular buffers do not intersect on time.
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] dist Distance
 * @csqlfn #Edwithin_tcbuffer_tcbuffer()
 * @errval -1
 */
int
edwithin_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tcbuffer_tcbuffer(temp1, temp2, dist, EVER);
}

/**
 * @ingroup meos_cbuffer_rel_ever
 * @brief Return 1 if two temporal circular buffers are always within a
 * distance, 0 if not, -1 on error or if they do not intersect on time
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] dist Distance
 * @csqlfn #Adwithin_tcbuffer_tcbuffer()
 * @errval -1
 */
int
adwithin_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  double dist)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tcbuffer_tcbuffer(temp1, temp2, dist, ALWAYS);
}

/*****************************************************************************/
