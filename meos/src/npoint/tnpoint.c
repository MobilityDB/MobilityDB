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
 * @brief Basic functions for temporal network points
 */

#include "npoint/tnpoint.h"

/* C */
#include <assert.h>
#include <limits.h>
/* PostgreSQL */
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/temporal_boxops.h"
#include "temporal/tsequence.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"

/*****************************************************************************
 * Validity functions
 *****************************************************************************/

/**
 * @brief Return true if temporal network point and a network point have a
 * common route identifier
 */
bool
common_rid_tnpoint_npoint(const Temporal *temp, const Npoint *np)
{
  assert(temp); assert(np);
  Set *routes = tnpoint_routes(temp);
  bool result = contains_set_value(routes, Int64GetDatum(np->rid));
  pfree(routes);
  return result;
}

/**
 * @brief Return true if temporal network point and a network point have a
 * common route identifier
 */
bool
common_rid_tnpoint_npointset(const Temporal *temp, const Set *s)
{
  assert(temp); assert(s); assert(s->settype == T_NPOINTSET);
  Set *routes1 = tnpoint_routes(temp);
  Set *routes2 = npointset_routes(s);
  bool result = overlaps_set_set(routes1, routes2);
  pfree(routes1); pfree(routes2);
  return result;
}

/**
 * @brief Ensure that two temporal network point instants have the same route
 * identifier
 */
bool
ensure_same_rid_tnpointinst(const TInstant *inst1, const TInstant *inst2)
{
  assert(inst1); assert(inst2);
  if (tnpointinst_route(inst1) != tnpointinst_route(inst2))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "All network points composing a temporal sequence must have same route identifier");
    return false;
  }
  return true;
}

/*****************************************************************************/

/**
 * @brief Return true if a temporal network point and a network point are
 * valid for operations
 * @param[in] temp Temporal network point
 * @param[in] np Network point
 */
bool
ensure_valid_tnpoint_npoint(const Temporal *temp, const Npoint *np)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, false); VALIDATE_NOT_NULL(np, false);
  if (! ensure_same_srid(tspatial_srid(temp), npoint_srid(np)))
    return false;
  return true;
}

/**
 * @brief Return true if a temporal network point and a network point set are
 * valid for operations
 * @param[in] temp Temporal network point
 * @param[in] s Network point set
 */
bool
ensure_valid_tnpoint_npointset(const Temporal *temp, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, false); VALIDATE_NPOINTSET(s, false);
  if (! ensure_same_srid(tspatial_srid(temp), spatialset_srid(s)))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a temporal network point and a geometry
 * @param[in] temp Temporal network point
 * @param[in] gs Geometry
 */
bool
ensure_valid_tnpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  VALIDATE_TNPOINT(temp, false); VALIDATE_NOT_NULL(gs, false);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a temporal network point and a
 * spatiotemporal box
 * @param[in] temp Temporal network point
 * @param[in] box Spatiotemporal box
 */
bool
ensure_valid_tnpoint_stbox(const Temporal *temp, const STBox *box)
{
  VALIDATE_TNPOINT(temp, false); VALIDATE_NOT_NULL(box, false);
  if (! ensure_has_X(T_STBOX, box->flags) || 
      ! ensure_same_srid(tspatial_srid(temp), box->srid))
    return false;
  return true;
}

/**
 * @brief Return true if a temporal network point and a network point are
 * valid for operations
 * @param[in] temp1,temp2 Temporal network points
 */
bool
ensure_valid_tnpoint_tnpoint(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp1, false); VALIDATE_TNPOINT(temp2, false);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)))
    return false;
  return true;
}

/*****************************************************************************
 * Intersection functions
 *****************************************************************************/

/**
 * @brief Return true if two temporal network point segments meet strictly
 * inside their period, dated in the output argument by the microsecond
 * nearest to the meeting
 * @details A segment of a temporal network point moves its position linearly
 * along one route, and two network points are one where their routes and
 * their positions are one. Two segments on one route thus meet where their
 * positions cross, decided exactly and dated as two float segments are
 * (#tnumbersegm_crossing); two segments on two routes never meet
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the meeting
 * @pre The segments are synchronized and each lies on one route
 */
bool
tnpointsegm_crossing(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  assert(lower < upper); assert(t);
  const Npoint *np1 = DatumGetNpointP(start1);
  const Npoint *np2 = DatumGetNpointP(end1);
  const Npoint *np3 = DatumGetNpointP(start2);
  const Npoint *np4 = DatumGetNpointP(end2);
  assert(np1->rid == np2->rid); assert(np3->rid == np4->rid);
  if (np1->rid != np3->rid)
    return false;
  return tnumbersegm_crossing(np1->pos, np2->pos, np3->pos, np4->pos, lower,
    upper, t);
}

/**
 * @brief Return 1 if two temporal network point segments over periods of their
 * own meet strictly inside a period both hold, 0 otherwise
 * @details The twin of #tnpointsegm_crossing for segments that are not
 * synchronized: the positions on one route are decided as those of two points
 * of one coordinate (#pointsegms_meet), and the difference of two segments on
 * two routes has the sign of the one of their routes
 * @param[in] values Start and end of the first segment, and of the second
 * @param[in] t Timestamps of these ends
 * @param[in] lower,upper Period, one instant where they are equal
 * @param[out] slower,supper,at Set as #pointsegms_meet does
 */
int
tnpointsegms_meet(const Datum values[4], const TimestampTz t[4],
  TimestampTz lower, TimestampTz upper, int *slower, int *supper,
  TimestampTz *at)
{
  const Npoint *np[4];
  for (int i = 0; i < 4; i++)
    np[i] = DatumGetNpointP(values[i]);
  assert(np[0]->rid == np[1]->rid); assert(np[2]->rid == np[3]->rid);
  if (np[0]->rid != np[2]->rid)
  {
    *slower = *supper = (np[0]->rid > np[2]->rid) ? 1 : -1;
    return 0;
  }
  const double *const v[4] = { &np[0]->pos, &np[1]->pos, &np[2]->pos,
    &np[3]->pos };
  return pointsegms_meet(v, t, 1, lower, upper, slower, supper, at) ? 1 : 0;
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_inout
 * @brief Return a temporal network point from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @csqlfn #Tnpoint_in(), #Tspatial_from_ewkt()
 */
Temporal *
tnpoint_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return tspatial_parse(&str, T_TNPOINT);
}

/**
 * @ingroup meos_npoint_inout
 * @brief Return a temporal network point from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
tnpoint_from_mfjson(const char *mfjson)
{
  VALIDATE_NOT_NULL(mfjson, NULL);
  return temporal_from_mfjson(mfjson, T_TNPOINT);
}

/**
 * @ingroup meos_internal_npoint_inout
 * @brief Return a temporal network point instant from its Well-Known Text 
 * (WKT) representation
 * @param[in] str String
 * @errval NULL
 */
TInstant *
tnpointinst_in(const char *str)
{
  return (TInstant *) temporal_in_subtype(tnpoint_in(str), TINSTANT);
}

/**
 * @ingroup meos_internal_npoint_inout
 * @brief Return a temporal network point sequence from its Well-Known Text 
 * (WKT) representation
 * @param[in] str String
 * @param[in] interp Interpolation
 * @errval NULL
 */
TSequence *
tnpointseq_in(const char *str, interpType interp UNUSED)
{
  return (TSequence *) temporal_in_subtype(tnpoint_in(str), TSEQUENCE);
}

/**
 * @ingroup meos_internal_npoint_inout
 * @brief Return a temporal network point sequence set from its Well-Known
 * Text (WKT) representation
 * @param[in] str String
 * @errval NULL
 */
TSequenceSet *
tnpointseqset_in(const char *str)
{
  return (TSequenceSet *) temporal_in_subtype(tnpoint_in(str), TSEQUENCESET);
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_constructor
 * @brief Return a temporal network point instant from a network point and a
 * timestamptz
 * @param[in] np Network point
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
tnpointinst_make(const Npoint *np, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(np, NULL);
  return tinstant_make(PointerGetDatum(np), T_TNPOINT, t);
}

/**
 * @ingroup meos_npoint_constructor
 * @brief Return a temporal network point from a network point and the time
 * frame of another temporal value
 * @param[in] np Value
 * @param[in] temp Temporal value
 */
Temporal *
tnpoint_from_base_temp(const Npoint *np, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(np, NULL); VALIDATE_NOT_NULL(temp, NULL);
  return temporal_from_base_temp(PointerGetDatum(np), T_TNPOINT, temp);
}

/**
 * @ingroup meos_npoint_constructor
 * @brief Return a temporal network point discrete sequence from a network
 * point and a timestamptz set
 * @param[in] np Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
tnpointseq_from_base_tstzset(const Npoint *np, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(np, NULL); VALIDATE_TSTZSET(s, NULL);
  return tsequence_from_base_tstzset(PointerGetDatum(np), T_TNPOINT, s);
}

/**
 * @ingroup meos_npoint_constructor
 * @brief Return a temporal network point sequence from a network point and a
 * timestamptz span
 * @param[in] np Value
 * @param[in] s Span
 * @param[in] interp Interpolation
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
tnpointseq_from_base_tstzspan(const Npoint *np, const Span *s,
  interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(np, NULL); VALIDATE_TSTZSPAN(s, NULL);
  return tsequence_from_base_tstzspan(PointerGetDatum(np), T_TNPOINT, s,
    interp);
}

/**
 * @ingroup meos_npoint_constructor
 * @brief Return a temporal network point sequence set from a network point and
 * a timestamptz span set
 * @param[in] np Value
 * @param[in] ss Span set
 * @param[in] interp Interpolation
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
tnpointseqset_from_base_tstzspanset(const Npoint *np, const SpanSet *ss,
  interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(np, NULL); VALIDATE_TSTZSPANSET(ss, NULL);
  return tsequenceset_from_base_tstzspanset(PointerGetDatum(np), T_TNPOINT,
    ss, interp);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @brief Convert a temporal network point into a temporal geometry point
 * @details The point of the route #route_point_at gives, the one
 * #npoint_to_geompoint gives
 * @param[in] inst Temporal network point
 * @param[out] bound When not NULL, the bound of construction of the route
 * (#route_line_bound)
 */
TInstant *
tnpointinst_tgeompointinst(const TInstant *inst, double *bound)
{
  assert(inst); assert(inst->temptype == T_TNPOINT);
  const Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
  /* A route that is found is not empty. The line belongs to the ways cache */
  const double *fracs;
  const LWLINE *lwline = route_line_bound(np->rid, bound, &fracs);
  if (! lwline)
    return NULL;
  POINT4D pt;
  route_point_at(lwline->points, ptarray_length_2d(lwline->points), fracs,
    np->pos, &pt);
  return tpointinst_make_coords(pt.x, pt.y, 0.0, false, false, lwline->srid,
    inst->t);
}

/**
 * @brief Return a temporal geometry point instant located at a point of a
 * route
 * @details The instant a point of a route makes, as
 * #tnpointinst_tgeompointinst makes it for a network point, made from its
 * coordinates by #tpointinst_make_coords. A route is a planar line with
 * finite coordinates, as #ensure_valid_route tests when the network is read,
 * and a point of it at a fraction of its length has two finite coordinates.
 * The point expands the spatial box of the points of the conversion as
 * #tgeoinstarr_set_stbox reads it from them, and starts it when the box has
 * no spatial extent yet. The instant is written in a slot of the block of
 * the instants of the conversion by #tpointinst_coords_set, the first one
 * whole and the others with the header of the first, as
 * #tpointseq_make_coords writes its points
 * @param[out] inst Instant, of #tpointinst_coords_size bytes
 * @param[in] model First instant of the conversion, NULL for the first one
 * @param[in] srid SRID of the route
 * @param[in] pt Point
 * @param[in] t Timestamp
 * @param[inout] box Spatial box of the points
 */
static TInstant *
route_point_tinstant(TInstant *inst, const TInstant *model, int32_t srid,
  const POINT4D *pt, TimestampTz t, STBox *box)
{
  if (! MEOS_FLAGS_GET_X(box->flags))
    stbox_set(true, false, false, srid, pt->x, pt->x, pt->y, pt->y, 0.0, 0.0,
      NULL, box);
  else
  {
    box->xmin = Min(box->xmin, pt->x); box->xmax = Max(box->xmax, pt->x);
    box->ymin = Min(box->ymin, pt->y); box->ymax = Max(box->ymax, pt->y);
  }
  tpointinst_coords_set(inst, model, pt->x, pt->y, 0.0, false, false, srid,
    t);
  return inst;
}

/**
 * @brief Set the box of a temporal geometry point sequence converted from a
 * temporal network point, given the spatial box of its points
 * @details The box #tinstarr_set_bbox computes from the instants, the
 * spatial box of their points and the period from the first instant to the
 * last, written in the sequence whose instants were written in place
 * (#tsequence_append_slot)
 * @param[in,out] seq Sequence
 * @param[in] lower_inc,upper_inc True if the respective bound is inclusive
 * @param[in] interp Interpolation
 * @param[in,out] box Spatial box of the points, completed with the period
 */
static void
route_points_set_stbox(TSequence *seq, bool lower_inc, bool upper_inc,
  interpType interp, STBox *box)
{
  span_set(TimestampTzGetDatum(TSEQUENCE_INST_N(seq, 0)->t),
    TimestampTzGetDatum(TSEQUENCE_INST_N(seq, seq->count - 1)->t), lower_inc,
    upper_inc, T_TIMESTAMPTZ, T_TSTZSPAN, &box->period);
  MEOS_FLAGS_SET_T(box->flags, true);
#ifndef NDEBUG
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    instants[i] = (TInstant *) TSEQUENCE_INST_N(seq, i);
  STBox box1;
  tinstarr_set_bbox(instants, seq->count, lower_inc, upper_inc, interp,
    &box1);
  assert(stbox_eq(box, &box1));
  pfree(instants);
#else
  (void) interp;
#endif /* NDEBUG */
  memcpy(TSEQUENCE_BBOX_PTR(seq), box, sizeof(STBox));
  return;
}

/**
 * @brief Return in the last argument the point of a route at a fraction of
 * its length
 * @details The point `lwline_interpolate_points` returns for one fraction,
 * computed by the same expressions in the same order, given the length of
 * the route instead of measuring it again, and written in place instead of
 * in a new point array. A route is a planar line, as #ensure_valid_route
 * tests when the network is read, so its points are read as the 2D points
 * they are, and the point has the Z and M of zero `getPoint4d_p` gives a
 * planar point and `interpolate_point4d` gives two of them. Given the
 * fractions of the segments of the route (#route_segment_fractions), the
 * segment holding the fraction is found among them by bisection, as
 * #tcontseq_find_timestamptz finds the segment of a sequence holding a
 * timestamp, instead of measuring the segments before it
 * @param[in] pa Points of the route, not empty
 * @param[in] length Length of the route, `ptarray_length_2d` of the points
 * @param[in] fracs Fractions of the segments of the route @nullable
 * @param[in] fraction Fraction of the length
 * @param[out] pt Point
 */
void
route_point_at(const POINTARRAY *pa, double length, const double *fracs,
  double fraction, POINT4D *pt)
{
  assert(! FLAGS_GET_Z(pa->flags)); assert(! FLAGS_GET_M(pa->flags));
  pt->z = pt->m = 0.0;
  const POINT2D *p1 = getPoint2d_cp(pa, 0);
  if (fraction == 0.0)
  {
    pt->x = p1->x; pt->y = p1->y;
    return;
  }
  const POINT2D *last = getPoint2d_cp(pa, pa->npoints - 1);
  if (fraction == 1.0)
  {
    pt->x = last->x; pt->y = last->y;
    return;
  }
  if (fracs)
  {
    /* The first segment whose end, the start of the next one, is beyond the
     * fraction; the starts never decrease */
    const double *starts = fracs, *segments = fracs + pa->npoints;
    uint32_t lo = 1, hi = pa->npoints;
    while (lo < hi)
    {
      uint32_t mid = lo + (hi - lo) / 2;
      if (fraction < starts[mid])
        hi = mid;
      else
        lo = mid + 1;
    }
    /* The last point of the route, which rounding can leave a fraction
     * short of 1 reaching */
    if (lo == pa->npoints)
    {
      pt->x = last->x; pt->y = last->y;
      return;
    }
    uint32_t i = lo - 1;
    p1 = getPoint2d_cp(pa, i);
    const POINT2D *p2 = getPoint2d_cp(pa, i + 1);
    /* The expressions of `interpolate_point4d` */
    double f = (fraction - starts[i]) / segments[i];
    assert(f >= 0 && f <= 1);
    pt->x = p1->x + ((p2->x - p1->x) * f);
    pt->y = p1->y + ((p2->y - p1->y) * f);
    return;
  }
  double consumed = 0.0;
  for (uint32_t i = 0; i < pa->npoints - 1; i++)
  {
    const POINT2D *p2 = getPoint2d_cp(pa, i + 1);
    double segment = distance2d_pt_pt(p1, p2) / length;
    if (fraction < consumed + segment)
    {
      /* The expressions of `interpolate_point4d` */
      double f = (fraction - consumed) / segment;
      assert(f >= 0 && f <= 1);
      pt->x = p1->x + ((p2->x - p1->x) * f);
      pt->y = p1->y + ((p2->y - p1->y) * f);
      return;
    }
    consumed += segment;
    p1 = p2;
  }
  /* The last point of the route, which rounding can leave a fraction short
   * of 1 reaching */
  pt->x = last->x; pt->y = last->y;
  return;
}

/**
 * @brief Return the fractions of the segments of a route
 * @details The fractions #route_point_at computes as it walks the route,
 * by the same expressions in the same order, so that it reads them instead:
 * the fraction of the length at the start of each point of the route,
 * the first one zero, followed by the fraction of the length of each
 * segment. Their order never decreases, which #route_point_at reads by
 * bisection, and #route_vertex_positions gives the positions of the
 * interior vertices by another expression
 * @param[in] pa Points of the route, not empty
 * @return Array of `2 * npoints - 1` fractions, NULL when the route has no
 * segment or no length
 */
double *
route_segment_fractions(const POINTARRAY *pa)
{
  assert(pa); assert(pa->npoints > 0);
  double length = ptarray_length_2d(pa);
  if (pa->npoints < 2 || length <= 0.0)
    return NULL;
  double *result = palloc(sizeof(double) * (2 * pa->npoints - 1));
  double *starts = result, *segments = result + pa->npoints;
  double consumed = 0.0;
  const POINT2D *p1 = getPoint2d_cp(pa, 0);
  starts[0] = 0.0;
  for (uint32_t i = 0; i < pa->npoints - 1; i++)
  {
    const POINT2D *p2 = getPoint2d_cp(pa, i + 1);
    double segment = distance2d_pt_pt(p1, p2) / length;
    segments[i] = segment;
    consumed += segment;
    starts[i + 1] = consumed;
    p1 = p2;
  }
  return result;
}

/**
 * @brief Return the positions of the interior vertices of a route
 * @details The position of a vertex is its distance along the route over the
 * length of the route, the measure with which `lwline_interpolate_points`
 * locates a position. #tnpointseq_tgeompointseq_cont reads the vertices a
 * linear segment passes from these positions, and the box of a linear
 * temporal network point computes the same positions as it walks the route
 * @param[in] pa Points of the route
 * @param[out] count Number of positions
 * @return NULL when the route has no interior vertex or no length
 */
double *
route_vertex_positions(const POINTARRAY *pa, int *count)
{
  assert(pa); assert(count);
  *count = 0;
  double length = ptarray_length_2d(pa);
  if (pa->npoints <= 2 || length <= 0.0)
    return NULL;
  double *result = palloc(sizeof(double) * (pa->npoints - 2));
  double cum = 0.0;
  for (uint32_t k = 1; k < pa->npoints - 1; k++)
  {
    const POINT2D *p1 = getPoint2d_cp(pa, k - 1);
    const POINT2D *p2 = getPoint2d_cp(pa, k);
    cum += hypot(p2->x - p1->x, p2->y - p1->y);
    result[(*count)++] = cum / length;
  }
  return result;
}

/**
 * @brief Convert a temporal network point into a temporal geometry point
 * @details Each instant is located on its route by #route_point_at, the
 * point #tnpointinst_tgeompointinst gives, and a route is read once for the
 * instants on it that follow one another, since the instants of a discrete
 * sequence may be on different routes
 * @param[in] seq Temporal network point
 * @param[out] bound When not NULL, the largest bound of construction of the
 * routes (#route_line_bound), at least its value on entry
 */
TSequence *
tnpointseq_tgeompointseq_disc(const TSequence *seq, double *bound)
{
  assert(seq); assert(seq->temptype == T_TNPOINT);
  /* The first instant is written on the stack and the sequence is made from
   * it with room for all the instants, which are written in place after it
   * (#tsequence_append_slot) */
  size_t size = tpointinst_coords_size(false);
  double first[8];
  assert(size <= sizeof(first));
  TSequence *result = NULL;
  const TInstant *model = NULL;
  int64 rid = -1;
  int32_t srid = SRID_UNKNOWN;
  const LWLINE *lwline = NULL;
  double length = 0.0;
  const double *fracs = NULL;
  STBox box;
  box.flags = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    const Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
    if (! lwline || np->rid != rid)
    {
      /* A route that is found is not empty. The line belongs to the ways
       * cache, which keeps the route used last while the next one is read */
      double b;
      lwline = route_line_bound(np->rid, &b, &fracs);
      if (! lwline)
      {
        if (result)
          pfree(result);
        return NULL;
      }
      if (bound)
        *bound = Max(*bound, b);
      rid = np->rid;
      srid = lwline->srid;
      length = ptarray_length_2d(lwline->points);
    }
    POINT4D pt;
    route_point_at(lwline->points, length, fracs, np->pos, &pt);
    if (i == 0)
    {
      TInstant *inst1 = route_point_tinstant((TInstant *) first, NULL, srid,
        &pt, inst->t, &box);
      /* The box of the first point, which the box of the sequence replaces
       * once its points are written */
      span_set(TimestampTzGetDatum(inst->t), TimestampTzGetDatum(inst->t),
        true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &box.period);
      MEOS_FLAGS_SET_T(box.flags, true);
      result = tsequence_make_exp1(&inst1, 1, seq->count, true, true,
        DISCRETE, NORMALIZE_NO, &box);
      model = TSEQUENCE_INST_N(result, 0);
    }
    else
    {
      TInstant *slot = tsequence_append_slot(result, size);
      assert(slot);
      route_point_tinstant(slot, model, srid, &pt, inst->t, &box);
    }
  }
  /* The instants are points of routes at the increasing timestamps of the
   * sequence, and every route is a planar line in the SRID of the network,
   * which #ensure_valid_route tests when the network is read, so the
   * sequence is valid by construction and is built without testing them
   * again, with the box of the points it made */
  assert(result->count == seq->count);
#ifndef NDEBUG
  for (int i = 1; i < result->count; i++)
    assert(TSEQUENCE_INST_N(result, i - 1)->t < TSEQUENCE_INST_N(result, i)->t);
#endif /* NDEBUG */
  route_points_set_stbox(result, true, true, DISCRETE, &box);
  return result;
}

/**
 * @brief Convert a temporal network point into a temporal geometry point
 * @details A linear segment travels its route between the positions of its
 * instants, so each vertex of the route that a segment passes is an instant
 * of the result, located at the vertex and dated where the position of the
 * segment crosses that of the vertex (#tfloatsegm_crossing)
 * @param[in] seq Temporal network point
 * @param[out] bound When not NULL, the largest bound of construction of the
 * route (#route_line_bound), at least its value on entry
 */
TSequence *
tnpointseq_tgeompointseq_cont(const TSequence *seq, double *bound)
{
  assert(seq); assert(seq->temptype == T_TNPOINT);
  const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
  const Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
  /* A route that is found is not empty. The line belongs to the ways cache */
  double b;
  const double *segfracs;
  const LWLINE *lwline = route_line_bound(np->rid, &b, &segfracs);
  if (! lwline)
    return NULL;
  if (bound)
    *bound = Max(*bound, b);
  int32_t srid = lwline->srid;
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);

  /* Positions of the interior vertices of the route, which a linear segment
   * passes and a step segment does not */
  const POINTARRAY *pa = lwline->points;
  double length = ptarray_length_2d(pa);
  int nfracs = 0;
  double *fracs = (interp == LINEAR) ?
    route_vertex_positions(pa, &nfracs) : NULL;

  /* Bound of the number of instants of the result */
  int count = seq->count;
  for (int i = 1; nfracs > 0 && i < seq->count; i++)
  {
    double pos1 = DatumGetNpointP(tinstant_value_p(
      TSEQUENCE_INST_N(seq, i - 1)))->pos;
    double pos2 = DatumGetNpointP(tinstant_value_p(
      TSEQUENCE_INST_N(seq, i)))->pos;
    for (int k = 0; k < nfracs; k++)
      if (fracs[k] > Min(pos1, pos2) && fracs[k] < Max(pos1, pos2))
        count++;
  }

  /* The first instant is written on the stack and the sequence is made from
   * it with room for the bound of its instants, which are written in place
   * after it (#tsequence_append_slot); a vertex not representable at
   * microsecond resolution leaves its room unused */
  size_t size = tpointinst_coords_size(false);
  double first[8];
  assert(size <= sizeof(first));
  TSequence *result = NULL;
  const TInstant *model = NULL;
  TimestampTz last = 0;
  STBox box;
  box.flags = 0;
  for (int i = 0; i < seq->count; i++)
  {
    inst = TSEQUENCE_INST_N(seq, i);
    np = DatumGetNpointP(tinstant_value_p(inst));
    if (i > 0 && nfracs > 0)
    {
      /* The vertices the segment ending at this instant passes, in the order
       * it travels them */
      const TInstant *prev = TSEQUENCE_INST_N(seq, i - 1);
      const Npoint *np1 = DatumGetNpointP(tinstant_value_p(prev));
      TimestampTz lower = prev->t;
      bool forward = np1->pos < np->pos;
      for (int j = 0; j < nfracs; j++)
      {
        int k = forward ? j : nfracs - 1 - j;
        if (fracs[k] <= Min(np1->pos, np->pos) ||
            fracs[k] >= Max(np1->pos, np->pos))
          continue;
        /* The instant dating the passage of the vertex, strictly inside
         * the segment */
        TimestampTz t;
        if (! tfloatsegm_crossing(np1->pos, np->pos, fracs[k], lower,
            inst->t, &t))
          continue;
        /* A vertex dated at an instant already in the result is not
         * representable at microsecond resolution */
        if (t <= last || t >= inst->t)
          continue;
        TInstant *slot = tsequence_append_slot(result, size);
        assert(slot);
        route_point_tinstant(slot, model, srid, getPoint4d_cp(pa, k + 1), t,
          &box);
        last = t;
      }
    }
    POINT4D pt;
    route_point_at(pa, length, segfracs, np->pos, &pt);
    if (i == 0)
    {
      TInstant *inst1 = route_point_tinstant((TInstant *) first, NULL, srid,
        &pt, inst->t, &box);
      /* The box of the first point, which the box of the sequence replaces
       * once its points are written */
      span_set(TimestampTzGetDatum(inst->t), TimestampTzGetDatum(inst->t),
        true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &box.period);
      MEOS_FLAGS_SET_T(box.flags, true);
      result = tsequence_make_exp1(&inst1, 1, count, seq->period.lower_inc,
        seq->period.upper_inc, interp, NORMALIZE_NO, &box);
      model = TSEQUENCE_INST_N(result, 0);
    }
    else
    {
      TInstant *slot = tsequence_append_slot(result, size);
      assert(slot);
      route_point_tinstant(slot, model, srid, &pt, inst->t, &box);
    }
    last = inst->t;
  }

  if (fracs)
    pfree(fracs);
  /* The instants are points of one route at increasing timestamps, the
   * instants of the sequence and the vertices dated strictly between them,
   * and the route is a planar line in the SRID of the network, which
   * #ensure_valid_route tests when the network is read, so the sequence is
   * valid by construction and is built without testing them again, with the
   * box of the points it made */
  assert(result->count > 0 && result->count <= count);
#ifndef NDEBUG
  for (int i = 1; i < result->count; i++)
    assert(TSEQUENCE_INST_N(result, i - 1)->t < TSEQUENCE_INST_N(result, i)->t);
#endif /* NDEBUG */
  route_points_set_stbox(result, seq->period.lower_inc,
    seq->period.upper_inc, interp, &box);
  return result;
}

/**
 * @brief Convert a temporal network point into a temporal geometry point
 * @param[in] ss Temporal network point
 * @param[out] bound When not NULL, the largest bound of construction of the
 * routes (#route_line_bound), at least its value on entry
 */
TSequenceSet *
tnpointseqset_tgeompointseqset(const TSequenceSet *ss, double *bound)
{
  assert(ss); assert(ss->temptype == T_TNPOINT);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    sequences[i] = tnpointseq_tgeompointseq_cont(TSEQUENCESET_SEQ_N(ss, i),
      bound);
    if (! sequences[i])
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
  }
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE_NO);
}

/**
 * @ingroup meos_npoint_conversion
 * @brief Convert a temporal network point into a temporal geometry point
 * @param[in] temp Temporal point
 * @csqlfn #Tnpoint_to_tgeompoint()
 */
Temporal *
tnpoint_to_tgeompoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);
  return tnpoint_tgeompoint_bound(temp, NULL);
}

/**
 * @brief Convert a temporal network point into a temporal geometry point,
 * as #tnpoint_to_tgeompoint converts it, and return in the last argument,
 * when it is not NULL, the largest bound of construction of the routes it
 * reads (#route_line_bound)
 * @param[in] temp Temporal network point
 * @param[out] bound Bound of construction
 */
Temporal *
tnpoint_tgeompoint_bound(const Temporal *temp, double *bound)
{
  assert(temp); assert(temp->temptype == T_TNPOINT);
  if (bound)
    *bound = 0.0;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tnpointinst_tgeompointinst((TInstant *) temp,
        bound);
    case TSEQUENCE:
      return MEOS_FLAGS_DISCRETE_INTERP(temp->flags) ?
        (Temporal *) tnpointseq_tgeompointseq_disc((TSequence *) temp,
          bound) :
        (Temporal *) tnpointseq_tgeompointseq_cont((TSequence *) temp,
          bound);
    default: /* TSEQUENCESET */
      return (Temporal *) tnpointseqset_tgeompointseqset((TSequenceSet *) temp,
        bound);
  }
}

/**
 * @ingroup meos_npoint_conversion
 * @brief Convert a temporal network point into a temporal geography point
 * @details The value converts through #tnpoint_to_tgeompoint and #tgeompoint_to_tgeogpoint, as every spatial type
 * does
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Tnpoint_to_tgeogpoint()
 */
Temporal *
tnpoint_to_tgeogpoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);
  Temporal *value = tnpoint_to_tgeompoint(temp);
  if (! value)
    return NULL;
  Temporal *result = tgeompoint_to_tgeogpoint(value);
  pfree(value);
  return result;
}

/*****************************************************************************/

/**
 * @brief Convert a temporal geometry point into a temporal network point
 */
TInstant *
tgeompointinst_tnpointinst(const TInstant *inst)
{
  assert(inst); assert(inst->temptype == T_TGEOMPOINT);
  const GSERIALIZED *gs = DatumGetGserializedP(tinstant_value_p(inst));
  Npoint *np = geompoint_route_npoint(gs, 0.0, true);
  if (np == NULL)
    return NULL;
  return tinstant_make_free(PointerGetDatum(np), T_TNPOINT, inst->t);
}

/**
 * @brief Convert a temporal geometry point into a temporal network point
 */
TSequence *
tgeompointseq_tnpointseq(const TSequence *seq)
{
  assert(seq); assert(seq->temptype == T_TGEOMPOINT);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    TInstant *inst = tgeompointinst_tnpointinst(TSEQUENCE_INST_N(seq, i));
    if (inst == NULL)
    {
      pfree_array((void **) instants, i);
      return NULL;
    }
    instants[i] = inst;
  }
  return tsequence_make_free(instants, seq->count, seq->period.lower_inc,
    seq->period.upper_inc, MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE);
}

/**
 * @brief Convert a temporal geometry point into a temporal network point
 */
TSequenceSet *
tgeompointseqset_tnpointseqset(const TSequenceSet *ss)
{
  assert(ss); assert(ss->temptype == T_TGEOMPOINT);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    TSequence *seq = tgeompointseq_tnpointseq(TSEQUENCESET_SEQ_N(ss, i));
    if (seq == NULL)
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
    sequences[i] = seq;
  }
  return tsequenceset_make_free(sequences, ss->count, true);
}

/**
 * @ingroup meos_npoint_conversion
 * @brief Convert a temporal geometry point into a temporal network point
 * @param[in] temp Temporal point
 * @csqlfn #Tgeompoint_to_tnpoint()
 */
Temporal *
tgeompoint_to_tnpoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEOMPOINT(temp, NULL);

  int32_t srid_tpoint = tspatial_srid(temp);
  int32_t srid_ways = get_srid_ways();
  if (! ensure_same_srid(srid_tpoint, srid_ways))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tgeompointinst_tnpointinst((TInstant *) temp);
    case TSEQUENCE:
      return (Temporal *) tgeompointseq_tnpointseq((TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) tgeompointseqset_tnpointseqset((TSequenceSet *) temp);
  }
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_npoint_accessor
 * @brief Return a copy of the start value of a temporal network point
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_start_value()
 */
Npoint *
tnpoint_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);
  return DatumGetNpointP(temporal_start_value(temp));
}

/**
 * @ingroup meos_npoint_accessor
 * @brief Return a copy of the end value of a temporal network point
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_end_value()
 */
Npoint *
tnpoint_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);
  return DatumGetNpointP(temporal_end_value(temp));
}

/**
 * @ingroup meos_npoint_accessor
 * @brief Return a copy of the n-th value of a temporal network point
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
tnpoint_value_n(const Temporal *temp, int n, Npoint **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetNpointP(dresult);
  return true;
}

/**
 * @ingroup meos_npoint_accessor
 * @brief Return the array of copies of base values of a temporal network point
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
Npoint **
tnpoint_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  Npoint **result = palloc(sizeof(Npoint *) * *count);
  for (int i = 0; i < *count; i++)
  {
    const Npoint *np = DatumGetNpointP(datumarr[i]);
    result[i] = npoint_make(np->rid, np->pos);
  }
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_npoint_transf
 * @brief Return the distinct values of a temporal network point, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
tnpoint_unnest(const Temporal *temp, Npoint ***values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  Npoint **vals = palloc(sizeof(Npoint *) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetNpointP(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/**
 * @ingroup meos_npoint_accessor
 * @brief Return the value of a temporal network point at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] value Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tnpoint_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  Npoint **value)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(value, false); VALIDATE_TNPOINT(temp, false);
  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *value = DatumGetNpointP(res);
  return true;
}

/**
 * @brief Return the network segments covered by the temporal network point
 */
Nsegment **
tnpointinst_positions(const TInstant *inst)
{
  Nsegment **result = palloc(sizeof(Nsegment *));
  Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
  result[0] = nsegment_make(np->rid, np->pos, np->pos);
  return result;
}

/**
 * @brief Return the network segments covered by the temporal network point
 * @note The function is used for both discrete and step interpolation
 */
Nsegment **
tnpointseq_step_positions(const TSequence *seq, int *count)
{
  int count1;
  /* The following function removes duplicate values */
  Datum *values = tsequence_values_p(seq, &count1);
  Nsegment **result = palloc(sizeof(Nsegment *) * count1);
  for (int i = 0; i < count1; i++)
  {
    Npoint *np = DatumGetNpointP(values[i]);
    result[i] = nsegment_make(np->rid, np->pos, np->pos);
  }
  pfree(values);
  *count = count1;
  return result;
}

/**
 * @brief Return the network segments covered by the temporal network point
 */
Nsegment *
tnpointseq_linear_positions(const TSequence *seq)
{
  Npoint *np = DatumGetNpointP(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)));
  int64 rid = np->rid;
  double minPos, maxPos;
  minPos = maxPos = np->pos;
  for (int i = 1; i < seq->count; i++)
  {
    np = DatumGetNpointP(tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
    minPos = Min(minPos, np->pos);
    maxPos = Max(maxPos, np->pos);
  }
  return nsegment_make(rid, minPos, maxPos);
}

/**
 * @brief Return the network segments covered by the temporal network point
 */
Nsegment **
tnpointseq_positions(const TSequence *seq, int *count)
{
  if (! MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    return tnpointseq_step_positions(seq, count);

  Nsegment **result = palloc(sizeof(Nsegment *));
  result[0] = tnpointseq_linear_positions(seq);
  *count = 1;
  return result;
}

/**
 * @brief Return the network segments covered by the temporal network point
 */
Nsegment **
tnpointseqset_linear_positions(const TSequenceSet *ss, int *count)
{
  Nsegment **segments = palloc(sizeof(Nsegment *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    segments[i] = tnpointseq_linear_positions(TSEQUENCESET_SEQ_N(ss, i));
  Nsegment **result = segments;
  int count1 = ss->count;
  if (count1 > 1)
  {
    result = nsegmentarr_normalize(segments, &count1);
    pfree(segments);
  }
  *count = count1;
  return result;
}

/**
 * @brief Return the network segments covered by the temporal network point
 */
Nsegment **
tnpointseqset_step_positions(const TSequenceSet *ss, int *count)
{
  /* The following function removes duplicate values */
  int newcount;
  Datum *values = tsequenceset_values_p(ss, &newcount);
  Nsegment **result = palloc(sizeof(Nsegment *) * newcount);
  for (int i = 0; i < newcount; i++)
  {
    const Npoint *np = DatumGetNpointP(values[i]);
    result[i] = nsegment_make(np->rid, np->pos, np->pos);
  }
  pfree(values);
  *count = newcount;
  return result;
}

/**
 * @brief Return the network segments covered by the temporal network point
 */
Nsegment **
tnpointseqset_positions(const TSequenceSet *ss, int *count)
{
  return (MEOS_FLAGS_LINEAR_INTERP(ss->flags)) ?
    tnpointseqset_linear_positions(ss, count) :
    tnpointseqset_step_positions(ss, count);
}

/**
 * @ingroup meos_npoint_accessor
 * @brief Return the network segments covered by the temporal network point
 * @param[in] temp Temporal value
 * @param[out] count Number of elements in the output array
 * @csqlfn #Tnpoint_positions()
 */
Nsegment **
tnpoint_positions(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      *count = 1;
      return tnpointinst_positions((TInstant *) temp);
    case TSEQUENCE:
      return tnpointseq_positions((TSequence *) temp, count);
    default: /* TSEQUENCESET */
      return tnpointseqset_positions((TSequenceSet *) temp, count);
  }
}

/*****************************************************************************/

/**
 * @brief Return the route of the temporal network point
 */
int64
tnpointinst_route(const TInstant *inst)
{
  const Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
  return np->rid;
}

/**
 * @ingroup meos_npoint_accessor
 * @brief Return the single route of a temporal network point
 * @errval INT64_MAX
 * @csqlfn #Tnpoint_route()
 */
int64
tnpoint_route(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, INT64_MAX);
  if (temp->subtype != TINSTANT && MEOS_FLAGS_DISCRETE_INTERP(temp->flags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Input must be a temporal instant or a temporal sequence with continuous interpolation");
    return INT64_MAX;
  }
  const TInstant *inst = (temp->subtype == TINSTANT) ?
    (const TInstant *) temp : TSEQUENCE_INST_N((const TSequence *) temp, 0);
  const Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
  return np->rid;
}

/**
 * @brief Return the routes of a temporal network point
 */
Set *
tnpointinst_routes(const TInstant *inst)
{
  Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
  Datum value = Int64GetDatum(np->rid);
  return set_make_exp(&value, 1, 1, T_INT8, ORDER_NO);
}

/**
 * @brief Return the routes of a temporal network point
 */
Set *
tnpointseq_disc_routes(const TSequence *seq)
{
  Datum *values = palloc(sizeof(Datum) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    const Npoint *np = DatumGetNpointP(tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
    values[i] = Int64GetDatum(np->rid);
  }
  datumarr_sort(values, seq->count, T_INT8);
  int count = datumarr_remove_duplicates(values, seq->count, T_INT8);
  return set_make_free(values, count, T_INT8, ORDER_NO);
}

/**
 * @brief Return the routes of a temporal network point
 */
Set *
tnpointseq_cont_routes(const TSequence *seq)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);
  const Npoint *np = DatumGetNpointP(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)));
  Datum value = Int64GetDatum(np->rid);
  return set_make_exp(&value, 1, 1, T_INT8, ORDER_NO);
}

/**
 * @brief Return the routes of a temporal network point
 */
Set *
tnpointseqset_routes(const TSequenceSet *ss)
{
  Datum *values = palloc(sizeof(int64) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, i), 0);
    const Npoint *np = DatumGetNpointP(tinstant_value_p(inst));
    values[i] = np->rid;
  }
  datumarr_sort(values, ss->count, T_INT8);
  int count = datumarr_remove_duplicates(values, ss->count, T_INT8);
  return set_make_free(values, count, T_INT8, ORDER_NO);
}

/**
 * @ingroup meos_npoint_accessor
 * @brief Return the array of routes of a temporal network point
 * @csqlfn #Tnpoint_routes()
 */
Set *
tnpoint_routes(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tnpointinst_routes((TInstant *) temp);
    case TSEQUENCE:
      return MEOS_FLAGS_DISCRETE_INTERP(temp->flags) ?
        tnpointseq_disc_routes((TSequence *) temp) :
        tnpointseq_cont_routes((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tnpointseqset_routes((TSequenceSet *) temp);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_npoint_set_accessor
 * @brief Return the routes of a network point set
 * @param[in] s Set
 * @csqlfn #Npointset_routes()
 */
Set *
npointset_routes(const Set *s)
{
  VALIDATE_NPOINTSET(s, NULL);
  Datum *values = palloc(sizeof(Datum) * s->count);
  for (int i = 0; i < s->count; i++)
  {
    const Npoint *np = DatumGetNpointP(SET_VAL_N(s, i));
    values[i] = Int64GetDatum(np->rid);
  }
  datumarr_sort(values, s->count, T_INT8);
  int count = datumarr_remove_duplicates(values, s->count, T_INT8);
  return set_make_free(values, count, T_INT8, ORDER_NO);
}

/*****************************************************************************
 * Restriction functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_npoint_restrict
 * @brief Restrict a temporal network point to (the complement of) a network point
 * @param[in] temp Temporal network point
 * @param[in] np Network point
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note This function does a bounding box test for the temporal types
 * different from instant. The singleton tests are done in the functions for
 * the specific temporal types.
 */
Temporal *
tnpoint_restrict_npoint(const Temporal *temp, const Npoint *np, bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL); VALIDATE_NOT_NULL(np, NULL);
  if (! ensure_valid_tnpoint_npoint(temp, np))
    return NULL;
  /* If the temporal network point does not contain the RID of the network point */
  if (! common_rid_tnpoint_npoint(temp, np))
    return atfunc ? NULL : temporal_copy(temp);

  return temporal_restrict_value(temp, PointerGetDatum(np), atfunc);
}

/**
 * @ingroup meos_npoint_restrict
 * @brief Restrict a temporal network point to a network point
 * @param[in] temp Temporal network point
 * @param[in] np Network point
 * @csqlfn #Tnpoint_at_npoint()
 */
Temporal *
tnpoint_at_npoint(const Temporal *temp, const Npoint *np)
{
  return tnpoint_restrict_npoint(temp, np, REST_AT);
}

/**
 * @ingroup meos_npoint_restrict
 * @brief Restrict a temporal network point to the complement of a network point
 * @param[in] temp Temporal network point
 * @param[in] np Network point
 * @csqlfn #Tnpoint_minus_npoint()
 */
Temporal *
tnpoint_minus_npoint(const Temporal *temp, const Npoint *np)
{
  return tnpoint_restrict_npoint(temp, np, REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_npoint_restrict
 * @brief Restrict a temporal network point to (the complement of) a set of
 * network points
 * @param[in] temp Temporal network point
 * @param[in] s Set of network points
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tnpoint_restrict_npointset(const Temporal *temp, const Set *s, bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNPOINT(temp, NULL); VALIDATE_NPOINTSET(s, NULL); 
  if (! ensure_valid_tnpoint_npointset(temp, s))
    return NULL;
  /* If the temporal network point and the set do not have a common RID */
  if (! common_rid_tnpoint_npointset(temp, s))
    return atfunc ? NULL : temporal_copy(temp);
  return temporal_restrict_values(temp, s, atfunc);
}

/**
 * @ingroup meos_npoint_restrict
 * @brief Restrict a temporal network point to a set of network points
 * @param[in] temp Temporal network point
 * @param[in] s Set of network points
 * @csqlfn #Tnpoint_at_npointset()
 */
Temporal *
tnpoint_at_npointset(const Temporal *temp, const Set *s)
{
  return tnpoint_restrict_npointset(temp, s, REST_AT);
}

/**
 * @ingroup meos_npoint_restrict
 * @brief Restrict a temporal network point to the complement of a set of
 * network points
 * @param[in] temp Temporal network point
 * @param[in] s Set of network points
 * @csqlfn #Tnpoint_minus_npointset()
 */
Temporal *
tnpoint_minus_npointset(const Temporal *temp, const Set *s)
{
  return tnpoint_restrict_npointset(temp, s, REST_MINUS);
}

/*****************************************************************************/

