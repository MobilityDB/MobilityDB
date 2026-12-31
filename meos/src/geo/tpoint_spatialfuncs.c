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
 * @brief Spatial functions for temporal points
 */

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/float.h>
#include <varatt.h>
/* PostGIS */
#include <liblwgeom.h>
#include <liblwgeom_internal.h>
#include <lwgeodetic.h>
#include <geodesic.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/lifting.h"
#include "temporal/span.h"
#include "temporal/temporal_compops.h"
#include "temporal/tnumber_mathfuncs.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"
#include "geo/stbox.h"
#include "geo/tgeo.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_spatialfuncs.h"
#if CBUFFER
  #include "cbuffer/cbuffer.h"
#endif
#if NPOINT
  #include "npoint/tnpoint.h"
  #include "npoint/tnpoint_spatialfuncs.h"
#endif
#if POSE
  #include "pose/pose.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/*****************************************************************************
 * Validity functions
 *****************************************************************************/


/**
 * @brief Ensure the validity of two temporal points
 */
bool
ensure_valid_tpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  VALIDATE_TPOINT(temp, false); VALIDATE_NOT_NULL(gs, false);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)) ||
      ! ensure_same_geodetic_tspatial_geo(temp, gs))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of two temporal points
 */
bool
ensure_valid_tpoint_tpoint(const Temporal *temp1, const Temporal *temp2)
{
  VALIDATE_TPOINT(temp1, false); VALIDATE_TPOINT(temp2, false);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
      ! ensure_same_geodetic(temp1->flags, temp2->flags))
    return false;
  return true;
}

/*****************************************************************************
 * Functions for extracting coordinates
 *****************************************************************************/

/**
 * @brief Get the X coordinates of a temporal point
 */
static Datum
point_get_x(Datum point)
{
  POINT4D p;
  datum_point4d(point, &p);
  return Float8GetDatum(p.x);
}

/**
 * @brief Get the Y coordinates of a temporal point
 */
static Datum
point_get_y(Datum point)
{
  POINT4D p;
  datum_point4d(point, &p);
  return Float8GetDatum(p.y);
}

/**
 * @brief Get the Z coordinates of a temporal point
 */
static Datum
point_get_z(Datum point)
{
  POINT4D p;
  datum_point4d(point, &p);
  return Float8GetDatum(p.z);
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return one of the coordinates of a temporal point as a temporal float
 * @param[in] temp Temporal point
 * @param[in] coord Coordinate number where 0 = X, 1 = Y, 2 = Z
 */
Temporal *
tpoint_get_coord(const Temporal *temp, int coord)
{
  assert(coord >= 0 && coord <= 2);
  /* Ensure the validity of the arguments */
  if (coord == 2 && ! ensure_has_Z(temp->temptype, temp->flags))
     return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  if (coord == 0)
    lfinfo.func = (varfunc) &point_get_x;
  else if (coord == 1)
    lfinfo.func = (varfunc) &point_get_y;
  else /* coord == 2 */
    lfinfo.func = (varfunc) &point_get_z;
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.restype = T_TFLOAT;
  /* Coordinate projection is affine: linear input -> linear output */
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the X coordinates of a temporal point as a temporal float
 * @param[in] temp Temporal point
 * @csqlfn #Tpoint_get_x()
 */
Temporal *
tpoint_get_x(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);
  return tpoint_get_coord(temp, 0);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the Y coordinates of a temporal point as a temporal float
 * @param[in] temp Temporal point
 * @csqlfn #Tpoint_get_y()
 */
Temporal *
tpoint_get_y(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);
  return tpoint_get_coord(temp, 1);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the Z coordinates of a temporal point as a temporal float
 * @param[in] temp Temporal point
 * @csqlfn #Tpoint_get_z()
 */
Temporal *
tpoint_get_z(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);
  return tpoint_get_coord(temp, 2);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the coordinates and the timestamps of the distinct instants
 * of a temporal point as parallel arrays
 * @details The arrays are those #tpointseq_make_coords takes, so a sequence
 * is made again from the arrays of its instants. The instants of a sequence
 * set follow one another across its sequences, an instant ending one sequence
 * and starting the next being read once.
 * @param[in] temp Temporal point
 * @param[out] ycoords Array of the y coordinates
 * @param[out] zcoords Array of the z coordinates, NULL for a point without Z
 * @param[out] times Array of the timestamps
 * @param[out] count Number of instants
 * @return Array of the x coordinates
 * @errval NULL
 */
double *
tpoint_coords(const Temporal *temp, double **ycoords, double **zcoords,
  TimestampTz **times, int *count)
{
  /* The out parameters are defined even when a later check fails */
  VALIDATE_NOT_NULL(ycoords, NULL); VALIDATE_NOT_NULL(zcoords, NULL);
  VALIDATE_NOT_NULL(times, NULL); VALIDATE_NOT_NULL(count, NULL);
  *ycoords = *zcoords = NULL;
  *times = NULL;
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);

  int ninsts;
  const TInstant **instants = temporal_insts_p(temp, &ninsts);
  bool hasz = MEOS_FLAGS_GET_Z(temp->flags);
  double *xs = palloc(sizeof(double) * ninsts);
  double *ys = palloc(sizeof(double) * ninsts);
  double *zs = hasz ? palloc(sizeof(double) * ninsts) : NULL;
  TimestampTz *ts = palloc(sizeof(TimestampTz) * ninsts);
  for (int i = 0; i < ninsts; i++)
  {
    POINT4D p;
    datum_point4d(tinstant_value_p(instants[i]), &p);
    xs[i] = p.x;
    ys[i] = p.y;
    if (hasz)
      zs[i] = p.z;
    ts[i] = instants[i]->t;
  }
  pfree(instants);
  *ycoords = ys;
  *zcoords = zs;
  *times = ts;
  *count = ninsts;
  return xs;
}

/*****************************************************************************
 * Functions derived from PostGIS to increase floating-point precision
 *****************************************************************************/



/**
 * @brief Return the location of the closest point on a geography segment to a
 * point, as a fraction of the total segment length
 * @details The location is a float between 0 and 1.
 * @param[in] p Reference point
 * @param[in] A,B Points defining the segment
 * @param[out] closest Closest point in the segment
 * @param[out] dist Distance between the closest point and the reference point
 */
static long double
closest_point_on_segment_sphere(const POINT4D *p, const POINT4D *A,
  const POINT4D *B, POINT4D *closest, double *dist)
{
  GEOGRAPHIC_EDGE e;
  GEOGRAPHIC_POINT gp, proj;
  long double length, /* length from A to the closest point */
    seglength; /* length of the segment AB */
  long double result; /* ratio */

  /* Initialize target point */
  geographic_point_init(p->x, p->y, &gp);

  /* Initialize edge */
  geographic_point_init(A->x, A->y, &(e.start));
  geographic_point_init(B->x, B->y, &(e.end));

  /* Get the spherical distance between point and edge */
  *dist = edge_distance_to_point(&e, &gp, &proj);

  /* Compute distance from beginning of the segment to closest point */
  seglength = (long double) sphere_distance(&(e.start), &(e.end));
  length = (long double) sphere_distance(&(e.start), &proj);
  result = length / seglength;

  if (closest)
  {
    /* Copy nearest into returning argument */
    closest->x = rad2deg(proj.lon);
    closest->y = rad2deg(proj.lat);

    /* Compute Z and M values for closest point */
    closest->z = (double) (A->z + ((B->z - A->z) * result));
    closest->m = (double) (A->m + ((B->m - A->m) * result));
  }
  return result;
}

/**
 * @brief Find the interpolation point @p p between geography points @p p1 and
 * @p p2 so that `len(p1,p) == len(p1,p2) * f` and @p p falls on the @p p1,p2
 * segment
 * @param[in] p1,p2 geography points we are interpolating between
 * @param[in] s Spheroid used for during the intepolation, @p NULL when
 * using sphere interpolation @nullable
 * @param[in] f Fraction
 * @param[out] p Result
 */
void
interpolate_point4d_spheroid(const POINT4D *p1, const POINT4D *p2,
  POINT4D *p, const SPHEROID *s, double f)
{
  GEOGRAPHIC_POINT g, g1, g2;
  geographic_point_init(p1->x, p1->y, &g1);
  geographic_point_init(p2->x, p2->y, &g2);
  int success;
  double dist, dir;

  /* Special sphere case */
  if ( s == NULL || s->a == s->b )
  {
    /* Calculate distance and direction between g1 and g2 */
    dist = sphere_distance(&g1, &g2);
    dir = sphere_direction(&g1, &g2, dist);
    /* Compute interpolation point */
    success = sphere_project(&g1, dist*f, dir, &g);
  }
  /* Spheroid case */
  else
  {
    /* Calculate distance and direction between g1 and g2 */
    dist = spheroid_distance(&g1, &g2, s);
    dir = spheroid_direction(&g1, &g2, s);
    /* Compute interpolation point */
    success = spheroid_project(&g1, s, dist*f, dir, &g);
  }

  /* Compute Cartesian interpolation and precompute z/m values */
  interpolate_point4d(p1, p2, p, f);

  /* If success, use newly computed lat and lon,
   * otherwise return precomputed cartesian result */
  if (success == LW_SUCCESS)
  {
    p->x = rad2deg(longitude_radians_normalize(g.lon));
    p->y = rad2deg(latitude_radians_normalize(g.lat));
    /* A path between two positions of one meridian runs along that meridian
     * and a path between two positions of the equator runs along the
     * equator, as #dggs_arc_init states them, so the position keeps the
     * longitude, or the latitude, the two state, which the angles state to
     * the last place instead */
    if (p1->x == p2->x && fabs(p1->y) != 90.0 && fabs(p2->y) != 90.0)
      p->x = p1->x;
    /* A path leaving or reaching a pole runs along the meridian of its other
     * endpoint, whichever longitude states the pole, where the projection
     * from a pole reads its longitude from the one stating the pole */
    else if (fabs(p1->y) == 90.0 && fabs(p2->y) != 90.0)
      p->x = p2->x;
    else if (fabs(p2->y) == 90.0 && fabs(p1->y) != 90.0)
      p->x = p1->x;
    if (p1->y == 0.0 && p2->y == 0.0 && fabs(p1->x - p2->x) != 180.0)
      p->y = 0.0;
    /* Two equal positions state that position throughout */
    if (p1->x == p2->x && p1->y == p2->y)
    {
      p->x = p1->x;
      p->y = p1->y;
    }
  }
  return;
}

/*****************************************************************************
 * Fractions of the length of a geography line
 *****************************************************************************/

/**
 * @brief Return the distance between two positions of a geography on the earth
 * model, with the height when there is one, as #geog_length measures an edge
 */
static double
geog_position_dist(const POINT4D *p1, const POINT4D *p2, bool hasz,
  const SPHEROID *s)
{
  GEOGRAPHIC_POINT g1, g2;
  geographic_point_init(p1->x, p1->y, &g1);
  geographic_point_init(p2->x, p2->y, &g2);
  double result = (s->a == s->b) ? s->radius * sphere_distance(&g1, &g2) :
    spheroid_distance(&g1, &g2, s);
  return hasz ? hypot(result, p2->z - p1->z) : result;
}

/**
 * @brief Return the distance between two positions with heights on the earth
 * model (#geog_position_dist)
 */
double
geog_position_height_dist(const POINT4D *p1, const POINT4D *p2,
  const SPHEROID *s)
{
  return geog_position_dist(p1, p2, true, s);
}

/**
 * @brief Return the share in [0,1] of the length of a geography edge that is
 * before a position of it, and the position in the last argument
 * @details The position is on the great circle of the edge, as every position
 * of a geography edge is, where #interpolate_point4d_spheroid places it. The
 * great circle is not the geodesic of the spheroid, so the distances from the
 * position to the two ends add up to slightly more than the distance between
 * the ends. The share is thus that of the first distance in the sum of both,
 * which is the same whatever the direction in which the edge is traversed.
 * @param[in] p1,p2 Ends of the edge
 * @param[in] hasz True when the edge has a height
 * @param[in] s Earth model
 * @param[in] ratio Share in [0,1] of the angle of the edge
 * @param[out] p Position
 */
static double
geog_edge_share(const POINT4D *p1, const POINT4D *p2, bool hasz,
  const SPHEROID *s, double ratio, POINT4D *p)
{
  if (ratio <= 0.0 || ratio >= 1.0)
  {
    *p = (ratio <= 0.0) ? *p1 : *p2;
    return (ratio <= 0.0) ? 0.0 : 1.0;
  }
  interpolate_point4d_spheroid(p1, p2, p, NULL, ratio);
  double before = geog_position_dist(p1, p, hasz, s);
  double after = geog_position_dist(p, p2, hasz, s);
  return (before + after == 0.0) ? 0.0 : before / (before + after);
}

/**
 * @brief Return the lengths of the edges of a geography line, and their sum in
 * the last argument
 */
static double *
geog_ptarray_lengths(const POINTARRAY *pa, const SPHEROID *s, double *total)
{
  assert(pa->npoints > 1);
  bool hasz = (bool) FLAGS_GET_Z(pa->flags);
  double *result = palloc(sizeof(double) * (pa->npoints - 1));
  POINT4D p1, p2;
  *total = 0.0;
  getPoint4d_p(pa, 0, &p1);
  for (uint32_t i = 0; i < pa->npoints - 1; i++)
  {
    getPoint4d_p(pa, i + 1, &p2);
    result[i] = geog_position_dist(&p1, &p2, hasz, s);
    *total += result[i];
    p1 = p2;
  }
  return result;
}

/**
 * @brief Return in the last argument the position of a geography line that a
 * length from its start reaches
 * @details The share of the length of an edge (#geog_edge_share) differs from
 * the share of its angle by the flattening of the earth model alone, so the
 * correction of the angle by the remaining share converges in a few steps. Each
 * step moves one bound of the interval that holds the angle to the angle tried,
 * and a correction leaving the interval, as for an edge joining almost opposite
 * positions, where the rate varies, gives way to its middle. The search ends
 * when a step reaches the longitude and latitude of the step before, or when the
 * interval holds no other number.
 * @param[in] pa Points of the line, at least two
 * @param[in] lengths Lengths of its edges (#geog_ptarray_lengths)
 * @param[in] s Earth model
 * @param[in] target Length from the start of the line
 * @param[in,out] edge Edge from which the search starts and edge reached, so
 * increasing lengths traverse the line once
 * @param[in,out] start Length of the line before the edge
 * @param[out] p Position
 */
static void
geog_ptarray_at_length(const POINTARRAY *pa, const double *lengths,
  const SPHEROID *s, double target, uint32_t *edge, double *start, POINT4D *p)
{
  bool hasz = (bool) FLAGS_GET_Z(pa->flags);
  uint32_t i = *edge;
  while (i < pa->npoints - 2 && target > *start + lengths[i])
    *start += lengths[i++];
  *edge = i;
  POINT4D p1, p2;
  getPoint4d_p(pa, i, &p1);
  getPoint4d_p(pa, i + 1, &p2);
  double part = target - *start;
  if (part <= 0.0 || part >= lengths[i])
  {
    *p = (part <= 0.0) ? p1 : p2;
    return;
  }
  double share = part / lengths[i];
  double ratio = share, lower = 0.0, upper = 1.0;
  POINT4D last = p1;
  while (true)
  {
    double diff = geog_edge_share(&p1, &p2, hasz, s, ratio, p) - share;
    double next = ratio - diff;
    if (next == ratio || (p->x == last.x && p->y == last.y))
      break;
    last = *p;
    if (diff > 0.0)
      upper = ratio;
    else
      lower = ratio;
    if (next <= lower || next >= upper)
      next = (lower + upper) / 2.0;
    if (next <= lower || next >= upper)
      break;
    ratio = next;
  }
  return;
}

/**
 * @brief Return the points of a geography line at a fraction of its length, or
 * at every multiple of the fraction, as #lwline_interpolate_points does for a
 * geometry line
 */
POINTARRAY *
geog_ptarray_interpolate_points(const POINTARRAY *pa, double fraction,
  const SPHEROID *s, bool repeat)
{
  char hasz = (char) FLAGS_GET_Z(pa->flags);
  char hasm = (char) FLAGS_GET_M(pa->flags);
  if (pa->npoints == 0)
    return ptarray_construct_empty(hasz, hasm, 0);
  POINT4D p;
  /* An end of the line is answered as it is */
  if (fraction == 0.0 || fraction == 1.0 || pa->npoints == 1)
  {
    POINTARRAY *result = ptarray_construct(hasz, hasm, 1);
    getPoint4d_p(pa, (fraction == 0.0) ? 0 : pa->npoints - 1, &p);
    ptarray_set_point4d(result, 0, &p);
    return result;
  }
  double total;
  double *lengths = geog_ptarray_lengths(pa, s, &total);
  uint32_t count = repeat ? (uint32_t) floor(1 / fraction) : 1;
  POINTARRAY *result = ptarray_construct(hasz, hasm, count);
  uint32_t edge = 0;
  double start = 0.0;
  for (uint32_t i = 0; i < count; i++)
  {
    geog_ptarray_at_length(pa, lengths, s, total * (fraction * (i + 1)),
      &edge, &start, &p);
    ptarray_set_point4d(result, i, &p);
  }
  pfree(lengths);
  return result;
}

/**
 * @brief Return the points of a geography line between two fractions of its
 * length, as #ptarray_substring does for a geometry line
 */
POINTARRAY *
geog_ptarray_substring(const POINTARRAY *pa, double from, double to,
  const SPHEROID *s)
{
  POINTARRAY *result = ptarray_construct_empty((char) FLAGS_GET_Z(pa->flags),
    (char) FLAGS_GET_M(pa->flags), pa->npoints);
  POINT4D p, last;
  if (pa->npoints < 2)
  {
    if (pa->npoints == 1)
    {
      getPoint4d_p(pa, 0, &p);
      ptarray_append_point(result, &p, LW_FALSE);
    }
    return result;
  }
  double total;
  double *lengths = geog_ptarray_lengths(pa, s, &total);
  uint32_t edge = 0;
  double start = 0.0;
  geog_ptarray_at_length(pa, lengths, s, total * from, &edge, &start, &p);
  uint32_t first = edge;
  geog_ptarray_at_length(pa, lengths, s, total * to, &edge, &start, &last);
  ptarray_append_point(result, &p, LW_FALSE);
  for (uint32_t i = first + 1; i <= edge; i++)
  {
    getPoint4d_p(pa, i, &p);
    ptarray_append_point(result, &p, LW_FALSE);
  }
  ptarray_append_point(result, &last, LW_FALSE);
  pfree(lengths);
  return result;
}

/**
 * @brief Return the fraction of the length of a geography line at which it
 * comes closest to a point, as #ptarray_locate_point does for a geometry line
 * @details The closest position is the one on the sphere
 * (#closest_point_on_segment_sphere), as for the shortest line between two
 * geographies, and the lengths are measured on the earth model.
 */
double
geog_ptarray_locate_point(const POINTARRAY *pa, const POINT4D *p,
  const SPHEROID *s)
{
  if (pa->npoints < 2)
    return 0.0;
  double total, part = 0.0, mindist = DBL_MAX, ratio = 0.0;
  uint32_t edge = 0;
  POINT4D p1, p2, closest;
  getPoint4d_p(pa, 0, &p1);
  for (uint32_t i = 0; i < pa->npoints - 1; i++)
  {
    double dist, r = 0.0;
    getPoint4d_p(pa, i + 1, &p2);
    GEOGRAPHIC_POINT g1, g2, g;
    geographic_point_init(p1.x, p1.y, &g1);
    geographic_point_init(p2.x, p2.y, &g2);
    /* The edge is a single position on the surface, which two longitudes state
     * on the antimeridian and at a pole */
    if (sphere_distance(&g1, &g2) == 0.0)
    {
      geographic_point_init(p->x, p->y, &g);
      dist = sphere_distance(&g1, &g);
    }
    else
      r = (double) closest_point_on_segment_sphere(p, &p1, &p2, NULL, &dist);
    if (dist < mindist)
    {
      mindist = dist;
      ratio = r;
      edge = i;
    }
    p1 = p2;
  }
  double *lengths = geog_ptarray_lengths(pa, s, &total);
  for (uint32_t i = 0; i < edge; i++)
    part += lengths[i];
  getPoint4d_p(pa, edge, &p1);
  getPoint4d_p(pa, edge + 1, &p2);
  part += lengths[edge] * geog_edge_share(&p1, &p2,
    (bool) FLAGS_GET_Z(pa->flags), s, ratio, &closest);
  pfree(lengths);
  return (total == 0.0) ? 0.0 : Min(part / total, 1.0);
}

/*****************************************************************************
 * Functions specializing the PostGIS functions ST_LineInterpolatePoint and
 * ST_LineLocatePoint
 *****************************************************************************/

/**
 * @brief Set the last argument to the coordinates of the point interpolated
 * from the coordinates of a geometry/geography segment with respect to the
 * fraction of its total length
 * @details A geography segment is interpolated on the sphere by
 * #interpolate_point4d_spheroid, and a geometry one coordinate by coordinate
 * by #floatsegm_interpolate
 * @param[in] p1,p2 Coordinates of the points defining the segment
 * @param[in] geodetic True when the segment is a geography one
 * @param[in] ratio Float between 0 and 1 representing the fraction of the
 * total length of the segment where the point must be located
 * @param[out] p Coordinates of the interpolated point
 */
void
point4dsegm_interpolate(const POINT4D *p1, const POINT4D *p2, bool geodetic,
  long double ratio, POINT4D *p)
{
  if (geodetic)
    interpolate_point4d_spheroid(p1, p2, p, NULL, (double) ratio);
  else
  {
    /* We cannot call the PostGIS function
     * interpolate_point4d(&p1, &p2, &p, ratio);
     * since it uses a double and not a long double for the interpolation */
    p->x = floatsegm_interpolate(p1->x, p2->x, ratio);
    p->y = floatsegm_interpolate(p1->y, p2->y, ratio);
    p->z = floatsegm_interpolate(p1->z, p2->z, ratio);
    p->m = 0.0;
  }
  return;
}

/**
 * @brief Return a point interpolated from the geometry/geography segment with
 * respect to the fraction of its total length
 * @param[in] start,end Points defining the segment
 * @param[in] ratio Float between 0 and 1 representing the fraction of the
 * total length of the segment where the point must be located
 */
Datum
pointsegm_interpolate(Datum start, Datum end, long double ratio)
{
  GSERIALIZED *gs = DatumGetGserializedP(start);
  int32_t srid = gserialized_get_srid(gs);
  POINT4D p1, p2, p;
  datum_point4d(start, &p1);
  datum_point4d(end, &p2);
  bool hasz = (bool) FLAGS_GET_Z(gs->gflags);
  bool geodetic = (bool) FLAGS_GET_GEODETIC(gs->gflags);
  point4dsegm_interpolate(&p1, &p2, geodetic, ratio, &p);
  Datum result = PointerGetDatum(geopoint_make(p.x, p.y, p.z, hasz, geodetic,
    srid));
  return result;
}

/**
 * @brief Return the location of the closest point on a line segment to a
 * point, as a fraction of the total segment length
 * @details The location is a float in (0,1). The function returns -1.0 if the
 * point is not located in the segment or if it is approximately equal to the
 * start or to the end point.
 * @param[in] start,end Points defining the segment
 * @param[in] point Reference point
 * @param[out] dist Distance
 * @note The function returns -1.0 if the point is approximately equal to the
 * start or the end point since it is used in the lifting infrastructure for
 * determining the crossings or the turning points after verifying that the
 * bounds of the segment are not equal to the point.
 */
long double
pointsegm_locate(Datum start, Datum end, Datum point, double *dist)
{
  GSERIALIZED *gs = DatumGetGserializedP(start);
  long double result;
  double dist1;
  if (FLAGS_GET_GEODETIC(gs->gflags))
  {
    POINT4D p1, p2, p, closest;
    datum_point4d(start, &p1);
    datum_point4d(end, &p2);
    datum_point4d(point, &p);
    /* Get the closest point and the distance */
    result = closest_point_on_segment_sphere(&p, &p1, &p2, &closest, &dist1);
    if (fabs(dist1) >= MEOS_EPSILON || p4d_same(&p1, &closest) ||
        p4d_same(&p2, &closest))
      return -1.0;
    /* Return the distance between the closest point and the point */
    if (dist)
    {
      dist1 = WGS84_RADIUS * dist1;
      /* Add to the distance the vertical displacement if we are in 3D */
      if (FLAGS_GET_Z(gs->gflags))
        dist1 = sqrt( (closest.z - p.z) * (closest.z - p.z) + dist1 * dist1 );
      *dist = dist1;
    }
  }
  else
  {
    if (FLAGS_GET_Z(gs->gflags))
    {
      const POINT3DZ *p1 = DATUM_POINT3DZ_P(start);
      const POINT3DZ *p2 = DATUM_POINT3DZ_P(end);
      const POINT3DZ *p = DATUM_POINT3DZ_P(point);
      const double cp[3] = { p->x, p->y, p->z },
        c1[3] = { p1->x, p1->y, p1->z }, c2[3] = { p2->x, p2->y, p2->z };
      double foot[3];
      result = point_segment_param_exact(cp, c1, c2, 3, foot);
      POINT3DZ proj = { foot[0], foot[1], foot[2] };
      dist1 = distance3d_pt_pt((POINT3D *) p, (POINT3D *) &proj);
      if (fabs(dist1) >= MEOS_EPSILON ||
          p3d_same((POINT3D *) p1, (POINT3D *) &proj) ||
          p3d_same((POINT3D *) p2, (POINT3D *) &proj))
        return -1.0;
      /* Return the distance between the closest point and the point */
      if (dist)
        *dist = distance3d_pt_pt((POINT3D *) p, (POINT3D *) &proj);
    }
    else
    {
      const POINT2D *p1 = DATUM_POINT2D_P(start);
      const POINT2D *p2 = DATUM_POINT2D_P(end);
      const POINT2D *p = DATUM_POINT2D_P(point);
      const double cp[2] = { p->x, p->y }, c1[2] = { p1->x, p1->y },
        c2[2] = { p2->x, p2->y };
      double foot[2];
      result = point_segment_param_exact(cp, c1, c2, 2, foot);
      POINT2D proj = { foot[0], foot[1] };
      dist1 = distance2d_pt_pt((POINT2D *) p, &proj);
      if (fabs(dist1) >= MEOS_EPSILON || p2d_same(p1, &proj) ||
          p2d_same(p2, &proj))
        return -1.0;
      /* Return the distance between the closest point and the segment */
      if (dist)
        *dist = dist1;
    }
  }
  return result;
}

/**
 * @brief Return the location of the closest point on a geography segment to a
 * point, wherever the point lies, as a fraction of the total segment length,
 * or -1.0 if the closest point is an end of the segment
 * @details Unlike #pointsegm_locate, the point need not lie on the segment. The
 * fraction is that of the angle on the sphere, along which
 * #interpolate_point4d_spheroid moves a temporal point at a constant speed, and
 * it is computed in doubles.
 * @param[in] start,end Points defining the segment, distinct
 * @param[in] point Reference point
 */
long double
geogpointsegm_closest(Datum start, Datum end, Datum point)
{
  POINT4D p1, p2, p;
  double dist;
  datum_point4d(start, &p1);
  datum_point4d(end, &p2);
  datum_point4d(point, &p);
  long double ratio = closest_point_on_segment_sphere(&p, &p1, &p2, NULL,
    &dist);
  return (ratio <= 0.0 || ratio >= 1.0) ? -1.0 : ratio;
}

/*****************************************************************************
 * Intersection functions
 * N.B. There is no function `tpointsegm_intersection_value` since the
 * function tinterrel_tgeo_geo for computing e.g., tintersects(tpoint, point)
 * is computed by a single call to PostGIS by (1) splitting the temporal point
 * sequence into an array of non self-intersecting fragments and (2) computing
 * the intersection of the trajectory of the fragment and the point.
 *****************************************************************************/

/**
 * @brief Return a coordinate of the difference of two temporal geometry point
 * segments that changes sign strictly over their period, where they meet
 * strictly inside it, decided exactly on the doubles of their ends, -1
 * otherwise
 * @details The difference of the two points moves linearly from
 * `start1 - start2` to `end1 - end2`, so the points meet strictly inside the
 * period where that difference passes through the origin: every coordinate
 * of it changes sign strictly between the two ends, or is zero at both, and
 * the two differences lie on one line through the origin, the cross product
 * of each pair of their coordinates being zero (#cross_product_sign, which
 * reads the differences of the doubles exactly). Nothing is constructed: the
 * meeting is the time parameter both coordinates share, as
 * #tgeogpointsegm_intersection reads the geodetic one, and every coordinate
 * changing sign crosses zero at it
 * @param[in] start1,end1 Coordinates of the ends of the first segment
 * @param[in] start2,end2 Coordinates of the ends of the second segment
 * @param[in] n Number of coordinates, those of a geometry point or the
 * dimensions of a point cloud point
 */
int
pointsegm_meet_coord(const double *start1, const double *end1,
  const double *start2, const double *end2, int n)
{
  int result = -1;
  for (int k = 0; k < n; k++)
  {
    int ds = (start1[k] > start2[k]) - (start1[k] < start2[k]);
    int de = (end1[k] > end2[k]) - (end1[k] < end2[k]);
    if (ds == 0 && de == 0)
      continue;
    if (ds == 0 || ds != - de)
      return -1;
    if (result < 0)
      result = k;
  }
  if (result < 0)
    return -1;
  for (int i = 0; i < n; i++)
    for (int j = i + 1; j < n; j++)
      if (cross_product_sign(start2[i], start2[j], start1[i], start1[j],
          end2[i], end2[j], end1[i], end1[j]) != 0)
        return -1;
  return result;
}

/**
 * @brief Return the fraction `F = p / q` at which coordinate @p k of the
 * difference of two segments is 0, `p = start1 - start2` and
 * `q = (start1 - start2) - (end1 - end2)`, exactly, its denominator positive
 * @param[in] ar The arena of the exact numbers
 * @param[in] start1,end1 Coordinates of the ends of the first segment
 * @param[in] start2,end2 Coordinates of the ends of the second segment
 * @param[in] k A coordinate that changes sign strictly
 * (#pointsegm_meet_coord)
 */
WideFrac
pointsegm_meet_frac(DyadicWideArena *ar, const double *start1,
  const double *end1, const double *start2, const double *end2, int k)
{
  const DyadicWide *p = dyadic_wide_add_double(ar,
    dyadic_wide_of_double(ar, start1[k]), start2[k], -1);
  const DyadicWide *q = dyadic_wide_sub(ar, p, dyadic_wide_add_double(ar,
    dyadic_wide_of_double(ar, end1[k]), end2[k], -1));
  return wide_frac_make(ar, p, q);
}

/**
 * @brief Return in the last arguments the coordinates of the ends of two
 * temporal geometry point segments and their number
 */
static int
tgeompointsegm_coords(Datum start1, Datum end1, Datum start2, Datum end2,
  double *s1, double *e1, double *s2, double *e2)
{
  POINT4D a1, a2, b1, b2;
  datum_point4d(start1, &a1);
  datum_point4d(end1, &a2);
  datum_point4d(start2, &b1);
  datum_point4d(end2, &b2);
  s1[0] = a1.x; s1[1] = a1.y; s1[2] = a1.z;
  e1[0] = a2.x; e1[1] = a2.y; e1[2] = a2.z;
  s2[0] = b1.x; s2[1] = b1.y; s2[2] = b1.z;
  e2[0] = b2.x; e2[1] = b2.y; e2[2] = b2.z;
  return FLAGS_GET_Z(DatumGetGserializedP(start1)->gflags) ? 3 : 2;
}

/**
 * @brief Return true if two temporal geometry point segments over one period
 * meet strictly inside it, decided exactly on the doubles of their ends
 * (#pointsegm_meet_coord)
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 */
bool
tgeompointsegm_meet(Datum start1, Datum end1, Datum start2, Datum end2)
{
  double s1[3], e1[3], s2[3], e2[3];
  int n = tgeompointsegm_coords(start1, end1, start2, end2, s1, e1, s2, e2);
  return pointsegm_meet_coord(s1, e1, s2, e2, n) >= 0;
}

/**
 * @brief Return true if two temporal geometry point segments meet strictly
 * inside their period, dated in the output argument by the microsecond
 * nearest to the meeting
 * @details The point twin of #tnumbersegm_crossing. The meeting is decided
 * exactly (#pointsegm_meet_coord), and every coordinate of the difference of
 * the two points that changes sign crosses zero at its time parameter, so
 * the crossing of the two segments of one such coordinate dates it
 * (#tnumbersegm_crossing)
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the meeting, a tie going to the even
 * timestamp, set where the segments meet inside the period, a bound where
 * the meeting belongs to it
 * @return False where the segments do not meet inside the period or where
 * the microsecond nearest to the meeting is a bound
 * @pre The segments are synchronized
 */
bool
tgeompointsegm_crossing(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  assert(lower < upper); assert(t);
  double s1[3], e1[3], s2[3], e2[3];
  int n = tgeompointsegm_coords(start1, end1, start2, end2, s1, e1, s2, e2);
  int k = pointsegm_meet_coord(s1, e1, s2, e2, n);
  if (k < 0)
    return false;
  return tnumbersegm_crossing(s1[k], e1[k], s2[k], e2[k], lower, upper, t);
}

/**
 * @brief Set in the output arrays the coordinates of two geography point
 * segments that move linearly in time, where their positions lie on the
 * equator or on one meridian, and return their number, or 0 otherwise
 * @details A geography point segment moves along the great circle of its ends
 * at a constant angular speed (#GeogSegmPair). Where the four ends lie on the
 * equator, their longitudes within less than 180 degrees of each other, a
 * position is its longitude, which then moves linearly; where they lie on one
 * meridian away from the poles, a position is its latitude, likewise. A Z
 * coordinate moves linearly in every case and is the second coordinate.
 * Every coordinate set is an input double: nothing is constructed
 * @param[in] p Ends: the start and the end of the first segment, then those
 * of the second
 * @param[in] hasz True when the points have a Z coordinate
 * @param[out] s1,e1,s2,e2 Coordinates of the ends
 */
static int
geogpointsegm_linear(const POINT4D *p, bool hasz, double *s1, double *e1,
  double *s2, double *e2)
{
  bool equator = true, meridian = true;
  double lomin = p[0].x, lomax = p[0].x;
  for (int i = 0; i < 4; i++)
  {
    equator = equator && p[i].y == 0.0;
    meridian = meridian && p[i].x == p[0].x && fabs(p[i].y) < 90.0;
    lomin = Min(lomin, p[i].x);
    lomax = Max(lomax, p[i].x);
  }
  if (equator && lomax - lomin < 180.0)
  {
    s1[0] = p[0].x; e1[0] = p[1].x; s2[0] = p[2].x; e2[0] = p[3].x;
  }
  else if (meridian)
  {
    s1[0] = p[0].y; e1[0] = p[1].y; s2[0] = p[2].y; e2[0] = p[3].y;
  }
  else
    return 0;
  if (! hasz)
    return 1;
  s1[1] = p[0].z; e1[1] = p[1].z; s2[1] = p[2].z; e2[1] = p[3].z;
  return 2;
}

/**
 * @brief Return true if the second of two geography point segments runs the
 * first one backward, its start the end of the first and its end the start
 */
static bool
geogpointsegm_reversed(const POINT4D *p, bool hasz)
{
  return p[2].x == p[1].x && p[2].y == p[1].y && p[3].x == p[0].x &&
    p[3].y == p[0].y && (p[0].x != p[1].x || p[0].y != p[1].y) &&
    (! hasz || (p[2].z == p[1].z && p[3].z == p[0].z));
}

/**
 * @brief Return true if the second of two geography point segments is the
 * mirror of the first across the equator and the first crosses it
 * @details The reflection across the plane of the equator maps the great
 * circle of a segment and its motion at a constant angular speed to those of
 * its mirror, so the two stand at one point where the first crosses the
 * equator, at a parameter no double computation states exactly
 */
static bool
geogpointsegm_mirrored(const POINT4D *p, bool hasz)
{
  return p[2].x == p[0].x && p[2].y == - p[0].y && p[3].x == p[1].x &&
    p[3].y == - p[1].y && ((p[0].y > 0.0 && p[1].y < 0.0) ||
      (p[0].y < 0.0 && p[1].y > 0.0)) &&
    (! hasz || (p[2].z == p[0].z && p[3].z == p[1].z));
}

/**
 * @brief Return true if the sum of the doubles of an array is exactly zero
 * @details The terms are gathered into an expansion by error-free sums
 * (#two_diff of the negated term), whose nonzero components do not overlap,
 * so that the sum is zero exactly where every component is zero
 * @param[in] x Terms, finite
 * @param[in] n Number of terms, at most 8
 */
static bool
double_sum_zero(const double *x, int n)
{
  assert(n <= 8);
  double e[8];
  int len = 0;
  for (int i = 0; i < n; i++)
  {
    double q = x[i];
    for (int j = 0; j < len; j++)
    {
      double s, r;
      two_diff(q, - e[j], &s, &r);
      e[j] = r;
      q = s;
    }
    e[len++] = q;
  }
  for (int j = 0; j < len; j++)
  {
    if (e[j] != 0.0)
      return false;
  }
  return true;
}

/**
 * @brief Return true where two positions in degrees are one position on the
 * sphere, or antipodal where @p antipode
 * @details Their latitudes are equal (opposite), and either they are a pole
 * or their longitudes differ by a multiple of 360 degrees (an odd multiple
 * of 180), decided on the remainders modulo 360, which fmod gives exactly,
 * whose difference lies within (-720, 720) (#double_sum_zero)
 */
bool
lonlat_same_position(const POINT2D *a, const POINT2D *b, bool antipode)
{
  if (a->y != (antipode ? - b->y : b->y))
    return false;
  if (fabs(a->y) == 90.0)
    return true;
  double ra = fmod(a->x, 360.0), rb = fmod(b->x, 360.0);
  for (int k = antipode ? -540 : -360; k <= 540; k += 360)
  {
    const double d[3] = { ra, - rb, (double) - k };
    if (double_sum_zero(d, 3))
      return true;
  }
  return false;
}

/**
 * @brief Return true if the second of two geography point segments is the
 * mirror of the first across the plane of a meridian and the first crosses
 * that plane strictly inside the period
 * @details The twin of #geogpointsegm_mirrored across the plane of the
 * meridian L, L + 180, where 2L is the sum of the longitudes of each pair of
 * mirrored ends, decided exactly (#double_sum_zero): the reflection maps the
 * great circle of a segment and its motion at a constant angular speed to
 * those of its mirror, so the two stand at one point where the first crosses
 * the plane. The distance of a position of longitude l to the plane has the
 * sign of sin(l - L), whose half difference of longitudes l - L is the half
 * difference of a pair of mirrored ends, so the first crosses the plane
 * strictly inside the period where those of its start and of its end have
 * opposite signs, a half difference of 180 degrees, a point of the plane,
 * crossing it at a bound. Ends at a pole are left to the other families
 */
static bool
geogpointsegm_meridian_mirrored(const POINT4D *p, bool hasz)
{
  if (p[2].y != p[0].y || p[3].y != p[1].y || fabs(p[0].y) == 90.0 ||
      fabs(p[1].y) == 90.0 || (hasz && (p[2].z != p[0].z ||
      p[3].z != p[1].z)))
    return false;
  const double x[4] = { p[0].x, p[2].x, - p[1].x, - p[3].x };
  if (! double_sum_zero(x, 4))
    return false;
  /* The half differences of the mirrored ends, exact in sign */
  double d0 = p[0].x - p[2].x, d1 = p[1].x - p[3].x;
  if (fabs(d0) == 360.0 || fabs(d1) == 360.0)
    return false;
  return (d0 > 0.0 && d1 < 0.0) || (d0 < 0.0 && d1 > 0.0);
}

/**
 * @brief Return true if the second of two geography point segments with
 * heights is the mirror of the first, across the equator
 * (#geogpointsegm_mirrored) or the plane of a meridian
 * (#geogpointsegm_meridian_mirrored), and the first crosses it
 */
bool
geogpointsegm_height_mirrored(const POINT4D *p)
{
  return geogpointsegm_mirrored(p, true) ||
    geogpointsegm_meridian_mirrored(p, true);
}

/**
 * @brief Return the point at which a geography point segment stands at the
 * middle of its period where a half turn exchanging its ends proves it
 * @details A half turn about an axis maps the great circle of a segment
 * whose ends it exchanges to itself, and its motion at a constant angular
 * speed to the same motion backward, so at the middle of the period the
 * segment stands at a point of the axis. Two axes are recognised exactly on
 * the doubles of the ends, their longitudes within [-180, 180] and their
 * latitudes strictly between -90 and 90, the ends not antipodal:
 * - the half turn about the axis through the point of the equator at the
 *   longitude L exchanges the ends (L + d, f) and (L - d, -f); the segment
 *   then stands at (L, 0) where the longitudes of its ends differ by less
 *   than 180 degrees and at its antipode otherwise. The middle is returned as
 *   the three terms whose sum is twice its longitude: the two end longitudes
 *   and 360 or 0;
 * - the half turn about the axis of the poles exchanges the ends (l, f) and
 *   (l + 180, f); the segment then crosses the pole on the side of f.
 * @param[in] a,b Ends of the segment
 * @param[out] twice Terms of twice the longitude of a middle on the equator
 * @return 1 for a middle on the equator, 2 for the north pole, 3 for the
 * south pole, 0 where no half turn proves the middle
 */
static int
geogpointsegm_middle(const POINT4D *a, const POINT4D *b, double *twice)
{
  if (! (fabs(a->x) <= 180.0 && fabs(b->x) <= 180.0 &&
         fabs(a->y) < 90.0 && fabs(b->y) < 90.0))
    return 0;
  /* The difference of the longitudes, exactly d + dlo, lies within
   * [-360, 360]; 180 being a double, the rounding d compares with 180 as the
   * difference does, except where d is 180, where dlo decides */
  double d, dlo;
  two_diff(a->x, b->x, &d, &dlo);
  double ad = fabs(d);
  bool half = (ad == 180.0 && dlo == 0.0);
  bool beyond = ad > 180.0 ||
    (ad == 180.0 && (d > 0.0 ? dlo > 0.0 : dlo < 0.0));
  if (b->y == - a->y)
  {
    /* Antipodal ends state no great circle */
    const POINT2D pa = { a->x, a->y }, pb = { b->x, b->y };
    if (lonlat_same_position(&pa, &pb, true))
      return 0;
    twice[0] = a->x;
    twice[1] = b->x;
    twice[2] = beyond ? 360.0 : 0.0;
    return 1;
  }
  if (b->y == a->y && half)
    return a->y > 0.0 ? 2 : 3;
  return 0;
}

/**
 * @brief Return true if two geography points are the same point of the sphere
 * (#lonlat_same_position), with the same Z coordinate where @p hasz
 */
static bool
geogpoint_same(const POINT4D *a, const POINT4D *b, bool hasz)
{
  const POINT2D pa = { a->x, a->y }, pb = { b->x, b->y };
  return lonlat_same_position(&pa, &pb, false) && (! hasz || a->z == b->z);
}

/**
 * @brief Return true if two geography point segments stand at one point at
 * the middle of their period, the point proved on the doubles of their ends
 * (#geogpointsegm_middle), and differ in their motion
 * @details Two segments standing at one point at the middle meet there and
 * nowhere else in the period. On two great circles they share only that
 * point and its antipode, and a minor arc passes through it once and never
 * through both; on one great circle the arc between their positions moves
 * at the difference of their speeds, over less than half a turn in each half
 * of the period, so it is zero only at the middle unless the two motions are
 * the same. A Z coordinate moves linearly, so it meets at the middle where
 * the sums of the Z coordinates of the ends are equal. Every comparison is
 * an exact sum of input doubles (#double_sum_zero)
 */
static bool
geogpointsegm_middle_meet(const POINT4D *p, bool hasz)
{
  double t1[3], t2[3];
  int k1 = geogpointsegm_middle(&p[0], &p[1], t1);
  if (k1 == 0 || geogpointsegm_middle(&p[2], &p[3], t2) != k1)
    return false;
  if (geogpoint_same(&p[0], &p[2], hasz) &&
      geogpoint_same(&p[1], &p[3], hasz))
    return false;
  if (hasz)
  {
    const double z[4] = { p[0].z, p[1].z, - p[2].z, - p[3].z };
    if (! double_sum_zero(z, 4))
      return false;
  }
  if (k1 != 1)
    return true;
  /* Twice the longitudes of the two middles lie within [-360, 720], so they
   * name one point where they differ by 0, 720 or -720 */
  for (int j = -1; j <= 1; j++)
  {
    const double s[7] = { t1[0], t1[1], t1[2], - t2[0], - t2[1], - t2[2],
      720.0 * j };
    if (double_sum_zero(s, 7))
      return true;
  }
  return false;
}

/* The correctly rounded trigonometry vendored under core-math/ */
extern double cr_sinpi(double x);
extern double cr_cospi(double x);
extern double cr_atan2(double y, double x);
extern double cr_sin(double x);
extern double cr_cos(double x);

/**
 * @brief A double and a bound on its distance to the real number it computes
 * @details The bounds follow those of #polynomial_sign_pairs: with
 * u = DBL_EPSILON / 2, a rounding of a result c moves it by at most u |c|, and
 * each bound is inflated by 1 + 16 DBL_EPSILON for its own rounding. A
 * result whose magnitude is below 2^-900 or not finite, where underflow could
 * lose its error, makes the evaluation decline
 */
typedef struct
{
  double v;   /**< Computed value */
  double e;   /**< Bound on its distance to the exact value */
} BoundedDouble;

#define BD_U (DBL_EPSILON / 2.0)
#define BD_INFLATE (1.0 + 16.0 * DBL_EPSILON)

/**
 * @brief Return true if a computed value keeps its error bound
 */
static bool
bd_valid(BoundedDouble a)
{
  return isfinite(a.v) && isfinite(a.e) &&
    (a.v == 0.0 || fabs(a.v) >= 0x1p-900);
}

/* A bounded constant */
static inline BoundedDouble
bd_const(double v)
{
  BoundedDouble r = { v, 0.0 };
  return r;
}

/* The bounded double enclosing [@p lo, @p hi], @p lo <= @p hi */
static inline BoundedDouble
bd_of_range(double lo, double hi)
{
  BoundedDouble r = { lo + (hi - lo) / 2.0, (hi - lo) / 2.0 * BD_INFLATE };
  return r;
}

/* The negation of a bounded double, exact */
static inline BoundedDouble
bd_neg(BoundedDouble a)
{
  a.v = - a.v;
  return a;
}

/* The lower and the upper end of the ball of a bounded double */
static inline double
bd_low(BoundedDouble a)
{
  return a.v - a.e;
}

static inline double
bd_high(BoundedDouble a)
{
  return a.v + a.e;
}

/**
 * @brief Return the sign of a number known as a bounded double, 0 where the
 * bound does not tell it
 * @details The smallest normal double covers what a product that underflows
 * loses
 */
static int
bd_sign(BoundedDouble a)
{
  double err = a.e + DBL_MIN;
  return (a.v > err) - (a.v < - err);
}

/* True where a bounded double is certainly positive, negative */
static inline bool
bd_pos(BoundedDouble a)
{
  return bd_valid(a) && bd_sign(a) > 0;
}

static inline bool
bd_neg_certain(BoundedDouble a)
{
  return bd_valid(a) && bd_sign(a) < 0;
}

/* The upper bound |a.v| + a.e of the magnitude of a bounded double, as
 * #ddb_mag_up bounds a pair of doubles */
static inline double
bd_mag_up(BoundedDouble a)
{
  return fabs(a.v) + a.e;
}

/* True where a bounded double is certainly positive or zero */
static inline bool
bd_nonneg(BoundedDouble a)
{
  return bd_valid(a) && bd_low(a) >= 0.0;
}

/**
 * @brief Return the sum of two bounded doubles
 */
static BoundedDouble
bd_add(BoundedDouble a, BoundedDouble b)
{
  BoundedDouble r;
  r.v = a.v + b.v;
  r.e = (a.e + b.e + BD_U * fabs(r.v)) * BD_INFLATE;
  return r;
}

/**
 * @brief Return the difference of two bounded doubles
 */
static BoundedDouble
bd_sub(BoundedDouble a, BoundedDouble b)
{
  return bd_add(a, bd_neg(b));
}

/* The difference a - b of two vectors of three bounded doubles */
static inline void
bd_sub3(const BoundedDouble *a, const BoundedDouble *b, BoundedDouble *r)
{
  for (int i = 0; i < 3; i++)
    r[i] = bd_sub(a[i], b[i]);
  return;
}

/**
 * @brief Return the product of two bounded doubles
 */
static BoundedDouble
bd_mul(BoundedDouble a, BoundedDouble b)
{
  BoundedDouble r;
  r.v = a.v * b.v;
  r.e = (fabs(a.v) * b.e + fabs(b.v) * a.e + a.e * b.e +
    BD_U * fabs(r.v)) * BD_INFLATE;
  return r;
}

/* The dot product x0 y0 + x1 y1 and the cross product x0 y1 - x1 y0 of the
 * horizontal parts of two vectors of bounded doubles */
static inline BoundedDouble
bd_dot2(const BoundedDouble *x, const BoundedDouble *y)
{
  return bd_add(bd_mul(x[0], y[0]), bd_mul(x[1], y[1]));
}

static inline BoundedDouble
bd_cross2(const BoundedDouble *x, const BoundedDouble *y)
{
  return bd_sub(bd_mul(x[0], y[1]), bd_mul(x[1], y[0]));
}

/**
 * @brief Return the dot product of two vectors of three bounded doubles
 * @details The bounded-double twin of #ddb_dot3 and #wide_interval_dot3,
 * summed in the order x0 y0 + x1 y1, then + x2 y2
 */
static pg_attribute_always_inline BoundedDouble
bd_dot3(const BoundedDouble *x, const BoundedDouble *y)
{
  return bd_add(bd_dot2(x, y), bd_mul(x[2], y[2]));
}

/**
 * @brief Return 1 where a bounded value @p x, widened by @p reach on either
 * side, lies at most at @p in, 0 where it lies beyond @p out, -1 where it
 * does not decide
 * @details The one side test of the within walks: the square of a chord
 * against the limit of the sphere (@p in = @p out) or against the two chords
 * between which the radii of curvature of the spheroid place the distance,
 * and a geodesic distance against the distance itself. The differences
 * in - x and x - out are bounded values, so that a reach of 0 decides a
 * single value on its bounds, and a reach bounding how far the value moves
 * over a range decides the whole range (#geog_dwithin_grid_reach)
 */
static pg_attribute_always_inline int
bd_reach_side(BoundedDouble x, double reach, BoundedDouble in,
  BoundedDouble out)
{
  BoundedDouble hin = bd_sub(in, x), hout = bd_sub(x, out);
  if (! bd_valid(hin) || ! bd_valid(hout) || ! isfinite(reach))
    return -1;
  if (bd_low(hin) >= reach)
    return 1;
  if (bd_low(hout) > reach)
    return 0;
  return -1;
}

/**
 * @brief Return the quotient of two bounded doubles, the error unbounded
 * where the divisor may be zero
 */
static BoundedDouble
bd_div(BoundedDouble a, BoundedDouble b)
{
  BoundedDouble r;
  r.v = a.v / b.v;
  double lo = fabs(b.v) - b.e;
  r.e = (lo > 0.0) ?
    ((a.e + fabs(r.v) * b.e) / lo + BD_U * fabs(r.v)) * BD_INFLATE :
    INFINITY;
  return r;
}

/**
 * @brief Return the square root of a bounded double, the error unbounded
 * where the argument may be zero or negative
 * @details |sqrt(x) - sqrt(y)| <= |x - y| / sqrt(min(x, y))
 */
static BoundedDouble
bd_sqrt(BoundedDouble a)
{
  BoundedDouble r;
  double lo = bd_low(a);
  r.v = sqrt(a.v);
  r.e = (lo > 0.0) ?
    (a.e / sqrt(lo) + BD_U * r.v) * BD_INFLATE : INFINITY;
  return r;
}

/*****************************************************************************
 * Two segments over periods of their own
 *****************************************************************************/

/**
 * @brief Return an integer as a bounded double
 */
static BoundedDouble
bd_of_int64(int64 v)
{
  BoundedDouble r;
  r.v = (double) v;
  r.e = (v > -(INT64CONST(1) << 53) && v < (INT64CONST(1) << 53)) ? 0.0 :
    BD_U * fabs(r.v) * BD_INFLATE;
  return r;
}

/**
 * @brief Return coordinate @p k of the difference of two segments over
 * periods of their own at a timestamp, times the durations of both, exactly
 * @details Segment i runs from `v[2 i]` to `v[2 i + 1]` over the timestamps of
 * these ends. The timestamps are subtracted as exact numbers, the longest
 * period of time exceeding a 64-bit integer
 */
static const DyadicWide *
pointsegms_gap_wide(DyadicWideArena *ar, const double *const v[4],
  const TimestampTz t[4], int k, TimestampTz at)
{
  const DyadicWide *tw[4], *pos[2], *atw = dyadic_wide_of_int64(ar, at);
  for (int i = 0; i < 4; i++)
    tw[i] = dyadic_wide_of_int64(ar, t[i]);
  for (int i = 0; i < 2; i++)
    pos[i] = dyadic_wide_mul(ar,
      dyadic_wide_sub(ar, tw[3 - 2 * i], tw[2 - 2 * i]),
      dyadic_wide_add(ar,
        dyadic_wide_mul(ar, dyadic_wide_sub(ar, tw[2 * i + 1], atw),
          dyadic_wide_of_double(ar, v[2 * i][k])),
        dyadic_wide_mul(ar, dyadic_wide_sub(ar, atw, tw[2 * i]),
          dyadic_wide_of_double(ar, v[2 * i + 1][k]))));
  return dyadic_wide_sub(ar, pos[0], pos[1]);
}

/**
 * @brief Return the sign of coordinate @p k of the difference of two segments
 * over periods of their own at a timestamp, and that coordinate with its
 * bound in the last argument
 * @details The sign is the one of the doubles where their bound tells it, and
 * else the exact one (#pointsegms_gap_wide)
 */
static int
pointsegms_gap_sign(DyadicWideArena *ar, const double *const v[4],
  const TimestampTz t[4], int k, TimestampTz at, BoundedDouble *gap)
{
  BoundedDouble pos[2];
  for (int i = 0; i < 2; i++)
  {
    BoundedDouble start = bd_const(v[2 * i][k]),
      end = bd_const(v[2 * i + 1][k]);
    if (at == t[2 * i] || at == t[2 * i + 1])
    {
      pos[i] = (at == t[2 * i]) ? start : end;
      continue;
    }
    BoundedDouble t0 = bd_of_int64(t[2 * i]);
    BoundedDouble ratio = bd_div(bd_sub(bd_of_int64(at), t0),
      bd_sub(bd_of_int64(t[2 * i + 1]), t0));
    pos[i] = bd_add(start, bd_mul(bd_sub(end, start), ratio));
  }
  *gap = bd_sub(pos[0], pos[1]);
  /* What the operations above lose to underflow */
  gap->e += DBL_MIN;
  int result = bd_sign(*gap);
  if (result != 0)
    return result;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  result = wide_sign(pointsegms_gap_wide(ar, v, t, k, at));
  dyadic_wide_arena_release(ar, mark);
  return result;
}

/**
 * @brief Return true if the microsecond nearest to the instant at which a
 * coordinate of the difference of two segments is 0 is proved, set in the
 * last argument
 * @details The coordinate moves linearly over the period between its two
 * bounds, of opposite signs, so the instant is the quotient of the first and
 * of their difference (#offset_nearest_bounded)
 * @param[in] gap Coordinate at the bounds of the period
 * @param[in] lower,upper Period
 * @param[out] at Microsecond nearest to the instant
 */
static bool
segms_gap_nearest(const BoundedDouble gap[2], TimestampTz lower,
  TimestampTz upper, TimestampTz *at)
{
  if ((double) upper - (double) lower >= (double) FLOATSEGM_FILTER_MAXD / 2.0)
    return false;
  int64 d = upper - lower, est;
  BoundedDouble x = bd_mul(bd_div(gap[0], bd_sub(gap[0], gap[1])),
    bd_of_int64(d));
  if (! offset_nearest_bounded(x.v, x.e * BD_INFLATE, d, &est))
    return false;
  *at = lower + est;
  return true;
}

/**
 * @brief Return true if two segments over periods of their own meet strictly
 * inside a period both hold, decided exactly on the doubles of their ends,
 * dated in the last argument by the microsecond nearest to the meeting
 * @details The twin of #pointsegm_meet_coord for segments that are not
 * synchronized. The position of one at the start of the other is a point no
 * double holds, so the difference of the two is read at the bounds of the
 * period multiplied by the durations of both segments, which is exact
 * (#pointsegms_gap_wide)
 * @param[in] v Coordinates of the start and of the end of the first segment,
 * and those of the second
 * @param[in] t Timestamps of these ends
 * @param[in] n Number of coordinates
 * @param[in] lower,upper Period, one instant where they are equal
 * @param[out] slower,supper Sign of the difference of the first coordinate
 * in which the segments differ at the bound, 0 where they are one there
 * @param[out] at Microsecond nearest to the meeting, a bound where the
 * meeting belongs to it, set where the segments meet
 */
bool
pointsegms_meet(const double *const v[4], const TimestampTz t[4], int n,
  TimestampTz lower, TimestampTz upper, int *slower, int *supper,
  TimestampTz *at)
{
  assert(slower); assert(supper); assert(at);
  assert(t[0] < t[1]); assert(t[2] < t[3]); assert(lower <= upper);
  assert(Max(t[0], t[2]) <= lower); assert(upper <= Min(t[1], t[3]));
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  bool meet = (lower < upper);
  int first = -1;
  BoundedDouble gfirst[2] = { { 0.0, 0.0 }, { 0.0, 0.0 } };
  *slower = *supper = 0;
  for (int k = 0; k < n; k++)
  {
    BoundedDouble g[2];
    int ds = pointsegms_gap_sign(ar, v, t, k, lower, &g[0]);
    int de = (lower < upper) ?
      pointsegms_gap_sign(ar, v, t, k, upper, &g[1]) : ds;
    if (*slower == 0)
      *slower = ds;
    if (*supper == 0)
      *supper = de;
    if (ds == 0 && de == 0)
      continue;
    if (ds == 0 || ds != - de)
      meet = false;
    if (first < 0)
    {
      first = k;
      gfirst[0] = g[0]; gfirst[1] = g[1];
    }
    /* Two coordinates are 0 at one instant where their cross product is 0 */
    else if (meet && bd_sign(bd_cross2(gfirst, g)) != 0)
      meet = false;
    /* Neither a meeting nor a common position is left to find */
    if (! meet && *slower != 0 && *supper != 0)
      break;
  }
  meet = meet && first >= 0;
  if (meet && (n > 1 || ! segms_gap_nearest(gfirst, lower, upper, at)))
  {
    const DyadicWide *s = pointsegms_gap_wide(ar, v, t, first, lower);
    const DyadicWide *e = pointsegms_gap_wide(ar, v, t, first, upper);
    /* Every other coordinate is one at the same instant */
    for (int k = first + 1; k < n && meet; k++)
      meet = dyadic_wide_product_cmp(ar, s,
        pointsegms_gap_wide(ar, v, t, k, upper), e,
        pointsegms_gap_wide(ar, v, t, k, lower)) == 0;
    /* The microseconds of the period are counted in a 64-bit integer, so one
     * too long for it is halved, the meeting being where the sign changes */
    if (meet && (uint64) upper - (uint64) lower > (uint64) PG_INT64_MAX)
    {
      TimestampTz mid = lower / 2 + upper / 2;
      const DyadicWide *m = pointsegms_gap_wide(ar, v, t, first, mid);
      if (m->sign == s->sign)
      {
        s = m; lower = mid;
      }
      else
      {
        e = m; upper = mid;
      }
    }
    if (meet)
    {
      WideFrac f = wide_frac_make(ar, s, dyadic_wide_sub(ar, s, e));
      wide_frac_nearest(ar, &f, lower, upper, at);
    }
  }
  dyadic_wide_arena_free(ar);
  return meet;
}

/**
 * @brief Return 1 if two temporal geometry point segments over periods of
 * their own meet strictly inside a period both hold, 0 otherwise
 * (#pointsegms_meet)
 * @param[in] values Start and end of the first segment, and of the second
 * @param[in] t Timestamps of these ends
 * @param[in] lower,upper Period, one instant where they are equal
 * @param[out] slower,supper,at Set as #pointsegms_meet does
 */
int
tgeompointsegms_meet(const Datum values[4], const TimestampTz t[4],
  TimestampTz lower, TimestampTz upper, int *slower, int *supper,
  TimestampTz *at)
{
  double c[4][3];
  const double *const v[4] = { c[0], c[1], c[2], c[3] };
  int n = tgeompointsegm_coords(values[0], values[1], values[2], values[3],
    c[0], c[1], c[2], c[3]);
  return pointsegms_meet(v, t, n, lower, upper, slower, supper, at) ? 1 : 0;
}

/**
 * @brief Return the angle of a vector of bounded coordinates, the error
 * unbounded where the vector may be zero or cross the cut of the angle
 * @details The gradient of the angle is (-y, x) / (x^2 + y^2), so over the
 * box of the vector, whose norm is at least lo, the angle moves by at most
 * (|y| ex + |x| ey) / lo^2, |x| and |y| taken at their largest in the box;
 * #cr_atan2 rounds it correctly
 */
static BoundedDouble
bd_atan2(BoundedDouble y, BoundedDouble x)
{
  BoundedDouble r;
  r.v = cr_atan2(y.v, x.v);
  double lo = hypot(x.v, y.v) * (1.0 - 4.0 * DBL_EPSILON) - (x.e + y.e);
  bool cut = bd_low(y) <= 0.0 && bd_high(y) >= 0.0 && bd_low(x) <= 0.0;
  r.e = (lo > 0.0 && ! cut) ?
    ((bd_mag_up(y) * x.e + bd_mag_up(x) * y.e) / (lo * lo) +
      BD_U * fabs(r.v)) * BD_INFLATE : INFINITY;
  return r;
}

/* Relative error of #bd_sincospi on each of its two values, in units u */
#define BD_SINCOSPI_U 40.0

/**
 * @brief Set the sine and the cosine of pi x for |x| at most a little above
 * 1/4, each within #BD_SINCOSPI_U u of itself
 * @details Their Taylor polynomials in y = x^2, of degrees 15 and 16 in x,
 * whose coefficients are the doubles nearest to (-1)^k pi^n / n!, evaluated
 * by Horner's rule with at most two roundings a step, the sine as x P(y).
 * The terms left out are below 5e-17 times the value. On |x| <= 1/4 the sums
 * of the magnitudes of the terms are at most sinh(pi / 4) / sin(pi / 4) <
 * 1.23 and cosh(pi / 4) / cos(pi / 4) < 1.88 times the values, so that the 7
 * and 8 steps of Horner's rule move them by at most 14 u 1.23 and 16 u 1.88,
 * the rounding of the coefficients by 1.23 u and 1.88 u, that of y and of
 * the product x P(y) by 2 u: under 21 u for the sine and 34 u for the
 * cosine, both within #BD_SINCOSPI_U u. The bound is relative, so that a
 * small sine keeps its relative accuracy, as the correctly rounded #cr_sinpi
 * does, at about a quarter of the cost of #cr_sinpi and #cr_cospi. A NULL
 * output is not evaluated
 */
static void
bd_sincospi(double x, double *s, double *c)
{
  static const double S[8] = {
    0x1.921fb54442d18p+1, -0x1.4abbce625be53p+2, 0x1.466bc6775aae2p+1,
    -0x1.32d2cce62bd86p-1, 0x1.50783487ee782p-4, -0x1.e3074fde8871fp-8,
    0x1.e8f434d018d63p-12, -0x1.6fadb9f155744p-16 };
  static const double C[9] = {
    0x1p+0, -0x1.3bd3cc9be45dep+2, 0x1.03c1f081b5ac4p+2,
    -0x1.55d3c7e3cbffap+0, 0x1.e1f506891babbp-3, -0x1.a6d1f2a204a8cp-6,
    0x1.f9d38a3763cc3p-10, -0x1.b6e24f44b128fp-14, 0x1.20c62c2f2d7f5p-18 };
  double y = x * x, p = S[7], q = C[8];
  if (s)
  {
    for (int k = 6; k >= 0; k--)
      p = p * y + S[k];
    *s = x * p;
  }
  if (c)
  {
    for (int k = 7; k >= 0; k--)
      q = q * y + C[k];
    *c = q;
  }
}

/**
 * @brief Set the sine and the cosine of an angle given in degrees, known
 * within an absolute error
 * @details The angle is reduced to [0, 45] degrees by the subtractions from
 * 360, 180 and 90 degrees, each exact by Sterbenz's lemma in the range where
 * it is taken, so that the error of the angle stays the given one. #cr_sinpi
 * and #cr_cospi round correctly the sine and the cosine of pi times the
 * reduced angle divided by 180, which is within u of itself, so that each
 * moves by at most pi / 180 times the error of the angle more. A reduced
 * angle near 0 keeps the relative accuracy of a small sine, which an angle
 * near 90 or 180 degrees divided by 180 loses. The bounded twin of the
 * trigonometry #geogsegm_circle reads in doubles from the ends of a segment.
 * Where @p taylor, #bd_sincospi gives them in place of #cr_sinpi and
 * #cr_cospi, within #BD_SINCOSPI_U u of themselves, for a reader whose
 * bounds only filter an exact sign, and the cosine only where @p c is not
 * NULL
 * @param[in] deg,lo Angle in degrees, between -360 and 360, as the sum of
 * a double and a correction much smaller than it
 * @param[in] err Bound on the distance of the sum to the exact angle
 * @param[in] taylor True for the sine and cosine of #bd_sincospi
 * @param[out] s,c Sine and cosine, @p c NULL where only the sine is read
 * and @p taylor
 */
static void
bd_sincos_deg_by(double deg, double lo, double err, bool taylor,
  BoundedDouble *s, BoundedDouble *c)
{
  double a = fabs(deg), ssign = (deg < 0.0) ? -1.0 : 1.0, csign = 1.0;
  bool swap = false;
  if (deg < 0.0)
    lo = - lo;
  if (a > 180.0)
  {
    a = 360.0 - a;
    lo = - lo;
    ssign = - ssign;
  }
  if (a > 90.0)
  {
    a = 180.0 - a;
    lo = - lo;
    csign = - csign;
  }
  if (a > 45.0)
  {
    a = 90.0 - a;
    lo = - lo;
    swap = true;
  }
  /* The correction is added after the reduction, the sum rounded once */
  a += lo;
  double x = a / 180.0;
  double ex = ((err + BD_U * fabs(a)) / 180.0 + BD_U * fabs(x)) *
    BD_INFLATE;
  double sv = 0.0, cv = 0.0, u = BD_U;
  if (taylor)
  {
    /* The sine of the angle is the cosine of the reduced one where swapped */
    bd_sincospi(x, (c || ! swap) ? &sv : NULL, (c || swap) ? &cv : NULL);
    u *= BD_SINCOSPI_U;
  }
  else
  {
    sv = cr_sinpi(x);
    cv = cr_cospi(x);
  }
  double se = (3.15 * ex + u * fabs(sv)) * BD_INFLATE;
  double ce = (3.15 * ex + u * fabs(cv)) * BD_INFLATE;
  s->v = ssign * (swap ? cv : sv);
  s->e = swap ? ce : se;
  if (c)
  {
    c->v = csign * (swap ? sv : cv);
    c->e = swap ? se : ce;
  }
}

/* The sine and the cosine of an angle in degrees, correctly rounded before
 * their bounds (#bd_sincos_deg_by) */
static void
bd_sincos_deg(double deg, double lo, double err, BoundedDouble *s,
  BoundedDouble *c)
{
  bd_sincos_deg_by(deg, lo, err, false, s, c);
}

/**
 * @brief Set the sine and the cosine of an angle given in radians, known
 * within an absolute error
 * @details The radians twin of #bd_sincos_deg: #cr_sin and #cr_cos of
 * core-math/ round correctly the sine and the cosine of the double, and each
 * moves by at most the error of the angle more, their derivatives being
 * bounded by 1
 * @param[in] a Angle in radians with its error
 * @param[out] s,c Sine and cosine
 */
static void
bd_sincos_rad(BoundedDouble a, BoundedDouble *s, BoundedDouble *c)
{
  double sv = cr_sin(a.v), cv = cr_cos(a.v);
  s->v = sv;
  s->e = (a.e + BD_U * fabs(sv)) * BD_INFLATE;
  c->v = cv;
  c->e = (a.e + BD_U * fabs(cv)) * BD_INFLATE;
}

/**
 * @brief Set the sine and the cosine of an angle given in radians, known
 * within an absolute error, by #bd_sincos_deg_by where @p taylor
 * @details The angle in degrees, a 180 / pi, is within 2 u of itself
 * relatively, the rounding of 180 / pi and that of the product, and the
 * error of the angle moves it by at most that error times 180 / pi;
 * #bd_sincos_deg_by reduces it and reads #bd_sincospi. An angle past a half
 * turn reads #bd_sincos_rad, as every angle does where @p taylor is false:
 * a reader whose bounds only filter an exact sign takes the cheaper sine
 */
static void
bd_sincos_rad_by(BoundedDouble a, bool taylor, BoundedDouble *s,
  BoundedDouble *c)
{
  if (! taylor || ! (fabs(a.v) <= M_PI))
  {
    bd_sincos_rad(a, s, c);
    return;
  }
  const double r = 180.0 / M_PI;
  double deg = a.v * r;
  double err = (a.e * r + 2.0 * BD_U * fabs(deg)) * BD_INFLATE;
  bd_sincos_deg_by(deg, 0.0, err, true, s, c);
}

/**
 * @brief Set the bounded unit vector of a longitude in degrees and of the
 * sine and the cosine of a latitude: cos(lat) cos(lon), cos(lat) sin(lon)
 * and sin(lat), the sine and the cosine of the longitude those of
 * #bd_sincos_deg_by
 */
static void
bd_unit_vector(BoundedDouble sla, BoundedDouble cla, double lon, bool taylor,
  BoundedDouble *v)
{
  BoundedDouble slo, clo;
  bd_sincos_deg_by(lon, 0.0, 0.0, taylor, &slo, &clo);
  v[0] = bd_mul(cla, clo);
  v[1] = bd_mul(cla, slo);
  v[2] = sla;
}

/**
 * @brief Set the unit vector of a longitude and a latitude in degrees,
 * cos(lat) cos(lon), cos(lat) sin(lon) and sin(lat), and in @p v[3] a bound
 * on the distance of each coordinate to the exact one
 * @details The bounded trigonometry of #bd_sincos_deg_by, of the Taylor
 * sine and cosine (#bd_sincospi), the longitude taken modulo 360 first,
 * which fmod does exactly; the cheap position a filter of an exact sign
 * reads, where the geodetic position (#lonlat_vector_nearest)
 * rounds each coordinate correctly at a far greater cost
 * @param[in] lon,lat Longitude and latitude, in degrees
 * @param[out] v The three coordinates and their bound
 */
void
lonlat_vector_bounded(double lon, double lat, double *v)
{
  /* The sine and the cosine of the latitude (#lat_sincos_bounded), then the
   * vector from them (#lonlat_vector_bounded_lat) */
  double z[4];
  lat_sincos_bounded(lat, z);
  lonlat_vector_bounded_lat(lon, z, v);
}

/**
 * @brief Set the sine of a latitude in degrees and in @p z[1] a bound on its
 * distance to the exact one, the third coordinate of the bounded unit vector
 * of a position (#lonlat_vector_bounded), and in @p z[2] and @p z[3] its
 * cosine and the bound of that, with no trigonometry of its longitude
 * @details The sine and the cosine are those #lonlat_vector_bounded reads,
 * so that #lonlat_vector_bounded_lat builds the same vector from them
 * @param[in] lat Latitude, in degrees
 * @param[out] z The sine, its bound, the cosine and its bound
 */
void
lat_sincos_bounded(double lat, double *z)
{
  BoundedDouble sla, cla;
  bd_sincos_deg_by(lat, 0.0, 0.0, true, &sla, &cla);
  z[0] = sla.v;
  z[1] = sla.e;
  z[2] = cla.v;
  z[3] = cla.e;
}

/**
 * @brief Set the bounded unit vector of a longitude in degrees and of a
 * latitude whose sine and cosine #lat_sincos_bounded set, the vector
 * #lonlat_vector_bounded sets for the two, with no trigonometry of the
 * latitude
 * @param[in] lon Longitude, in degrees
 * @param[in] z The sine and the cosine of the latitude with their bounds
 * (#lat_sincos_bounded)
 * @param[out] v The three coordinates and their bound
 */
void
lonlat_vector_bounded_lat(double lon, const double *z, double *v)
{
  BoundedDouble sla = { z[0], z[1] }, cla = { z[2], z[3] }, u[3];
  bd_unit_vector(sla, cla, fmod(lon, 360.0), true, u);
  for (int i = 0; i < 3; i++)
    v[i] = u[i].v;
  v[3] = fmax(fmax(u[0].e, u[1].e), u[2].e);
}

/**
 * @brief The sines and the cosines of a geography point segment, the angle
 * om between its ends and the haversine of that angle, each with its bound
 * @details Read by #geogpointsegm_mirror_date and #geog_dwithin_grid_set
 */
typedef struct
{
  BoundedDouble sa, ca, sb, cb;  /**< Sines and cosines of the end latitudes */
  BoundedDouble sh, ch, sq, cq;  /**< Of half their difference and sum */
  BoundedDouble sd, cd;          /**< Of half the difference of longitudes */
  BoundedDouble hav;             /**< sin^2(om / 2) */
  BoundedDouble comp;            /**< cos^2(om / 2) */
  BoundedDouble om;              /**< Angle between the ends */
  BoundedDouble sinom;           /**< Its sine */
} GeogArcBounds;

/**
 * @brief Set the bounded trigonometry of a geography point segment
 * @details The sines and cosines of the end latitudes, of half their
 * difference and of half their sum, rounded once, and of half the difference
 * of the longitudes, held exactly (#two_diff), so that its cosine near 90
 * degrees, the ends nearly antipodal, keeps its relative accuracy. The
 * haversine of the angle om between the ends and its complement,
 * hav = sin^2(om / 2) and 1 - hav = cos^2(om / 2), are each a sum of positive
 * terms, so that both keep their relative accuracy where om is near 0 or
 * near 180 degrees
 * @param[in] lon0,lat0,lon1,lat1 Ends of the segment, in degrees
 * @param[out] arc Bounded trigonometry
 */
static void
bd_geogsegm_arc(double lon0, double lat0, double lon1, double lat1,
  GeogArcBounds *arc)
{
  double dlat = lat1 - lat0, slat = lat0 + lat1, dlon, dlonlo;
  two_diff(lon1, lon0, &dlon, &dlonlo);
  bd_sincos_deg(lat0, 0.0, 0.0, &arc->sa, &arc->ca);
  bd_sincos_deg(lat1, 0.0, 0.0, &arc->sb, &arc->cb);
  bd_sincos_deg(dlat / 2.0, 0.0, BD_U * fabs(dlat) / 2.0, &arc->sh, &arc->ch);
  bd_sincos_deg(slat / 2.0, 0.0, BD_U * fabs(slat) / 2.0, &arc->sq, &arc->cq);
  bd_sincos_deg(dlon / 2.0, dlonlo / 2.0, 0.0, &arc->sd, &arc->cd);
  BoundedDouble cacb = bd_mul(arc->ca, arc->cb);
  arc->hav = bd_add(bd_mul(arc->sh, arc->sh),
    bd_mul(cacb, bd_mul(arc->sd, arc->sd)));
  arc->comp = bd_add(bd_mul(arc->sq, arc->sq),
    bd_mul(cacb, bd_mul(arc->cd, arc->cd)));
  BoundedDouble rh = bd_sqrt(arc->hav), rc = bd_sqrt(arc->comp);
  BoundedDouble two = bd_const(2.0);
  arc->om = bd_mul(two, bd_atan2(rh, rc));
  arc->sinom = bd_mul(two, bd_mul(rh, rc));
  return;
}

/**
 * @brief The great circles of two geography point segments over one segment
 * of time, read with bounds, for the exact within distance on the sphere
 * @details The geodetic twin of the planar DWithinGrid of geo_funcs.c. A
 * segment moves along the great circle of its ends at a constant angular
 * speed (#GeogSegmPair): at the fraction f it stands at
 * P(f) = A cos(om f) + C sin(om f), A the unit vector of its start, B that of
 * its end, C = (B - cos(om) A) / sin(om); a segment whose ends are one
 * position stands still at A
 */
typedef struct
{
  BoundedDouble A[2][3];  /**< Unit vectors of the starts */
  BoundedDouble C[2][3];  /**< Unit vectors orthogonal to them */
  BoundedDouble om[2];    /**< Angles the segments sweep */
  bool rest[2];           /**< True for a segment standing still */
  BoundedDouble lim2;     /**< Square of the chord of the distance */
  bool all;               /**< True for a distance of half the circumference
                               2 pi radius or more, which every position
                               satisfies (#geog_dwithin_surface_set) */
  double w2;              /**< Bound on |P1'' - P2''|, om1^2 + om2^2 */
  int64 D;                /**< Duration of the segment in microseconds */
  const POINT2D *ends[4]; /**< Ends of the two segments, for the precise
                               tier (#geog_motion_dwithin_at_wide) */
  double dist;            /**< Distance */
  double radius;          /**< Radius of the sphere */
  bool taylor;            /**< True where the walk reading the grid decides
                               every sign it filters on exact intervals,
                               so that its positions take #bd_sincos_rad_by */
} GeogDWithinGrid;

/**
 * @brief Set the bounded great circle of one geography point segment
 * @return False where the ends are antipodal, which states no great circle
 */
static bool
geog_dwithin_grid_circle(GeogDWithinGrid *g, int k, const POINT2D *p0,
  const POINT2D *p1)
{
  BoundedDouble *A = g->A[k], *C = g->C[k], B[3];
  /* The ends are one position, at the same degrees or at a pole: its vector
   * is read from the sine and the cosine of its latitude as
   * #bd_geogsegm_arc reads them, with no arc */
  if (lonlat_same_position(p0, p1, false))
  {
    BoundedDouble sa, ca;
    bd_sincos_deg(p0->y, 0.0, 0.0, &sa, &ca);
    bd_unit_vector(sa, ca, p0->x, false, A);
    const BoundedDouble zero = bd_const(0.0);
    g->rest[k] = true;
    g->om[k] = zero;
    for (int i = 0; i < 3; i++)
      C[i] = zero;
    return true;
  }
  if (lonlat_same_position(p0, p1, true))
    return false;
  GeogArcBounds arc;
  bd_geogsegm_arc(p0->x, p0->y, p1->x, p1->y, &arc);
  bd_unit_vector(arc.sa, arc.ca, p0->x, false, A);
  bd_unit_vector(arc.sb, arc.cb, p1->x, false, B);
  g->rest[k] = false;
  g->om[k] = arc.om;
  /* cos(om) = cos^2(om / 2) - sin^2(om / 2) */
  BoundedDouble cosom = bd_sub(arc.comp, arc.hav);
  for (int i = 0; i < 3; i++)
    C[i] = bd_div(bd_sub(B[i], bd_mul(cosom, A[i])), arc.sinom);
  return true;
}

/* The angle d / 2R on the unit sphere of the distance @p dist on a sphere of
 * radius @p radius, 2R exact */
static inline BoundedDouble
bd_half_angle(double dist, double radius)
{
  return bd_div(bd_const(dist), bd_const(2.0 * radius));
}

/* The angle d a / b^2 on the unit sphere of the distance @p dist at the
 * least radius of curvature b^2 / a of an ellipsoid of semi-axes @p a and
 * @p b, the radius of a sphere where a = b */
static inline BoundedDouble
bd_dist_angle(double dist, double a, double b)
{
  return bd_div(bd_mul(bd_const(dist), bd_const(a)),
    bd_mul(bd_const(b), bd_const(b)));
}

/**
 * @brief Return true where the bounded angle @p x is at least pi / 2, so that
 * the chord of the angle 2x on the unit sphere holds the chord of every two
 * positions
 */
static inline bool
bd_half_turn_reached(BoundedDouble x)
{
  return bd_low(x) >= M_PI_2;
}

/**
 * @brief Return 4 sin^2(x), the square of the chord of the angle 2x on the
 * unit sphere, or 4 where x is at least pi / 2, every chord of two positions
 * lying within the chord of an angle of pi or more, its sine by
 * #bd_sincospi where @p taylor (#bd_sincos_rad_by)
 */
static BoundedDouble
bd_chord2_half(BoundedDouble x, bool taylor)
{
  BoundedDouble s, c, four = bd_const(4.0);
  if (bd_half_turn_reached(x))
    return four;
  bd_sincos_rad_by(x, taylor, &s, &c);
  return bd_mul(four, bd_mul(s, s));
}

/**
 * @brief Set the bounded great circles of two geography point segments and
 * the chord of a distance on the sphere
 * @details Two positions of the unit sphere are within the distance d on the
 * sphere of radius R where their chord is at most 2 sin(d / 2R), the square
 * of the chord |P1 - P2|^2 = 2 - 2 P1.P2 being a difference of positions that
 * keeps its relative accuracy for positions near each other, where 1 - P1.P2
 * cancels
 * @return False where the ends of a segment are antipodal
 */
static bool
geog_dwithin_grid_set(GeogDWithinGrid *g, const POINT2D *a0,
  const POINT2D *a1, const POINT2D *b0, const POINT2D *b1, double dist,
  double radius, int64 D)
{
  if (! geog_dwithin_grid_circle(g, 0, a0, a1) ||
      ! geog_dwithin_grid_circle(g, 1, b0, b1))
    return false;
  g->D = D;
  g->ends[0] = a0; g->ends[1] = a1; g->ends[2] = b0; g->ends[3] = b1;
  g->dist = dist;
  g->radius = radius;
  g->taylor = false;
  BoundedDouble x = bd_half_angle(dist, radius);
  /* d / 2R at pi / 2 or more: the chord of every pair of positions is within
   * 2 = 2 sin(pi / 2) */
  g->all = bd_half_turn_reached(x);
  /* The limit is read by the signs alone, whose bounds filter the exact
   * tier of #geog_dwithin_surface_sign, so that it takes the cheaper sine */
  g->lim2 = bd_chord2_half(x, true);
  double w0 = bd_mag_up(g->om[0]), w1 = bd_mag_up(g->om[1]);
  g->w2 = (w0 * w0 + w1 * w1) * (1.0 + 8.0 * DBL_EPSILON);
  return true;
}

/**
 * @brief Set the position and the velocity on the unit sphere of the segment
 * @p k of a grid at a fraction, its sines by #bd_sincospi where @p taylor
 */
static void
geog_dwithin_grid_pos_by(const GeogDWithinGrid *g, int k, BoundedDouble f,
  bool taylor, BoundedDouble *P, BoundedDouble *V)
{
  if (g->rest[k])
  {
    for (int i = 0; i < 3; i++)
    {
      P[i] = g->A[k][i];
      V[i] = g->om[k];
    }
    return;
  }
  BoundedDouble st, ct;
  bd_sincos_rad_by(bd_mul(g->om[k], f), taylor, &st, &ct);
  for (int i = 0; i < 3; i++)
  {
    P[i] = bd_add(bd_mul(g->A[k][i], ct), bd_mul(g->C[k][i], st));
    V[i] = bd_mul(g->om[k], bd_sub(bd_mul(g->C[k][i], ct),
      bd_mul(g->A[k][i], st)));
  }
  return;
}

/**
 * @brief Set the positions and the velocities on the unit sphere of the two
 * segments of a grid at a fraction, the sines by #bd_sincospi where
 * @p taylor (#geog_dwithin_grid_pos_by)
 */
static inline void
geog_dwithin_grid_pos2(const GeogDWithinGrid *g, BoundedDouble f,
  bool taylor, BoundedDouble P[2][3], BoundedDouble V[2][3])
{
  for (int k = 0; k < 2; k++)
    geog_dwithin_grid_pos_by(g, k, f, taylor, P[k], V[k]);
  return;
}

/**
 * @brief Set the differences of the positions and of the velocities of the
 * two segments of a grid (#geog_dwithin_grid_pos2)
 */
static inline void
geog_dwithin_grid_diff_pv(BoundedDouble P[2][3], BoundedDouble V[2][3],
  BoundedDouble *dp, BoundedDouble *dv)
{
  bd_sub3(P[0], P[1], dp);
  bd_sub3(V[0], V[1], dv);
  return;
}

/**
 * @brief Set the difference of the positions of the two segments of a grid
 * at a fraction, and of their derivatives with respect to the fraction, the
 * sines by #bd_sincos_rad_by where @p taylor: the middles of the walk, whose
 * bounds only filter, read the cheaper sine, and the signs it decides the
 * correctly rounded one (#geog_dwithin_node, #geog_dwithin_surface_sign)
 */
static void
geog_dwithin_grid_diff(const GeogDWithinGrid *g, BoundedDouble f,
  bool taylor, BoundedDouble *dp, BoundedDouble *dv)
{
  BoundedDouble P[2][3], V[2][3];
  geog_dwithin_grid_pos2(g, f, taylor, P, V);
  geog_dwithin_grid_diff_pv(P, V, dp, dv);
  return;
}

/**
 * @brief Return the fraction of the microsecond @p n of the segment of a grid
 * with its bound: the rounding of the quotient, and past 2^53 microseconds
 * those of @p n and of the duration, half a unit of the last place each
 */
static inline BoundedDouble
geog_dwithin_grid_frac(const GeogDWithinGrid *g, int64 n)
{
  BoundedDouble f;
  f.v = (double) n / (double) g->D;
  f.e = (g->D <= 2 * FLOATSEGM_FILTER_MAXD ? 1.0 : 3.0) * BD_U * f.v *
    BD_INFLATE;
  return f;
}

/**
 * @brief Return the fraction ball of the microseconds [@p a, @p b] of the
 * segment of a grid, the hull of the fractions of its ends
 * (#geog_dwithin_grid_frac)
 */
static inline BoundedDouble
geog_dwithin_grid_frac_range(const GeogDWithinGrid *g, int64 a, int64 b)
{
  BoundedDouble fa = geog_dwithin_grid_frac(g, a),
    fb = geog_dwithin_grid_frac(g, b);
  return bd_of_range(bd_low(fa), bd_high(fb));
}

/**
 * @brief Return the square |dp|^2 of the chord of two positions from their
 * difference @p dp
 */
static pg_attribute_always_inline BoundedDouble
geog_dwithin_chord2(const BoundedDouble *dp)
{
  return bd_dot3(dp, dp);
}

/* The square of the chord of two positions @p P and @p Q
 * (#geog_dwithin_chord2) */
static pg_attribute_always_inline BoundedDouble
geog_dwithin_chord2_pts(const BoundedDouble *P, const BoundedDouble *Q)
{
  BoundedDouble dp[3];
  bd_sub3(P, Q, dp);
  return geog_dwithin_chord2(dp);
}

/**
 * @brief Return h = 4 sin^2(d / 2R) - |P1 - P2|^2, not negative where the
 * positions of the two segments are within the distance, at a fraction
 */
static BoundedDouble
geog_dwithin_grid_h(const GeogDWithinGrid *g, const BoundedDouble *dp)
{
  return bd_sub(g->lim2, geog_dwithin_chord2(dp));
}

/**
 * @brief Set in @p hw the half width of the interval [@p a, @p b] of
 * middle @p m as a fraction of the segment, in @p V a bound on |P1' - P2'|
 * over it and in @p R one on |P1 - P2|, from their differences @p dp and
 * @p dv at the middle: |P1' - P2'| at m plus w2 times the half width, and
 * |P1 - P2| at m plus V times the half width
 * @return The reach 2 R V times the half width, a bound on how far the
 * square of the chord moves from its value at the middle over the interval
 */
static double
geog_dwithin_grid_reach(const GeogDWithinGrid *g, const BoundedDouble *dp,
  const BoundedDouble *dv, int64 a, int64 m, int64 b, double *hw, double *V,
  double *R)
{
  double rp = 0.0, rv = 0.0;
  for (int i = 0; i < 3; i++)
  {
    double x = bd_mag_up(dp[i]), y = bd_mag_up(dv[i]);
    rp += x * x;
    rv += y * y;
  }
  *hw = ((double) Max(m - a, b - m) / (double) g->D) * BD_INFLATE;
  *V = (sqrt(rv) * BD_INFLATE + g->w2 * *hw) * BD_INFLATE;
  *R = (sqrt(rp) * BD_INFLATE + *V * *hw) * BD_INFLATE;
  return 2.0 * *R * *V * *hw * BD_INFLATE;
}

/**
 * @brief Return the square of the chord of two bounded unit vectors
 * (#lonlat_vector_bounded) with its bound (#geog_dwithin_chord2)
 */
static BoundedDouble
lonlat_chord2_bounded(const double *p, const double *q)
{
  BoundedDouble P[3], Q[3];
  for (int i = 0; i < 3; i++)
  {
    P[i] = (BoundedDouble) { p[i], p[3] };
    Q[i] = (BoundedDouble) { q[i], q[3] };
  }
  return geog_dwithin_chord2_pts(P, Q);
}

/**
 * @brief Set the halves of the latitude and the longitude differences of two
 * positions in degrees, the longitude one at most pi / 2, and their
 * latitudes, in radians
 * @details Each is within 3 u of itself, the longitude one within 4 u where
 * it is folded with a longitude below 90 in magnitude. A longitude
 * difference past 180 is folded as the sum of the distances of the two
 * longitudes to the antimeridian, each exact by Sterbenz's lemma where the
 * longitude is at least 90 in magnitude; where one is below 90 the other is
 * above 90, so that only one distance rounds and the sum, at least 90, is
 * within 2 u. Two positions on either side of the antimeridian thus keep
 * the relative rounding of their difference
 * @return False where a longitude lies outside [-180, 180] or a latitude
 * outside [-90, 90]
 */
static bool
lonlat_half_diffs(const POINT2D *p, const POINT2D *q, double *h, double *l,
  double *f1, double *f2)
{
  if (! (fabs(p->x) <= 180.0) || ! (fabs(q->x) <= 180.0) ||
      ! (fabs(p->y) <= 90.0) || ! (fabs(q->y) <= 90.0))
    return false;
  double dx = fabs(p->x - q->x);
  if (dx > 180.0)
    dx = (180.0 - fabs(p->x)) + (180.0 - fabs(q->x));
  *h = fabs(p->y - q->y) * (M_PI / 360.0);
  *l = dx * (M_PI / 360.0);
  *f1 = p->y * (M_PI / 180.0);
  *f2 = q->y * (M_PI / 180.0);
  return true;
}

/* Error, in units u, of the polynomial bounds of the chord evaluated in
 * doubles, relative to the magnitude 4 (h^2 + l^2) (#lonlat_chord2_bounds) */
#define LONLAT_CHORD2_U 64.0

/**
 * @brief Set a lower and an upper bound on the square of the chord of two
 * positions in degrees, with no trigonometry, as bounded doubles
 * @details The square of the chord is
 * 4 (sin^2(dlat / 2) + cos(lat1) cos(lat2) sin^2(dlon / 2)). For an angle t
 * in [0, pi / 2], t - t^3 / 6 <= sin t <= t; for a latitude f,
 * max(1 - f^2 / 2, 0) <= cos f <= min(1 - f^2 / 2 + f^4 / 24, 1). Both bounds
 * are evaluated in doubles, as #bd_sincospi evaluates its polynomials, and
 * carry #LONLAT_CHORD2_U u of the magnitude 4 (h^2 + l^2): the half
 * differences and latitudes within 3 u, the longitude one within 4 u
 * (#lonlat_half_diffs), t - t^3 / 6 within 14 u of itself and its square
 * within 28.5 u, 18.2 u and 37.4 u for the longitude, a factor 1 - f^2 / 2
 * within 8.6 u and the product of two within 18 u, so that the lower bound
 * errs by at most 57 u of the magnitude and the upper one, whose factors
 * 1 - f^2 / 2 + f^4 / 24 err by 13 u, by at most 38 u. A longitude outside
 * [-180, 180] or a latitude outside [-90, 90] gives bounds that decide
 * nothing
 */
static void
lonlat_chord2_bounds(const POINT2D *p, const POINT2D *q, BoundedDouble *lo,
  BoundedDouble *hi)
{
  double h, l, f1, f2;
  if (! lonlat_half_diffs(p, q, &h, &l, &f1, &f2))
  {
    *lo = (BoundedDouble) { 0.0, INFINITY };
    *hi = (BoundedDouble) { 4.0, INFINITY };
    return;
  }
  double sh = h - h * h * h / 6.0, sl = l - l * l * l / 6.0;
  double g1 = f1 * f1, g2 = f2 * f2;
  double c1 = Max(1.0 - g1 / 2.0, 0.0), c2 = Max(1.0 - g2 / 2.0, 0.0);
  double d1 = Min(1.0 - g1 / 2.0 + g1 * g1 / 24.0, 1.0),
    d2 = Min(1.0 - g2 / 2.0 + g2 * g2 / 24.0, 1.0);
  double err = LONLAT_CHORD2_U * BD_U * 4.0 * (h * h + l * l) * BD_INFLATE;
  *lo = (BoundedDouble) { 4.0 * (sh * sh + c1 * c2 * sl * sl), err };
  *hi = (BoundedDouble) { 4.0 * (h * h + d1 * d2 * l * l), err };
  return;
}

/**
 * @brief Return true where the chord @p c of the two starts or of the two
 * ends of two segments proves them beyond the distance, the two signs
 * e = c^2 - U - x^2 > 0 and e^2 > 4 U x^2 (#geog_segms_beyond)
 * @param[in] c Squares of the chords of the two starts and of the two ends,
 * enclosures of values at most their own
 * @param[in] u Enclosure of a value at least U
 * @param[in] x2 Enclosure of the square of the angle of the distance
 */
static bool
geog_chords_beyond(const BoundedDouble *c, BoundedDouble u, BoundedDouble x2)
{
  BoundedDouble r = bd_mul(bd_const(4.0), bd_mul(u, x2));
  if (! bd_valid(x2) || ! bd_valid(u) || ! bd_valid(r))
    return false;
  for (int k = 0; k < 2; k++)
  {
    BoundedDouble e = bd_sub(bd_sub(c[k], u), x2);
    if (bd_pos(e) && bd_pos(bd_sub(bd_mul(e, e), r)))
      return true;
  }
  return false;
}

/**
 * @brief Return true where a geography point segment is proved within a
 * distance of a position over the whole segment, false where it is not proved
 * @details The near twin of #geog_segms_beyond, on the upper bounds of the
 * chords of #lonlat_chord2_bounds. The cosine of the angle from the position
 * to the segment is a sinusoid of the angle swept, concave where it is
 * positive, so that the angle is largest at an end where it is below a
 * quarter turn at both. The angle of a chord c <= 1 is at most
 * c (1 + c^2 / 16), and the geodesic distance at most a^2 / b times the angle,
 * the greatest radius of curvature
 * @param[in] p0,p1 Ends of the segment, longitude and latitude
 * @param[in] q Position
 * @param[in] dist Distance in the units of the semi-axes, positive
 * @param[in] a,b Semi-axes of the ellipsoid, equal for a sphere
 */
bool
geog_segm_within_position(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *q, double dist, double a, double b)
{
  BoundedDouble x = bd_div(bd_mul(bd_const(dist), bd_const(b)),
    bd_mul(bd_const(a), bd_const(a))), x2 = bd_mul(x, x);
  const POINT2D *p[2] = { p0, p1 };
  for (int k = 0; k < 2; k++)
  {
    BoundedDouble lo, c2;
    lonlat_chord2_bounds(p[k], q, &lo, &c2);
    if (! (bd_high(c2) <= 1.0))
      return false;
    BoundedDouble f = bd_add(bd_const(1.0), bd_div(c2, bd_const(16.0)));
    if (! bd_pos(bd_sub(x2, bd_mul(c2, bd_mul(f, f)))))
      return false;
  }
  return true;
}

/**
 * @brief Return true where two geography point segments are proved beyond a
 * distance on the sphere or on the spheroid over the whole segment, false
 * where it is not proved
 * @details The far filter of the walks, read before #geog_dwithin_grid_set
 * sets the bounded great circles, which the family holds no other routine
 * for; its bounded unit vectors are the cheap ones of
 * #lonlat_vector_bounded, which a filter with the walk behind it may read.
 * A segment moves along the great circle of its ends, sweeping an
 * angle below a half circle, so that each of its positions is within the
 * chord hA of its ends from its start and from its end. The chord of the two
 * positions is then at least c - hA - hB for the chord c of the two starts
 * or of the two ends, and the angle of two positions is at least their
 * chord. The geodesic distance on the ellipsoid of semi-axes a and b is at
 * least b^2 / a times the angle, the least radius of curvature, which is the
 * radius of a sphere, a = b. The two are thus beyond the distance at every
 * instant where c > sqrt(U) + x for the angle x = dist a / b^2 and a bound U
 * on (hA + hB)^2: hA^2 + hB^2 where a segment stands still, its ends one pair
 * of doubles, and 2 (hA^2 + hB^2) otherwise. That holds where
 * e = c^2 - U - x^2 > 0 and e^2 > 4 U x^2, signs on bounded values: no root
 * and no sine is read (#geog_chords_beyond). The polynomial bounds of the
 * chord (#lonlat_chord2_bounds) are read first: where their values leave e at
 * most 0 for both pairs, no pair can be proved and no vector is read; where
 * they prove both signs, the lower bound of the chords of the pairs against
 * the upper bound of those of the segments, the pair is beyond and no vector
 * is read either. The ends of an antipodal segment are 2 apart, which proves
 * nothing, so that the walk refuses them (#geog_dwithin_grid_set)
 * @param[in] a0,a1 Ends of the first segment, longitude and latitude
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] dist Distance in the units of the semi-axes, positive, as
 * #geog_dwithin_grid_set reads it, the routine this filter is read before
 * @param[in] a,b Semi-axes of the ellipsoid, equal for a sphere
 */
bool
geog_segms_beyond(const POINT2D *a0, const POINT2D *a1, const POINT2D *b0,
  const POINT2D *b1, double dist, double a, double b)
{
  const POINT2D *p[4] = { a0, a1, b0, b1 };
  bool still[2] = { a0->x == a1->x && a0->y == a1->y,
    b0->x == b1->x && b0->y == b1->y };
  /* The polynomial bounds of the chords of the segments and of the pairs */
  BoundedDouble zero = bd_const(0.0), two = bd_const(2.0), slo[2], shi[2],
    plo[2], phi[2];
  for (int k = 0; k < 2; k++)
  {
    if (still[k])
      slo[k] = shi[k] = zero;
    else
      lonlat_chord2_bounds(p[2 * k], p[2 * k + 1], &slo[k], &shi[k]);
    lonlat_chord2_bounds(p[k], p[k + 2], &plo[k], &phi[k]);
  }
  double ulo = slo[0].v + slo[1].v;
  BoundedDouble uhi = bd_add(shi[0], shi[1]);
  if (! still[0] && ! still[1])
  {
    ulo *= 2.0;
    uhi = bd_mul(two, uhi);
  }
  BoundedDouble x = bd_dist_angle(dist, a, b), x2 = bd_mul(x, x);
  /* No pair can be proved beyond where the square of its chord is at most
   * U + x^2 for the values of the bounds, read before any sine */
  if (phi[0].v <= ulo + x2.v && phi[1].v <= ulo + x2.v)
    return false;
  if (geog_chords_beyond(plo, uhi, x2))
    return true;
  /* Each position is read once, as #geog_reading_vec reads a vertex, so that
   * a segment standing still reads the vector of its one position */
  double v[4][4];
  for (int k = 0; k < 4; k++)
  {
    if ((k & 1) && still[k / 2])
      memcpy(v[k], v[k - 1], sizeof(v[k]));
    else
      lonlat_vector_bounded(p[k]->x, p[k]->y, v[k]);
  }
  /* The chord of the ends of a segment standing still is zero */
  BoundedDouble u = bd_add(
    still[0] ? zero : lonlat_chord2_bounded(v[0], v[1]),
    still[1] ? zero : lonlat_chord2_bounded(v[2], v[3]));
  if (! still[0] && ! still[1])
    u = bd_mul(two, u);
  /* The chord of the two starts, then of the two ends */
  BoundedDouble c[2] = { lonlat_chord2_bounded(v[0], v[2]),
    lonlat_chord2_bounded(v[1], v[3]) };
  return geog_chords_beyond(c, u, x2);
}

/* The within sign #grid_sign_within reads of a grid sign @p s, 1 or 0 where
 * the two are within the distance or not and -1 where it is not decided:
 * not positive where they are within */
static inline int
geog_dwithin_sign_within(int s)
{
  if (s < 0)
    return GRID_SIGN_UNDECIDED;
  return (s == 1) ? 0 : 1;
}

/**
 * @brief Set the dot products qa = Q.A and qc = Q.C of the point Q at rest
 * of a grid with the unit vectors of the great circle of the moving segment,
 * returning the index of the moving segment
 * @details The moving position at the angle t of its arc is A cos t + C sin t
 * (#GeogDWithinGrid), so that its dot product with Q is
 * qa cos t + qc sin t, which the chord to Q decreases with: the two read
 * the distance of a segment and a point at rest in closed form, as
 * #geog_dwithin_grid_h reads it at a fraction
 * @pre Exactly one of the two segments stands still
 */
static int
geog_dwithin_grid_rest_dots(const GeogDWithinGrid *g, BoundedDouble *qa,
  BoundedDouble *qc)
{
  int m = g->rest[0] ? 1 : 0;
  const BoundedDouble *Q = g->A[1 - m], *A = g->A[m], *C = g->C[m];
  *qa = bd_dot3(Q, A);
  *qc = bd_dot3(Q, C);
  return m;
}

/**
 * @brief Set in @p n the microsecond, a double, of the first root between the
 * microseconds @p a and @p b of a sinusoid c cos t + s sin t at the limit
 * @p lim, over a segment of @p D microseconds turning the angle @p om, and
 * return whether there is one (#geogsegm_sinusoid_roots)
 */
static bool
geogsegm_sinusoid_root_within(double c, double s, double lim, double om,
  int64 D, int64 a, int64 b, double *n)
{
  double frac[6];
  int nfrac = 0;
  geogsegm_sinusoid_roots(c, s, lim, om, frac, &nfrac);
  for (int i = 0; i < nfrac; i++)
  {
    *n = frac[i] * (double) D;
    if (*n >= (double) a && *n <= (double) b)
      return true;
  }
  return false;
}

/**
 * @brief Return an estimate in microseconds of the one crossing of the
 * distance between the microseconds @p a and @p b of a grid, from which
 * #grid_sign_within starts its search on the exact signs
 * @details The geodetic twin of the double root of #dwithin_grid_root. For a
 * segment and a point at rest the two are within where
 * qa cos t + qc sin t >= k = 1 - lim2 / 2 (#geog_dwithin_grid_rest_dots),
 * so that the crossings are the roots of that sinusoid, read in doubles by
 * #geogsegm_sinusoid_roots as #dwithin_quadratic_period reads the roots of
 * its quadratic, the one in the bracket taken. Otherwise Newton steps on h
 * of #geog_dwithin_grid_h from the middle of the bracket,
 * h' = 2 (P1 - P2).(P1' - P2') per unit of fraction, the positions read with
 * the cheaper sines
 * (#geog_dwithin_grid_diff), each step kept in the bracket. The estimate
 * decides nothing, so that a poor one costs signs of the search and never
 * an answer
 */
static double
geog_dwithin_grid_estimate(const GeogDWithinGrid *g, int64 a, int64 b)
{
  double D = (double) g->D, t = (double) a + (double) (b - a) / 2.0;
  if (g->rest[0] != g->rest[1])
  {
    BoundedDouble qa, qc;
    int m = geog_dwithin_grid_rest_dots(g, &qa, &qc);
    double n;
    if (geogsegm_sinusoid_root_within(qa.v, qc.v, 1.0 - g->lim2.v / 2.0,
          g->om[m].v, g->D, a, b, &n))
      return n;
  }
  for (int i = 0; i < 4; i++)
  {
    BoundedDouble f = bd_const(t / D), dp[3], dv[3];
    geog_dwithin_grid_diff(g, f, true, dp, dv);
    BoundedDouble h = geog_dwithin_grid_h(g, dp);
    double dh = bd_dot3(dp, dv).v;
    double t1 = t + D * h.v / (2.0 * dh);
    if (! isfinite(t1))
      break;
    t1 = Max((double) a, Min((double) b, t1));
    bool done = fabs(t1 - t) < 0.5;
    t = t1;
    if (done)
      break;
  }
  return t;
}

/**
 * @brief Return true where the square of the chord of a grid is monotone
 * over a range of half width @p hw, read at its middle as @p dp and @p dv,
 * with @p V and @p R the bounds of #geog_dwithin_grid_reach: its derivative
 * there exceeds 2 (V^2 + R w2) times the half width, which bounds how far
 * the derivative moves over the range
 */
static bool
geog_dwithin_grid_monotone(const GeogDWithinGrid *g, const BoundedDouble *dp,
  const BoundedDouble *dv, double hw, double V, double R)
{
  BoundedDouble dh = bd_dot3(dp, dv);
  return isfinite(dh.v) && isfinite(dh.e) &&
    2.0 * (fabs(dh.v) - dh.e) > 2.0 * (V * V + R * g->w2) * hw * BD_INFLATE;
}

/**
 * @brief Return the offset ang / om d in microseconds, with its bound, of the
 * angle @p ang from the start of a segment of @p d microseconds whose arc
 * turns the angle @p om at a constant angular speed (#GeogSegmPair)
 */
static BoundedDouble
geog_angle_offset_bounded(BoundedDouble ang, BoundedDouble om, int64 d)
{
  return bd_mul(bd_div(ang, om), bd_of_int64(d));
}

/**
 * @brief Return true where a grid of a moving segment and a point at rest
 * sets in @p lo and @p hi microseconds bracketing the one extremum of their
 * distance in the segment, outside of which the distance is monotone
 * @details The geodetic twin of the vertex at which #dwithin_quadratic_period
 * splits a planar segment. The dot product of the moving position with the
 * point at rest is qa cos t + qc sin t = R cos(t - phi)
 * (#geog_dwithin_grid_rest_dots) for phi = atan2(qc, qa): its extrema are
 * at phi and phi + pi, a half turn
 * apart, so that an arc of less than a half turn holds at most one, at the
 * one of atan2(qc, qa) and atan2(-qc, -qa) that is not negative. Its angle
 * is dated as #geogpointsegm_angle_date dates one
 * (#geog_angle_offset_bounded), the bracket widened by
 * the bound of the date and clipped to the segment, its microseconds taken
 * as #dwithin_grid_start takes one
 * @return False where the bound does not place the extremum, at the branch
 * cut of #bd_atan2
 */
static bool
geog_dwithin_grid_vertex(const GeogDWithinGrid *g, int64 *lo, int64 *hi)
{
  BoundedDouble qa, qc;
  int m = geog_dwithin_grid_rest_dots(g, &qa, &qc);
  BoundedDouble ang = bd_atan2(qc, qa);
  if (ang.v < 0.0)
  {
    qa = bd_neg(qa);
    qc = bd_neg(qc);
    ang = bd_atan2(qc, qa);
  }
  BoundedDouble x = geog_angle_offset_bounded(ang, g->om[m], g->D);
  if (! bd_valid(ang) || ! bd_valid(x))
    return false;
  double D = (double) g->D, e = x.e * BD_INFLATE;
  double l = floor(x.v - e), h = ceil(x.v + e);
  *lo = (l <= 0.0) ? 0 : (l >= D) ? g->D : llrint(l);
  *hi = (h <= 0.0) ? 0 : (h >= D) ? g->D : llrint(h);
  return true;
}

/*****************************************************************************
 * Within distance of two geography point segments on the spheroid
 *
 * The spheroid twin of #geog_motion_dwithin_crossings_exact. A segment moves
 * along the great circle of its ends at a constant angular speed
 * (#GeogSegmPair), its longitude and latitude read on the ellipsoid of the
 * semi-axes a and b MEOS holds, and two are within the distance at a
 * microsecond where the geodesic distance of their positions is at most it.
 * The geodesic distance is enclosed on the bounded doubles of the sphere twin
 * (#BoundedDouble): the inverse problem in the canonical form of Karney's
 * "Algorithms for geodesics", J. Geodesy 87, its azimuth between two
 * whose signs are certain and its two integrals as series in k^2 with a bound
 * on their tails; where the bounds do not decide a microsecond, the precise
 * tier does (#geog_spheroid_dwithin_at_wide).
 *****************************************************************************/

/** Order of the series of the geodesic integrals in k^2 */
#define SPHEROID_SERIES 10
/* Chords of the walk on the spheroid held for its next nodes, whose ends are
 * the microseconds the nodes before them read */
#define SPHEROID_CHORDS 8

/* What the walk of a grid on the spheroid sets as it reads it, held apart
 * from the grid, which the walk reads as constant (#DWithinNodeFn) */
typedef struct
{
  struct geod_geodesic gd;   /**< The ellipsoid of the geodesics of PROJ,
                                  which only starts the search of an
                                  azimuth (#spheroid_inverse_solve) */
  bool gdset;                /**< True where @p gd is set, which the walk
                                  does before it reads a geodesic */
  BoundedDouble chord_in;    /**< Square of the chord within which every
                                  pair is within the distance */
  BoundedDouble chord_out;   /**< Square of the chord beyond which no pair
                                  is, or 4 where none is beyond */
  bool local;                /**< True where the chords are those of the
                                  radii of the segment pair
                                  (#spheroid_radii), false where they are
                                  those of the whole ellipsoid */
  int64 chord_at[SPHEROID_CHORDS];        /**< Microseconds of the last
                                               chords read
                                               (#spheroid_grid_chord2_at) */
  BoundedDouble chord2[SPHEROID_CHORDS];  /**< Their squares */
  int nchords;                            /**< Chords read so far */
} SpheroidState;

/**
 * @brief The two segments of a within distance on the spheroid, the ellipsoid
 * and the distance, read with bounds
 * @details The great circles are those of #GeogDWithinGrid. The ellipsoid of
 * semi-axes a and b has the flattening f = (a - b) / a, a - b being exact,
 * and e^2 = 1 - (1 - f)^2, e'^2 = e^2 / (1 - f)^2. Its radii of curvature M
 * and N lie in [b^2 / a, a^2 / b], so the geodesic distance s of two
 * positions an angle t apart on the unit sphere lies in
 * [t b^2 / a, t a^2 / b]: the image of a path of the sphere on the ellipsoid
 * is at most a^2 / b and at least b^2 / a times as long as it
 */
typedef struct
{
  GeogDWithinGrid g;         /**< Great circles of the two segments */
  double a, b;               /**< Semi-axes */
  BoundedDouble f, omf;      /**< Flattening and 1 - f */
  BoundedDouble e2, ep2;     /**< Squares of the two eccentricities */
  BoundedDouble c1[SPHEROID_SERIES + 1];  /**< Coefficients of
                                   sqrt(1 + x), exact (#spheroid_sqrt_coef) */
  BoundedDouble c3[SPHEROID_SERIES + 1];  /**< Series of the longitude
                                               integrand (#spheroid_set) */
  double rlo, rhi;           /**< The least and the greatest radii of
                                  curvature, b^2 / a and a^2 / b, bounds */
  double om;                 /**< Bound on om1 + om2 */
  int64 nodes;               /**< Nodes left to the walk */
  SpheroidState *st;         /**< What the walk sets as it reads it */
} SpheroidGrid;

/** Number of intervals the walk of a segment reads at most */
#define SPHEROID_MAX_NODES 100000

/* The bounded double enclosing [-m, m], m the largest magnitude of @p a */
static inline BoundedDouble
bd_symmetric(BoundedDouble a)
{
  double m = bd_mag_up(a);
  return bd_of_range(-m, m);
}

/**
 * @brief Return the square root of a bounded double whose exact value is not
 * negative, the enclosure of [sqrt(max(lo, 0)), sqrt(hi)]
 * @details #bd_sqrt bounds the error where the argument is certainly
 * positive; a ball reaching 0 is enclosed from its ends
 */
static BoundedDouble
bd_sqrt_pos(BoundedDouble a)
{
  if (bd_pos(a))
    return bd_sqrt(a);
  return bd_of_range(0.0, sqrt(Max(bd_high(a), 0.0)) * BD_INFLATE);
}

/**
 * @brief Set the squares of the chords of the angles d / 2 Rhi and
 * d / 2 Rlo, or 4 for an angle of pi / 2 or more, within which every pair is
 * within the distance and beyond which none is, for a geodesic distance
 * between @p rlo and @p rhi times the angle on the unit sphere
 */
static void
spheroid_chords(const SpheroidGrid *sg, double dist, double rlo, double rhi)
{
  sg->st->chord_in = bd_chord2_half(bd_half_angle(dist, rhi), false);
  sg->st->chord_out = bd_chord2_half(bd_half_angle(dist, rlo), false);
  return;
}

/**
 * @brief Set the radii of curvature of the ellipsoid at a height z, the sine
 * of a geodetic latitude: M = a (1 - f)^2 / W^3 along the meridian and
 * N = a / W along the prime vertical, W = sqrt(1 - e^2 z^2)
 * @return False where W is not enclosed
 */
static bool
spheroid_curvature(const SpheroidGrid *sg, BoundedDouble z, BoundedDouble *W,
  BoundedDouble *M, BoundedDouble *N)
{
  *W = bd_sqrt(bd_sub(bd_const(1.0), bd_mul(sg->e2, bd_mul(z, z))));
  if (! bd_valid(*W))
    return false;
  BoundedDouble A = bd_const(sg->a);
  *M = bd_div(bd_mul(A, bd_mul(sg->omf, sg->omf)),
    bd_mul(*W, bd_mul(*W, *W)));
  *N = bd_div(A, *W);
  return true;
}

/**
 * @brief Set bounds on the ratio of a geodesic distance to its angle on the
 * unit sphere where the heights |z| of its points lie in [@p zlo, @p zhi]:
 * M at the lowest height and N at the highest (#spheroid_curvature)
 */
static void
spheroid_ratio(const SpheroidGrid *sg, double zlo, double zhi, double *rlo,
  double *rhi)
{
  BoundedDouble W, M, N, Ml, Nl;
  if (! spheroid_curvature(sg, bd_const(zlo), &W, &M, &Nl) ||
      ! spheroid_curvature(sg, bd_const(zhi), &W, &Ml, &N))
  {
    /* Bounds that decide no range */
    *rlo = 0.0;
    *rhi = INFINITY;
    return;
  }
  *rlo = bd_low(M);
  *rhi = bd_mag_up(N);
  return;
}

/**
 * @brief Set bounds on the ratio of the geodesic distance on the spheroid of
 * two positions of a segment pair at one fraction to the angle between them
 * on the unit sphere
 * @details The metric of the spheroid in geodetic coordinates,
 * M^2 dphi^2 + N^2 cos^2 phi dlambda^2, is that of the unit sphere scaled by
 * the radii of curvature M <= N (#spheroid_curvature), both increasing in
 * |z|, z = sin phi. The geodesic is no longer than the image of the great
 * circle arc between the positions, at most N times the angle at the highest
 * |z| of that arc, and its own image on the sphere is no shorter than the
 * angle, so that it is at least M times the angle at its lowest |z|. The
 * positions sweep the arcs of the segments, and the arc between them is the
 * angle d a / b^2 at most where the chord says within, d / 2 Rhi being below
 * d / 2 (b^2 / a); #geog_arc_z_range bounds the heights of each.
 * - Lowest: where the heights of the positions lie on one side of the
 *   equator, the geodesic between them stays on that side, the reflection in
 *   the equator being an isometry, and latitude along a geodesic has no
 *   interior minimum there, so that its lowest |z| is that of a position.
 *   Elsewhere it is 0, M being b^2 / a.
 * - Highest: the highest |z| of the arc between the positions, at most 1
 * @param[in] sg Grid of the segment pair and ellipsoid
 * @param[in] dist Distance
 * @param[out] rlo,rhi Lower and upper bounds on the ratio
 */
static void
spheroid_radii(const SpheroidGrid *sg, double dist, double *rlo, double *rhi)
{
  const GeogDWithinGrid *g = &sg->g;
  /* The heights of the positions, over the arcs of the two segments */
  double plo = 1.0, phi = -1.0;
  for (int k = 0; k < 2; k++)
  {
    double elo = 1.0, ehi = -1.0, lo, hi;
    for (int i = 2 * k; i < 2 * k + 2; i++)
    {
      BoundedDouble sl, cl;
      bd_sincos_deg(g->ends[i]->y, 0.0, 0.0, &sl, &cl);
      elo = Min(elo, bd_low(sl));
      ehi = Max(ehi, bd_high(sl));
    }
    if (! geog_arc_z_range(elo, ehi, bd_mag_up(g->om[k]), &lo, &hi))
    {
      lo = -1.0;
      hi = 1.0;
    }
    plo = Min(plo, lo);
    phi = Max(phi, hi);
  }
  double zlo = (plo >= 0.0) ? plo : ((phi <= 0.0) ? - phi : 0.0);
  /* The heights of the arc between the positions */
  BoundedDouble x = bd_dist_angle(dist, sg->a, sg->b);
  double t = bd_mag_up(x) * BD_INFLATE;
  double alo, ahi, zhi = 1.0;
  if (geog_arc_z_range(plo, phi, t, &alo, &ahi))
    zhi = Min(Max(fabs(alo), fabs(ahi)), 1.0);
  zlo = Min(Max(zlo, 0.0), 1.0);
  spheroid_ratio(sg, zlo, zhi, rlo, rhi);
  return;
}

/**
 * @brief Set the ellipsoid, the distance and the series of a within distance
 * on the spheroid
 * @details The longitude integrand of Karney's eq. (8),
 * (2 - f) / (1 + (1 - f) sqrt(1 + x)), is 1 / (1 + r y) with
 * r = (1 - f) / (2 - f) and y = sqrt(1 + x) - 1 = sum_{j >= 1} b_j x^j, so its
 * coefficients c_j in x satisfy c_0 = 1 and c_j = -r sum_{i=1}^{j} b_i c_{j-i}
 */
static void
spheroid_set(SpheroidGrid *sg, double a, double b, double dist,
  SpheroidState *st)
{
  sg->a = a;
  sg->b = b;
  sg->st = st;
  st->gdset = false;
  st->nchords = 0;
  /* Every sign of the spheroid's walk left open by its bounds is decided on
   * pairs of doubles or exact intervals */
  sg->g.taylor = true;
  BoundedDouble A = bd_const(a), B = bd_const(b);
  /* a - b is exact by Sterbenz's lemma, b lying in [a / 2, 2 a] */
  BoundedDouble amb = bd_const(a - b);
  sg->f = bd_div(amb, A);
  sg->omf = bd_div(B, A);
  sg->e2 = bd_div(bd_mul(amb, bd_add(A, B)), bd_mul(A, A));
  sg->ep2 = bd_div(bd_mul(amb, bd_add(A, B)), bd_mul(B, B));
  BoundedDouble r = bd_div(sg->omf, bd_add(bd_const(1.0), sg->omf));
  for (int j = 0; j <= SPHEROID_SERIES; j++)
    sg->c1[j] = bd_const(ldexp((double) spheroid_sqrt_coef(j), - 2 * j));
  sg->c3[0] = bd_const(1.0);
  for (int j = 1; j <= SPHEROID_SERIES; j++)
  {
    BoundedDouble sum = bd_const(0.0);
    for (int i = 1; i <= j; i++)
      sum = bd_add(sum, bd_mul(sg->c1[i], sg->c3[j - i]));
    sg->c3[j] = bd_neg(bd_mul(r, sum));
  }
  /* The ratio between b^2 / a and a^2 / b on the whole ellipsoid, M at the
   * equator and N at the pole */
  spheroid_ratio(sg, 0.0, 1.0, &sg->rlo, &sg->rhi);
  spheroid_chords(sg, dist, sg->rlo, sg->rhi);
  sg->st->local = false;
  sg->om = (bd_mag_up(sg->g.om[0]) + bd_mag_up(sg->g.om[1])) *
    (1.0 + 8.0 * DBL_EPSILON);
  sg->nodes = SPHEROID_MAX_NODES;
  return;
}

/* The side test of the spheroid's chords, its two chords bracketing the
 * distance whatever the ellipsoid's curvature (#bd_reach_side) */
static inline int
spheroid_chord2_side(const SpheroidGrid *sg, BoundedDouble c2, double reach)
{
  return bd_reach_side(c2, reach, sg->st->chord_in, sg->st->chord_out);
}

/**
 * @brief Return 1 where the chord of two positions of the grid places them
 * within the distance for every ratio its chords hold, 0 where it places
 * them beyond it, -1 where it does not decide (#spheroid_chord2_side)
 */
static int
spheroid_chord_side(const SpheroidGrid *sg, const BoundedDouble *P0,
  const BoundedDouble *P1)
{
  BoundedDouble c2 = geog_dwithin_chord2_pts(P0, P1);
  return bd_valid(c2) ? spheroid_chord2_side(sg, c2, 0.0) : -1;
}

/* The side test of a geodesic distance, widened by @p reach, against the
 * distance of the grid (#bd_reach_side) */
static inline int
spheroid_dist_side(const SpheroidGrid *sg, BoundedDouble s, double reach)
{
  BoundedDouble dist = bd_const(sg->g.dist);
  return bd_reach_side(s, reach, dist, dist);
}

/* One end of a geodesic: its reduced latitude and its velocity, in metres
 * per unit fraction, northward and eastward */
typedef struct
{
  BoundedDouble sb, cb;      /**< Sine and cosine of the reduced latitude */
  BoundedDouble north, east; /**< Velocity on the ellipsoid */
  bool zero;                 /**< True on the equator exactly */
} SpheroidEnd;

/**
 * @brief Set an end of a geodesic from its position and its velocity on the
 * unit sphere
 * @details The position (x, y, z) is the unit vector of the geodetic latitude
 * phi, so that sin phi = z and cos phi = rho = sqrt(x^2 + y^2). The reduced
 * latitude, tan beta = (1 - f) tan phi, has sin beta = (1 - f) z / W and
 * cos beta = rho / W with W = sqrt(1 - e^2 z^2). The velocity V has the
 * northward component Vz / rho and the eastward one (x Vy - y Vx) / rho on
 * the unit sphere, which the radii of curvature M and N scale on the
 * ellipsoid (#spheroid_curvature)
 * @return False where the position is at a pole
 */
static bool
spheroid_end(const SpheroidGrid *sg, const BoundedDouble *P,
  const BoundedDouble *V, SpheroidEnd *e)
{
  BoundedDouble rho = bd_sqrt(bd_dot2(P, P));
  BoundedDouble W, M, N;
  if (! bd_valid(rho) || ! bd_pos(rho) ||
      ! spheroid_curvature(sg, P[2], &W, &M, &N))
    return false;
  e->zero = (P[2].v == 0.0 && P[2].e == 0.0);
  e->sb = bd_div(bd_mul(sg->omf, P[2]), W);
  e->cb = bd_div(rho, W);
  e->north = bd_div(bd_mul(M, V[2]), rho);
  e->east = bd_div(bd_mul(N, bd_cross2(P, V)), rho);
  return true;
}

/* The canonical inverse problem: beta1 <= 0, |beta2| <= |beta1|,
 * lambda12 in [0, pi] */
typedef struct
{
  BoundedDouble sb1, cb1, sb2, cb2, lam12;
  bool taylor;              /**< True for the sines of #bd_sincospi */
} SpheroidInverse;

/* What #spheroid_inverse_eval states at an azimuth */
typedef struct
{
  BoundedDouble F;          /**< lambda12(alpha1) less the target */
  BoundedDouble s12;        /**< Distance */
  BoundedDouble sa1, ca1;   /**< Azimuth at the first end */
  BoundedDouble sa0;        /**< sin alpha0 = cos beta2 sin alpha2 */
  BoundedDouble r;          /**< cos alpha2 cos beta2 */
} SpheroidAzimuth;

/**
 * @brief Return the differences between two values of sigma of the integrals
 * of the distance and of the longitude, Karney's eqs. (7) and (8), as series
 * in k^2 of SPHEROID_SERIES terms with a bound on their tails
 * @details With x = k^2 sin^2 t, the integrand of the distance is
 * sqrt(1 + x) = sum b_j x^j and that of the longitude sum c_j x^j
 * (#spheroid_set), so both integrals are sums of
 * S_j(s) = integral_0^s sin^{2j} t dt, with S_0(s) = s and
 * S_j = ((2j - 1) S_{j-1} - sin^{2j-1}(s) cos(s)) / 2j. Over |x| <= 1/2 the
 * first integrand is bounded by sqrt(3/2) and |b_j| <= 1/2, the second by
 * 1.2, so its coefficients are at most 1.2 2^j (Cauchy); with x <= k^2 the
 * tails beyond the order J are at most x^{J+1} / 2 (1 - x) and
 * 1.2 (2x)^{J+1} / (1 - 2x) times |s2 - s1|
 */
static bool
spheroid_integrals(const SpheroidGrid *sg, BoundedDouble k2,
  BoundedDouble sig1, BoundedDouble sig2, bool taylor, BoundedDouble *d1,
  BoundedDouble *d3)
{
  BoundedDouble s1, c1, s2, c2;
  bd_sincos_rad_by(sig1, taylor, &s1, &c1);
  bd_sincos_rad_by(sig2, taylor, &s2, &c2);
  BoundedDouble q1 = bd_mul(s1, s1), q2 = bd_mul(s2, s2);
  /* p = sin^{2j-1}(s) cos(s) at j = 1 */
  BoundedDouble p1 = bd_mul(s1, c1), p2 = bd_mul(s2, c2);
  BoundedDouble dS = bd_sub(sig2, sig1);
  BoundedDouble kp = bd_const(1.0);
  *d1 = dS;
  *d3 = dS;
  for (int j = 1; j <= SPHEROID_SERIES; j++)
  {
    BoundedDouble m = bd_const((double) (2 * j - 1)), den = bd_const(2.0 * j);
    dS = bd_div(bd_sub(bd_mul(m, dS), bd_sub(p2, p1)), den);
    p1 = bd_mul(p1, q1);
    p2 = bd_mul(p2, q2);
    kp = bd_mul(kp, k2);
    BoundedDouble t = bd_mul(kp, dS);
    *d1 = bd_add(*d1, bd_mul(sg->c1[j], t));
    *d3 = bd_add(*d3, bd_mul(sg->c3[j], t));
  }
  double x = bd_mag_up(k2);
  if (! bd_valid(*d1) || ! bd_valid(*d3) || ! (x < 0.25))
    return false;
  double w = bd_mag_up(bd_sub(sig2, sig1));
  double t1, t3;
  spheroid_series_tails(x, w, SPHEROID_SERIES, &t1, &t3);
  d1->e = (d1->e + t1) * BD_INFLATE;
  d3->e = (d3->e + t3) * BD_INFLATE;
  return true;
}

/**
 * @brief Return true where the canonical inverse problem is evaluated at an
 * azimuth, set in @p az: lambda12(alpha1) less the target and, where @p dist,
 * the distance, the bracket of #spheroid_inverse_solve being certain of the
 * sign of the first
 * @details Karney's eqs. (5), (10), (11), (12), (16), (17) and (21) on the
 * auxiliary sphere: sin alpha0 = sin alpha1 cos beta1,
 * tan sigma1 = tan beta1 / cos alpha1,
 * cos alpha2 cos beta2 = sqrt(cos^2 alpha1 cos^2 beta1 + cos^2 beta2 -
 * cos^2 beta1), the difference of squares near 1 read as
 * (sin beta1 - sin beta2)(sin beta1 + sin beta2), which is not negative in
 * the canonical form, tan sigma2 = tan beta2 / cos alpha2,
 * tan omega = sin alpha0 tan sigma and
 * lambda12 = omega2 - omega1 - f sin alpha0 (I3(sigma2) - I3(sigma1)),
 * s12 = b (I1(sigma2) - I1(sigma1)), k^2 = e'^2 cos^2 alpha0
 * @return False where the radicand is not certainly positive or a bound is
 * lost
 */
static bool
spheroid_inverse_eval(const SpheroidGrid *sg, const SpheroidInverse *iv,
  BoundedDouble alpha1, bool dist, SpheroidAzimuth *az)
{
  BoundedDouble sa1, ca1;
  bd_sincos_rad_by(alpha1, iv->taylor, &sa1, &ca1);
  BoundedDouble sa0 = bd_mul(sa1, iv->cb1);
  BoundedDouble t = bd_mul(sa1, iv->sb1);
  BoundedDouble ca0sq = bd_add(bd_mul(ca1, ca1), bd_mul(t, t));
  BoundedDouble x1 = bd_mul(ca1, iv->cb1);
  BoundedDouble rad = bd_add(bd_mul(x1, x1),
    bd_mul(bd_sub(iv->sb1, iv->sb2), bd_add(iv->sb1, iv->sb2)));
  if (! bd_nonneg(rad))
    return false;
  BoundedDouble r = bd_sqrt_pos(rad);
  BoundedDouble sig1 = bd_atan2(iv->sb1, x1), sig2 = bd_atan2(iv->sb2, r);
  BoundedDouble ss1, cs1, ss2, cs2;
  bd_sincos_rad_by(sig1, iv->taylor, &ss1, &cs1);
  bd_sincos_rad_by(sig2, iv->taylor, &ss2, &cs2);
  BoundedDouble om1 = bd_atan2(bd_mul(sa0, ss1), cs1);
  BoundedDouble om2 = bd_atan2(bd_mul(sa0, ss2), cs2);
  BoundedDouble k2 = bd_mul(sg->ep2, ca0sq);
  BoundedDouble d1, d3;
  if (! bd_valid(sig1) || ! bd_valid(sig2) || ! bd_valid(om1) ||
      ! bd_valid(om2) ||
      ! spheroid_integrals(sg, k2, sig1, sig2, iv->taylor, &d1, &d3))
    return false;
  az->F = bd_sub(bd_sub(bd_sub(om2, om1),
    bd_mul(sg->f, bd_mul(sa0, d3))), iv->lam12);
  az->s12 = dist ? bd_mul(bd_const(sg->b), d1) : bd_const(0.0);
  az->sa1 = sa1;
  az->ca1 = ca1;
  az->sa0 = sa0;
  az->r = r;
  return bd_valid(az->F) && bd_valid(az->s12);
}

/* The sign of lambda12 less the target at an exact azimuth: -1, 1, or 0
 * where it is not certain */
static int
spheroid_inverse_sign(const SpheroidGrid *sg, const SpheroidInverse *iv,
  double alpha)
{
  SpheroidAzimuth az;
  return spheroid_inverse_eval(sg, iv, bd_const(alpha), false, &az) ?
    bd_sign(az.F) : 0;
}

/**
 * @brief Set the length @p s12 and the first azimuth @p azi1, in radians,
 * of the geodesic of two positions given by their latitudes and longitudes
 * in radians, as PROJ computes it (geod_inverse) on the ellipsoid the walk
 * sets: estimates, with no bound; either output is not set where NULL
 */
static void
spheroid_geod_inverse(const SpheroidState *st, double lat1, double lon1,
  double lat2, double lon2, double *s12, double *azi1)
{
  double azi;
  geod_inverse(&st->gd, rad2deg(lat1), rad2deg(lon1), rad2deg(lat2),
    rad2deg(lon2), s12, azi1 ? &azi : NULL, NULL);
  if (azi1)
    *azi1 = deg2rad(azi);
  return;
}

/**
 * @brief Return true where the secant from (@p x0, @p F0) and (@p x1,
 * @p F1) reaches a root of F, set in @p next; false where F1 = F0
 */
static bool
secant_next(double x0, double F0, double x1, double F1, double *next)
{
  if (F1 == F0)
    return false;
  *next = x1 - F1 * (x1 - x0) / (F1 - F0);
  return true;
}

/**
 * @brief Return true where the distance of the canonical inverse problem is
 * enclosed, set in @p s, with in @p alpha the azimuth it is read at where
 * @p alpha is not NULL, and where @p az is not NULL the problem evaluated
 * over an azimuth bracket, set in @p az
 * @details The start is the azimuth of the geodesic as PROJ computes it
 * (geod_inverse) where the walk has set its ellipsoid, the azimuth on the
 * sphere of the reduced latitudes elsewhere, kept where F lies within its
 * own bound and refined by the secant on the computed values otherwise, to
 * an azimuth alpha. The
 * geodesic leaving the first end at alpha reaches the latitude of the second
 * at a longitude F = lambda12(alpha) less the target from it, along the
 * parallel of radius a cos beta2; being the shortest path to the point it
 * reaches, which the canonical form makes it (Karney, sec. 4), its length
 * is within a cos beta2 |F| of the distance sought, the distance being
 * 1-Lipschitz in each end. The azimuth of the solution, which the derivative
 * of the distance reads, is enclosed by a bracket: lambda12 increases with
 * alpha1 over [0, pi], so an azimuth at which its sign is certainly negative
 * and one at which it is certainly positive enclose it, the bracket widened
 * about alpha until its two signs are certain; at 0, lambda12 is 0 and the
 * sign is not positive
 */
static bool
spheroid_inverse_solve(const SpheroidGrid *sg, const SpheroidInverse *iv,
  BoundedDouble *s, double *alpha, SpheroidAzimuth *az)
{
  double l = iv->lam12.v;
  /* The azimuth of the geodesic of the two ends as PROJ computes it
   * (geod_inverse) only starts the search: the bounds of the length at the
   * azimuth reached are what decides */
  double x0 = -1.0;
  if (sg->st->gdset)
    spheroid_geod_inverse(sg->st, atan2(iv->sb1.v, sg->omf.v * iv->cb1.v),
      0.0, atan2(iv->sb2.v, sg->omf.v * iv->cb2.v), l, NULL, &x0);
  x0 = spheroid_search_start(x0, iv->sb1.v, iv->cb1.v, iv->sb2.v, iv->cb2.v,
    l);
  SpheroidAzimuth em, e0, e1;
  if (! spheroid_inverse_eval(sg, iv, bd_const(x0), true, &em))
    return false;
  e0 = e1 = em;
  double x1 = x0;
  if (bd_pos(em.F) || bd_neg_certain(em.F))
  {
    /* The start is off: a secant on F from it */
    x1 = Min(x0 + 1e-9, M_PI);
    if (x1 == x0)
      x1 = x0 - 1e-9;
    if (! spheroid_inverse_eval(sg, iv, bd_const(x1), false, &e1))
      return false;
  }
  for (int it = 0; it < 30 && x1 != x0; it++)
  {
    double nx;
    if (e1.F.v == 0.0 || ! secant_next(x0, e0.F.v, x1, e1.F.v, &nx))
      break;
    nx = fmin(fmax(nx, 0.0), M_PI);
    if (nx == x1)
      break;
    x0 = x1; e0 = e1;
    x1 = nx;
    if (! spheroid_inverse_eval(sg, iv, bd_const(x1), false, &e1))
      return false;
  }
  if (x1 != x0 && ! spheroid_inverse_eval(sg, iv, bd_const(x1), true, &em))
    return false;
  double par = sg->a * bd_mag_up(iv->cb2) *
    bd_mag_up(em.F) * (1.0 + 8.0 * DBL_EPSILON);
  s->v = em.s12.v;
  s->e = (em.s12.e + par) * BD_INFLATE;
  if (alpha)
    *alpha = x1;
  if (! bd_valid(*s))
    return false;
  if (! az)
    return true;
  /* The bracket starts at the width the bound of F asks for, read on the
   * sphere, where d lambda12 / d alpha1 = sin sigma12 / (cos alpha2
   * cos beta2): the signs at its ends decide, so the width only saves
   * widenings */
  double del = 4.0 * DBL_EPSILON * Max(1.0, x1), lo = x1, hi = x1;
  double num = 2.0 * bd_mag_up(em.F) * fabs(em.r.v),
    den = fabs(sin(em.s12.v / sg->a));
  if (den > num)
    del = Max(del, num / den);
  bool found = false;
  while (! found && del < 1.0)
  {
    lo = Max(0.0, x1 - del);
    hi = Min(M_PI, x1 + del);
    found = (lo == 0.0 || spheroid_inverse_sign(sg, iv, lo) < 0) &&
      spheroid_inverse_sign(sg, iv, hi) > 0;
    del *= 4.0;
  }
  if (! found)
    return false;
  return spheroid_inverse_eval(sg, iv, bd_of_range(lo, hi), false, az);
}

/**
 * @brief Return true where the geodesic distance of two positions of the
 * grid is enclosed, set in @p s, and where @p ds is not NULL its derivative
 * with respect to the fraction, set in @p ds, over the balls of the
 * positions and velocities given; where @p alpha is not NULL, the azimuth of
 * the canonical problem the distance is read at, in [0, pi], or -1 where
 * none is, the ends on the equator
 * @details The canonical form (Karney, sec. 4) is reached by exact
 * symmetries: the ends swapped so that |beta1| >= |beta2| on the computed
 * values, the longitudes reflected so that lambda12 >= 0, and the latitudes
 * so that beta1 <= 0, each velocity following its end. Two ends on the
 * equator exactly are joined by the equator up to a longitude difference of
 * (1 - f) pi, where s = a lambda12. By the first variation of the length,
 * ds = v2 . T2 - v1 . T1, T1 and T2 the unit tangents of the geodesic at its
 * ends, of azimuths alpha1 and alpha2
 */
static bool
spheroid_distance_bounded(const SpheroidGrid *sg, const BoundedDouble *P0,
  const BoundedDouble *V0, const BoundedDouble *P1, const BoundedDouble *V1,
  bool taylor, BoundedDouble *s, BoundedDouble *ds, double *alpha)
{
  if (alpha)
    *alpha = -1.0;
  SpheroidEnd e[2];
  if (! spheroid_end(sg, P0, V0, &e[0]) || ! spheroid_end(sg, P1, V1, &e[1]))
    return false;
  const BoundedDouble *Q0 = P0, *Q1 = P1;
  if (fabs(e[0].sb.v) < fabs(e[1].sb.v))
  {
    SpheroidEnd t = e[0];
    e[0] = e[1];
    e[1] = t;
    Q0 = P1;
    Q1 = P0;
  }
  /* lambda12 from the horizontal parts of the positions, in (-pi, pi] */
  BoundedDouble lam = bd_atan2(bd_cross2(Q0, Q1), bd_dot2(Q0, Q1));
  if (! bd_valid(lam))
    return false;
  if (bd_neg_certain(lam))
  {
    lam = bd_neg(lam);
    e[0].east = bd_neg(e[0].east);
    e[1].east = bd_neg(e[1].east);
  }
  else if (! bd_nonneg(lam))
  {
    /* The ends on one meridian, up to the bound: the distance is even in
     * lambda12, its derivative takes either sign of the eastward parts */
    lam = bd_of_range(0.0, bd_mag_up(lam) * BD_INFLATE);
    e[0].east = bd_symmetric(e[0].east);
    e[1].east = bd_symmetric(e[1].east);
  }
  if (e[0].zero && e[1].zero)
  {
    BoundedDouble lim = bd_mul(sg->omf, bd_const(M_PI));
    if (! bd_pos(bd_sub(lim, lam)))
      return false;
    BoundedDouble A = bd_const(sg->a);
    *s = bd_mul(A, lam);
    if (ds)
      *ds = bd_sub(e[1].east, e[0].east);
    return bd_valid(*s);
  }
  if (bd_pos(e[0].sb))
  {
    for (int k = 0; k < 2; k++)
    {
      e[k].sb = bd_neg(e[k].sb);
      e[k].north = bd_neg(e[k].north);
    }
  }
  else if (! bd_neg_certain(e[0].sb))
    return false;
  SpheroidInverse iv = { e[0].sb, e[0].cb, e[1].sb, e[1].cb, lam, taylor };
  SpheroidAzimuth az;
  if (! spheroid_inverse_solve(sg, &iv, s, alpha, ds ? &az : NULL))
    return false;
  if (ds)
  {
    /* cos alpha2 = r / cos beta2, sin alpha2 = sin alpha0 / cos beta2 */
    BoundedDouble t2 = bd_div(bd_add(bd_mul(e[1].north, az.r),
      bd_mul(e[1].east, az.sa0)), e[1].cb);
    BoundedDouble t1 = bd_add(bd_mul(e[0].north, az.ca1),
      bd_mul(e[0].east, az.sa1));
    *ds = bd_sub(t2, t1);
    if (! bd_valid(*ds))
      return false;
  }
  return true;
}

/**
 * @brief The surface on which the within walk of two geography point
 * segments measures the distance: the sphere of radius a where the semi-axes
 * are equal, the ellipsoid of semi-axes a and b otherwise
 * @details The grid of the sphere sets the great circles of the segments on
 * both surfaces; the spheroid's grid extends it with the geodesics of the
 * ellipsoid (#SpheroidGrid). The two read one sign
 * (#geog_dwithin_surface_sign) and one node (#geog_dwithin_node) of the one
 * walk (#dwithin_walk): the chords of the distance first, one on the sphere
 * and two on the spheroid (#spheroid_chord2_side), then the last stage of the
 * surface where the chords leave a question open
 */
typedef struct
{
  SpheroidGrid sg;    /**< Grid of the surface, sg.g and sg.st alone on
                           the sphere */
  SpheroidState st;   /**< State of the grid */
  bool sphere;        /**< True where the semi-axes are equal */
  const double *z;    /**< Heights of the four ends, linear over the segment,
                           NULL where they do not enter the distance */
} GeogDWithinSurface;

/* Set what the kernels of the heights read of a surface of semi-axis @p a */
static void
geog_height_surface(GeogDWithinSurface *sf, double a)
{
  /* No distance on the surface bounds the one with the heights */
  sf->sg.g.all = false;
  if (! sf->sphere)
    return;
  sf->sg.a = sf->sg.b = sf->sg.rlo = sf->sg.rhi = a;
  sf->sg.om = (bd_mag_up(sf->sg.g.om[0]) + bd_mag_up(sf->sg.g.om[1])) *
    (1.0 + 8.0 * DBL_EPSILON);
  sf->sg.nodes = SPHEROID_MAX_NODES;
  return;
}

/**
 * @brief Set the surface and the grid of two geography point segments over a
 * segment of @p D microseconds
 * @return False where the segment is too long for the grid or an end pair is
 * antipodal
 */
static bool
geog_dwithin_surface_set(GeogDWithinSurface *sf, const POINT2D *a0,
  const POINT2D *a1, const POINT2D *b0, const POINT2D *b1, const double *z,
  double dist, double a, double b, int64 D)
{
  /* The pairs of doubles hold the microseconds below 2^62 (#ddb_set_int64) */
  if (D >= INT64CONST(1) << 62 ||
      ! geog_dwithin_grid_set(&sf->sg.g, a0, a1, b0, b1, dist, a, D))
    return false;
  sf->sphere = (a == b);
  /* Every pair is within a distance of half the circumference of the sphere
   * of radius a or more (#GeogDWithinGrid), and on the ellipsoid where
   * a >= b: the plane through two points and the centre cuts it in an
   * ellipse of semi-axes a and at least b, whose shorter arc between the two
   * is at most pi a long, and no geodesic is longer */
  if (b > a)
    sf->sg.g.all = false;
  if (sf->sphere)
  {
    /* The band of the sphere is the one chord of the distance */
    sf->sg.st = &sf->st;
    sf->st.chord_in = sf->st.chord_out = sf->sg.g.lim2;
    sf->st.local = true;
    sf->st.nchords = 0;
    sf->st.gdset = false;
  }
  else
    spheroid_set(&sf->sg, a, b, dist, &sf->st);
  /* Equal heights at both ends are equal over the segment, and leave the
   * distance on the surface */
  sf->z = (z && (z[0] != z[2] || z[1] != z[3])) ? z : NULL;
  if (sf->z)
    geog_height_surface(sf, a);
  return true;
}

/*
 * The heights in the within test. Two positions of heights apart by h(f),
 * linear over the segment, are within the distance d where their distance s on
 * the surface satisfies s^2 <= L2(f), L2 = d^2 - h(f)^2, as two moving discs
 * are where |w|^2 <= L^2 for the sum L of their radii and the distance
 * (#point_motion_dwithin_coeffs): what moves enters the limit, and no root of
 * a sum of squares is read. The walk reads G = s^2 - L2.
 */

/**
 * @brief Return the limit L2 = d^2 - h^2 of the square of the distance on the
 * surface at a fraction ball, and set in @p slope its derivative with respect
 * to the fraction where it is not NULL
 */
static BoundedDouble
geog_height_limit2(const GeogDWithinSurface *sf, BoundedDouble f,
  BoundedDouble *slope)
{
  const double *z = sf->z;
  BoundedDouble h0 = bd_sub(bd_const(z[0]), bd_const(z[2])),
    h1 = bd_sub(bd_const(z[1]), bd_const(z[3])), dh = bd_sub(h1, h0),
    h = bd_add(h0, bd_mul(f, dh)), d = bd_const(sf->sg.g.dist);
  if (slope)
    *slope = bd_mul(bd_const(-2.0), bd_mul(h, dh));
  return bd_mul(bd_sub(d, h), bd_add(d, h));
}

/**
 * @brief Return an enclosure of the square of the distance on the surface of
 * two positions the square of whose chord is within @p reach of @p c2, and set
 * in @p tlo and @p thi their least and greatest angles
 * @details The angle of the chord c is 2 atan2(c, sqrt(4 - c^2)), and the
 * distance the angle times a radius between the least and the greatest radii
 * of curvature, one on the sphere
 */
static BoundedDouble
geog_height_dist2(const SpheroidGrid *sg, BoundedDouble c2, double reach,
  double *tlo, double *thi)
{
  const double end[2] = { (bd_low(c2) - reach) * (1.0 - BD_U) - DBL_MIN,
    (bd_high(c2) + reach) * BD_INFLATE };
  double t[2] = { 0.0, M_PI * BD_INFLATE };
  for (int k = 0; k < 2; k++)
  {
    if (! (end[k] > 0.0 && end[k] < 4.0))
      continue;
    BoundedDouble c = bd_const(end[k]), x = bd_mul(bd_const(2.0),
      bd_atan2(bd_sqrt(c), bd_sqrt(bd_sub(bd_const(4.0), c))));
    if (bd_valid(x))
      t[k] = k ? bd_high(x) : Max(bd_low(x), 0.0);
  }
  *tlo = t[0];
  *thi = t[1];
  double lo = sg->rlo * t[0] * (1.0 - 4.0 * DBL_EPSILON),
    hi = sg->rhi * t[1] * BD_INFLATE;
  BoundedDouble r = bd_of_range(lo * lo * (1.0 - 4.0 * DBL_EPSILON),
    hi * hi * BD_INFLATE);
  r.e = (r.e + 2.0 * BD_U * r.v) * BD_INFLATE;
  return r;
}

/**
 * @brief Return 1 or 0 where the two segments of a surface, with heights, are
 * within the distance at the microsecond @p n, or not, decided exactly, -1
 * where no precision decides it (#geog_dwithin_surface_sign)
 */
static int
geog_height_sign(const GeogDWithinSurface *sf, int64 n)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  BoundedDouble f = geog_dwithin_grid_frac(g, n), P[2][3], V[2][3], s;
  geog_dwithin_grid_pos2(g, f, false, P, V);
  BoundedDouble lim = geog_height_limit2(sf, f, NULL);
  double tlo, thi;
  int side = bd_reach_side(geog_height_dist2(sg,
    geog_dwithin_chord2_pts(P[0], P[1]), 0.0, &tlo, &thi), 0.0, lim, lim);
  if (side >= 0)
    return side;
  if (! sf->sphere && spheroid_distance_bounded(sg, P[0], V[0], P[1], V[1],
      false, &s, NULL, NULL))
  {
    side = bd_reach_side(bd_mul(s, s), 0.0, lim, lim);
    if (side >= 0)
      return side;
  }
  POINT4D p[4];
  for (int k = 0; k < 4; k++)
    p[k] = (POINT4D) { g->ends[k]->x, g->ends[k]->y, sf->z[k], 0.0 };
  int w = geog_height_dwithin_at_exact(&p[0], &p[1], &p[2], &p[3], g->dist,
    0.0, sg->a, sf->sphere ? sg->a : sg->b, g->D, n, g->D, n);
  return (w == 2) ? -1 : w;
}

/* Keep in @p r the closer of two enclosures */
static inline void
geog_height_closer(BoundedDouble a, BoundedDouble *r)
{
  if (isfinite(a.v) && isfinite(a.e) && a.e < r->e)
    *r = a;
  return;
}

/* The angle below which #geog_height_short is read, about 6 km */
#define SPHEROID_SHORT 1e-3

/**
 * @brief Set the position in space @p X of a point of the ellipsoid given its
 * normal @p P and the velocity @p V of the normal, which turns at a constant
 * speed on a great circle, the velocity @p Y of the position and, where it is
 * not NULL, its acceleration @p Z, and return a bound of the length of @p Y
 * @details For E = diag(a^2, a^2, b^2), w^2 = n . E n and r = n' . E n / w^2,
 * X = E n / w, X' = E n' / w - r X and, as n'' = - |n'|^2 n,
 * X'' = (3 r^2 - n' . E n' / w^2) X - 2 r E n' / w
 */
static double
geog_height_space(const SpheroidGrid *sg, const BoundedDouble *P,
  const BoundedDouble *V, BoundedDouble *X, BoundedDouble *Y, BoundedDouble *Z)
{
  BoundedDouble a2 = bd_mul(bd_const(sg->a), bd_const(sg->a)),
    b2 = bd_mul(bd_const(sg->b), bd_const(sg->b)),
    N[3] = { bd_mul(a2, P[0]), bd_mul(a2, P[1]), bd_mul(b2, P[2]) },
    M[3] = { bd_mul(a2, V[0]), bd_mul(a2, V[1]), bd_mul(b2, V[2]) },
    w2 = bd_dot3(P, N), w = bd_sqrt(w2), r = bd_div(bd_dot3(V, N), w2);
  double v2 = 0.0;
  for (int i = 0; i < 3; i++)
  {
    X[i] = bd_div(N[i], w);
    M[i] = bd_div(M[i], w);
    Y[i] = bd_sub(M[i], bd_mul(X[i], r));
    v2 += bd_mag_up(Y[i]) * bd_mag_up(Y[i]);
  }
  if (Z)
  {
    BoundedDouble t = bd_sub(bd_mul(bd_const(3.0), bd_mul(r, r)),
        bd_div(bd_dot3(V, M), w)), r2 = bd_mul(bd_const(2.0), r);
    for (int i = 0; i < 3; i++)
      Z[i] = bd_sub(bd_mul(t, X[i]), bd_mul(r2, M[i]));
  }
  return sqrt(v2) * BD_INFLATE;
}

/**
 * @brief Set closer enclosures of the square of a short distance on the
 * spheroid and of its derivative from the chord of the two positions
 * @details The curvature of a geodesic is at most k = 1 / Rlo, so that its
 * length s is at most that of the arc of curvature k on its chord L (Schur),
 * L <= s <= L (1 + k^2 L^2 / 12) for k L below 1. Its normal is that of the
 * surface, which turns by at most k along it and is perpendicular to the
 * velocity X' at an end, so that the chord vector less s times the tangent
 * there, the double integral of the curvature along the normals, has a dot
 * product with X' of at most |X'| k^2 s^3 / 6. Hence s s' is the dot product
 * of the chord vector and the difference of the velocities within
 * (|X1'| + |X2'|) k^2 s^3 / 6
 */
static void
geog_height_short(const SpheroidGrid *sg, BoundedDouble P[2][3],
  BoundedDouble V[2][3], BoundedDouble *s2, BoundedDouble *slope)
{
  BoundedDouble X[2][3], Y[2][3], dx[3], dy[3];
  double speed = 0.0;
  for (int k = 0; k < 2; k++)
    speed += geog_height_space(sg, P[k], V[k], X[k], Y[k], NULL);
  bd_sub3(X[1], X[0], dx);
  bd_sub3(Y[1], Y[0], dy);
  BoundedDouble L2 = bd_dot3(dx, dx),
    r = bd_mul(bd_const(2.0), bd_dot3(dx, dy));
  double k = 1.0 / sg->rlo * BD_INFLATE, top = bd_mag_up(L2) * BD_INFLATE,
    kl = k * k * top;
  /* (1 + x / 12)^2 <= 1 + x / 5 for x below 1 */
  if (! (kl < 1.0))
    return;
  L2.e = (L2.e + top * kl / 5.0) * BD_INFLATE;
  r.e = (r.e + speed * kl * sqrt(top) * (1.0 + kl) / 3.0) * BD_INFLATE;
  geog_height_closer(L2, s2);
  geog_height_closer(r, slope);
  return;
}

/**
 * @brief Set in @p slope an enclosure of the derivative of the square of the
 * distance on the surface over balls of two positions and of their velocities
 * @details On the sphere of radius R the square is R^2 t^2 for the angle t of
 * the chord c, whose derivative is R^2 (t / sin t) (c^2)', the factor
 * t / sin t increasing from 1. On the spheroid it is 2 s s', with the
 * enclosures of #spheroid_distance_bounded, set in @p s2 too. Where neither is
 * enclosed, as at half a turn or where the two pass one another, |s'| is at
 * most the sum @p om of the angular speeds times the greatest radius
 */
static void
geog_height_slope(const GeogDWithinSurface *sf, BoundedDouble P[2][3],
  BoundedDouble V[2][3], double om, double tlo, double thi, bool enclose,
  BoundedDouble *s2, BoundedDouble *slope)
{
  const SpheroidGrid *sg = &sf->sg;
  double most = 2.0 * sg->rhi * thi * om * sg->rhi * BD_INFLATE;
  *slope = (BoundedDouble) { 0.0, most * BD_INFLATE };
  BoundedDouble r, s, ds;
  if (! sf->sphere && thi < SPHEROID_SHORT)
    geog_height_short(sg, P, V, s2, slope);
  if (sf->sphere ? thi > 3.0 : ! enclose)
    return;
  if (sf->sphere)
  {
    BoundedDouble dp[3], dv[3], q[2] = { bd_const(1.0), bd_const(1.0) };
    geog_dwithin_grid_diff_pv(P, V, dp, dv);
    const double t[2] = { tlo, thi };
    for (int k = 0; k < 2; k++)
      if (t[k] > 1e-3)
      {
        BoundedDouble sn, cs;
        bd_sincos_rad(bd_const(t[k]), &sn, &cs);
        q[k] = bd_div(bd_const(t[k]), sn);
      }
      else if (k)
        /* t / sin t <= 1 + t^2 / 5 */
        q[k] = bd_const(1.0 + t[k] * t[k] / 5.0);
    if (! bd_valid(q[0]) || ! bd_valid(q[1]))
      return;
    BoundedDouble R2 = bd_mul(bd_const(sg->a), bd_const(sg->a));
    r = bd_mul(bd_mul(R2, bd_of_range(bd_low(q[0]) * (1.0 - DBL_EPSILON),
      bd_high(q[1]) * BD_INFLATE)), bd_mul(bd_const(2.0), bd_dot3(dp, dv)));
  }
  else
  {
    if (! spheroid_distance_bounded(sg, P[0], V[0], P[1], V[1], true, &s, &ds,
        NULL))
      return;
    geog_height_closer(bd_mul(s, s), s2);
    r = bd_mul(bd_const(2.0), bd_mul(s, ds));
  }
  geog_height_closer(r, slope);
  return;
}

/**
 * @brief Return what the node of the within walk (#dwithin_walk) of a surface
 * reads of the microseconds [@p a, @p b] where the heights enter the distance
 * @details The twin of #geog_dwithin_node on G = s^2 - L2. No crossing lies in
 * the interval where the enclosures of s^2 and of L2 over it lie apart, nor
 * where G at the middle lies farther from zero than its derivative moves it
 * over half the interval; at most one where the derivative keeps its sign.
 * Elsewhere the interval splits at its middle
 */
static DWithinNode
geog_height_node(const GeogDWithinSurface *sf, int64 a, int64 m, int64 b,
  bool cross, double *est, int *side)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  BoundedDouble dp[3], dv[3], P[2][3], V[2][3], PI[2][3], VI[2][3], dlim;
  BoundedDouble fm = geog_dwithin_grid_frac(g, m),
    fI = geog_dwithin_grid_frac_range(g, a, b);
  geog_dwithin_grid_pos2(g, fm, true, P, V);
  geog_dwithin_grid_diff_pv(P, V, dp, dv);
  BoundedDouble c2 = geog_dwithin_chord2(dp),
    lim = geog_height_limit2(sf, fI, &dlim);
  double hw, Vb, Rb, tlo, thi, mlo, mhi;
  double reach = geog_dwithin_grid_reach(g, dp, dv, a, m, b, &hw, &Vb, &Rb);
  BoundedDouble s2 = geog_height_dist2(sg, c2, reach, &tlo, &thi), slope;
  if (bd_reach_side(s2, 0.0, lim, lim) >= 0)
    return DWITHIN_NODE_NONE;
  BoundedDouble s2m = geog_height_dist2(sg, c2, 0.0, &mlo, &mhi), s;
  /* The enclosure of the geodesic is read where #geog_dwithin_node reads it */
  bool enclose = ! sf->sphere &&
    sg->om * sg->rhi * hw < 0.05 * sg->a * mlo;
  BoundedDouble s2I = s2;
  geog_dwithin_grid_pos2(g, fI, true, PI, VI);
  geog_height_slope(sf, PI, VI, sg->om, tlo, thi, enclose, &s2I, &slope);
  if (enclose && bd_reach_side(s2I, 0.0, lim, lim) >= 0)
    return DWITHIN_NODE_NONE;
  BoundedDouble dG = bd_sub(slope, dlim);
  bool one = bd_pos(dG) || bd_neg_certain(dG);
  if (one && ! cross)
    return DWITHIN_NODE_NONE;
  if (! sf->sphere && spheroid_distance_bounded(sg, P[0], V[0], P[1], V[1],
      true, &s, NULL, NULL))
    s2m = bd_mul(s, s);
  BoundedDouble limm = geog_height_limit2(sf, fm, NULL);
  if (one)
  {
    double x = (double) m - (s2m.v - limm.v) / dG.v * (double) g->D;
    *est = isfinite(x) ? fmin(fmax(x, (double) a), (double) b) : (double) m;
    return DWITHIN_NODE_ONE;
  }
  if (bd_reach_side(s2m, bd_mag_up(dG) * hw * BD_INFLATE, limm, limm) >= 0)
    return DWITHIN_NODE_NONE;
  *side = bd_reach_side(s2m, 0.0, limm, limm);
  if (*side < 0)
    *side = geog_height_sign(sf, m);
  return (*side < 0) ? DWITHIN_NODE_FAIL : DWITHIN_NODE_SPLIT;
}

/**
 * @brief Return 1 or 0 where the two segments of a surface are within the
 * distance at the microsecond @p n, or not, decided exactly, -1 where no
 * precision decides it
 * @details The geodetic twin of #dwithin_grid_sign of geo_funcs.c. The chord
 * of the two positions first (#spheroid_chord_side), against the one chord
 * of the distance on the sphere and the two chords of the radii of curvature
 * on the spheroid. Where it does not decide, the sphere reads bounded pairs
 * of doubles (#geog_sphere_dwithin_at_dd) and the precise tier past them
 * (#geog_motion_dwithin_at_wide), and the spheroid the geodesic
 * distance on the bounded doubles, on bounded pairs of doubles where they do
 * not decide (#geog_spheroid_dwithin_at_dd), and the precise tier where none
 * does (#geog_spheroid_dwithin_at_wide). On the sphere the chord only
 * filters the tiers past it, so that it takes the cheaper sines; on the
 * spheroid a microsecond is decided at the distance itself, where the width
 * of the bounds sends it to the pairs of doubles, so that its sines are the
 * correctly rounded ones
 */
static int
geog_dwithin_surface_sign(const GeogDWithinSurface *sf, int64 n)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  if (sf->z)
    return geog_height_sign(sf, n);
  if (g->all)
    return 1;
  BoundedDouble f = geog_dwithin_grid_frac(g, n), P[2][3], V[2][3];
  geog_dwithin_grid_pos2(g, f, sf->sphere, P, V);
  int side = spheroid_chord_side(sg, P[0], P[1]);
  if (side >= 0)
    return side;
  int w;
  if (sf->sphere)
  {
    w = geog_sphere_dwithin_at_dd(g->ends[0], g->ends[1], g->ends[2],
      g->ends[3], g->dist, g->radius, g->D, n);
    if (w == 2)
      w = geog_motion_dwithin_at_wide(g->ends[0], g->ends[1], g->ends[2],
        g->ends[3], g->dist, g->radius, g->D, n);
  }
  else
  {
    BoundedDouble d;
    double alpha1;
    if (spheroid_distance_bounded(sg, P[0], V[0], P[1], V[1], false, &d, NULL,
        &alpha1))
    {
      side = spheroid_dist_side(sg, d, 0.0);
      if (side >= 0)
        return side;
    }
    w = geog_spheroid_dwithin_at_dd(g->ends[0], g->ends[1], g->ends[2],
      g->ends[3], g->dist, sg->a, sg->b, g->D, n, g->D, n, 0.0, alpha1);
    if (w == 2)
      w = geog_spheroid_dwithin_at_wide(g->ends[0], g->ends[1], g->ends[2],
        g->ends[3], g->dist, sg->a, sg->b, g->D, n, g->D, n, 0.0, alpha1);
  }
  return (w == 2) ? -1 : w;
}

/* The within sign of two geography point segments at a microsecond
 * (#geog_dwithin_surface_sign) */
static int
geog_dwithin_within_sign(const void *ctx, int64 n)
{
  return geog_dwithin_sign_within(geog_dwithin_surface_sign(
    (const GeogDWithinSurface *) ctx, n));
}

/**
 * @brief Return the node of the within walk (#dwithin_walk) of a range of
 * microseconds [@p a, @p b] of a surface holding at most one crossing: none
 * where its ends agree, as @p cross states, else one, from the estimate of
 * #geog_dwithin_grid_estimate
 */
static DWithinNode
geog_dwithin_grid_one(const void *ctx, int64 a, int64 m, int64 b,
  bool cross, double *est, int *side)
{
  (void) m;
  (void) side;
  if (! cross)
    return DWITHIN_NODE_NONE;
  *est = geog_dwithin_grid_estimate(
    &((const GeogDWithinSurface *) ctx)->sg.g, a, b);
  return DWITHIN_NODE_ONE;
}

/**
 * @brief Return the geodesic distance of two positions on the unit sphere,
 * unit vectors of their geodetic latitudes, as PROJ computes it
 * (geod_inverse) on the ellipsoid the walk sets: an estimate, with no bound
 */
static double
spheroid_grid_estimate(const SpheroidGrid *sg, const BoundedDouble *P0,
  const BoundedDouble *P1)
{
  POINT3D q0 = { P0[0].v, P0[1].v, P0[2].v }, q1 = { P1[0].v, P1[1].v,
    P1[2].v };
  GEOGRAPHIC_POINT g0, g1;
  cart2geog(&q0, &g0);
  cart2geog(&q1, &g1);
  double s12;
  spheroid_geod_inverse(sg->st, g0.lat, g0.lon, g1.lat, g1.lon, &s12, NULL);
  return s12;
}

/**
 * @brief Return the estimate @p est of the one crossing of the distance
 * between the microseconds @p a and @p b refined by secant steps on the
 * distance at a microsecond
 * @details The search of #grid_sign_within decides every microsecond it
 * reads, so that the estimate sets only how many it reads: about twice the
 * logarithm of its error. An extrapolation from the middle of a long stretch
 * is off by thousands of microseconds, which a few steps bring under one.
 * The steps read the distance of PROJ on the ellipsoid the walk has set
 * (#spheroid_grid_estimate)
 */
static double
spheroid_grid_refine(const SpheroidGrid *sg, int64 a, int64 b, double est)
{
  double x[2], g[2];
  for (int k = 0; k < 6; k++)
  {
    int64 n = (int64) llround(fmin(fmax(est, (double) a), (double) b));
    BoundedDouble f = geog_dwithin_grid_frac(&sg->g, n), P[2][3], V[2][3];
    geog_dwithin_grid_pos2(&sg->g, f, sg->g.taylor, P, V);
    int i = Min(k, 1);
    if (k > 1)
    {
      x[0] = x[1];
      g[0] = g[1];
    }
    x[i] = (double) n;
    g[i] = spheroid_grid_estimate(sg, P[0], P[1]) - sg->g.dist;
    if (k == 0)
    {
      /* A first step of one microsecond starts the secant */
      est = (double) n + ((n < b) ? 1.0 : -1.0);
      continue;
    }
    double next;
    if (! secant_next(x[0], g[0], x[1], g[1], &next))
      break;
    est = next;
    if (fabs(next - x[1]) < 0.5)
      break;
  }
  return fmin(fmax(est, (double) a), (double) b);
}

/**
 * @brief Hold the square of the chord @p c2 of a grid on the spheroid at the
 * microsecond @p n among the last chords the walk reads, in place of the
 * oldest
 */
static void
spheroid_grid_chord2_put(const SpheroidGrid *sg, int64 n, BoundedDouble c2)
{
  SpheroidState *st = sg->st;
  int k = st->nchords++ % SPHEROID_CHORDS;
  st->chord_at[k] = n;
  st->chord2[k] = c2;
}

/**
 * @brief Return the square of the chord on the unit sphere of the two
 * positions of a grid on the spheroid at the microsecond @p n, with its
 * bound, as #geog_dwithin_node reads it at the middle of a range
 */
static BoundedDouble
spheroid_grid_chord2_at(const SpheroidGrid *sg, int64 n)
{
  SpheroidState *st = sg->st;
  int held = Min(st->nchords, SPHEROID_CHORDS);
  for (int k = 0; k < held; k++)
    if (st->chord_at[k] == n)
      return st->chord2[k];
  BoundedDouble dp[3], dv[3];
  geog_dwithin_grid_diff(&sg->g, geog_dwithin_grid_frac(&sg->g, n),
    sg->g.taylor, dp, dv);
  BoundedDouble c2 = geog_dwithin_chord2(dp);
  spheroid_grid_chord2_put(sg, n, c2);
  return c2;
}

/**
 * @brief Return true where the square of the chord, monotone over the
 * microseconds [@p a, @p b], lies past one bound of #spheroid_chord2_side
 * at both ends, so that the range holds no crossing
 * @details A monotone chord over a range takes every value between its
 * values at the ends and no other. The middle @p m, whose chord @p c2m the
 * node has read, is an end of the two halves the walk reads next, which
 * read it from the chords the walk holds (#spheroid_grid_chord2_at)
 */
static bool
spheroid_grid_ends_one_side(const SpheroidGrid *sg, int64 a, int64 m,
  int64 b, BoundedDouble c2m)
{
  spheroid_grid_chord2_put(sg, m, c2m);
  BoundedDouble c2a = spheroid_grid_chord2_at(sg, a);
  if (! bd_valid(c2a))
    return false;
  int sa = spheroid_chord2_side(sg, c2a, 0.0);
  if (sa < 0)
    return false;
  BoundedDouble c2b = spheroid_grid_chord2_at(sg, b);
  return bd_valid(c2b) && spheroid_chord2_side(sg, c2b, 0.0) == sa;
}

/**
 * @brief Return what the node of the within walk (#dwithin_walk) of a
 * surface reads of the microseconds [@p a, @p b], at their middle @p m
 * @details The square of the chord on the unit sphere c2 is read at the
 * middle with its bound. With V a bound on |P1' - P2'| over the interval,
 * |P1' - P2'| at m plus w2 times the half width, and R a bound on |P1 - P2|,
 * |P1 - P2| at m plus V times the half width, |c2'| is at most 2 R V and
 * |c2''| at most 2 (V^2 + R w2) (#geog_dwithin_grid_reach,
 * #geog_dwithin_grid_monotone). No crossing lies in the interval where c2
 * lies past one chord of the surface over it (#spheroid_chord2_side): the one
 * chord of the distance on the sphere; on the spheroid those of the least
 * and the greatest radii of curvature, of the segment pair's own radii from
 * the first interval those of the whole ellipsoid leave open
 * (#spheroid_radii). Where c2 is monotone over the interval, on the sphere
 * the distance is too, a function of the chord, so that the interval holds
 * no crossing where its ends agree and one otherwise, which a search on the
 * exact signs of the microseconds dates (#grid_sign_within); on the
 * spheroid the geodesic distance is no function of the chord, so that the
 * interval holds none only where the chords of both its ends lie past one
 * of its chords (#spheroid_grid_ends_one_side). A middle whose chord lies
 * past one is split there. Otherwise the sphere splits the interval at the
 * exact sign of its middle, and the spheroid reads the geodesic distance s
 * over the interval with its derivative s' first: no crossing lies in the
 * interval where that enclosure lies on one side of the distance, and at
 * most one where s' keeps its sign, dated from the estimate of Newton's
 * step. Where neither holds, the distance at the middle bounds s over the
 * interval by the mean value theorem, s(m) + s'(I) (I - m), and states the
 * side the interval splits at; the spread of the azimuths that admits the
 * enclosure is read on the distance the chord at the middle states on the
 * sphere of radius a. Where the geodesic over the interval is not enclosed,
 * s is bound about
 * s(m) by the speeds of the two ends, at most (a^2 / b) om each
 * (#SpheroidGrid). The walk on the spheroid spends one of the segment's
 * nodes on every node it reads (#SPHEROID_MAX_NODES), its enclosures of the
 * geodesic leaving some intervals open down to single microseconds
 */
static DWithinNode
geog_dwithin_node(const void *ctx, int64 a, int64 m, int64 b, bool cross,
  double *est, int *side)
{
  const GeogDWithinSurface *sf = (const GeogDWithinSurface *) ctx;
  if (sf->z)
    return geog_height_node(sf, a, m, b, cross, est, side);
  const SpheroidGrid *sg = &sf->sg;
  const int64 D = sg->g.D;
  /* The chord only filters, so that it takes the cheaper sines on both
   * surfaces */
  BoundedDouble dp[3], dv[3], Pm[2][3], Vm[2][3];
  BoundedDouble fm = geog_dwithin_grid_frac(&sg->g, m);
  geog_dwithin_grid_pos2(&sg->g, fm, true, Pm, Vm);
  geog_dwithin_grid_diff_pv(Pm, Vm, dp, dv);
  BoundedDouble c2 = geog_dwithin_chord2(dp);
  double hw, Vb, Rb;
  double creach = geog_dwithin_grid_reach(&sg->g, dp, dv, a, m, b, &hw, &Vb,
    &Rb);
  if (bd_valid(c2) && isfinite(creach))
  {
    if (spheroid_chord2_side(sg, c2, creach) >= 0)
      return DWITHIN_NODE_NONE;
    /* The chords of the segment pair's own radii, set on the first range
     * those of the whole ellipsoid leave open */
    if (! sg->st->local)
    {
      double rlo, rhi;
      spheroid_radii(sg, sg->g.dist, &rlo, &rhi);
      spheroid_chords(sg, sg->g.dist, rlo, rhi);
      sg->st->local = true;
      if (spheroid_chord2_side(sg, c2, creach) >= 0)
        return DWITHIN_NODE_NONE;
    }
    *side = spheroid_chord2_side(sg, c2, 0.0);
    if (geog_dwithin_grid_monotone(&sg->g, dp, dv, hw, Vb, Rb))
    {
      /* Monotone over the range: on the sphere no crossing where the ends
       * agree, else one; on the spheroid none where the chords of both ends
       * lie past one of its chords */
      if (sf->sphere)
        return geog_dwithin_grid_one(ctx, a, m, b, cross, est, side);
      if (spheroid_grid_ends_one_side(sg, a, m, b, c2))
        return DWITHIN_NODE_NONE;
    }
    if (*side >= 0)
      return DWITHIN_NODE_SPLIT;
  }
  if (sf->sphere)
  {
    *side = geog_dwithin_surface_sign(sf, m);
    return (*side < 0) ? DWITHIN_NODE_FAIL : DWITHIN_NODE_SPLIT;
  }
  BoundedDouble fI = geog_dwithin_grid_frac_range(&sg->g, a, b), P[2][3], V[2][3];
  geog_dwithin_grid_pos2(&sg->g, fI, sg->g.taylor, P, V);
  BoundedDouble sm, dsI;
  if (! sg->st->gdset)
  {
    geod_init(&sg->st->gd, sg->a, sg->f.v);
    sg->st->gdset = true;
  }
  double slope = sg->om * sg->rhi * (1.0 + 8 * DBL_EPSILON);
  /* The azimuths of the geodesics over the interval spread over about the
   * reach of the positions divided by the distance: past 1/20 radian their
   * bracket leaves the sign of the derivative open, so that the walk splits
   * on the reach alone, never reading it. The distance is the one the chord
   * at the middle states on the sphere of radius a, an estimate */
  double sest = bd_valid(c2) ?
    2.0 * sg->a * asin(Min(1.0, sqrt(Max(c2.v, 0.0)) / 2.0)) : 0.0;
  BoundedDouble sI;
  bool okI = slope * hw < 0.05 * sest &&
    spheroid_distance_bounded(sg, P[0], V[0], P[1], V[1], sg->g.taylor,
      &sI, &dsI, NULL);
  if (okI)
  {
    if (spheroid_dist_side(sg, sI, 0.0) >= 0)
      return DWITHIN_NODE_NONE;
    if (bd_pos(dsI) || bd_neg_certain(dsI))
    {
      /* Monotone over the interval: no crossing where the ends agree, else
       * one, dated from Newton's step about the middle of the enclosure */
      if (! cross)
        return DWITHIN_NODE_NONE;
      *est = spheroid_grid_refine(sg, a, b,
        (double) m + (sg->g.dist - sI.v) / dsI.v * (double) D);
      return DWITHIN_NODE_ONE;
    }
    slope = Min(slope, bd_mag_up(dsI) * BD_INFLATE);
  }
  bool okm = spheroid_distance_bounded(sg, Pm[0], Vm[0], Pm[1], Vm[1],
    sg->g.taylor, &sm, NULL, NULL);
  double move = slope * hw * BD_INFLATE;
  if (okm && spheroid_dist_side(sg, sm, move) >= 0)
    return DWITHIN_NODE_NONE;
  /* Where the bounded doubles do not read the distance at the middle, as at a
   * pole, the pairs of doubles state whether it stays on one side */
  if (! okm && move < sg->g.dist &&
      (geog_spheroid_dwithin_at_dd(sg->g.ends[0], sg->g.ends[1],
         sg->g.ends[2], sg->g.ends[3], sg->g.dist, sg->a, sg->b, D, m, D, m,
         move, -1.0) == 0 ||
       geog_spheroid_dwithin_at_dd(sg->g.ends[0], sg->g.ends[1],
         sg->g.ends[2], sg->g.ends[3], sg->g.dist, sg->a, sg->b, D, m, D, m,
         - move, -1.0) == 1))
    return DWITHIN_NODE_NONE;
  /* The side of the middle, from the distance read there where it decides
   * it, the chord having left it open */
  *side = okm ? spheroid_dist_side(sg, sm, 0.0) : -1;
  if (*side < 0)
    *side = geog_dwithin_surface_sign(sf, m);
  return (*side < 0) ? DWITHIN_NODE_FAIL : DWITHIN_NODE_SPLIT;
}

/**
 * @brief Return true where two geography point segments are within a
 * distance on the sphere or on the spheroid at the microsecond @p n of a
 * segment of @p D microseconds, set in @p result, decided exactly
 * @details The geodetic twin of #point_motion_dwithin_at_exact. Each segment
 * moves along the great circle of its ends at a constant angular speed
 * (#GeogSegmPair); on the sphere the two are within the distance where the
 * square of the chord of their positions is at most 4 sin^2(d / 2R), and on
 * the spheroid where the geodesic distance of their positions is at most the
 * distance (#GeogDWithinSurface), read with the bounds of the correctly
 * rounded trigonometry of core-math/ (#bd_sincos_deg, #bd_sincos_rad,
 * #bd_atan2), no position being constructed
 * @param[in] a0,a1 Ends of the first segment, longitude and latitude
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] z Heights of the four ends, in the order of the ends, which
 * enter the distance, or NULL
 * @param[in] dist Distance in the units of the semi-axes, positive
 * @param[in] a,b Semi-axes of the ellipsoid, equal for a sphere
 * @param[in] D Duration of the segment in microseconds
 * @param[in] n Microsecond from the start of the segment
 * @param[out] result True where the two are within the distance
 * @return False where an end pair is antipodal or no precision decides it
 * @pre `0 < D`, `0 <= n <= D`
 */
bool
geog_motion_dwithin_at_exact(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, const double *z, double dist,
  double a, double b, int64 D, int64 n, bool *result)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  GeogDWithinSurface sf;
  if (! geog_dwithin_surface_set(&sf, a0, a1, b0, b1, z, dist, a, b, D))
    return false;
  int sign = geog_dwithin_surface_sign(&sf, n);
  if (sign < 0)
    return false;
  *result = (sign == 1);
  return true;
}

/**
 * @brief Return the number of crossings of a distance on the sphere or on
 * the spheroid by two geography point segments over a segment of @p D
 * microseconds, each dated in @p dated by the microsecond from the start of
 * the segment at which the two are within on its side, the first within for
 * a crossing entering the distance and the last for one leaving it, with in
 * @p after the value the two take after it, decided exactly; -1 where an end
 * pair is antipodal, a sign is not decided or more than @p maxcross
 * crossings are found
 * @details The geodetic twin of #point_motion_dwithin_period_exact, whose
 * distance is not convex in time, so that the two segments may come within
 * the distance and leave it several times. The answer at every microsecond
 * is the exact one (#geog_motion_dwithin_at_exact), so that a within period
 * holds exactly the whole microseconds at which the two are within, as
 * #point_motion_dwithin_period_exact states a planar one, and a touch
 * between two microseconds states no instant (#dwithin_walk). The two
 * surfaces read one node and one sign (#GeogDWithinSurface); on the sphere a
 * segment against a point at rest is split at the one extremum of their
 * distance (#geog_dwithin_grid_vertex)
 * @param[in] a0,a1 Ends of the first segment, longitude and latitude
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] z Heights of the four ends, in the order of the ends, which
 * enter the distance, or NULL
 * @param[in] dist Distance in the units of the semi-axes, positive
 * @param[in] a,b Semi-axes of the ellipsoid, equal for a sphere
 * @param[in] D Duration of the segment in microseconds
 * @param[out] in0 Whether the two are within the distance at the start
 * @param[out] dated Microseconds dating the crossings, increasing
 * @param[out] after Values after each crossing
 * @param[in] maxcross Number of crossings @p dated holds
 * @pre `0 < D`
 */
int
geog_motion_dwithin_crossings_exact(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, const double *z, double dist,
  double a, double b, int64 D, bool *in0, int64 *dated, bool *after,
  int maxcross)
{
  assert(D > 0); assert(dist > 0.0);
  GeogDWithinSurface sf;
  if (! geog_dwithin_surface_set(&sf, a0, a1, b0, b1, z, dist, a, b, D))
    return -1;
  int s0 = geog_dwithin_surface_sign(&sf, 0),
    s1 = geog_dwithin_surface_sign(&sf, D);
  if (s0 < 0 || s1 < 0)
    return -1;
  *in0 = (s0 == 1);
  int count = 0;
  const GeogDWithinGrid *g = &sf.sg.g;
  if (g->all)
    return 0;
  DWithinWalker w = { &sf, &geog_dwithin_node, &geog_dwithin_within_sign,
    (sf.sphere && ! sf.z) ? NULL : &sf.sg.nodes };
  /* A segment and a point at rest on the sphere: the distance, a function
   * of the chord, is monotone on each side of the one extremum of the chord
   * (#geog_dwithin_grid_vertex), so that each side holds at most one
   * crossing, and the walk reads the bracket of the extremum alone, as
   * #dwithin_quadratic_period splits a planar segment at its vertex. The
   * geodesic distance on the spheroid is no function of the chord, so that
   * the extremum of the chord bounds none of its crossings there, and the
   * heights move the distance too */
  if (sf.sphere && ! sf.z)
  {
    int64 lo, hi;
    if (g->rest[0] != g->rest[1] && geog_dwithin_grid_vertex(g, &lo, &hi))
    {
      DWithinWalker w1 = { &sf, &geog_dwithin_grid_one,
        &geog_dwithin_within_sign, NULL };
      int slo = (lo == 0) ? s0 : geog_dwithin_surface_sign(&sf, lo);
      int shi = (hi == D) ? s1 : (hi == lo) ? slo :
        geog_dwithin_surface_sign(&sf, hi);
      if (slo < 0 || shi < 0 ||
          ! dwithin_walk(&w1, 0, lo, s0 == 1, slo == 1, dated, after, &count,
            maxcross) ||
          ! dwithin_walk(&w, lo, hi, slo == 1, shi == 1, dated, after,
            &count, maxcross) ||
          ! dwithin_walk(&w1, hi, D, shi == 1, s1 == 1, dated, after, &count,
            maxcross))
        return -1;
      return count;
    }
  }
  if (! dwithin_walk(&w, 0, D, s0 == 1, s1 == 1, dated, after, &count,
      maxcross))
    return -1;
  return count;
}

/*****************************************************************************
 * Within distance of a geography point segment and an edge of a geography
 *
 * The geodetic twin of #point_motion_segm_dwithin_period_exact. The nearest
 * point of an edge lies inside it over the lune between the planes through
 * its ends orthogonal to its great circle, where the distance is the one to
 * that circle, and at the nearer end elsewhere. Over a segment, the sine of
 * the angle to the circle and the sides of the two planes are each one
 * sinusoid of the angle of the segment, so that the node of the walk reads
 * the sinusoids inside the lune and hands the interval to the node of the two
 * points (#geog_dwithin_node) outside it.
 *
 * The distance to an edge on the spheroid is the least geodesic distance over
 * its points, the positions of its great circle. The least distance on the
 * unit sphere, scaled by the radii of curvature, answers where it lies clear
 * of the distance; elsewhere the point of the edge nearest on the spheroid is
 * read (#spheroid_edge_nearest).
 *****************************************************************************/

/* A sinusoid c cos(t) + s sin(t) of the angle t a segment has swept, the dot
 * product of its position with a vector, and a bound on its amplitude */
typedef struct
{
  BoundedDouble c, s;
  double m;
} GeogSinusoid;

/**
 * @brief A geography point segment and an edge of a geography
 */
typedef struct
{
  GeogDWithinSurface end[2]; /**< The segment against the start and the end of
                                  the edge at rest */
  GeogDWithinSurface edge;   /**< The segment against the edge, whose points
                                  the spheroid reads */
  const POINT2D *a, *b;      /**< Ends of the edge */
  GeogSinusoid sine;         /**< Sine of the angle to the great circle of the
                                  edge */
  GeogSinusoid lune[2];      /**< Sides of the planes through the start and
                                  the end of the edge, positive on its side */
  GeogSinusoid nearer;       /**< Positive nearer the start than the end */
  BoundedDouble lim_in;      /**< Sine of the angle to the great circle
                                  within which every position is within the
                                  distance of it */
  BoundedDouble lim_out;     /**< Sine beyond which none is, the same on the
                                  sphere */
  bool quarter;              /**< True for a distance of a quarter turn or
                                  more, which every position is within of the
                                  great circle */
  int64 nodes;               /**< Nodes the walk may still read */
} GeogDWithinEdge;

/* The sinusoid of the dot product of the first segment of a grid with @p M */
static GeogSinusoid
geog_sinusoid_set(const GeogDWithinGrid *g, const BoundedDouble *M)
{
  GeogSinusoid q;
  q.c = bd_dot3(g->A[0], M);
  q.s = g->rest[0] ? bd_const(0.0) : bd_dot3(g->C[0], M);
  double x = bd_mag_up(q.c), y = bd_mag_up(q.s);
  q.m = sqrt(x * x + y * y) * BD_INFLATE;
  return q;
}

/* The value of a sinusoid at the angle of sine @p st and cosine @p ct */
static inline BoundedDouble
geog_sinusoid_at(const GeogSinusoid *q, BoundedDouble st, BoundedDouble ct)
{
  return bd_add(bd_mul(q->c, ct), bd_mul(q->s, st));
}

/* The derivative of a sinusoid with respect to its angle */
static inline BoundedDouble
geog_sinusoid_slope(const GeogSinusoid *q, BoundedDouble st,
  BoundedDouble ct)
{
  return bd_sub(bd_mul(q->s, ct), bd_mul(q->c, st));
}

/* 1 or -1 where a value @p v moving by at most @p reach keeps the sign, 0
 * where it may not */
static inline int
geog_sinusoid_side(BoundedDouble v, double reach)
{
  if (! bd_valid(v))
    return 0;
  return (bd_low(v) > reach) ? 1 : ((bd_high(v) < - reach) ? -1 : 0);
}

/**
 * @brief Set the unit normal of the great circle of an edge from @p a, whose
 * bounded trigonometry is @p arc
 * @details The formula of #robust_cross_product on the bounded trigonometry
 * of the edge (#bd_geogsegm_arc), each of whose products keeps its relative
 * accuracy where the two are near each other, divided by the sine of the
 * angle between them
 */
static void
bd_geogedge_normal(const POINT2D *a, const GeogArcBounds *arc,
  BoundedDouble *N)
{
  BoundedDouble slo, clo, two = bd_const(2.0);
  bd_sincos_deg(a->x, 0.0, 0.0, &slo, &clo);
  /* The longitude halfway, that of a plus half the difference */
  BoundedDouble sm = bd_add(bd_mul(slo, arc->cd), bd_mul(clo, arc->sd));
  BoundedDouble cm = bd_sub(bd_mul(clo, arc->cd), bd_mul(slo, arc->sd));
  BoundedDouble u = bd_mul(bd_mul(arc->sh, arc->ch), arc->cd);
  BoundedDouble v = bd_mul(bd_mul(arc->sq, arc->cq), arc->sd);
  BoundedDouble X[3] = { bd_sub(bd_mul(u, sm), bd_mul(v, cm)),
    bd_neg(bd_add(bd_mul(u, cm), bd_mul(v, sm))),
    bd_mul(bd_mul(arc->ca, arc->cb), bd_mul(arc->sd, arc->cd)) };
  for (int i = 0; i < 3; i++)
    N[i] = bd_div(bd_mul(two, X[i]), arc->sinom);
  return;
}

/* The vector product of two vectors of three bounded doubles */
static inline void
bd_cross3(const BoundedDouble *x, const BoundedDouble *y, BoundedDouble *r)
{
  r[0] = bd_sub(bd_mul(x[1], y[2]), bd_mul(x[2], y[1]));
  r[1] = bd_sub(bd_mul(x[2], y[0]), bd_mul(x[0], y[2]));
  r[2] = bd_cross2(x, y);
  return;
}

/**
 * @brief Return the sine of the angle of a distance over a radius up to a
 * quarter turn, read from its half, setting @p quarter to true, where given,
 * where the angle is past it
 * @details M_PI_4 is below pi / 4 and its next double above it, so that a
 * bound past M_PI_4 is past the quarter turn. An angle whose bound holds the
 * quarter turn has a sine in [1/2, 1], which leaves every value above 1/2 to
 * the exact signs
 */
static BoundedDouble
geog_edge_sine(double dist, double radius, bool *quarter)
{
  BoundedDouble x = bd_half_angle(dist, radius), sx, cx;
  if (quarter)
    *quarter = bd_low(x) > M_PI_4;
  if (! (bd_high(x) < M_PI_4))
    return bd_of_range(0.5, 1.0);
  bd_sincos_rad(x, &sx, &cx);
  return bd_mul(bd_const(2.0), bd_mul(sx, cx));
}

/**
 * @brief Set a geography point segment against an edge over a segment of
 * @p D microseconds
 * @return False where the segment is too long for the grid or an end pair is
 * antipodal
 */
static bool
geog_dwithin_edge_set(GeogDWithinEdge *ed, const POINT2D *p0,
  const POINT2D *p1, const POINT2D *a, const POINT2D *b, double dist,
  double sa, double sb, int64 D)
{
  if (! geog_dwithin_surface_set(&ed->end[0], p0, p1, a, a, NULL, dist, sa, sb,
        D) ||
      ! geog_dwithin_surface_set(&ed->end[1], p0, p1, b, b, NULL, dist, sa, sb,
        D) || lonlat_same_position(a, b, true))
    return false;
  ed->a = a;
  ed->b = b;
  ed->nodes = SPHEROID_MAX_NODES;
  const GeogDWithinGrid *g = &ed->end[0].sg.g;
  const BoundedDouble *A = g->A[1], *B = ed->end[1].sg.g.A[1];
  GeogArcBounds arc;
  bd_geogsegm_arc(a->x, a->y, b->x, b->y, &arc);
  if (! ed->end[0].sphere &&
      ! geog_dwithin_surface_set(&ed->edge, p0, p1, a, b, NULL, dist, sa, sb, D))
    return false;
  BoundedDouble N[3], M[3];
  bd_geogedge_normal(a, &arc, N);
  ed->sine = geog_sinusoid_set(g, N);
  bd_cross3(N, A, M);
  ed->lune[0] = geog_sinusoid_set(g, M);
  bd_cross3(B, N, M);
  ed->lune[1] = geog_sinusoid_set(g, M);
  bd_sub3(A, B, M);
  ed->nearer = geog_sinusoid_set(g, M);
  /* The angles d / Rhi and d / Rlo of the distance, one on the sphere */
  const SpheroidGrid *sg = &ed->end[0].sg;
  bool sphere = ed->end[0].sphere;
  ed->quarter = false;
  ed->lim_out = geog_edge_sine(dist, sphere ? sa : sg->rlo, &ed->quarter);
  ed->lim_in = sphere ? ed->lim_out : geog_edge_sine(dist, sg->rhi, NULL);
  return true;
}

/* Set the sine and the cosine of the angle a segment has swept at the
 * microsecond @p n */
static inline void
geog_dwithin_edge_angle(const GeogDWithinGrid *g, int64 n, BoundedDouble *st,
  BoundedDouble *ct)
{
  bd_sincos_rad_by(bd_mul(g->om[0], geog_dwithin_grid_frac(g, n)), true, st,
    ct);
  return;
}

/* A sign of a segment against an edge at the microsecond @p n, on bounded
 * pairs of doubles, then on intervals of exact values */
static int
geog_dwithin_edge_exact(const GeogDWithinEdge *ed, int64 n,
  GeogEdgeSign which)
{
  const GeogDWithinGrid *g = &ed->end[0].sg.g;
  int w = geog_segm_edge_sign_at_dd(g->ends[0], g->ends[1], ed->a, ed->b,
    g->dist, g->radius, g->D, n, which);
  return (w != 2) ? w : geog_segm_edge_sign_at_wide(g->ends[0], g->ends[1],
    ed->a, ed->b, g->dist, g->radius, g->D, n, which);
}

/* The points of an edge #spheroid_edge_nearest reads, as fractions of it */
#define SPHEROID_EDGE_FRAC (INT64CONST(1) << 51)
/* The greatest number of points it reads */
#define SPHEROID_EDGE_STEPS 12
/* The angle by which a point of an edge is moved where the geodesic to it is
 * not read, as next to the equator */
#define SPHEROID_EDGE_SHIFT 1e-12
/* The sine from the axis below which a position is read as next to a pole */
#define SPHEROID_EDGE_POLE 1e-12

/* The geodesic distance @p s of the position @p P to the point @p m of an
 * edge, and its derivative @p ds with respect to the fraction of the edge */
static bool
spheroid_edge_distance(const GeogDWithinEdge *ed, const BoundedDouble *P,
  int64 m, BoundedDouble *s, BoundedDouble *ds)
{
  const SpheroidGrid *sg = &ed->edge.sg;
  const BoundedDouble zero = bd_const(0.0), V0[3] = { zero, zero, zero };
  BoundedDouble Q[3], V[3],
    f = bd_const((double) m / (double) SPHEROID_EDGE_FRAC);
  geog_dwithin_grid_pos_by(&sg->g, 1, f, false, Q, V);
  return spheroid_distance_bounded(sg, P, V0, Q, V, false, s, ds, NULL) &&
    bd_valid(*s) && bd_valid(*ds);
}

/* The points read of an edge for a position: an enclosure of its least
 * distance, and the point the precise tiers read, whose distance exceeds the
 * least one by at most the slack */
typedef struct
{
  double lo, hi;             /**< Bounds of the least distance */
  int64 m;                   /**< Point, a fraction of #SPHEROID_EDGE_FRAC */
  double slack;              /**< Bound on its excess over the least one */
} SpheroidEdgeNearest;

/* Whether the bounds #spheroid_edge_nearest states of the second derivative of
 * the distance to the points of an edge hold on a spheroid */
static bool
spheroid_edge_bounds_hold(const SpheroidGrid *sg)
{
  return sg->a >= sg->b && bd_mag_up(sg->ep2) < 1.0;
}

/**
 * @brief Set the least geodesic distance on the spheroid from a position to an
 * edge, enclosed, and a point of the edge next to the nearest one
 * @details Let f be the distance to the point at the angle t of the edge on
 * the unit sphere. Its second derivative is Hess(V, V) + <grad, A>, V the
 * velocity on the ellipsoid, between Rlo = b^2 / a and Rhi = a^2 / b long, and
 * A its covariant acceleration. The Hessian of a distance s is 0 along the
 * geodesic and between cot(s / Rlo) / Rlo and 1 / s across it, the Gaussian
 * curvature being positive and at most 1 / b^2 <= 1 / Rlo^2, up to
 * s = 1.55 Rlo here. With the metric M^2 dphi^2 + N^2 cos^2 phi dlambda^2 a
 * great circle of the unit sphere has the acceleration
 * M sin phi cos phi (3 e^2 / W^2 v^2 + (e'^2 (2 + e'^2 cos^2 phi) -
 * (N / M)^2 e^2 / W^2) u^2) northward and 2 N e^2 sin phi cos phi / W^2 u v
 * eastward for the unit velocity (v, u), W^2 = 1 - e^2 sin^2 phi, which is
 * below 2 Rhi e'^2 for e'^2 below 1: the first is at most 3/2 Rhi e'^2, the
 * greater of its factors being 3 e'^2 there, and the second Rhi e'^2 / 2.
 * Hence, where |f'| is at most Rlo / 2,
 * mu = 3/4 Rlo cot(f / Rlo) - 2 Rhi e'^2 <= f'' <= Rhi^2 / f + 2 Rhi e'^2, mu
 * positive here: f' never comes back below Rlo / 2 past it, so that f has one
 * least value over the edge, at least f(c) - f'(c)^2 / (2 mu) for every point
 * c, and f(c) where c is an end from which f increases.
 *
 * Next to the equator the geodesic to the nearest point is not read, or with
 * wide bounds. The derivative at the point a step of Newton's method leads to
 * is bounded there from the one at the point read and the bounds of f''
 * @param[in] ed Segment and edge
 * @param[in] P Position on the unit sphere
 * @param[out] nst Least distance and point
 * @return False where the bounds do not hold it, the point nearest on the unit
 * sphere being set in @p nst
 */
static bool
spheroid_edge_nearest(const GeogDWithinEdge *ed, const BoundedDouble *P,
  SpheroidEdgeNearest *nst)
{
  const SpheroidGrid *sg = &ed->edge.sg;
  const GeogDWithinGrid *g = &sg->g;
  const int64 M = SPHEROID_EDGE_FRAC;
  /* Factors that round a few products up and down */
  const double up = 1.0 + 0x1p-40, down = 1.0 - 0x1p-40;
  double om = g->om[1].v, acc = 2.0 * sg->rhi * bd_mag_up(sg->ep2) * up;
  /* The nearest point on the unit sphere */
  double t = atan2(bd_dot3(P, g->C[1]).v, bd_dot3(P, g->A[1]).v) / om;
  if (t < 0.0 || t > 1.0)
    t = (bd_dot3(P, ed->end[0].sg.g.A[1]).v >=
      bd_dot3(P, ed->end[1].sg.g.A[1]).v) ? 0.0 : 1.0;
  int64 c = llrint(t * (double) M),
    shift = llrint(Min(SPHEROID_EDGE_SHIFT / om, 0.25) * (double) M);
  nst->lo = 0.0;
  nst->hi = nst->slack = INFINITY;
  nst->m = c;
  if (! spheroid_edge_bounds_hold(sg))
    return false;
  bool shifted = false;
  for (int i = 0; i < SPHEROID_EDGE_STEPS; i++)
  {
    BoundedDouble d, dd;
    if (! spheroid_edge_distance(ed, P, c, &d, &dd))
    {
      if (shifted)
        break;
      shifted = true;
      c += (c < M / 2) ? shift : - shift;
      if (! spheroid_edge_distance(ed, P, c, &d, &dd))
        break;
    }
    double dlo = bd_low(d), dhi = bd_high(d);
    if (! (dlo > 0.0) || ! (dhi < 1.55 * sg->rlo))
      break;
    nst->hi = Min(nst->hi, dhi);
    /* The derivatives with respect to the angle */
    double f1lo = bd_low(dd) / om, f1hi = bd_high(dd) / om;
    double pad = Max(fabs(f1lo), fabs(f1hi)) * (up - 1.0);
    f1lo -= pad;
    f1hi += pad;
    /* The step of Newton's method with the second derivative on a sphere */
    double x = d.v / sg->a, sl = dd.v / (om * sg->a),
      second = (1.0 - Min(sl * sl, 0.99)) / tan(x) * sg->a;
    double next = (double) c / (double) M - dd.v / (om * om * second);
    int64 nc = llrint(Max(0.0, Min(1.0, next)) * (double) M);
    /* The point read, then the one the step leads to */
    for (int k = 0; k < 2; k++)
    {
      int64 p = k ? nc : c;
      double h = (double) (p - c) / (double) M * om, ha = fabs(h) * up;
      double plo = dlo - sg->rhi * ha * up, phi = dhi + sg->rhi * ha * up;
      if (! (plo > 0.0) || ! (phi < 1.55 * sg->rlo))
        continue;
      double most = (sg->rhi * sg->rhi / plo + acc) * up,
        mu = 0.75 * sg->rlo / tan(phi / sg->rlo) * down - acc;
      double slope = Max(fabs(f1lo), fabs(f1hi)) + ha * most * up, exc;
      if (! (mu > 0.0))
        continue;
      /* An end from which f increases, however steep: at the start the step
       * goes back and f' lessens by at most ha most, and at the end it goes
       * forth and f' grows by at most as much */
      double turn = (ha * most + (Max(fabs(f1lo), fabs(f1hi)) + ha * most) *
        (up - 1.0)) * up;
      if ((p == 0 && f1lo - turn >= 0.0) || (p == M && f1hi + turn <= 0.0))
      {
        nst->lo = Max(nst->lo, plo * down);
        nst->m = p;
        nst->slack = 0.0;
        continue;
      }
      if (! (slope <= sg->rlo / 2.0))
        continue;
      /* The bounds of f'' between the two, sharper than mu */
      double least = ((sg->rlo * sg->rlo - slope * slope * up) / sg->rlo) /
        tan(phi / sg->rlo) * down - acc;
      least = Max(least, mu);
      double glo = f1lo + (h >= 0.0 ? h * least * down : h * most * up),
        ghi = f1hi + (h >= 0.0 ? h * most * up : h * least * down);
      double gpad = (Max(fabs(f1lo), fabs(f1hi)) + ha * most) * (up - 1.0);
      glo -= gpad;
      ghi += gpad;
      double gm = Max(fabs(glo), fabs(ghi));
      exc = gm * gm / (2.0 * mu) * up;
      nst->lo = Max(nst->lo, (plo - exc) * down);
      if (exc < nst->slack)
      {
        nst->m = p;
        nst->slack = exc;
      }
    }
    if (nc == c || nst->slack == 0.0 || fabs(dd.v) <= 2.0 * dd.e)
      break;
    c = nc;
  }
  if (isfinite(nst->slack))
    return true;
  /* Next to a pole no geodesic is read from P. The distance from the pole
   * increases with the angle to it, so that the point t nearest on the unit
   * sphere, read within 1e-14, is the nearest one but for Rhi times that, and
   * P is within Rhi rho pi / 2 of the pole, rho its sine from the axis */
  double rho = bd_mag_up(P[0]) + bd_mag_up(P[1]);
  if (! (rho < SPHEROID_EDGE_POLE))
    return false;
  nst->lo = 0.0;
  nst->hi = INFINITY;
  nst->m = llrint(t * (double) M);
  nst->slack = sg->rhi * (4.0 * rho + 1e-14) * up;
  return true;
}

/* The number of steps #spheroid_edge_refine takes */
#define SPHEROID_REFINE_STEPS 6

/**
 * @brief Move the point of an edge next to the nearest one at the microsecond
 * @p n closer to it, on the precise tiers, and bound its excess again
 * @details The distances at the points c - h, c and c + h state the quotients
 * l and r on either side of c. Where both are at most Rlo / 4 in magnitude,
 * |f'(c)| is below Rlo / 2, past which f' does not come back
 * (#spheroid_edge_nearest), so that f' increases about c, l <= f'(c) <= r and
 * the excess is at most max(|l|, |r|)^2 / (2 mu). At an end of the edge from
 * which f increases, f lies above the line of the next two points, so that the
 * excess is at most the second difference of the three. Where the quotient next
 * to an end exceeds what f' varies by over h, f'' being at most
 * Rhi^2 / f + 2 Rhi e'^2, f increases from that end however steep, and the end
 * is the nearest point
 * @param[in] ed Segment and edge
 * @param[in] n Microsecond
 * @param[in] wide True to read the distances past the pairs of doubles where
 * these do not hold them closely (#geog_spheroid_distance_at)
 * @param[in,out] nst Point and slack, the least slack read being kept
 */
static void
spheroid_edge_refine(const GeogDWithinEdge *ed, int64 n, bool wide,
  SpheroidEdgeNearest *nst)
{
  const SpheroidGrid *sg = &ed->edge.sg;
  const GeogDWithinGrid *g = &sg->g;
  const int64 M = SPHEROID_EDGE_FRAC;
  const double up = 1.0 + 0x1p-40, down = 1.0 - 0x1p-40;
  double om = g->om[1].v, acc = 2.0 * sg->rhi * bd_mag_up(sg->ep2) * up;
  int64 c = nst->m;
  if (! spheroid_edge_bounds_hold(sg))
    return;
  for (int i = 0; i < SPHEROID_REFINE_STEPS; i++)
  {
    DDBound f[3];
    if (! geog_spheroid_distance_at(g->ends[0], g->ends[1], g->ends[2],
          g->ends[3], sg->a, sg->b, g->D, n, M, c, wide,
          &f[1]))
      return;
    /* The step where the bound e of the distance f, e / h in the quotients,
     * weighs as much as the curvature, a^2 h / f, 1e-7 f / a at least */
    double y = ddb_mag_up(f[1]);
    y = Max(1e-7 * y, sqrt(y * f[1].e)) / (sg->a * om);
    int64 h = llrint(Min(y, 0.125) * (double) M);
    h = Max(h, 1);
    /* The middle of the three points, within the edge */
    int64 p = Max(h, Min(M - h, c));
    for (int k = 0; k < 3; k++)
      if (! geog_spheroid_distance_at(g->ends[0], g->ends[1], g->ends[2],
            g->ends[3], sg->a, sg->b, g->D, n, M, p + (k - 1) * h, wide,
            &f[k]))
        return;
    double top = ddb_mag_up(f[1]) + sg->rhi * om * (double) h / (double) M *
      up;
    if (! (top < 1.55 * sg->rlo))
      return;
    double mu = 0.75 * sg->rlo / tan(top / sg->rlo) * down - acc,
      ha = (double) h / (double) M * om;
    DDBound dl = ddb_sub(f[1], f[0]), dr = ddb_sub(f[2], f[1]);
    double slope = Max(ddb_mag_up(dl), ddb_mag_up(dr)) / ha * up;
    if (! (mu > 0.0))
      return;
    double least = f[1].hi - f[1].e - sg->rhi * ha * up;
    if (least > 0.0)
    {
      double turn = ha * ha * (sg->rhi * sg->rhi / least + acc) * up;
      if ((p == h && dl.hi * down - dl.e > turn) ||
          (p == M - h && - dr.hi * down - dr.e > turn))
      {
        nst->m = (p == h) ? 0 : M;
        nst->slack = 0.0;
        return;
      }
    }
    /* Farther from the nearest point only the step below is taken */
    bool gentle = slope <= sg->rlo / 4.0;
    double exc = slope * slope / (2.0 * mu) * up;
    int64 q = p;
    if (gentle && ((p == h && ddb_sign(dl) > 0) ||
        (p == M - h && ddb_sign(dr) < 0)))
    {
      q = (p == h) ? 0 : M;
      exc = ddb_mag_up(ddb_sub(dr, dl));
    }
    if (gentle && exc < nst->slack)
    {
      nst->m = q;
      nst->slack = exc;
    }
    /* The foot of the perpendicular on a sphere, from any slope */
    double second = sg->a / tan(f[1].hi / sg->a),
      mean = (dl.hi + dr.hi) / (2.0 * ha);
    double next = (double) p - mean / second / om * (double) M;
    int64 nc = llrint(Max(0.0, Min((double) M, next)));
    if (nc == p || q != p)
      return;
    c = nc;
  }
}

/* 1 or 0 where the least distance of an edge at the microsecond @p n is within
 * the distance or beyond it, from the point and the slack of @p nst on the two
 * precise tiers of two geography points, the point of the edge being one of its
 * great circle at a rational fraction; -1 where they do not state it */
static int
spheroid_edge_point_sign(const GeogDWithinEdge *ed, int64 n,
  const SpheroidEdgeNearest *nst)
{
  const SpheroidGrid *sg = &ed->edge.sg;
  const GeogDWithinGrid *g = &sg->g;
  for (int k = 0; k < 2; k++)
  {
    /* Within at the point, then beyond by the slack */
    double add = k ? nst->slack : 0.0;
    int w = geog_spheroid_dwithin_at_dd(g->ends[0], g->ends[1], g->ends[2],
      g->ends[3], g->dist, sg->a, sg->b, g->D, n, SPHEROID_EDGE_FRAC, nst->m,
      add, -1.0);
    if (w == 2)
      w = geog_spheroid_dwithin_at_wide(g->ends[0], g->ends[1], g->ends[2],
        g->ends[3], g->dist, sg->a, sg->b, g->D, n, SPHEROID_EDGE_FRAC,
        nst->m, add, -1.0);
    if (w == 2)
      return -1;
    if (w == (k ? 0 : 1))
      return w;
    if (k == 0 && nst->slack == 0.0)
      return 0;
  }
  return -1;
}

/**
 * @brief Return 1 or 0 where a segment is within the distance of an edge on
 * the spheroid at the microsecond @p n, or not, decided exactly, -1 where no
 * precision decides it
 * @details The position is within the distance where one point of the edge is
 * (#spheroid_edge_nearest), and beyond it where the distance to that point is
 * beyond it by the bound on its excess. The signs are read on bounded doubles,
 * then on the two precise tiers (#spheroid_edge_point_sign), at a point brought
 * closer to the nearest one where they leave it open (#spheroid_edge_refine)
 * @param[in] ed Segment and edge
 * @param[in] n Microsecond
 * @param[in] side Sides of the lune of the edge
 */
static int
spheroid_edge_sign(const GeogDWithinEdge *ed, int64 n, const int *side)
{
  const SpheroidGrid *sg = &ed->edge.sg;
  const GeogDWithinGrid *g = &sg->g;
  BoundedDouble P[3], V[3];
  geog_dwithin_grid_pos_by(g, 0, geog_dwithin_grid_frac(g, n), false, P, V);
  /* The chords to the ends, the nearest points on the unit sphere outside
   * the lune */
  bool beyond = side[0] < 0 || side[1] < 0;
  for (int k = 0; k < 2; k++)
  {
    int w = spheroid_chord_side(&ed->end[k].sg, P, ed->end[k].sg.g.A[1]);
    if (w == 1)
      return 1;
    beyond = beyond && w == 0;
  }
  if (beyond)
    return 0;
  SpheroidEdgeNearest nst;
  bool found = spheroid_edge_nearest(ed, P, &nst);
  if (found)
  {
    if (nst.hi <= g->dist)
      return 1;
    if (nst.lo > g->dist)
      return 0;
    int w = spheroid_edge_point_sign(ed, n, &nst);
    if (w >= 0)
      return w;
  }
  /* The point the bounded doubles state is not close enough */
  int w = -1;
  for (int k = 0; k < 2 && w < 0; k++)
  {
    double slack = nst.slack;
    spheroid_edge_refine(ed, n, k == 1, &nst);
    if (nst.slack < slack)
      w = spheroid_edge_point_sign(ed, n, &nst);
    /* At a distance of 0 of an end, as at a pole, it is read alone */
    if (w < 0 && k == 0 && (geog_dwithin_surface_sign(&ed->end[0], n) == 1 ||
        geog_dwithin_surface_sign(&ed->end[1], n) == 1))
      w = 1;
  }
  return w;
}

/**
 * @brief Return 1 or 0 where a segment is within the distance of an edge at
 * the microsecond @p n, or not, decided exactly, -1 where no precision
 * decides it
 * @details The position is within the distance of the edge where it is within
 * the distance of one of its ends, or within that of its great circle on the
 * inner side of both planes of its lune. Away from the great circle it is
 * beyond the edge, and outside the lune its ends alone decide. The planes are
 * read last, where the position is within the distance of the circle and
 * beyond the two ends: a position on the plane of an end is nearest to that
 * end, at the distance of the circle, so that no side read there is 0
 */
static int
geog_dwithin_edge_sign(const GeogDWithinEdge *ed, int64 n)
{
  const GeogDWithinGrid *g = &ed->end[0].sg.g;
  if (g->all)
    return 1;
  BoundedDouble st, ct;
  geog_dwithin_edge_angle(g, n, &st, &ct);
  int strip = 1;
  if (! ed->quarter)
  {
    BoundedDouble v = geog_sinusoid_at(&ed->sine, st, ct);
    v.v = fabs(v.v);
    strip = bd_reach_side(v, 0.0, ed->lim_in, ed->lim_out);
    if (strip == 0)
      return 0;
  }
  int side[2];
  for (int k = 0; k < 2; k++)
    side[k] = geog_sinusoid_side(geog_sinusoid_at(&ed->lune[k], st, ct), 0.0);
  bool inside = side[0] > 0 && side[1] > 0;
  if (inside && strip == 1)
    return 1;
  if (! ed->end[0].sphere)
    return spheroid_edge_sign(ed, n, side);
  if (! inside)
  {
    for (int k = 0; k < 2; k++)
    {
      int w = geog_dwithin_surface_sign(&ed->end[k], n);
      if (w != 0)
        return w;
    }
    if (side[0] < 0 || side[1] < 0)
      return 0;
  }
  if (strip != 1)
  {
    strip = geog_dwithin_edge_exact(ed, n, GEOG_EDGE_STRIP);
    if (strip != 1)
      return (strip == 2) ? -1 : 0;
  }
  for (int k = 0; k < 2; k++)
  {
    if (side[k] > 0)
      continue;
    int w = geog_dwithin_edge_exact(ed, n, k ? GEOG_EDGE_END :
      GEOG_EDGE_START);
    if (w != 1)
      return (w == 2) ? -1 : 0;
  }
  return 1;
}

/* The within sign of a segment and an edge at a microsecond
 * (#geog_dwithin_edge_sign) */
static int
geog_dwithin_edge_within_sign(const void *ctx, int64 n)
{
  return geog_dwithin_sign_within(geog_dwithin_edge_sign(
    (const GeogDWithinEdge *) ctx, n));
}

/* The estimate in microseconds of the one crossing between the microseconds
 * @p a and @p b of the distance of the great circle of an edge, the root of
 * its sinusoid at the limit or at its opposite, as
 * #geog_dwithin_grid_estimate reads the one of a point at rest */
static double
geog_dwithin_edge_estimate(const GeogDWithinEdge *ed, int64 a, int64 b,
  double lim)
{
  const GeogDWithinGrid *g = &ed->end[0].sg.g;
  double n;
  return geogsegm_sinusoid_root_within(ed->sine.c.v, ed->sine.s.v, lim,
      g->om[0].v, g->D, a, b, &n) ? n :
    (double) a + (double) (b - a) / 2.0;
}

/* Whether both ends of an edge stay beyond the distance of a position that
 * moves from @p P by at most the angle @p w: their chords c, moving by at most
 * w, stay past the chord l beyond which no pair is within it where
 * c^2 > (l + w)^2 */
static bool
geog_dwithin_edge_ends_beyond(const GeogDWithinEdge *ed,
  const BoundedDouble *P, double w)
{
  double l = (sqrt(Max(bd_high(ed->end[0].sg.st->chord_out), 0.0)) + w) *
    (1.0 + 4.0 * DBL_EPSILON);
  for (int k = 0; k < 2; k++)
  {
    BoundedDouble c2 = geog_dwithin_chord2_pts(P, ed->end[k].sg.g.A[1]);
    if (! bd_valid(c2) || ! (bd_low(c2) > l * l * (1.0 + 4.0 * DBL_EPSILON)))
      return false;
  }
  return true;
}

/**
 * @brief Return what the node of the within walk (#dwithin_walk) of a segment
 * against an edge reads of the microseconds [@p a, @p b], at their middle
 * @p m
 * @details Over the interval the segment moves by at most the angle w of its
 * half width, so that a sinusoid moves by at most w times its amplitude, as
 * its derivative does. No crossing lies in the interval where the position
 * stays beyond the distance of the great circle. Where it stays inside the
 * lune, none lies in it where it stays within that distance, and at most one
 * where the sine of the angle to the circle keeps its sign and its
 * derivative does. Where it stays outside the lune and nearer one end, the
 * interval is the one of the segment against that end at rest. Where it
 * crosses a plane of the lune within reach of an end, none lies in it
 * where the chord to the end, moving by at most w, stays within the chord of
 * the distance. The interval is split at the exact sign of its middle
 * otherwise
 */
static DWithinNode
geog_dwithin_edge_node(const void *ctx, int64 a, int64 m, int64 b, bool cross,
  double *est, int *side)
{
  const GeogDWithinEdge *ed = (const GeogDWithinEdge *) ctx;
  const GeogDWithinGrid *g = &ed->end[0].sg.g;
  double w = bd_mag_up(g->om[0]) *
    ((double) Max(m - a, b - m) / (double) g->D) * BD_INFLATE;
  BoundedDouble st, ct;
  geog_dwithin_edge_angle(g, m, &st, &ct);
  BoundedDouble v = geog_sinusoid_at(&ed->sine, st, ct), mag = v;
  mag.v = fabs(v.v);
  double reach = ed->sine.m * w * BD_INFLATE;
  int strip = ed->quarter ? 1 : bd_reach_side(mag, reach, ed->lim_in,
    ed->lim_out);
  if (strip == 0)
    return DWITHIN_NODE_NONE;
  int in[2];
  for (int k = 0; k < 2; k++)
    in[k] = geog_sinusoid_side(geog_sinusoid_at(&ed->lune[k], st, ct),
      ed->lune[k].m * w * BD_INFLATE);
  if (in[0] > 0 && in[1] > 0)
  {
    if (strip == 1)
      return DWITHIN_NODE_NONE;
    int sv = ed->end[0].sphere ? geog_sinusoid_side(v, reach) : 0;
    if (sv != 0 && geog_sinusoid_side(geog_sinusoid_slope(&ed->sine, st, ct),
        reach) != 0)
    {
      if (! cross)
        return DWITHIN_NODE_NONE;
      *est = geog_dwithin_edge_estimate(ed, a, b, sv * ed->lim_in.v);
      return DWITHIN_NODE_ONE;
    }
  }
  else if (ed->end[0].sphere && (in[0] < 0 || in[1] < 0))
  {
    int nst = geog_sinusoid_side(geog_sinusoid_at(&ed->nearer, st, ct),
      ed->nearer.m * w * BD_INFLATE);
    if (nst != 0)
      return geog_dwithin_node(&ed->end[nst > 0 ? 0 : 1], a, m, b, cross,
        est, side);
  }
  else
  {
    /* The chord c to an end stays within the chord l of the distance over the
     * interval where c + w <= l, that is where c^2 <= (l - w)^2 */
    double l = sqrt(Max(bd_low(ed->end[0].sg.st->chord_in), 0.0)) *
      (1.0 - 4.0 * DBL_EPSILON) - w;
    for (int k = 0; k < 2 && l > 0.0; k++)
    {
      BoundedDouble dp[3], dv[3];
      geog_dwithin_grid_diff(&ed->end[k].sg.g, geog_dwithin_grid_frac(g, m),
        true, dp, dv);
      BoundedDouble c2 = geog_dwithin_chord2(dp);
      if (bd_valid(c2) && bd_high(c2) <= l * l * (1.0 - 4.0 * DBL_EPSILON))
        return DWITHIN_NODE_NONE;
    }
  }
  if (! ed->end[0].sphere)
  {
    /* The least distance moves by at most Rhi w over the interval */
    const SpheroidGrid *sg = &ed->edge.sg;
    BoundedDouble P[3], V[3];
    SpheroidEdgeNearest nst;
    double move = sg->rhi * w * BD_INFLATE;
    geog_dwithin_grid_pos_by(&sg->g, 0, geog_dwithin_grid_frac(g, m), false, P,
      V);
    if ((in[0] < 0 || in[1] < 0) &&
        geog_dwithin_edge_ends_beyond(ed, P, w))
      return DWITHIN_NODE_NONE;
    bool found = spheroid_edge_nearest(ed, P, &nst);
    if (! found)
    {
      spheroid_edge_refine(ed, m, false, &nst);
      found = isfinite(nst.slack);
    }
    if (found)
    {
      if ((nst.hi + move) * (1.0 + 4.0 * DBL_EPSILON) <= g->dist ||
          (nst.lo - move) * (1.0 - 4.0 * DBL_EPSILON) > g->dist)
        return DWITHIN_NODE_NONE;
      /* Where the bounds of the distance and not the motion leave it open, the
       * two sides are read on pairs of doubles, at a point whose excess is
       * less than the motion */
      bool open = nst.hi - nst.lo > move / 4.0 && move < g->dist;
      if (open && nst.slack > move / 4.0)
        spheroid_edge_refine(ed, m, false, &nst);
      if (open &&
          (geog_spheroid_dwithin_at_dd(g->ends[0], g->ends[1], sg->g.ends[2],
             sg->g.ends[3], g->dist, sg->a, sg->b, g->D, m,
             SPHEROID_EDGE_FRAC, nst.m, nst.slack + move, -1.0) == 0 ||
           geog_spheroid_dwithin_at_dd(g->ends[0], g->ends[1], sg->g.ends[2],
             sg->g.ends[3], g->dist, sg->a, sg->b, g->D, m,
             SPHEROID_EDGE_FRAC, nst.m, - move, -1.0) == 1))
        return DWITHIN_NODE_NONE;
    }
  }
  *side = geog_dwithin_edge_sign(ed, m);
  return (*side < 0) ? DWITHIN_NODE_FAIL : DWITHIN_NODE_SPLIT;
}

/*
 * The heights in the within test of a segment and an edge. At a fraction f of
 * the segment the square of the distance to the point w of the edge is
 * G(f, w) = s^2 + h^2, s their distance on the surface and h the difference of
 * their heights, linear in f and in w, and F(f) is its least value over the
 * edge.
 *
 * G is convex in w below a quarter turn. For the distance s to the points of
 * an edge at the angle t, s'' is at least
 * cot(s / Rlo) / Rlo (Rlo^2 - s'^2) - 2 Rhi e'^2 (#spheroid_edge_nearest), so
 * that (s^2)'' / 2 = s'^2 + s s'' is at least
 * K = Rlo^2 x cot x - 2 s Rhi e'^2 for x = s / Rlo, as x cot x is at most 1.
 * With om the angle of the edge and dz its rise, G'' / 2 is at least
 * mu = K om^2 + dz^2, whence F is at least G(w) - G'(w)^2 / (4 mu) for every
 * w, and G(w) at an end from which G increases.
 *
 * The derivative of F is that of G with respect to f at the nearest point,
 * which the walk encloses over the points it may be.
 */

/* A lower bound of (s^2)'' / 2 with respect to the angle of an edge where the
 * distance s is at most @p s, not positive where none is known */
static double
geog_height_convex(const GeogDWithinSurface *sf, double s)
{
  const SpheroidGrid *sg = &sf->sg;
  double x = s / sg->rlo * (1.0 + 0x1p-40);
  if (! (x < 1.55))
    return -1.0;
  double r = sg->rlo * sg->rlo * ((x < 1e-4) ? 1.0 - x * x : x / tan(x)) *
    (1.0 - 0x1p-40);
  if (! sf->sphere)
    r -= 2.0 * s * sg->rhi * bd_mag_up(sg->ep2) * (1.0 + 0x1p-40);
  return r;
}

/* The height of the point @p w of an edge */
static BoundedDouble
geog_height_edge_z(const GeogDWithinSurface *sf, BoundedDouble w)
{
  BoundedDouble za = bd_const(sf->z[2]);
  return bd_add(za, bd_mul(w, bd_sub(bd_const(sf->z[3]), za)));
}

/**
 * @brief Set the square @p s2 of the distance on the surface between the
 * positions @p P and those of the points @p w of an edge, and its derivative
 * @p slope along the edge, or with the motion of velocity @p V where it is not
 * NULL
 */
static void
geog_height_edge_pair(const GeogDWithinSurface *sf, const BoundedDouble *P,
  const BoundedDouble *V, BoundedDouble w, BoundedDouble *s2,
  BoundedDouble *slope)
{
  const GeogDWithinGrid *g = &sf->sg.g;
  const BoundedDouble zero = bd_const(0.0);
  BoundedDouble PP[2][3], VV[2][3];
  geog_dwithin_grid_pos_by(g, 1, w, false, PP[1], VV[1]);
  for (int i = 0; i < 3; i++)
  {
    PP[0][i] = P[i];
    VV[0][i] = V ? V[i] : zero;
    if (V)
      VV[1][i] = zero;
  }
  double tlo, thi;
  *s2 = geog_height_dist2(&sf->sg, geog_dwithin_chord2_pts(PP[0], PP[1]), 0.0,
    &tlo, &thi);
  BoundedDouble s2g = *s2;
  geog_height_slope(sf, PP, VV, bd_mag_up(g->om[V ? 0 : 1]), tlo, thi, true,
    &s2g, slope);
  if (bd_valid(s2g) && s2g.e < s2->e)
    *s2 = s2g;
  return;
}

/**
 * @brief Set the point of an edge next to the nearest one to a position with
 * the height @p zp, and bounds of the least square of the distance
 * @details Newton's method on the convex G from the point nearest on the unit
 * sphere, whose angle and the least difference of heights bound the least
 * square wherever the point lies. The bounds and the slack of @p nearest are
 * those of squares of the distance, -1 its point where none is read
 */
static void
geog_height_edge_nearest(const GeogDWithinSurface *sf, const BoundedDouble *P,
  BoundedDouble zp, SpheroidEdgeNearest *nearest)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  const int64 M = SPHEROID_EDGE_FRAC;
  const double up = 1.0 + 0x1p-40, down = 1.0 - 0x1p-40;
  double om = g->om[1].v;
  BoundedDouble dz = bd_sub(bd_const(sf->z[3]), bd_const(sf->z[2]));
  double t = 0.0, last = 0.0;
  if (! g->rest[1])
  {
    t = atan2(bd_dot3(P, g->C[1]).v, bd_dot3(P, g->A[1]).v) / om;
    if (t < 0.0 || t > 1.0)
    {
      BoundedDouble B[3], V[3];
      geog_dwithin_grid_pos_by(g, 1, bd_const(1.0), false, B, V);
      t = (bd_dot3(P, g->A[1]).v >= bd_dot3(P, B).v) ? 0.0 : 1.0;
    }
  }
  int64 c = llrint(t * (double) M);
  nearest->m = -1;
  nearest->slack = nearest->hi = DBL_MAX;
  /* The least of each term alone */
  double zlo = Min(sf->z[2], sf->z[3]), zhi = Max(sf->z[2], sf->z[3]),
    hmin = Max(0.0, Max(zlo - bd_high(zp), bd_low(zp) - zhi)) * down;
  for (int i = 0; i < SPHEROID_EDGE_STEPS; i++)
  {
    BoundedDouble w = bd_const((double) c / (double) M), s2, ds2,
      h = bd_sub(zp, geog_height_edge_z(sf, w));
    geog_height_edge_pair(sf, P, NULL, w, &s2, &ds2);
    BoundedDouble G = bd_add(s2, bd_mul(h, h)),
      g1 = bd_sub(ds2, bd_mul(bd_const(2.0), bd_mul(h, dz)));
    if (i == 0)
    {
      /* The angle at which the point read is taken errs by the errors of the
       * direction of the edge and of the position */
      double tlo, thi, err = 1e-14;
      BoundedDouble Q[3], V[3];
      for (int k = 0; k < 3; k++)
        err += 4.0 * (g->C[1][k].e + g->A[1][k].e + P[k].e);
      geog_dwithin_grid_pos_by(g, 1, w, false, Q, V);
      geog_height_dist2(sg, geog_dwithin_chord2_pts(P, Q), 0.0, &tlo, &thi);
      double smin = Max(0.0, tlo - err) * sg->rlo * down;
      nearest->lo = (smin * smin + hmin * hmin) * down;
    }
    if (! isfinite(G.v) || ! isfinite(G.e) || ! isfinite(g1.v) ||
        ! isfinite(g1.e))
      break;
    nearest->hi = Min(nearest->hi, bd_high(G) * up);
    /* No nearer point lies farther on the surface than this one is away */
    double k = geog_height_convex(sf, sqrt(Max(bd_high(G), 0.0)) * up),
      mu = (k * om * om + dz.v * dz.v) * down;
    if (! (k > 0.0) || ! (mu > 0.0))
      break;
    double most = bd_mag_up(g1) * up,
      slack = ((c == 0 && bd_low(g1) >= 0.0) ||
        (c == M && bd_high(g1) <= 0.0)) ? 0.0 : most * most / (4.0 * mu) * up;
    nearest->lo = Max(nearest->lo,
      (bd_low(G) - slack) * (1.0 - 4.0 * DBL_EPSILON));
    if (nearest->m < 0 || slack < nearest->slack)
    {
      nearest->m = c;
      nearest->slack = slack;
    }
    /* The step reads the second derivative on a sphere */
    double s = sqrt(Max(s2.v, 0.0)), x = s / sg->a,
      sl = (s > 0.0 && om > 0.0) ? ds2.v / (2.0 * s * om * sg->a) : 0.0;
    sl = Min(sl * sl, 1.0);
    double half = ((x > 1e-4 ? x / tan(x) : 1.0) * (1.0 - sl) + sl) * om * om *
      sg->a * sg->a + dz.v * dz.v;
    int64 nc = llrint(Max(0.0, Min(1.0, (double) c / (double) M -
      g1.v / (2.0 * Max(half, mu)))) * (double) M);
    double step = fabs((double) (nc - c));
    if (slack == 0.0 || nc == c || (i > 2 && step >= last) ||
        fabs(g1.v) <= 2.0 * g1.e)
      break;
    last = step;
    c = nc;
  }
  return;
}

/* The square of the distance from the segment at the microsecond @p n to the
 * point @p c of an edge, enclosed on pairs of doubles */
static bool
geog_height_edge_dd(const GeogDWithinSurface *sf, int64 n, int64 c, bool wide,
  DDBound *G)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  const double *z = sf->z;
  DDBound s, D, m, f;
  if (! geog_spheroid_distance_at(g->ends[0], g->ends[1], g->ends[2],
        g->ends[3], sg->a, sf->sphere ? sg->a : sg->b, g->D, n,
        SPHEROID_EDGE_FRAC, c, wide, &s) ||
      ! ddb_set_int64(g->D, &D) || ! ddb_set_int64(n, &m) ||
      ! ddb_div(m, D, &f))
    return false;
  /* The fraction of the edge is a double */
  DDBound w = ddb_of_double((double) c / (double) SPHEROID_EDGE_FRAC),
    zp = ddb_add(ddb_of_double(z[0]), ddb_mul(f,
      ddb_sub(ddb_of_double(z[1]), ddb_of_double(z[0])))),
    zq = ddb_add(ddb_of_double(z[2]), ddb_mul(w,
      ddb_sub(ddb_of_double(z[3]), ddb_of_double(z[2])))),
    h = ddb_sub(zp, zq);
  *G = ddb_add(ddb_mul(s, s), ddb_mul(h, h));
  return true;
}

/**
 * @brief Move the point of an edge next to the nearest one closer to it, on
 * the precise tiers, and bound its excess again
 * @details The twin of #spheroid_edge_refine on the convex square G: the
 * differences l and r of its values at c - h, c and c + h bound its derivative
 * at c between l / h and r / h, whence the excess at c is at most
 * max(|l|, |r|)^2 / (4 mu h^2). Where G increases from the start, the excess
 * there is at most the second difference r - l, G lying above the line of the
 * next two points, and none where l exceeds what the derivative varies by over
 * h, G'' / 2 being at most (Rhi^2 + 2 s Rhi e'^2) om^2 + dz^2; likewise at the
 * end
 * @param[in] sf Segment and edge
 * @param[in] n Microsecond
 * @param[in] wide True to read the distances past the pairs of doubles where
 * these do not hold them closely (#geog_spheroid_distance_at)
 * @param[in,out] nearest Point and slack, the least slack read being kept
 */
static void
geog_height_edge_refine(const GeogDWithinSurface *sf, int64 n, bool wide,
  SpheroidEdgeNearest *nearest)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  const int64 M = SPHEROID_EDGE_FRAC;
  const double up = 1.0 + 0x1p-40, down = 1.0 - 0x1p-40;
  double om = g->om[1].v, dz = sf->z[3] - sf->z[2];
  int64 c = nearest->m;
  for (int i = 0; i < SPHEROID_REFINE_STEPS; i++)
  {
    DDBound G[3];
    if (! geog_height_edge_dd(sf, n, c, wide, &G[1]))
      return;
    double s = sqrt(ddb_mag_up(G[1])) * up,
      most = ((sg->rhi * sg->rhi + (sf->sphere ? 0.0 :
        2.0 * s * sg->rhi * bd_mag_up(sg->ep2))) * om * om + dz * dz) * up;
    /* The step where the bound e of G weighs as much as its curvature */
    double y = sqrt((G[1].e + 0x1p-96 * s * s) / most);
    int64 h = Max(llrint(Min(y, 0.125) * (double) M), 1),
      p = Max(h, Min(M - h, c));
    for (int k = 0; k < 3; k++)
      if (! geog_height_edge_dd(sf, n, p + (k - 1) * h, wide, &G[k]))
        return;
    double hw = (double) h / (double) M,
      kc = geog_height_convex(sf, sqrt(ddb_mag_up(G[1])) * up),
      mu = (kc * om * om + dz * dz) * down;
    if (! (kc > 0.0) || ! (mu > 0.0))
      return;
    DDBound l = ddb_sub(G[1], G[0]), r = ddb_sub(G[2], G[1]);
    double turn = most * hw * hw * up,
      slope = Max(ddb_mag_up(l), ddb_mag_up(r)),
      exc = slope * slope / (4.0 * mu * hw * hw) * up;
    int64 q = p;
    if (p == h && l.hi * down - l.e > 0.0)
    {
      q = 0;
      exc = (l.hi * down - l.e > turn) ? 0.0 : ddb_mag_up(ddb_sub(r, l));
    }
    else if (p == M - h && - r.hi * down - r.e > 0.0)
    {
      q = M;
      exc = (- r.hi * down - r.e > turn) ? 0.0 : ddb_mag_up(ddb_sub(r, l));
    }
    if (exc < nearest->slack)
    {
      nearest->m = q;
      nearest->slack = exc;
    }
    if (q != p)
      return;
    /* The least of the parabola of the three */
    double bend = r.hi - l.hi;
    if (! (bend > 0.0))
      return;
    int64 nc = llrint(Max(0.0, Min((double) M, (double) p -
      (r.hi + l.hi) / (2.0 * bend) * (double) h)));
    if (nc == p)
      return;
    c = nc;
  }
  return;
}

/**
 * @brief Return 1 or 0 where a segment is within the distance of an edge, with
 * heights, at the microsecond @p n, or not, decided exactly, -1 where no
 * precision decides it
 * @details It is within where the point read is (#geog_height_edge_nearest),
 * and beyond where the square of the distance to that point passes the one of
 * the distance by more than its excess (#geog_height_dwithin_at_exact), at a
 * point brought closer to the nearest one where they leave it open
 * (#geog_height_edge_refine). On a level edge that holds the position the
 * heights alone decide
 */
static int
geog_height_edge_sign(const GeogDWithinSurface *sf, int64 n)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  BoundedDouble f = geog_dwithin_grid_frac(g, n), P[3], V[3],
    z0 = bd_const(sf->z[0]), d = bd_const(g->dist), d2 = bd_mul(d, d),
    zp = bd_add(z0, bd_mul(f, bd_sub(bd_const(sf->z[1]), z0)));
  geog_dwithin_grid_pos_by(g, 0, f, false, P, V);
  SpheroidEdgeNearest nearest;
  geog_height_edge_nearest(sf, P, zp, &nearest);
  if (nearest.hi <= bd_low(d2))
    return 1;
  if (nearest.lo > bd_high(d2))
    return 0;
  if (nearest.m < 0)
    return -1;
  POINT4D p[4];
  for (int k = 0; k < 4; k++)
    p[k] = (POINT4D) { g->ends[k]->x, g->ends[k]->y, sf->z[k], 0.0 };
  const double b = sf->sphere ? sg->a : sg->b;
  int w;
  for (int k = 0; k < 3; k++)
  {
    /* The point the bounded doubles state, then those of the precise tiers */
    double slack = nearest.slack;
    if (k > 0)
      geog_height_edge_refine(sf, n, k == 2, &nearest);
    if (k > 0 && nearest.slack == slack)
      continue;
    w = geog_height_dwithin_at_exact(&p[0], &p[1], &p[2], &p[3], g->dist, 0.0,
      sg->a, b, g->D, n, SPHEROID_EDGE_FRAC, nearest.m);
    if (w == 1 || (w == 0 && nearest.slack == 0.0))
      return w;
    if (geog_height_dwithin_at_exact(&p[0], &p[1], &p[2], &p[3], g->dist,
        nearest.slack, sg->a, b, g->D, n, SPHEROID_EDGE_FRAC, nearest.m) == 0)
      return 0;
  }
  if (p[2].z == p[3].z && ! g->rest[1] && geog_motion_segm_side_at(g->ends[0],
      g->ends[1], g->ends[2], g->ends[3], g->D, n) == 0 &&
      nearest.m > 0 && nearest.m < SPHEROID_EDGE_FRAC)
  {
    /* The position is one of the edge, its nearest point */
    POINT4D q[2] = { p[0], p[1] };
    q[0].z = q[1].z = p[2].z;
    w = geog_height_dwithin_at_exact(&p[0], &p[1], &q[0], &q[1], g->dist, 0.0,
      sg->a, b, g->D, n, g->D, n);
    if (w != 2)
      return w;
  }
  return -1;
}

/* The within sign of a segment and an edge with heights at a microsecond
 * (#geog_height_edge_sign) */
static int
geog_height_edge_within_sign(const void *ctx, int64 n)
{
  return geog_dwithin_sign_within(geog_height_edge_sign(
    (const GeogDWithinSurface *) ctx, n));
}

/**
 * @brief Set in @p dF an enclosure of the derivative of the least square of
 * the distance of a segment to an edge close to it over an interval where the
 * nearest point is no end of the edge, and return false where none is proved
 * @details A segment that runs along an edge moves far while its distance to
 * the edge hardly changes, so that its position and that of the nearest point
 * are not enclosed apart. For the point w(f) = w0 + v (f - fm) of the edge,
 * which moves along with the segment, the difference of the positions in space
 * is D = X0(f) - X1(w(f)), with D' = X0' - v X1' and D'' = X0'' - v^2 X1'',
 * and the one of the heights is h, linear, each enclosed from its value at the
 * middle fm. The derivative of G along the edge at w(f), - 2 g for
 * g = D . X1' + h dz, tells the nearest point w(f) + u by |u| <= |g| / mu.
 * There the derivative of G along the edge is 0, so that the one of F is that
 * of G along (1, v), twice D* . D*' + h* h' for the differences
 * D* = D - u X1', D*' = D' - v u X1'' and h* = h - u dz, the values of X1' and
 * X1'' being those between the two points. The chords replace the geodesics
 * within the bound of #geog_height_short
 */
static bool
geog_height_edge_along(const GeogDWithinSurface *sf, const BoundedDouble *P,
  const BoundedDouble *V, const BoundedDouble *PI, const BoundedDouble *VI,
  BoundedDouble h, BoundedDouble dzp, double w0, double hw, BoundedDouble *dF)
{
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  const double up = 1.0 + 0x1p-40, down = 1.0 - 0x1p-40,
    k = 1.0 / sg->rlo * BD_INFLATE;
  BoundedDouble dz = bd_sub(bd_const(sf->z[3]), bd_const(sf->z[2])),
    dt = { 0.0, hw }, X0[3], Y0[3], X1[3], Y1[3], Q[3], U[3], X[3], ZI[3],
    YJ[3], ZJ[3];
  geog_height_space(sg, P, V, X0, Y0, NULL);
  geog_dwithin_grid_pos_by(g, 1, bd_const(w0), false, Q, U);
  geog_height_space(sg, Q, U, X1, Y1, NULL);
  double vd = bd_dot3(Y0, Y1).v + dzp.v * dz.v,
    vn = bd_dot3(Y1, Y1).v + dz.v * dz.v, v = vd / vn;
  if (! isfinite(v))
    return false;
  /* The points w(f) */
  double span = fabs(v) * hw * up;
  if (! (w0 - span > 0.0 && w0 + span < 1.0))
    return false;
  double speed = geog_height_space(sg, PI, VI, X, YJ, ZI);
  geog_dwithin_grid_pos_by(g, 1, (BoundedDouble) { w0, span }, true, Q, U);
  double speed1 = geog_height_space(sg, Q, U, X, YJ, ZJ);
  BoundedDouble bv = bd_const(v), v2 = bd_mul(bv, bv), D0[3], E0[3], D[3],
    E[3], A[3], dh = bd_sub(dzp, bd_mul(bv, dz)),
    hI = bd_add(h, bd_mul(dt, dh));
  for (int i = 0; i < 3; i++)
  {
    D0[i] = bd_sub(X0[i], X1[i]);
    E0[i] = bd_sub(Y0[i], bd_mul(bv, Y1[i]));
    A[i] = bd_sub(ZI[i], bd_mul(v2, ZJ[i]));
    E[i] = bd_add(E0[i], bd_mul(dt, A[i]));
    D[i] = bd_add(D0[i], bd_mul(dt, E[i]));
  }
  double L = sqrt(bd_mag_up(bd_dot3(D, D))) * up, top = bd_mag_up(hI);
  if (! (k * L < SPHEROID_SHORT))
    return false;
  /* s <= L (1 + k^2 L^2 / 12) */
  double s = L * (1.0 + SPHEROID_SHORT * SPHEROID_SHORT),
    kc = geog_height_convex(sf, sqrt(s * s + top * top) * up),
    om = g->om[1].v, mu = (kc * om * om + dz.v * dz.v) * down;
  if (! (kc > 0.0) || ! (mu > 0.0))
    return false;
  BoundedDouble slope = bd_add(bd_add(bd_dot3(D0, Y1), bd_mul(h, dz)),
    bd_mul(dt, bd_add(bd_add(bd_dot3(E, YJ), bd_mul(bv, bd_dot3(D, ZJ))),
      bd_mul(dh, dz))));
  double reach = (bd_mag_up(slope) + speed1 * k * k * s * s * s / 6.0 * up) /
    mu * up;
  if (! (w0 - span - reach > 0.0 && w0 + span + reach < 1.0))
    return false;
  /* From the points w(f) to the nearest ones */
  geog_dwithin_grid_pos_by(g, 1, (BoundedDouble) { w0, (span + reach) * up },
    true, Q, U);
  speed1 = geog_height_space(sg, Q, U, X, YJ, ZJ);
  BoundedDouble u = { 0.0, reach }, F[3];
  for (int i = 0; i < 3; i++)
    F[i] = bd_sub(D[i], bd_mul(u, YJ[i]));
  double L1 = sqrt(bd_mag_up(bd_dot3(F, F))) * up;
  if (! (k * L1 < SPHEROID_SHORT))
    return false;
  BoundedDouble r = bd_add(bd_dot3(D0, E0), bd_mul(h, dh));
  r = bd_add(r, bd_mul(dt, bd_add(bd_add(bd_dot3(E, E), bd_dot3(D, A)),
    bd_mul(dh, dh))));
  r = bd_sub(r, bd_mul(u, bd_add(bd_dot3(YJ, E), bd_mul(dz, dh))));
  r = bd_sub(r, bd_mul(bd_mul(bv, u), bd_dot3(ZJ, F)));
  r.e = (r.e + (speed + fabs(v) * speed1) * k * k * L1 * L1 * L1 / 6.0 *
    (1.0 + SPHEROID_SHORT)) * up;
  *dF = bd_mul(bd_const(2.0), r);
  return isfinite(dF->v) && isfinite(dF->e);
}

/**
 * @brief Return what the node of the within walk (#dwithin_walk) of a segment
 * against an edge, with heights, reads of the microseconds [@p a, @p b]
 * @details The distance moves by at most the speed of the segment in space
 * over the interval, which leaves no crossing where it stays clear of the
 * limit. Otherwise the derivative of G along the edge at the point nearest at
 * the middle, over the interval, bounds where the nearest points of the
 * interval lie, and the derivative of G with the motion over these points that
 * of F: none lies in the interval where it keeps its sign and the ends agree
 * or where F at the middle stays clear by it, one where it keeps its sign and
 * they do not. For a segment that runs along the edge the derivative is read
 * along with it (#geog_height_edge_along)
 */
static DWithinNode
geog_height_edge_node(const void *ctx, int64 a, int64 m, int64 b, bool cross,
  double *est, int *side)
{
  const GeogDWithinSurface *sf = (const GeogDWithinSurface *) ctx;
  const SpheroidGrid *sg = &sf->sg;
  const GeogDWithinGrid *g = &sg->g;
  const double up = 1.0 + 0x1p-40, down = 1.0 - 0x1p-40;
  BoundedDouble fm = geog_dwithin_grid_frac(g, m),
    fI = geog_dwithin_grid_frac_range(g, a, b), P[3], V[3],
    z0 = bd_const(sf->z[0]), dzp = bd_sub(bd_const(sf->z[1]), z0),
    zm = bd_add(z0, bd_mul(fm, dzp)), zI = bd_add(z0, bd_mul(fI, dzp)),
    d = bd_const(g->dist), d2 = bd_mul(d, d);
  geog_dwithin_grid_pos_by(g, 0, fm, false, P, V);
  SpheroidEdgeNearest nearest;
  geog_height_edge_nearest(sf, P, zm, &nearest);
  double hw = ((double) Max(m - a, b - m) / (double) g->D) * up,
    speed = bd_mag_up(g->om[0]) * sg->rhi * up, rise = bd_mag_up(dzp),
    move = sqrt(speed * speed + rise * rise) * hw * up;
  if (sqrt(Max(nearest.lo, 0.0)) * down - move > g->dist * up)
    return DWITHIN_NODE_NONE;
  double beyond = sqrt(Max(nearest.hi, 0.0)) * up + move;
  if (beyond < g->dist * down)
    return DWITHIN_NODE_NONE;
  if (nearest.m >= 0)
  {
    double w0 = (double) nearest.m / (double) SPHEROID_EDGE_FRAC;
    BoundedDouble PI[3], VI[3], s2, ds2, w = bd_const(w0),
      dz = bd_sub(bd_const(sf->z[3]), bd_const(sf->z[2])),
      h = bd_sub(zI, geog_height_edge_z(sf, w));
    geog_dwithin_grid_pos_by(g, 0, fI, true, PI, VI);
    geog_height_edge_pair(sf, PI, NULL, w, &s2, &ds2);
    BoundedDouble g1 = bd_sub(ds2, bd_mul(bd_const(2.0), bd_mul(h, dz)));
    /* The distance to the point read over the interval */
    BoundedDouble h0 = bd_sub(zm, geog_height_edge_z(sf, w)), Gm, unused;
    geog_height_edge_pair(sf, P, NULL, w, &Gm, &unused);
    Gm = bd_add(Gm, bd_mul(h0, h0));
    double k = geog_height_convex(sf, sqrt(Max(bd_high(Gm), 0.0)) * up + move),
      om = g->om[1].v, mu = (k * om * om + dz.v * dz.v) * down;
    if (k > 0.0 && mu > 0.0 && isfinite(g1.v) && isfinite(g1.e))
    {
      double wlo = w0 - Max(bd_high(g1), 0.0) / (2.0 * mu) * up,
        whi = w0 + Max(- bd_low(g1), 0.0) / (2.0 * mu) * up;
      wlo = Max(0.0, wlo * down);
      whi = Min(1.0, whi * up);
      BoundedDouble wI = (wlo < whi) ? bd_of_range(wlo, whi) : w;
      wI.e += 2.0 * DBL_EPSILON;
      geog_height_edge_pair(sf, PI, VI, wI, &s2, &ds2);
      BoundedDouble dF = bd_add(ds2, bd_mul(bd_const(2.0),
        bd_mul(bd_sub(zI, geog_height_edge_z(sf, wI)), dzp))), along;
      if (geog_height_edge_along(sf, P, V, PI, VI, h0, dzp, w0, hw, &along))
        geog_height_closer(along, &dF);
      if (bd_pos(dF) || bd_neg_certain(dF))
      {
        if (! cross)
          return DWITHIN_NODE_NONE;
        double x = (double) m - (Gm.v - d2.v) / dF.v * (double) g->D;
        *est = isfinite(x) ? fmin(fmax(x, (double) a), (double) b) :
          (double) m;
        return DWITHIN_NODE_ONE;
      }
      double reach = bd_mag_up(dF) * hw * up;
      if (isfinite(reach) && (nearest.hi + reach < bd_low(d2) * down ||
          nearest.lo - reach > bd_high(d2) * up))
        return DWITHIN_NODE_NONE;
    }
  }
  *side = (nearest.hi <= bd_low(d2)) ? 1 : ((nearest.lo > bd_high(d2)) ? 0 :
    geog_height_edge_sign(sf, m));
  return (*side < 0) ? DWITHIN_NODE_FAIL : DWITHIN_NODE_SPLIT;
}

/* Set a segment and an edge with heights over @p D microseconds */
static bool
geog_height_edge_set(GeogDWithinSurface *sf, const POINT2D *p0,
  const POINT2D *p1, const POINT2D *a, const POINT2D *b, const double *z,
  double dist, double sa, double sb, int64 D)
{
  if (! geog_dwithin_surface_set(sf, p0, p1, a, b, NULL, dist, sa, sb, D))
    return false;
  sf->z = z;
  geog_height_surface(sf, sa);
  return true;
}

/* Whether the heights of a segment and of an edge enter their distance, not
 * where the four are one */
static inline bool
geog_edge_heights(const double *z)
{
  return z && (z[0] != z[1] || z[0] != z[2] || z[0] != z[3]);
}

/**
 * @brief Return true where a geography point segment is within a distance of
 * an edge at the microsecond @p n of a segment of @p D
 * microseconds, set in @p result, decided exactly
 * (#geog_motion_segm_dwithin_crossings_exact)
 * @return False where an end pair is antipodal or no precision decides it
 */
bool
geog_motion_segm_dwithin_at_exact(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, const double *z, double dist,
  double sa, double sb, int64 D, int64 n, bool *result)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  if (! geog_edge_heights(z))
    z = NULL;
  if (lonlat_same_position(a, b, false) && (! z || z[2] == z[3]))
    return geog_motion_dwithin_at_exact(p0, p1, a, a, z, dist, sa, sb, D, n,
      result);
  if (z)
  {
    GeogDWithinSurface sf;
    int w = geog_height_edge_set(&sf, p0, p1, a, b, z, dist, sa, sb, D) ?
      geog_height_edge_sign(&sf, n) : -1;
    *result = (w == 1);
    return w >= 0;
  }
  GeogDWithinEdge ed;
  if (! geog_dwithin_edge_set(&ed, p0, p1, a, b, dist, sa, sb, D))
    return false;
  int sign = geog_dwithin_edge_sign(&ed, n);
  *result = (sign == 1);
  return sign >= 0;
}

/**
 * @brief Return the number of crossings of a distance by a
 * geography point segment and an edge of a geography over a segment of @p D
 * microseconds, dated as #geog_motion_dwithin_crossings_exact dates those of
 * two segments; -1 where an end pair is antipodal, a sign is not decided or
 * more than @p maxcross crossings are found
 * @details The geodetic twin of #point_motion_segm_dwithin_period_exact. The
 * answer at every microsecond is the exact one (#geog_dwithin_edge_sign), so
 * that a within period holds exactly the whole microseconds at which the
 * segment is within the distance of the edge. An edge of one position is that
 * position at rest
 * @param[in] p0,p1 Ends of the segment, longitude and latitude
 * @param[in] a,b Ends of the edge
 * @param[in] z Heights of the four ends, in the order of the ends, which
 * enter the distance, or NULL
 * @param[in] dist Distance in the units of the semi-axes, positive, below
 * 1.5 b^2 / a where they differ (#spheroid_edge_nearest) or where the heights
 * enter it (#geog_height_edge_nearest)
 * @param[in] sa,sb Semi-axes, equal for a sphere
 * @param[in] D Duration of the segment in microseconds
 * @param[out] in0 Whether the two are within the distance at the start
 * @param[out] dated Microseconds dating the crossings, increasing
 * @param[out] after Values after each crossing
 * @param[in] maxcross Number of crossings @p dated holds
 * @pre `0 < D`
 */
int
geog_motion_segm_dwithin_crossings_exact(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, const double *z, double dist,
  double sa, double sb, int64 D, bool *in0, int64 *dated, bool *after,
  int maxcross)
{
  assert(D > 0); assert(dist > 0.0);
  if (! geog_edge_heights(z))
    z = NULL;
  if (lonlat_same_position(a, b, false) && (! z || z[2] == z[3]))
    return geog_motion_dwithin_crossings_exact(p0, p1, a, a, z, dist, sa, sb,
      D, in0, dated, after, maxcross);
  if (z)
  {
    GeogDWithinSurface sf;
    if (! geog_height_edge_set(&sf, p0, p1, a, b, z, dist, sa, sb, D))
      return -1;
    int w0 = geog_height_edge_sign(&sf, 0), w1 = geog_height_edge_sign(&sf, D),
      ncross = 0;
    if (w0 < 0 || w1 < 0)
      return -1;
    *in0 = (w0 == 1);
    if (sf.sg.g.rest[0] && z[0] == z[1])
      return 0;
    DWithinWalker wz = { &sf, &geog_height_edge_node,
      &geog_height_edge_within_sign, &sf.sg.nodes };
    return dwithin_walk(&wz, 0, D, w0 == 1, w1 == 1, dated, after, &ncross,
      maxcross) ? ncross : -1;
  }
  GeogDWithinEdge ed;
  if (! geog_dwithin_edge_set(&ed, p0, p1, a, b, dist, sa, sb, D))
    return -1;
  int s0 = geog_dwithin_edge_sign(&ed, 0);
  if (s0 < 0)
    return -1;
  *in0 = (s0 == 1);
  const GeogDWithinGrid *g = &ed.end[0].sg.g;
  if (g->all || g->rest[0])
    return 0;
  int s1 = geog_dwithin_edge_sign(&ed, D), count = 0;
  if (s1 < 0)
    return -1;
  DWithinWalker w = { &ed, &geog_dwithin_edge_node,
    &geog_dwithin_edge_within_sign, &ed.nodes };
  if (! dwithin_walk(&w, 0, D, s0 == 1, s1 == 1, dated, after, &count,
      maxcross))
    return -1;
  return count;
}

/* A geography point segment one of whose degrees moves linearly in time, from
 * the one of @p start by the sum of @p d (#geog_motion_degrees_set) */
typedef struct
{
  POINT2D start;             /**< Position at the start */
  double d[3];               /**< Terms of the degrees it moves by */
  bool lat;                  /**< True for the latitude */
} GeogMotionDegrees;

/**
 * @brief Set the degrees of a geography point segment where one of them moves
 * linearly in time, and return whether one does
 * @details Along the equator the longitude does, by the shorter way between
 * the two, along a meridian the latitude does, and over a pole the angle from
 * the start, the latitude going on past the pole on the meridian of the start
 * up to 180 less that of the end, or -180 less it, on the side of the sum of
 * the two latitudes
 */
static bool
geog_motion_degrees_set(const POINT2D *p0, const POINT2D *p1,
  GeogMotionDegrees *md)
{
  md->start = *p0;
  md->lat = ! (p0->y == 0.0 && p1->y == 0.0);
  if (! md->lat)
  {
    md->d[0] = p1->x;
    md->d[1] = - p0->x;
    /* The difference of the longitudes brought into [-180, 180] */
    md->d[2] = (lon_diff_cmp(p1->x, p0->x, 180.0) > 0) ? -360.0 :
      (lon_diff_cmp(p1->x, p0->x, -180.0) < 0) ? 360.0 : 0.0;
    return true;
  }
  /* A pole lies on the meridian of the other end */
  bool pole0 = fabs(p0->y) == 90.0, pole1 = fabs(p1->y) == 90.0;
  const POINT2D e0 = { p0->x, 0.0 }, e1 = { p1->x, 0.0 };
  md->d[1] = - p0->y;
  if (pole0 || pole1 || lonlat_same_position(&e0, &e1, false))
  {
    if (pole0)
      md->start.x = p1->x;
    md->d[0] = p1->y;
    md->d[2] = 0.0;
    return true;
  }
  md->d[0] = (p0->y > - p1->y) ? 180.0 : -180.0;
  md->d[2] = - p1->y;
  return p0->y != - p1->y && lonlat_same_position(&e0, &e1, true);
}

/**
 * @brief Return true where @p x0 + (@p d[0] + @p d[1] + @p d[2]) n / D is a
 * double, set in @p x (#wide_linear_value)
 */
static bool
linear_value_exact(double x0, const double *d, int64 n, int64 D, double *x)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  /* Only the double nearest the quotient can equal it */
  const DyadicWide *wd = dyadic_wide_of_int64(ar, D),
    *num = wide_linear_value(ar, x0, d, n, D);
  double v = dyadic_wide_nearest_quotient(num, wd);
  bool found = dyadic_wide_cmp(dyadic_wide_mul(ar,
    dyadic_wide_of_double(ar, v), wd), num) == 0;
  if (found)
    *x = v;
  dyadic_wide_arena_free(ar);
  return found;
}

/**
 * @brief Return true where the position of a geography point segment at
 * @p n / @p D of its duration is proved to be two doubles of degrees, set in
 * @p q
 * @details The ends are the positions the segment states. Where one of the
 * degrees moves linearly in time (#geog_motion_degrees_set) a position is a
 * rational number of degrees (#linear_value_exact). The middle of a segment
 * between two opposite latitudes lies on the equator, halfway
 */
static bool
geog_motion_position_exact(const POINT2D *p0, const POINT2D *p1, int64 D,
  int64 n, POINT2D *q)
{
  if (n == 0 || n == D)
  {
    *q = (n == 0) ? *p0 : *p1;
    return true;
  }
  GeogMotionDegrees md;
  double hi, lo, rest;
  if (geog_motion_degrees_set(p0, p1, &md))
  {
    *q = md.start;
    if (! md.lat)
      return linear_value_exact(p0->x, md.d, n, D, &q->x);
    if (! linear_value_exact(p0->y, md.d, n, D, &q->y))
      return false;
    if (fabs(q->y) <= 90.0)
      return true;
    /* Past the pole, on the meridian of the end */
    q->x = p1->x;
    two_diff(md.d[0], q->y, &hi, &lo);
    q->y = hi;
    return lo == 0.0;
  }
  const POINT4D m0 = { p0->x, p0->y, 0.0, 0.0 }, m1 = { p1->x, p1->y, 0.0,
    0.0 };
  double twice[3];
  if (2 * n != D || geogpointsegm_middle(&m0, &m1, twice) != 1)
    return false;
  /* Twice the longitude, moved by a turn into its range */
  two_diff(twice[0], - twice[1], &hi, &lo);
  q->y = 0.0;
  two_diff(hi / 2.0, hi > 0.0 ? twice[2] / 2.0 : - twice[2] / 2.0, &q->x,
    &rest);
  return lo == 0.0 && rest == 0.0;
}

/**
 * @brief Set the position of a geography point segment at the microsecond
 * @p n of a segment of @p D microseconds, rounded to the doubles of its
 * degrees, and a bound on the angle from it to the exact one
 * @details The bound is 0 where the position is proved to be two doubles of
 * degrees, as at the ends (#geog_motion_position_exact)
 * @return False where the ends of the segment are antipodal or the bound does
 * not hold
 */
bool
geog_motion_position(const POINT2D *p0, const POINT2D *p1, int64 D, int64 n,
  POINT2D *q, double *err)
{
  assert(D > 0); assert(0 <= n && n <= D);
  *err = 0.0;
  if (lonlat_same_position(p0, p1, false))
  {
    *q = *p0;
    return true;
  }
  if (geog_motion_position_exact(p0, p1, D, n, q))
    return true;
  GeogDWithinGrid g;
  if (! geog_dwithin_grid_set(&g, p0, p1, p0, p0, 1.0, 1.0, D))
    return false;
  BoundedDouble P[3], V[3];
  geog_dwithin_grid_pos_by(&g, 0, geog_dwithin_grid_frac(&g, n), false, P, V);
  POINT3D v = { P[0].v, P[1].v, P[2].v };
  GEOGRAPHIC_POINT gp;
  cart2geog(&v, &gp);
  q->x = fmax(-180.0, fmin(180.0, rad2deg(gp.lon)));
  q->y = fmax(-90.0, fmin(90.0, rad2deg(gp.lat)));
  double u[4];
  lonlat_vector_bounded(q->x, q->y, u);
  BoundedDouble Q[3];
  for (int i = 0; i < 3; i++)
    Q[i] = (BoundedDouble) { u[i], u[3] };
  BoundedDouble c2 = geog_dwithin_chord2_pts(P, Q);
  if (! isfinite(c2.v) || ! isfinite(c2.e) || ! (bd_high(c2) < 0x1p-40))
    return false;
  /* The angle of a chord c below 2^-20 is at most c (1 + c^2) */
  *err = sqrt(bd_high(c2)) * (1.0 + 0x1p-30);
  return true;
}

/*****************************************************************************
 * A geography point segment meeting an edge of a geography
 *
 * A segment moves along an arc of less than a half turn, so that the sign of
 * its side of a great circle through the centre changes once at most. Where
 * it meets an edge is told by the signs of the four ends, and when by the
 * microsecond at which such a sign changes, each sign exact.
 *****************************************************************************/

/* The sign of the side of the end @p from of an edge, positive towards its
 * other end @p to, on which a position of its great circle lies: 0 at that end
 * and at its antipode, 2 where it is not decided */
static int
geog_edge_end_sign(const POINT2D *from, const POINT2D *to, const POINT2D *p)
{
  if (lonlat_same_position(from, p, false) ||
      lonlat_same_position(from, p, true))
    return 0;
  return geodetic_order_sign(from, to, p);
}

/* A sign of a geography point segment against an edge along its duration */
typedef struct
{
  GeogDWithinEdge ed;        /**< The two, over twice the microseconds */
  const POINT2D *p0, *p1;    /**< Ends of the segment */
  GeogEdgeSign which;        /**< Sign read */
  bool below;                /**< Whether the sign at the start is below 0 */
  bool undecided;            /**< Set where a sign is not decided */
  int64 open;                /**< Microsecond where it is not, -1 for none */
} GeogMotionSign;

/* The sinusoid whose sign is read */
static inline const GeogSinusoid *
geog_motion_sinusoid(const GeogMotionSign *ms)
{
  return (ms->which == GEOG_EDGE_LEFT) ? &ms->ed.sine :
    &ms->ed.lune[ms->which == GEOG_EDGE_START ? 0 : 1];
}

/**
 * @brief Return the sign of a segment against an edge at the half microsecond
 * @p n: -1, 0 or 1, and 2 where it is not decided
 * @details The sign is read on bounded doubles, then on the position where it
 * is proved to be two doubles of degrees (#geog_motion_position_exact) and,
 * for the side of the great circle, at the middle of the segment
 * (#geodetic_middle_on_circle) and where one of the degrees moves linearly in
 * time (#geodetic_motion_on_circle), each of which proves a sign of 0, then on
 * bounded pairs of doubles and on intervals of exact values
 * @pre The segment lies on the great circle of the edge for the sides of its
 * ends (#GEOG_EDGE_START, #GEOG_EDGE_END)
 */
static int
geog_motion_sign_at(const GeogMotionSign *ms, int64 n)
{
  const GeogDWithinEdge *ed = &ms->ed;
  const GeogDWithinGrid *g = &ed->end[0].sg.g;
  BoundedDouble st, ct;
  geog_dwithin_edge_angle(g, n, &st, &ct);
  int side = geog_sinusoid_side(geog_sinusoid_at(geog_motion_sinusoid(ms),
    st, ct), 0.0);
  if (side != 0)
    return side;
  bool left = (ms->which == GEOG_EDGE_LEFT);
  POINT2D p;
  if (geog_motion_position_exact(ms->p0, ms->p1, g->D, n, &p))
  {
    if (! left)
      return (ms->which == GEOG_EDGE_START) ?
        geog_edge_end_sign(ed->a, ed->b, &p) :
        geog_edge_end_sign(ed->b, ed->a, &p);
    double va[4], vb[4], vp[4];
    lonlat_vector_bounded(ed->a->x, ed->a->y, va);
    lonlat_vector_bounded(ed->b->x, ed->b->y, vb);
    lonlat_vector_bounded(p.x, p.y, vp);
    return geodetic_side(ed->a, ed->b, &p, va, vb, vp);
  }
  if (left && 2 * n == g->D &&
      geodetic_middle_on_circle(ed->a, ed->b, ms->p0, ms->p1))
    return 0;
  GeogMotionDegrees md;
  if (left && geog_motion_degrees_set(ms->p0, ms->p1, &md) &&
      geodetic_motion_on_circle(ed->a, ed->b, &md.start, md.lat, md.d, n,
        g->D))
    return 0;
  int w = geog_dwithin_edge_exact(ed, n, ms->which);
  return (w == 2) ? 2 : (w ? 1 : -1);
}

/* The sign at a microsecond or a half after it (#LinearSignFn) */
static int
geog_motion_sign_half(const void *ctx, int64 m, double half)
{
  GeogMotionSign *ms = (GeogMotionSign *) ctx;
  int sign = geog_motion_sign_at(ms, 2 * m + (half == 0.5 ? 1 : 0));
  if (sign == 2)
  {
    ms->undecided = true;
    return 0;
  }
  return sign;
}

/* Whether the sign at a microsecond is below 0 as at the start, 2 where it is
 * not decided, the side #geog_motion_sign_first gives #monotone_search */
static int
geog_motion_sign_beyond(uint64 key, void *arg)
{
  GeogMotionSign *ms = (GeogMotionSign *) arg;
  int64 n = key;
  int sign = geog_motion_sign_at(ms, 2 * n);
  if (sign == 2)
  {
    ms->open = n;
    return 2;
  }
  return (sign < 0) == ms->below;
}

/* The change of a sign in microseconds, computed in doubles, the start of the
 * search for it */
static double
geog_motion_sign_estimate(const GeogMotionSign *ms, int64 D)
{
  const GeogSinusoid *q = geog_motion_sinusoid(ms);
  double n;
  return geogsegm_sinusoid_root_within(q->c.v, q->s.v, 0.0,
      ms->ed.end[0].sg.g.om[0].v, D, 0, D, &n) ? n : (double) D / 2.0;
}

/* Set a segment and an edge whose signs are read over @p D microseconds; no
 * side of a great circle reads the distance nor the radius */
static bool
geog_motion_sign_set(GeogMotionSign *ms, const POINT2D *p0,
  const POINT2D *p1, const POINT2D *a, const POINT2D *b, int64 D)
{
  ms->p0 = p0;
  ms->p1 = p1;
  ms->undecided = false;
  ms->open = -1;
  return D < INT64CONST(1) << 61 &&
    geog_dwithin_edge_set(&ms->ed, p0, p1, a, b, 1.0, 1.0, 1.0, 2 * D);
}

/**
 * @brief Return the side of the great circle through @p a and @p b on which a
 * geography point segment lies at the microsecond @p n of @p D, exactly: 1 on
 * the left, -1 on the right, 0 on the circle, 2 where it is not decided
 */
int
geog_motion_segm_side_at(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, int64 D, int64 n)
{
  GeogMotionSign ms;
  if (! geog_motion_sign_set(&ms, p0, p1, a, b, D))
    return 2;
  ms.which = GEOG_EDGE_LEFT;
  return geog_motion_sign_at(&ms, 2 * n);
}

/**
 * @brief Set in @p n the first microsecond at which a sign of a segment is
 * not below 0 where it is at the start (@p below), or is below 0 where it is
 * not at the start
 * @return False where a sign is not decided
 * @pre The sign at the end is on the other side than the one at the start
 */
static bool
geog_motion_sign_first(GeogMotionSign *ms, GeogEdgeSign which, bool below,
  int64 D, int64 *n)
{
  ms->which = which;
  ms->below = below;
  uint64 key = 0;
  if (! monotone_search((uint64) ceil(geog_motion_sign_estimate(ms, D)),
      (uint64) D, &geog_motion_sign_beyond, ms, 0, &key))
    return false;
  *n = key;
  return true;
}

/**
 * @brief Set the microseconds [@p lo, @p hi] of a geography point segment
 * enclosing the instant between two microseconds at which it crosses the great
 * circle of an edge, at most two apart, `hi < lo` where it crosses none
 * @details An arc of less than a half turn meets the great circle once at
 * most, or lies on it, so that it crosses the circle where its ends lie on
 * opposite sides of it (#geodetic_side), and at an end on the circle only
 * there. The first microsecond on the side of the end
 * (#geog_motion_sign_first) closes the bracket; where no precision tells the
 * side at a microsecond, the crossing lies between the ones about it
 * @param[in] p0,p1 Ends of the segment, longitude and latitude
 * @param[in] a,b Ends of the edge
 * @param[in] D Duration of the segment in microseconds
 * @param[out] lo,hi Bracket
 * @return False where an end pair is antipodal or the side of an end is not
 * decided
 */
bool
geog_motion_segm_circle_bracket(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, int64 D, int64 *lo, int64 *hi)
{
  *lo = 1;
  *hi = 0;
  double va[4], vb[4], v0[4], v1[4];
  lonlat_vector_bounded(a->x, a->y, va);
  lonlat_vector_bounded(b->x, b->y, vb);
  lonlat_vector_bounded(p0->x, p0->y, v0);
  lonlat_vector_bounded(p1->x, p1->y, v1);
  int s0 = geodetic_side(a, b, p0, va, vb, v0);
  int s1 = geodetic_side(a, b, p1, va, vb, v1);
  if (s0 == 2 || s1 == 2)
    return false;
  if (s0 * s1 >= 0)
    return true;
  GeogMotionSign ms;
  int64 n;
  if (! geog_motion_sign_set(&ms, p0, p1, a, b, D))
    return false;
  bool first = geog_motion_sign_first(&ms, GEOG_EDGE_LEFT, s0 < 0, D, &n);
  if (! first && ms.open < 0)
    return false;
  *lo = (first ? n : ms.open) - 1;
  *hi = first ? n : ms.open + 1;
  return true;
}

/**
 * @brief Set in @p n the microsecond nearest to the instant at which a sign of
 * a segment changes (#linear_crossing_nearest)
 * @return 1, 0 where it is a bound of the segment, to which the instant
 * belongs, and -1 where a sign is not decided
 */
static int
geog_motion_sign_nearest(GeogMotionSign *ms, GeogEdgeSign which, int sstart,
  int64 D, TimestampTz lower, int64 *n)
{
  ms->which = which;
  TimestampTz t;
  bool in = linear_crossing_nearest(&geog_motion_sign_half, ms, sstart,
    - sstart, geog_motion_sign_estimate(ms, D), -1.0, lower, lower + D, &t);
  if (ms->undecided)
    return -1;
  *n = t - lower;
  return in ? 1 : 0;
}

/**
 * @brief Set the whole microseconds [@p lo, @p hi] a segment on the great
 * circle of an edge spends on the edge, `hi < lo` for a stretch between two
 * microseconds, and return 1, 0 where it never lies on the edge, -1 where a
 * sign is not decided
 * @details A position of the circle lies on the edge where it is on the side
 * of its start and of its end, or at one of them, each of which holds over one
 * interval of the segment, the sine of an arc of less than a half turn
 * changing its sign once at most
 */
static int
geog_motion_edge_stretch(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, int64 D, int64 *lo, int64 *hi)
{
  GeogMotionSign ms;
  bool set = false;
  *lo = 0;
  *hi = D;
  for (int k = 0; k < 2; k++)
  {
    const POINT2D *from = k ? b : a, *to = k ? a : b;
    int s0 = geog_edge_end_sign(from, to, p0),
      s1 = geog_edge_end_sign(from, to, p1);
    if (s0 == 2 || s1 == 2)
      return -1;
    if (s0 < 0 && s1 < 0)
      return 0;
    if (s0 >= 0 && s1 >= 0)
      continue;
    if (! set && ! geog_motion_sign_set(&ms, p0, p1, a, b, D))
      return -1;
    set = true;
    int64 n;
    if (! geog_motion_sign_first(&ms, k ? GEOG_EDGE_END : GEOG_EDGE_START,
        s0 < 0, D, &n))
      return -1;
    if (s0 < 0)
      *lo = Max(*lo, n);
    else
      *hi = Min(*hi, n - 1);
  }
  return 1;
}

/**
 * @brief Set the period [@p lo, @p hi], in microseconds from its start, at
 * which a geography point segment lies on an edge of a geography, decided
 * exactly, and return 1, 0 where it never does, -1 where a sign is not decided
 * @details The geodetic twin, at a distance of 0, of
 * #point_motion_segm_dwithin_period_exact and of #motion_edges_contacts. An
 * end of the segment on the edge is the microsecond of its bound. Otherwise:
 * - on the great circle of the edge, the segment lies on it over a stretch,
 *   stated by the whole microseconds it holds (#geog_motion_edge_stretch);
 * - elsewhere it crosses the edge once at most, where the ends of each lie on
 *   opposite sides of the other (#geodetic_side) and the two orientations
 *   name one position rather than two antipodal ones. It meets an edge of a
 *   line at the microsecond nearest to the crossing, and one of a polygon at
 *   the crossing where it is a whole microsecond. A crossing of a polygon
 *   between two microseconds gives a period with `hi < lo`, which only splits
 *   the microseconds before it from those after it (#within_periods_merge);
 * - an edge of one position is met at the microsecond nearest to the instant
 *   at which the segment passes it.
 * @param[in] p0,p1 Ends of the segment, neither one position nor antipodal
 * @param[in] v0,v1 Their unit vectors (#lonlat_vector_bounded)
 * @param[in] a,b Ends of the edge, not antipodal
 * @param[in] va,vb Their unit vectors
 * @param[in] area True for an edge of a polygon
 * @param[in] D Duration of the segment in microseconds
 * @param[in] lower Timestamp of the start of the segment
 * @param[out] lo,hi Period
 */
int
geog_motion_segm_meet_period(const POINT2D *p0, const POINT2D *p1,
  const double *v0, const double *v1, const POINT2D *a, const POINT2D *b,
  const double *va, const double *vb, bool area, int64 D, TimestampTz lower,
  int64 *lo, int64 *hi)
{
  assert(D > 0);
  GeogMotionSign ms;
  int on;
  if (lonlat_same_position(a, b, false))
  {
    int side = geodetic_side(p0, p1, a, v0, v1, va);
    if (side != 0)
      return (side == 2) ? -1 : 0;
    on = geog_edge_holds_lonlat(p0, p1, a);
    if (on != 1)
      return (on == 2) ? -1 : 0;
    bool first = lonlat_same_position(a, p0, false);
    if (first || lonlat_same_position(a, p1, false))
    {
      *lo = *hi = first ? 0 : D;
      return 1;
    }
    /* The segment passes the position from the side away from its own end */
    if (! geog_motion_sign_set(&ms, p0, p1, a, p1, D))
      return -1;
    on = geog_motion_sign_nearest(&ms, GEOG_EDGE_START, -1, D, lower, lo);
    *hi = *lo;
    return on;
  }
  int s0 = geodetic_side(a, b, p0, va, vb, v0);
  int s1 = geodetic_side(a, b, p1, va, vb, v1);
  if (s0 == 2 || s1 == 2)
    return -1;
  if (s0 * s1 > 0)
    return 0;
  if (s0 == 0 && s1 == 0)
    return geog_motion_edge_stretch(p0, p1, a, b, D, lo, hi);
  if (s0 == 0 || s1 == 0)
  {
    /* The two circles meet at this end and at its antipode only */
    on = geog_edge_holds_lonlat(a, b, s0 == 0 ? p0 : p1);
    *lo = *hi = (s0 == 0) ? 0 : D;
    return (on == 2) ? -1 : on;
  }
  int ta = geodetic_side(p0, p1, a, v0, v1, va);
  int tb = geodetic_side(p0, p1, b, v0, v1, vb);
  if (ta == 2 || tb == 2)
    return -1;
  /* Where the segment starts on the left of the edge, it crosses the edge
   * where the edge ends on the left of the segment and starts on its right;
   * the reverse crosses its antipode */
  if (ta == s0 || tb == - s0)
    return 0;
  if (! geog_motion_sign_set(&ms, p0, p1, a, b, D))
    return -1;
  if (! area)
  {
    on = geog_motion_sign_nearest(&ms, GEOG_EDGE_LEFT, s0, D, lower, lo);
    *hi = *lo;
    return on;
  }
  /* The microsecond that may lie on the edge, where the sign is 0 and hence
   * not below it, is the first one not below 0 or the last one before the
   * first below 0 */
  int64 n;
  if (! geog_motion_sign_first(&ms, GEOG_EDGE_LEFT, s0 < 0, D, &n))
    return -1;
  *lo = (s0 < 0) ? n : n - 1;
  on = geog_motion_sign_at(&ms, 2 * *lo);
  if (on == 2)
    return -1;
  *hi = *lo;
  if (on != 0)
  {
    *lo = n;
    *hi = n - 1;
  }
  return 1;
}

/* The height of a segment above the edge on whose great circle it lies
 * (#geog_motion_edge_height_sign) */
typedef struct
{
  const POINT4D *p0, *p1, *a, *b;
  int64 D;
  bool undecided;    /**< Whether a sign read is not decided */
} GeogEdgeHeight;

/* Its sign at a microsecond or a half after it (#LinearSignFn) */
static int
geog_edge_height_half(const void *ctx, int64 m, double half)
{
  GeogEdgeHeight *eh = (GeogEdgeHeight *) ctx;
  int sign = geog_motion_edge_height_sign(eh->p0, eh->p1, eh->a, eh->b,
    2 * eh->D, 2 * m + (half == 0.5 ? 1 : 0));
  if (sign == 2)
  {
    eh->undecided = true;
    return 0;
  }
  return sign;
}

/* The height of a segment at rest above a level edge, and its sign outside of
 * the vertical edge that ends there */
typedef struct
{
  const POINT4D *p0, *p1, *a, *b;
  int64 D;
  int out;
} GeogEdgeOutside;

/* 1 where the segment is outside at a microsecond, -1 or 0 elsewhere
 * (#GridSignFn) */
static int
geog_edge_outside_sign(const void *ctx, int64 n)
{
  const GeogEdgeOutside *eo = ctx;
  int sign = geog_motion_edge_height_sign(eo->p0, eo->p1, eo->a, eo->b, eo->D,
    n);
  return (sign == 2) ? GRID_SIGN_UNDECIDED : eo->out * sign;
}

/* Narrow the period of a segment at rest on a vertical edge to the whole
 * microseconds it spends between the two heights of the edge */
static int
geog_motion_vertical_period(const POINT4D *p0, const POINT4D *p1,
  const POINT4D *a, const POINT4D *b, int64 D, int64 *lo, int64 *hi)
{
  *lo = 0;
  *hi = D;
  const double z[2] = { Min(a->z, b->z), Max(a->z, b->z) };
  for (int k = 0; k < 2; k++)
  {
    /* The height above a level edge, and its sign outside of the vertical one,
     * below the least height or above the greatest one */
    POINT4D e0 = *a, e1 = *a;
    e0.z = e1.z = z[k];
    int out = k ? 1 : -1,
      s0 = geog_motion_edge_height_sign(p0, p1, &e0, &e1, D, 0),
      s1 = geog_motion_edge_height_sign(p0, p1, &e0, &e1, D, D);
    if (s0 == out && s1 == out)
      return 0;
    if (s0 != out && s1 != out)
      continue;
    /* The one change of that sign, dated as every within form dates one */
    GeogEdgeOutside eo = { p0, p1, &e0, &e1, D, out };
    int64 n;
    if (! grid_sign_within(&eo, &geog_edge_outside_sign, 0, D,
        (double) D * ((z[k] - p0->z) / (p1->z - p0->z)), s0 == out, &n))
      return -1;
    if (s0 == out)
      *lo = Max(*lo, n);
    else
      *hi = Min(*hi, n);
  }
  return (*lo <= *hi) ? 1 : 0;
}

/**
 * @brief Narrow the period [@p lo, @p hi] at which a geography point segment
 * lies on an edge (#geog_motion_segm_meet_period) to the one at which it is at
 * its height too, and return 1, 0 where it never is, -1 where it is undecided
 * @details The heights of the two are linear with the angle, so that a segment
 * meets an edge in space where the path it follows does
 * (#geodetic_edges_meet). It does so at the instant at which it crosses the
 * edge or, on the great circle of the edge, at the microsecond nearest to the
 * change of the sign of the height above the edge, read over the whole
 * segment since that height is linear, unless the two keep one height. A
 * vertical edge is met by a segment at rest there at the whole microseconds
 * spent between its two heights
 * @param[in] p0,p1 Ends of the segment, with their heights
 * @param[in] v0,v1 Their unit vectors (#lonlat_vector_bounded)
 * @param[in] a,b Ends of the edge, with their heights
 * @param[in] va,vb Their unit vectors
 * @param[in] D Duration of the segment in microseconds
 * @param[in] lower Timestamp of the start of the segment
 * @param[in] on True where the segment lies on the edge over the period, false
 * where no microsecond states it, as for a stretch shorter than one
 * @param[in,out] lo,hi Period
 */
int
geog_motion_segm_height_period(const POINT4D *p0, const POINT4D *p1,
  const double *v0, const double *v1, const POINT4D *a, const POINT4D *b,
  const double *va, const double *vb, int64 D, TimestampTz lower, bool on,
  int64 *lo, int64 *hi)
{
  POINT2D q0 = { p0->x, p0->y }, q1 = { p1->x, p1->y }, qa = { a->x, a->y },
    qb = { b->x, b->y };
  bool vertical = lonlat_same_position(&qa, &qb, false), along = false;
  if (! vertical)
  {
    int s0 = geodetic_side(&qa, &qb, &q0, va, vb, v0),
      s1 = (s0 == 0) ? geodetic_side(&qa, &qb, &q1, va, vb, v1) : s0;
    if (s0 == 2 || s1 == 2)
      return -1;
    along = (s0 == 0 && s1 == 0);
  }
  if (! on && ! along)
    return 0;
  if (vertical && lonlat_same_position(&q0, &q1, false))
    return geog_motion_vertical_period(p0, p1, a, b, D, lo, hi);
  int meet = geodetic_edges_meet(p0, p1, a, b);
  if (meet != 1)
    return (meet == 2) ? -1 : 0;
  if (! along)
    return 1;
  GeogEdgeHeight eh = { p0, p1, a, b, D, false };
  int s0 = geog_edge_height_half(&eh, 0, 0.0),
    s1 = geog_edge_height_half(&eh, D, 0.0);
  if (eh.undecided)
    return -1;
  if (s0 == 0 && s1 == 0)
    return on ? 1 : 0;
  if (s0 == 0 || s1 == 0)
  {
    *lo = *hi = (s0 == 0) ? 0 : D;
    return 1;
  }
  if (s0 == s1)
    return -1;
  TimestampTz t;
  (void) linear_crossing_nearest(&geog_edge_height_half, &eh, s0, s1,
    (double) D / 2.0, -1.0, lower, lower + D, &t);
  if (eh.undecided)
    return -1;
  *lo = *hi = t - lower;
  return 1;
}

/**
 * @brief Return true if the microsecond nearest to the instant at which a
 * geography point segment reaches the angle @p ang from its start is proved,
 * set in the output argument
 * @details The segment sweeps the angle om of its arc at a constant angular
 * speed (#GeogSegmPair), so it reaches the angle at the parameter ang / om,
 * computed with its error bound (#BoundedDouble). A transcendental offset is
 * no tie, so the nearest microsecond is proved by #offset_nearest_bounded,
 * where the bound keeps the offset away from the middle of two microseconds;
 * elsewhere it is not stated
 * @param[in] arc Bounded trigonometry of the segment (#bd_geogsegm_arc)
 * @param[in] ang Angle from the start, with its bound
 * @param[in] lower,upper Timestamps defining the segment
 * @param[out] t Microsecond nearest to the instant, set where it is proved,
 * a bound where the instant belongs to it
 * @return False where the date is not proved or where it is a bound
 */
static bool
geogpointsegm_angle_date(const GeogArcBounds *arc, BoundedDouble ang,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  int64 d = upper - lower;
  if (d >= FLOATSEGM_FILTER_MAXD)
    return false;
  BoundedDouble x = geog_angle_offset_bounded(ang, arc->om, d);
  if (! bd_valid(arc->hav) || ! bd_valid(arc->comp) || ! bd_valid(arc->om) ||
      ! bd_valid(ang) || ! bd_valid(x))
    return false;
  /* The offset lies within x.e of x.v */
  int64 est;
  if (! offset_nearest_bounded(x.v, x.e * BD_INFLATE, d, &est))
    return false;
  /* An instant whose nearest microsecond is a bound belongs to the bound,
   * which dates it */
  *t = lower + est;
  return (est > 0 && est < d);
}

/**
 * @brief Return true if the microsecond nearest to the meeting of a geography
 * point segment and its mirror across the equator is proved, set in the
 * output argument
 * @details The first segment moves along the great circle of its ends A and B
 * at a constant angular speed (#GeogSegmPair), its mirror at the mirror
 * position, so the two meet where the first crosses the equator. With sa and
 * sb the sines of the end latitudes and om the angle between the ends, its
 * position at the angle t from A along the circle, sin(om - t) A + sin(t) B
 * over sin(om), is on the equator where
 * tan t = sin(om) sa / (cos(om) sa - sb), so at the parameter t / om. The
 * parameter is computed with its error bound from the correctly rounded
 * trigonometry of core-math/ (#BoundedDouble), om from the haversine of the
 * ends and its complement, sums of positive terms that keep their relative
 * accuracy for ends very near each other or nearly antipodal. A transcendental
 * offset is no tie, so the nearest microsecond is proved by
 * #offset_nearest_bounded, where the bound keeps the offset away from the
 * middle of two microseconds; elsewhere it is not stated
 * @param[in] p Ends: the start and the end of the first segment, then those
 * of the second
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the meeting, set where it is proved,
 * a bound where the meeting belongs to it
 * @return False where the date is not proved or where it is a bound
 */
static bool
geogpointsegm_mirror_date(const POINT4D *p, TimestampTz lower,
  TimestampTz upper, TimestampTz *t)
{
  /* The bounded trigonometry of the segment (#bd_geogsegm_arc) */
  GeogArcBounds arc;
  bd_geogsegm_arc(p[0].x, p[0].y, p[1].x, p[1].y, &arc);
  BoundedDouble sa = arc.sa, sh = arc.sh, cq = arc.cq, hav = arc.hav,
    sinom = arc.sinom;
  /* cos(om) sa - sb, which cancels where the ends are near each other or
   * nearly antipodal, in the form that does not: with cos(om) = 1 - 2 hav and
   * sa - sb = -2 cos(Q / 2) sin(P / 2), P and Q the difference and the sum of
   * the end latitudes, it is -2 (cq sh + hav sa) for om up to 90 degrees;
   * with cos(om) = 2 (1 - hav) - 1 and sa + sb = 2 sin(Q / 2) cos(P / 2), it
   * is 2 ((1 - hav) sa - sq ch) beyond */
  BoundedDouble half = bd_add(bd_mul(cq, sh), bd_mul(hav, sa));
  if (hav.v > 0.5)
    half = bd_sub(bd_mul(arc.sq, arc.ch), bd_mul(arc.comp, sa));
  BoundedDouble mtwo = bd_const(-2.0);
  BoundedDouble ang = bd_atan2(bd_mul(sinom, sa), bd_mul(mtwo, half));
  return geogpointsegm_angle_date(&arc, ang, lower, upper, t);
}

/**
 * @brief Return true if the microsecond nearest to the meeting of a geography
 * point segment and its mirror across the plane of a meridian is proved, set
 * in the output argument
 * @details The twin of #geogpointsegm_mirror_date across the plane of the
 * meridian L (#geogpointsegm_meridian_mirrored). The distances of the ends A
 * and B of the first segment to the plane are a = cos(lat A) sin(lon A - L)
 * and b = cos(lat B) sin(lon B - L), of opposite signs, each half difference
 * lon - L the half difference of a pair of mirrored ends, held exactly
 * (#two_diff). The position at the angle t from A, sin(om - t) A + sin(t) B
 * over sin(om), is on the plane where
 * tan t = |a| sin(om) / (|a| cos(om) + |b|), a sum of positive terms where
 * om is up to 90 degrees, dated as #geogpointsegm_angle_date dates it
 * @param[in] p Ends: the start and the end of the first segment, then those
 * of the second
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the meeting, set where it is proved,
 * a bound where the meeting belongs to it
 * @return False where the date is not proved or where it is a bound
 */
static bool
geogpointsegm_meridian_date(const POINT4D *p, TimestampTz lower,
  TimestampTz upper, TimestampTz *t)
{
  GeogArcBounds arc;
  bd_geogsegm_arc(p[0].x, p[0].y, p[1].x, p[1].y, &arc);
  double h0, l0, h1, l1;
  two_diff(p[0].x, p[2].x, &h0, &l0);
  two_diff(p[1].x, p[3].x, &h1, &l1);
  BoundedDouble s0, c0, s1, c1;
  bd_sincos_deg(h0 / 2.0, l0 / 2.0, 0.0, &s0, &c0);
  bd_sincos_deg(h1 / 2.0, l1 / 2.0, 0.0, &s1, &c1);
  BoundedDouble a = bd_mul(arc.ca, s0), b = bd_mul(arc.cb, s1);
  /* The magnitudes, a and b of opposite signs */
  a.v = fabs(a.v);
  b.v = fabs(b.v);
  BoundedDouble cosom = bd_sub(arc.comp, arc.hav);
  BoundedDouble ang = bd_atan2(bd_mul(a, arc.sinom),
    bd_add(bd_mul(a, cosom), b));
  return geogpointsegm_angle_date(&arc, ang, lower, upper, t);
}

/**
 * @brief Return true if two temporal geography point segments meet strictly
 * inside their period, proved on the doubles of their ends, setting in the
 * output argument the microsecond nearest to the meeting
 * @details A geography point segment moves along the great circle of its ends
 * at a constant angular speed (#GeogSegmPair). Two segments meet where the
 * inputs prove it: a segment and its reverse meet at the middle of the
 * period, both standing at the middle of the arc; segments that a half turn
 * exchanging the ends of each proves to stand at one point at the middle of
 * the period meet there (#geogpointsegm_middle_meet), on one great circle or
 * on two; segments on the equator or
 * on one meridian move linearly in longitude or in latitude
 * (#geogpointsegm_linear) and meet as two planar points do
 * (#pointsegm_meet_coord); a segment and its mirror across the equator meet
 * where the first crosses it (#geogpointsegm_mirrored), at the middle where
 * the latitudes of its ends are opposite and at an instant that is not dated
 * otherwise; a segment and its mirror across the plane of a meridian meet
 * where the first crosses that plane (#geogpointsegm_meridian_mirrored).
 * Elsewhere a meeting is the coincidence of two angles computed in
 * floating trigonometry, which no input proves, and none is stated. The
 * meeting is dated as #tnumbersegm_crossing dates the crossing of one
 * coordinate that changes sign, a tie going to the even timestamp
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] meet True where the segments meet strictly inside the period
 * @param[out] t Microsecond nearest to the meeting, set where they meet
 * @return False where the segments meet nowhere strictly inside the period,
 * where the microsecond nearest to the meeting is a bound, or where the
 * meeting is not dated
 */
static bool
geogpointsegm_meeting(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper, bool *meet, TimestampTz *t)
{
  POINT4D p[4];
  datum_point4d(start1, &p[0]);
  datum_point4d(end1, &p[1]);
  datum_point4d(start2, &p[2]);
  datum_point4d(end2, &p[3]);
  bool hasz = FLAGS_GET_Z(DatumGetGserializedP(start1)->gflags);
  *meet = false;
  if (geogpointsegm_reversed(p, hasz))
  {
    *meet = true;
    return tnumbersegm_crossing(0.0, 1.0, 1.0, 0.0, lower, upper, t);
  }
  /* Two segments that a half turn proves to stand at one point at the middle
   * of the period meet there (#geogpointsegm_middle_meet) */
  if (geogpointsegm_middle_meet(p, hasz))
  {
    *meet = true;
    return tnumbersegm_crossing(0.0, 1.0, 1.0, 0.0, lower, upper, t);
  }
  /* A segment and its mirror across the equator meet where the first crosses
   * it. A first segment whose end latitude is the opposite of its start one
   * crosses it at its middle, the rotation by a half turn about the axis
   * through the point of the equator at the middle longitude exchanging its
   * ends; a pair on one meridian moves linearly in latitude and is dated
   * below; elsewhere the instant is dated where its bound proves it
   * (#geogpointsegm_mirror_date) */
  if (geogpointsegm_mirrored(p, hasz) && p[1].x != p[0].x)
  {
    *meet = true;
    if (p[1].y == - p[0].y)
      return tnumbersegm_crossing(0.0, 1.0, 1.0, 0.0, lower, upper, t);
    return geogpointsegm_mirror_date(p, lower, upper, t);
  }
  /* A segment and its mirror across the plane of a meridian meet where the
   * first crosses the plane (#geogpointsegm_meridian_mirrored) */
  if (geogpointsegm_meridian_mirrored(p, hasz))
  {
    *meet = true;
    return geogpointsegm_meridian_date(p, lower, upper, t);
  }
  double s1[2], e1[2], s2[2], e2[2];
  int n = geogpointsegm_linear(p, hasz, s1, e1, s2, e2);
  int k = (n > 0) ? pointsegm_meet_coord(s1, e1, s2, e2, n) : -1;
  if (k < 0)
    return false;
  *meet = true;
  return tnumbersegm_crossing(s1[k], e1[k], s2[k], e2[k], lower, upper, t);
}

/**
 * @brief Return true if two temporal geography point segments meet strictly
 * inside their period, proved on the doubles of their ends
 * (#geogpointsegm_meeting)
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 */
bool
tgeogpointsegm_meet(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper)
{
  bool meet;
  TimestampTz t;
  geogpointsegm_meeting(start1, end1, start2, end2, lower, upper, &meet, &t);
  return meet;
}

/**
 * @brief Return true if two temporal geography point segments meet strictly
 * inside their period, dated in the output argument by the microsecond
 * nearest to the meeting (#geogpointsegm_meeting)
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the meeting, a tie going to the even
 * timestamp
 * @return False where the segments do not meet inside the period or where
 * the microsecond nearest to the meeting is a bound
 */
bool
tgeogpointsegm_crossing(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  assert(lower < upper); assert(t);
  bool meet;
  return geogpointsegm_meeting(start1, end1, start2, end2, lower, upper,
    &meet, t);
}

/**
 * @brief Return 1 if two temporal geography point segments intersect at the
 * instant in the output timestamps, return 0 otherwise
 * @details The meeting is proved on the doubles of the ends and dated by the
 * microsecond nearest to it (#tgeogpointsegm_crossing)
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t1,t2 Timestamps defining the resulting period, equal
 */
int
tgeogpointsegm_intersection(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t1, TimestampTz *t2)
{
  assert(t1); assert(t2);
  if (! tgeogpointsegm_crossing(start1, end1, start2, end2, lower, upper, t1))
    return 0;
  *t2 = *t1;
  return 1;
}

/*****************************************************************************
 * Collinear functions
 *****************************************************************************/

/**
 * @brief Return true if the three values are collinear
 * @details A planar point interpolates its coordinates linearly, so each of
 * them is collinear exactly as #float_collinear decides it. A geography point
 * moves along the great circle of its neighbours at a constant angular speed
 * (#GeogSegmPair), and the middle point is on that path where the doubles
 * prove it: on the equator, the longitudes of the three within less than 180
 * degrees of each other, the longitude moves linearly; on one meridian away
 * from the poles, the latitude does; and at the middle of the period, a
 * segment that a half turn exchanging its ends proves to stand at one point
 * there (#geogpointsegm_middle) stands at the middle point where that is the
 * point. Elsewhere the middle point is a point no input proves on the path,
 * and it is kept. The Z coordinate interpolates linearly and is collinear as
 * #float_collinear decides it
 * @param[in] value1,value2,value3 Values
 * @param[in] t1,t2,t3 Timestamps of the values, in increasing order
 * @param[in] hasz True if the points have Z coordinates
 * @param[in] geodetic True for geography, false for geometry
 */
bool
geopoint_collinear(Datum value1, Datum value2, Datum value3,
  TimestampTz t1, TimestampTz t2, TimestampTz t3, bool hasz, bool geodetic)
{
  POINT4D p1, p2, p3;
  datum_point4d(value1, &p1);
  datum_point4d(value2, &p2);
  datum_point4d(value3, &p3);
  if (hasz && ! float_collinear(p1.z, p2.z, p3.z, t1, t2, t3))
    return false;
  if (! geodetic)
    return float_collinear(p1.x, p2.x, p3.x, t1, t2, t3) &&
      float_collinear(p1.y, p2.y, p3.y, t1, t2, t3);
  /* On the equator the longitude moves linearly */
  if (p1.y == 0.0 && p2.y == 0.0 && p3.y == 0.0 &&
      Max(p1.x, Max(p2.x, p3.x)) - Min(p1.x, Min(p2.x, p3.x)) < 180.0)
    return float_collinear(p1.x, p2.x, p3.x, t1, t2, t3);
  /* On one meridian away from the poles the latitude moves linearly */
  if (p1.x == p2.x && p2.x == p3.x && fabs(p1.y) < 90.0 &&
      fabs(p2.y) < 90.0 && fabs(p3.y) < 90.0)
    return float_collinear(p1.y, p2.y, p3.y, t1, t2, t3);
  /* At the middle of the period, the middle a half turn proves */
  if (t2 - t1 != t3 - t2)
    return false;
  double twice[3];
  int k = geogpointsegm_middle(&p1, &p3, twice);
  if (k == 2 || k == 3)
    return p2.y == (k == 2 ? 90.0 : -90.0);
  if (k != 1 || p2.y != 0.0 || fabs(p2.x) > 180.0)
    return false;
  /* Twice the longitude of the middle against twice that of the point, which
   * lie within [-360, 720] and name one point where they differ by 0, 720 or
   * -720 */
  for (int j = -1; j <= 1; j++)
  {
    const double sum[5] = { twice[0], twice[1], twice[2], - 2.0 * p2.x,
      720.0 * j };
    if (double_sum_zero(sum, 5))
      return true;
  }
  return false;
}

/*****************************************************************************
 * Trajectory functions
 *****************************************************************************/






/**
 * @brief Return the line connecting two geometry points
 * @param[in] value1,value2 Points
 */
LWLINE *
lwline_make(Datum value1, Datum value2)
{
  /* Obtain the flags and the SRID from the first value */
  GSERIALIZED *gs = DatumGetGserializedP(value1);
  int32_t srid = gserialized_get_srid(gs);
  int hasz = FLAGS_GET_Z(gs->gflags);
  int geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  /* Since there is no M value a 0 value is passed */
  POINTARRAY *pa = ptarray_construct_empty((char) hasz, 0, 2);
  POINT4D pt;
  datum_point4d(value1, &pt);
  ptarray_append_point(pa, &pt, LW_TRUE);
  datum_point4d(value2, &pt);
  ptarray_append_point(pa, &pt, LW_TRUE);
  LWLINE *result = lwline_construct(srid, NULL, pa);
  FLAGS_SET_Z(result->flags, hasz);
  FLAGS_SET_GEODETIC(result->flags, geodetic);
  return result;
}

/**
 * @brief Return a geometry from an array of points and lines
 * @pre There is at least one geometry in both arrays
 */
static LWGEOM *
lwcoll_from_points_lines(LWGEOM **points, LWGEOM **lines, int npoints,
  int nlines)
{
  assert(npoints > 0 || nlines > 0);
  LWGEOM *result, *respoints = NULL, *reslines = NULL;
  if (npoints > 0)
  {
    if (npoints == 1)
      respoints = points[0];
    else
    {
      /* There may be less points than the size of the array */
      LWGEOM **points1 = palloc(sizeof(LWGEOM *) * npoints);
      memcpy(points1, points, sizeof(LWGEOM *) * npoints);
      // TODO add the bounding box instead of ask PostGIS to compute it again
      respoints = (LWGEOM *) lwcollection_construct(MULTIPOINTTYPE,
        points[0]->srid, NULL, (uint32_t) npoints, points1);
      FLAGS_SET_Z(respoints->flags, FLAGS_GET_Z(points[0]->flags));
      FLAGS_SET_GEODETIC(respoints->flags, FLAGS_GET_GEODETIC(points[0]->flags));
    }
  }
  if (nlines > 0)
  {
    if (nlines == 1)
      reslines = (LWGEOM *) lines[0];
    else
    {
      /* There may be less lines than the size of the array */
      LWGEOM **lines1 = palloc(sizeof(LWGEOM *) * nlines);
      memcpy(lines1, lines, sizeof(LWGEOM *) * nlines);
      // TODO add the bounding box instead of ask PostGIS to compute it again
      reslines = (LWGEOM *) lwcollection_construct(MULTILINETYPE,
        lines[0]->srid, NULL, (uint32_t) nlines, lines1);
      FLAGS_SET_Z(reslines->flags, FLAGS_GET_Z(lines[0]->flags));
      FLAGS_SET_GEODETIC(reslines->flags, FLAGS_GET_GEODETIC(lines[0]->flags));
    }
  }
  /* If both points and lines */
  if (npoints > 0 && nlines > 0)
  {
    LWGEOM **geoms = palloc(sizeof(LWGEOM *) * 2);
    geoms[0] = respoints;
    geoms[1] = reslines;
    // TODO add the bounding box instead of ask PostGIS to compute it again
    result = (LWGEOM *) lwcollection_construct(COLLECTIONTYPE, respoints->srid,
      NULL, (uint32_t) 2, geoms);
    FLAGS_SET_Z(result->flags, FLAGS_GET_Z(respoints->flags));
    FLAGS_SET_GEODETIC(result->flags, FLAGS_GET_GEODETIC(respoints->flags));
  }
  /* If only points */
  else if (nlines == 0)
    result = respoints;
  /* If only lines */
  else /* npoints == 0 */
    result = reslines;
  return result;
}

/*****************************************************************************/

/**
 * @brief Return a trajectory from a set of points
 * @details The result is either a linestring or a multipoint depending on
 * whether the interpolation is either step/discrete or linear.
 * @param[in] points Array of points
 * @param[in] count Number of elements in the input array
 * @param[in] interp Interpolation
 * @note The function does not remove duplicate points, that is, repeated
 * points in a multipoint or consecutive equal points in a line string
 */
GSERIALIZED *
geopointarr_make_trajectory(GSERIALIZED **points, int count, interpType interp)
{
  assert(points); assert(count > 0);
  if (count == 1)
    return geo_copy(points[0]);

  /* General case */
  if (interp == LINEAR)
    return geo_makeline_garray(points, count);
  else
    return geo_collect_garray(points, count);
}

/**
 * @brief Return a trajectory from a set of points and lines
 * @details The result is either a geometry collection, a (multi)point or a-
 * (multi)linestring
 * @param[in] points Array of points
 * @param[in] npoints Number of elements in the points array
 * @param[in] lines Array of lines
 * @param[in] nlines Number of elements in the lines array
 * @note The function does not remove duplicate points, that is, repeated
 * points in a multipoint or consecutive equal points in a line string
 */
GSERIALIZED *
geopointlinearr_make_trajectory(GSERIALIZED **points, int npoints,
  GSERIALIZED **lines, int nlines)
{
  assert(npoints > 0 || nlines > 0); assert(npoints == 0 || points);
  assert(nlines == 0 || lines);

  if (npoints == 1 && nlines == 0)
    return geo_copy(points[0]);
  if (npoints == 0 && nlines == 1)
    return geo_copy(lines[0]);

  /* General case */
  GSERIALIZED *result;
  if (npoints > 0 && nlines > 0)
  {
    GSERIALIZED *gsarr[2];
    gsarr[0] = geoarr_collect(points, npoints);
    gsarr[1] = geoarr_collect(lines, nlines);
    result = geo_collect_garray(gsarr, 2);
    pfree(gsarr[0]); pfree(gsarr[1]);
  }
  else if (npoints > 1)
    result = geo_collect_garray(points, npoints);
  else /* nlines > 1 */
    result = geo_collect_garray(lines, nlines);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the trajectory of a temporal point sequence
 * @param[in] seq Temporal sequence
 * @param[in] unary_union True when the `ST_UnaryUnion` function is applied to
 * the result to remove redundant geometry components
 * @note Since the sequence has been already validated there is no verification
 * of the input in this function, in particular for geographies it is supposed
 * that the composing points are geodetic
 * @csqlfn #Tpoint_trajectory()
 */
GSERIALIZED *
tpointseq_linear_trajectory(const TSequence *seq, bool unary_union)
{
  assert(seq); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Instantaneous or stationary sequence*/
  if (seq->count == 1 || (seq->count == 2 &&
        datum_point_eq(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)),
          tinstant_value_p(TSEQUENCE_INST_N(seq, 1)))))
    /* Function #tinstant_value return a copy of the value */
    return DatumGetGserializedP(tinstant_value(TSEQUENCE_INST_N(seq, 0)));

  /* General case */
  GSERIALIZED **points = palloc(sizeof(GSERIALIZED *) * seq->count);
  points[0] = DatumGetGserializedP(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)));
  int npoints = 1;
  for (int i = 1; i < seq->count; i++)
  {
    GSERIALIZED *gs =
      DatumGetGserializedP(tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
    /* Two consecutive equal points are one vertex of the path. Points are
     * compared exactly: two positions apart by any distance are two vertices,
     * so the length of the path is the length the positions traverse */
    if (unary_union || ! geopoint_eq(gs, points[npoints - 1]))
      points[npoints++] = gs;
  }
  GSERIALIZED *res = geopointarr_make_trajectory(points, npoints, LINEAR);
  pfree(points);
  if (! unary_union)
    return res;
  GSERIALIZED *result = geom_unary_union(res);
  pfree(res);
  return result;
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the trajectory of a temporal point sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] unary_union True when the `ST_UnaryUnion` function is applied to
 * the result to remove redundant geometry components
 * @csqlfn #Tpoint_trajectory()
 */
GSERIALIZED *
tpointseqset_linear_trajectory(const TSequenceSet *ss, bool unary_union)
{
  assert(ss); assert(tpoint_type(ss->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(ss->flags));
  /* Singleton sequence set */
  if (ss->count == 1)
    return tpointseq_linear_trajectory(TSEQUENCESET_SEQ_N(ss, 0), unary_union);

  GSERIALIZED **points = palloc(sizeof(GSERIALIZED *) * ss->totalcount);
  GSERIALIZED **lines = palloc(sizeof(GSERIALIZED *) * ss->count);
  int npoints = 0, nlines = 0;
  /* Iterate as in #tpointseq_linear_trajectory accumulating the results. The
   * union of the sequences' unions is the union of their trajectories, so the
   * union is taken once, of the whole: the union of one sequence may answer
   * without the elevation another keeps, and the collection of the two would
   * mix dimensions */
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    GSERIALIZED *gs = tpointseq_linear_trajectory(seq, false);
    if (gserialized_get_type(gs) == POINTTYPE)
      points[npoints++] = gs;
    else
      lines[nlines++] = gs;
  }
  GSERIALIZED *coll;
  /* Only points */
  if (npoints > 0 && nlines == 0)
    /* We force the interpolation to STEP since the points are obtained from
     * difference sequences and thus the result should be a (multi) point */
    coll = geopointarr_make_trajectory(points, npoints, STEP);
  else
    coll = geopointlinearr_make_trajectory(points, npoints, lines, nlines);
  pfree_array((void **) points, npoints);
  pfree_array((void **) lines, nlines);
  if (! unary_union)
    return coll;
  GSERIALIZED *result = geom_unary_union(coll);
  pfree(coll);
  return result;
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the trajectory of a temporal point
 * @param[in] temp Temporal point
 * @param[in] unary_union True when the `ST_UnaryUnion` function is applied to
 * the result to remove redundant geometry components. Note that applying the
 * `ST_UnaryUnion` function is EXTREMELY slow as reported by Issue #679.
 * @csqlfn #Tpoint_trajectory()
 */
GSERIALIZED *
tpoint_trajectory(const Temporal *temp, bool unary_union)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);

  /* A point that does not interpolate stands at each of its values and covers
   * nothing between them, so the values it takes are its whole trajectory */
  if (! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return geo_values_collect(temp, unary_union);

  assert(temptype_subtype(temp->subtype));
  /* The TINSTANT case is taken care by the call to #tgeo_traversed_area */
  if (temp->subtype == TSEQUENCE)
    return tpointseq_linear_trajectory((TSequence *) temp, unary_union);
  else /* TSEQUENCESET */
    return tpointseqset_linear_trajectory((TSequenceSet *) temp, unary_union);
}

/*****************************************************************************
 * Convert a temporal point into a PostGIS geometry/geography where the M
 * coordinates are
 * - either given in the second parameter
 * - or encode the timestamps of the temporal point in Unix epoch
 *
 * Notice that the original subtype is lost in the translation since when
 * converting back and forth a temporal point and a geometry/geography,
 * the minimal subtype is used. Therefore,
 * - an instantaneous sequence converted back and forth will result into an
 *   instant
 * - a singleton sequence set converted back and forth will result into a
 *   sequence
 * This does not affect equality since in MobilityDB equality of temporal types
 * does not take into account the subtype but the temporal semantics. However,
 * this may be an issue when the column of a table is restricted to a given
 * temporal subtype using a type modifier or typmod. We refer to the MobilityDB
 * manual for understanding how to restrict columns of tables using typmod.
 *
 * Notice also that the step interpolation is lost in the translation.
 * Therefore, when converting back and forth a temporal sequence (set) with
 * step interpolation to a geometry/geography the result will be a temporal
 * sequence with step interpolation.

 * Notice also that the temporal bounds are lost in the translation.
 * By default, the temporal bounds are set to true when converting back from a
 * geometry/geography to a temporal point.

 * Therefore, the equivalence
 * temp == (temp::geometry/geography)::tgeompoint/tgeogpoint
 * is true ONLY IF all temporal bounds are true and for temporal points with
 * linear interpolation
 *****************************************************************************/

/**
 * @brief Return a geometry/geography point and a measure transformed into a
 * PostGIS point with M coordinates
 */
static LWGEOM *
point_meas_to_lwpoint(Datum point, Datum meas)
{
  GSERIALIZED *gs = DatumGetGserializedP(point);
  int32_t srid = gserialized_get_srid(gs);
  int hasz = FLAGS_GET_Z(gs->gflags);
  int geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  double d = DatumGetFloat8(meas);
  LWPOINT *lwresult;
  if (hasz)
  {
    const POINT3DZ *pt = GSERIALIZED_POINT3DZ_P(gs);
    lwresult = lwpoint_make4d(srid, pt->x, pt->y, pt->z, d);
  }
  else
  {
    const POINT2D *pt = GSERIALIZED_POINT2D_P(gs);
    lwresult = lwpoint_make3dm(srid, pt->x, pt->y, d);
  }
  FLAGS_SET_Z(lwresult->flags, hasz);
  FLAGS_SET_GEODETIC(lwresult->flags, geodetic);
  return (LWGEOM *) lwresult;
}

/**
 * @brief Return the M coordinate that states a timestamp, its Unix time, that
 * is, the number of seconds since '1970-01-01'
 */
double
timestamptz_to_measure(TimestampTz t)
{
  return ((double) t / 1e6) + DELTA_UNIX_POSTGRES_EPOCH;
}

/**
 * @brief Return a geometry/geography with M measure from the temporal
 * point instant and optionally a temporal float (iterator function)
 * @param[in] inst Temporal point
 * @param[in] meas Temporal float @nullable
 * @pre The temporal point and the measure are synchronized
 */
static LWGEOM *
tpointinst_to_geomeas_iter(const TInstant *inst, const TInstant *meas)
{
  Datum m = meas ? tinstant_value_p(meas) :
    Float8GetDatum(timestamptz_to_measure(inst->t));
  return point_meas_to_lwpoint(tinstant_value_p(inst), m);
}

/**
 * @brief Return a geometry/geography with M measure from a temporal point
 * instant and optionally a temporal float
 * @param[in] inst Temporal point
 * @param[in] meas Temporal float @nullable
 * @pre The temporal point and the measure are synchronized
 */
static GSERIALIZED *
tpointinst_to_geomeas(const TInstant *inst, const TInstant *meas)
{
  LWGEOM *lwresult = tpointinst_to_geomeas_iter(inst, meas);
  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwresult);
  return result;
}

/**
 * @brief Return a geometry/geography with M measure from the temporal
 * point discrete sequence and optionally a temporal float
 * @param[in] seq Temporal point
 * @param[in] meas Temporal float @nullable
 * @pre The temporal point and the measure are synchronized
 */
static GSERIALIZED *
tpointseq_disc_to_geomeas(const TSequence *seq, const TSequence *meas)
{
  const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
  const TInstant *m = meas ? TSEQUENCE_INST_N(meas, 0) : NULL;

  /* Instantaneous sequence */
  if (seq->count == 1)
    return tpointinst_to_geomeas(inst, m);

  /* General case */
  int32_t srid = tspatial_srid((Temporal *) seq);
  bool hasz = MEOS_FLAGS_GET_Z(seq->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(seq->flags);
  LWGEOM **points = palloc(sizeof(LWGEOM *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    inst = TSEQUENCE_INST_N(seq, i);
    m = meas ? TSEQUENCE_INST_N(meas, i) : NULL;
    points[i] = tpointinst_to_geomeas_iter(inst, m);
  }
  LWGEOM *lwresult = (LWGEOM *) lwcollection_construct(MULTIPOINTTYPE, srid,
    NULL, (uint32_t) seq->count, points);
  FLAGS_SET_Z(lwresult->flags, hasz);
  FLAGS_SET_GEODETIC(lwresult->flags, geodetic);
  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwresult);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return a geometry/geography with M measure from the temporal
 * point sequence and optionally a temporal float
 * @param[in] seq Temporal point
 * @param[in] meas Temporal float @nullable
 * @pre The temporal point and the measure are synchronized
 * @note The function does not add a point if is equal to the previous one.
 */
static GSERIALIZED *
tpointseq_cont_to_geomeas(const TSequence *seq, const TSequence *meas)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Instantaneous sequence */
  if (seq->count == 1)
    return tpointinst_to_geomeas(TSEQUENCE_INST_N(seq, 0),
      meas ? TSEQUENCE_INST_N(meas, 0) : NULL);

  /* General case */
  int32_t srid = tspatial_srid((Temporal *) seq);
  bool hasz = MEOS_FLAGS_GET_Z(seq->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(seq->flags);
  bool linear = MEOS_FLAGS_LINEAR_INTERP(seq->flags);
  LWGEOM **points = palloc(sizeof(LWPOINT *) * seq->count);
  /* Keep the first point */
  const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
  const TInstant *m = meas ? TSEQUENCE_INST_N(meas, 0) : NULL;
  LWGEOM *value1 = tpointinst_to_geomeas_iter(inst, m);
  points[0] = value1;
  int npoints = 1;
  for (int i = 1; i < seq->count; i++)
  {
    inst = TSEQUENCE_INST_N(seq, i);
    m = meas ? TSEQUENCE_INST_N(meas, i) : NULL;
    LWGEOM *value2 = tpointinst_to_geomeas_iter(inst, m);
    /* Do not add a point if it is equal to the previous one */
    if (lwpoint_same((LWPOINT *) value1, (LWPOINT *) value2) != LW_TRUE)
    {
      points[npoints++] = value2;
      value1 = value2;
    }
    else
      lwgeom_free(value2);
  }
  LWGEOM *lwresult;
  if (npoints == 1)
  {
    lwresult = points[0];
    pfree(points);
  }
  else
  {
    if (linear)
    {
      lwresult = (LWGEOM *) lwline_from_lwgeom_array(srid, (uint32_t) npoints,
        points);
      for (int i = 0; i < npoints; i++)
        lwgeom_free(points[i]);
      pfree(points);
    }
    else
    {
      lwresult = (LWGEOM *) lwcollection_construct(MULTIPOINTTYPE, srid, NULL,
        (uint32_t) npoints, points);
    }
  }
  FLAGS_SET_Z(lwresult->flags, hasz);
  FLAGS_SET_GEODETIC(lwresult->flags, geodetic);
  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwresult);
  return result;
}

/**
 * @brief Return a geometry/geography with M measure from a temporal
 * point sequence set and optionally a temporal float
 * @param[in] ss Temporal point
 * @param[in] meas Temporal float @nullable
 * @pre The temporal point and the measure are synchronized
 */
static GSERIALIZED *
tpointseqset_to_geomeas(const TSequenceSet *ss, const TSequenceSet *meas)
{
  const TSequence *seq1, *seq2;

  /* Singleton sequence set */
  if (ss->count == 1)
  {
    seq1 = TSEQUENCESET_SEQ_N(ss, 0);
    seq2 = (meas) ? TSEQUENCESET_SEQ_N(meas, 0) : NULL;
    return tpointseq_cont_to_geomeas(seq1, seq2);
  }

  int32_t srid = tspatial_srid((Temporal *) ss);
  bool hasz = MEOS_FLAGS_GET_Z(ss->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(ss->flags);
  bool linear = MEOS_FLAGS_LINEAR_INTERP(ss->flags);
  LWGEOM **points = palloc(sizeof(LWGEOM *) * ss->totalcount);
  LWGEOM **lines = palloc(sizeof(LWGEOM *) * ss->count);
  int npoints = 0, nlines = 0;
  /* Iterate as in #tpointseq_to_geomeas accumulating the results */
  for (int i = 0; i < ss->count; i++)
  {
    seq1 = TSEQUENCESET_SEQ_N(ss, i);
    seq2 = (meas) ? TSEQUENCESET_SEQ_N(meas, i) : NULL;
    /* Keep the first point */
    const TInstant *inst = TSEQUENCE_INST_N(seq1, 0);
    const TInstant *m = seq2 ? TSEQUENCE_INST_N(seq2, 0) : NULL;
    LWGEOM *value1 = tpointinst_to_geomeas_iter(inst, m);
    /* npoints is the current number of points so far, k is the number of
     * additional points from the current sequence */
    points[npoints] = value1;
    int k = 1;
    for (int j = 1; j < seq1->count; j++)
    {
      inst = TSEQUENCE_INST_N(seq1, j);
      m = meas ? TSEQUENCE_INST_N(seq2, j) : NULL;
      LWGEOM *value2 = tpointinst_to_geomeas_iter(inst, m);
      /* Do not add a point if it is equal to the previous one */
      if (lwpoint_same((LWPOINT *) value1, (LWPOINT *) value2) != LW_TRUE)
      {
        points[npoints + k++] = value2;
        value1 = value2;
      }
      else
        lwgeom_free(value2);
    }
    if (linear && k > 1)
    {
      lines[nlines] = (LWGEOM *) lwline_from_lwgeom_array(srid, (uint32_t) k,
        &points[npoints]);
      FLAGS_SET_Z(lines[nlines]->flags, hasz);
      FLAGS_SET_GEODETIC(lines[nlines]->flags, geodetic);
      nlines++;
      for (int j = 0; j < k; j++)
        lwgeom_free(points[npoints + j]);
    }
    else
      npoints += k;
  }
  LWGEOM *lwresult = lwcoll_from_points_lines(points, lines, npoints, nlines);
  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwresult); pfree(points); pfree(lines);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return a geometry/geography with M measure from a temporal point
 * sequence and optionally a temporal float
 * @param[in] seq Temporal point
 * @param[in] meas Temporal float @nullable
 * @return The result is a (Multi)Point when there are only instantaneous
 * sequences or a (Multi)linestring when each composing linestring corresponds
 * to a segment of a sequence of the temporal point
 */
static GSERIALIZED *
tpointseq_cont_to_geomeas_segm(const TSequence *seq, const TSequence *meas)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Instantaneous sequence */
  if (seq->count == 1)
    /* Result is a point */
    return tpointinst_to_geomeas(TSEQUENCE_INST_N(seq, 0),
      meas ? TSEQUENCE_INST_N(meas, 0) : NULL);

  /* General case */
  int32_t srid = tspatial_srid((Temporal *) seq);
  bool hasz = MEOS_FLAGS_GET_Z(seq->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(seq->flags);
  const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
  const TInstant *m = meas ? TSEQUENCE_INST_N(meas, 0) : NULL;
  LWGEOM **lines = palloc(sizeof(LWGEOM *) * (seq->count - 1));
  LWGEOM *points[2];
  points[0] = tpointinst_to_geomeas_iter(inst, m);
  for (int i = 0; i < seq->count - 1; i++)
  {
    inst = TSEQUENCE_INST_N(seq, i + 1);
    m = meas ? TSEQUENCE_INST_N(meas, i + 1) : NULL;
    points[1] = tpointinst_to_geomeas_iter(inst, m);
    lines[i] = (LWGEOM *) lwline_from_lwgeom_array(srid, 2, points);
    FLAGS_SET_Z(lines[i]->flags, hasz);
    FLAGS_SET_GEODETIC(lines[i]->flags, geodetic);
    lwgeom_free(points[0]);
    points[0] = points[1];
  }
  lwgeom_free(points[0]);
  LWGEOM *lwresult;
  if (seq->count == 2)
  {
    /* Result is a linestring */
    lwresult = lines[0];
    pfree(lines);
  }
  else
  {
    /* Result is a multilinestring */
    lwresult = (LWGEOM *) lwcollection_construct(MULTILINETYPE, srid, NULL,
      (uint32_t) seq->count - 1, lines);
    FLAGS_SET_Z(lwresult->flags, hasz);
    FLAGS_SET_GEODETIC(lwresult->flags, geodetic);
  }
  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwresult);
  return result;
}

/**
 * @brief Return a geometry/geography with M measure from a temporal
 * point sequence set and optionally a temporal float
 * @return The result is a (Multi)Point when there are only
 * instantaneous sequences or a (Multi)linestring when each composing
 * linestring corresponds to a segment of a sequence of the temporal point
 * @param[in] ss Temporal point
 * @param[in] meas Temporal float @nullable
 */
static GSERIALIZED *
tpointseqset_to_geomeas_segm(const TSequenceSet *ss, const TSequenceSet *meas)
{
  const TSequence *seq1, *seq2;

  /* Singleton sequence set */
  if (ss->count == 1)
  {
    seq1 = TSEQUENCESET_SEQ_N(ss, 0);
    seq2 = (meas) ? TSEQUENCESET_SEQ_N(meas, 0) : NULL;
    return tpointseq_cont_to_geomeas_segm(seq1, seq2);
  }

  int32_t srid = tspatial_srid((Temporal *) ss);
  bool hasz = MEOS_FLAGS_GET_Z(ss->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(ss->flags);
  LWGEOM **points = palloc(sizeof(LWGEOM *) * ss->totalcount);
  LWGEOM **lines = palloc(sizeof(LWGEOM *) * ss->totalcount);
  int npoints = 0, nlines = 0;
  /* Iterate as in #tpointseq_to_geomeas_segm accumulating the results */
  for (int i = 0; i < ss->count; i++)
  {
    seq1 = TSEQUENCESET_SEQ_N(ss, i);
    seq2 = (meas) ? TSEQUENCESET_SEQ_N(meas, i) : NULL;
    /* Keep the first point */
    const TInstant *inst = TSEQUENCE_INST_N(seq1, 0);
    const TInstant *m = seq2 ? TSEQUENCE_INST_N(seq2, 0) : NULL;
    /* npoints is the current number of points so far, k is the number of
     * additional points from the current sequence */
    points[npoints] = tpointinst_to_geomeas_iter(inst, m);
    if (seq1->count == 1)
    {
      /* Add a point for the current sequence */
      npoints++;
      continue;
    }
    /* Add lines for each segment of the current sequence */
    for (int j = 1; j < seq1->count; j++)
    {
      inst = TSEQUENCE_INST_N(seq1, j);
      m = meas ? TSEQUENCE_INST_N(seq2, j) : NULL;
      points[npoints + 1] = tpointinst_to_geomeas_iter(inst, m);
      lines[nlines] = (LWGEOM *) lwline_from_lwgeom_array(srid, 2,
        &points[npoints]);
      FLAGS_SET_Z(lines[nlines]->flags, hasz);
      FLAGS_SET_GEODETIC(lines[nlines]->flags, geodetic);
      nlines++;
      lwgeom_free(points[npoints]);
      points[npoints] = points[npoints + 1];
    }
    lwgeom_free(points[npoints]);
  }
  LWGEOM *lwresult = lwcoll_from_points_lines(points, lines, npoints, nlines);
  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwresult); pfree(points); pfree(lines);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_conversion
 * @brief Return a geometry/geography with M measure from a temporal point and
 * optionally a temporal float
 * @details If a temporal float is given the M coordinates of the result encode
 * the float values. Otherwise, the M coordinates encode the time information
 * of the temporal point in Unix time, that is, the number of seconds since
 * '1970-01-01'
 * @note A float with step interpolation over a point with linear
 * interpolation holds its value while the point moves: the result starts a
 * new component where the float changes
 * @param[in] tpoint Temporal point
 * @param[in] meas Temporal float, NULL for none
 * @param[in] segmentize When true, in the general case the resulting geometry
 * will be a MultiLineString composed of one Linestring per segment of the
 * temporal sequence (set)
 * @param[out] result Resulting geometry array
 * @csqlfn #Tpoint_to_geomeas(), #Tpoint_tfloat_to_geomeas()
 */
bool
tpoint_tfloat_to_geomeas_intl(const Temporal *tpoint, const Temporal *meas,
  bool segmentize, GSERIALIZED **result)
{
  assert(tpoint); assert(tpoint_type(tpoint->temptype)); assert(result);
  assert(! meas || meas->temptype == T_TFLOAT);
  Temporal *sync1, *sync2;
  if (meas)
  {
    /* Return false if the temporal values do not intersect in time */
    if (! synchronize_tpoint_tfloat(tpoint, meas, &sync1, &sync2))
      return false;
  }
  else
  {
    sync1 = (Temporal *) tpoint;
    sync2 = NULL;
  }

  assert(temptype_subtype(sync1->subtype));
  switch (sync1->subtype)
  {
    case TINSTANT:
      *result = tpointinst_to_geomeas((TInstant *) sync1, (TInstant *) sync2);
      break;
    case TSEQUENCE:
    {
      if (MEOS_FLAGS_DISCRETE_INTERP(sync1->flags))
        *result = tpointseq_disc_to_geomeas((TSequence *) sync1,
          (TSequence *) sync2);
      else
        *result = segmentize ?
          tpointseq_cont_to_geomeas_segm(
            (TSequence *) sync1, (TSequence *) sync2) :
          tpointseq_cont_to_geomeas(
            (TSequence *) sync1, (TSequence *) sync2);
      break;
    }
    default: /* TSEQUENCESET */
      *result = segmentize ?
        tpointseqset_to_geomeas_segm(
          (TSequenceSet *) sync1, (TSequenceSet *) sync2) :
        tpointseqset_to_geomeas(
          (TSequenceSet *) sync1, (TSequenceSet *) sync2);
  }
  if (meas)
  {
    pfree(sync1); pfree(sync2);
  }
  return true;
}

/**
 * @ingroup meos_geo_conversion
 * @brief Return a geometry/geography with M measure from a temporal point,
 * the M coordinates encoding its time in Unix time, that is, the number of
 * seconds since '1970-01-01'
 * @param[in] tpoint Temporal point
 * @param[in] segmentize When true, in the general case the resulting geometry
 * will be a MultiLineString composed of one Linestring per segment of the
 * temporal sequence (set)
 * @csqlfn #Tpoint_to_geomeas()
 */
GSERIALIZED *
tpoint_to_geomeas(const Temporal *tpoint, bool segmentize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(tpoint, NULL);
  GSERIALIZED *result;
  tpoint_tfloat_to_geomeas_intl(tpoint, NULL, segmentize, &result);
  return result;
}

/**
 * @ingroup meos_geo_conversion
 * @brief Return a geometry/geography with M measure from a temporal point and
 * a temporal float
 * @details The M coordinates of the result encode the float values, as
 * #tpoint_to_geomeas encodes the time of the point
 * @param[in] tpoint Temporal point
 * @param[in] meas Temporal float
 * @param[in] segmentize When true, in the general case the resulting geometry
 * will be a MultiLineString composed of one Linestring per segment of the
 * temporal sequence (set)
 * @param[out] result Resulting geometry array
 * @return False when the two values do not intersect in time
 * @csqlfn #Tpoint_tfloat_to_geomeas()
 */
bool
tpoint_tfloat_to_geomeas(const Temporal *tpoint, const Temporal *meas,
  bool segmentize, GSERIALIZED **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(tpoint, false); VALIDATE_TFLOAT(meas, false);
  VALIDATE_NOT_NULL(result, false);
  return tpoint_tfloat_to_geomeas_intl(tpoint, meas, segmentize, result);
}

/*****************************************************************************
 * Convert trajectory geometry/geography where the M coordinates encode the
 * timestamps in Unix epoch into a temporal point.
 *****************************************************************************/

/**
 * @brief Return a geometry/geography where the M coordinates encode the
 * timestamps in Unix epoch transformed into a temporal point instant
 */
static TInstant *
geomeas_tpointinst_iter(LWPOINT *lwpoint)
{
  bool hasz = (bool) FLAGS_GET_Z(lwpoint->flags);
  bool geodetic = (bool) FLAGS_GET_GEODETIC(lwpoint->flags);
  LWPOINT *lwpoint1;
  TimestampTz t;
  if (hasz)
  {
    POINT4D point = getPoint4d(lwpoint->point, 0);
    t = (TimestampTz) ((point.m - DELTA_UNIX_POSTGRES_EPOCH) * 1e6);
    lwpoint1 = lwpoint_make3dz(lwpoint->srid, point.x, point.y, point.z);
  }
  else
  {
    POINT3DM point = getPoint3dm(lwpoint->point, 0);
    t = (TimestampTz) ((point.m - DELTA_UNIX_POSTGRES_EPOCH) * 1e6);
    lwpoint1 = lwpoint_make2d(lwpoint->srid, point.x, point.y);
  }
  FLAGS_SET_Z(lwpoint1->flags, hasz);
  FLAGS_SET_GEODETIC(lwpoint1->flags, geodetic);
  GSERIALIZED *gs = geo_serialize((LWGEOM *) lwpoint1);
  lwpoint_free(lwpoint1);
  return tinstant_make_free(PointerGetDatum(gs),
    geodetic ? T_TGEOGPOINT : T_TGEOMPOINT, t);
}

/**
 * @brief Return a temporal point instant transformed from a PostGIS trajectory
 * geometry/geography
 * @details The M coordinates of the geometry/geography encode the timestamps
 * in Unix epoch.
 */
static TInstant *
geomeas_tpointinst(const LWGEOM *geom)
{
  /* Geometry is a POINT */
  return geomeas_tpointinst_iter((LWPOINT *) geom);
}

/**
 * @brief Ensure that a PostGIS trajectory has increasing timestamps
 * @note The verification is made in this function since calling the PostGIS
 * function lwgeom_is_trajectory causes discrepancies with regression tests
 * due to the error message that varies across PostGIS versions.
 */
pg_nodiscard static bool
ensure_valid_trajectory(const LWGEOM *geom, bool hasz, bool discrete)
{
  assert(geom->type != MULTIPOINTTYPE || geom->type != MULTILINETYPE);
  LWCOLLECTION *coll = NULL;
  LWLINE *line = NULL;
  uint32_t npoints;
  if (discrete)
  {
    coll = lwgeom_as_lwcollection(geom);
    npoints = coll->ngeoms;
  }
  else
  {
    line = lwgeom_as_lwline(geom);
    npoints = line->points->npoints;
  }
  double m1 = -1 * DBL_MAX, m2;
  for (uint32_t i = 0; i < npoints; i++)
  {
    const POINTARRAY *pa = discrete ?
      ((LWPOINT *) coll->geoms[i])->point : line->points;
    uint32_t where = discrete ? 0 : i;
    if (hasz)
    {
      POINT4D point = getPoint4d(pa, where);
      m2 = point.m;
    }
    else
    {
      POINT3DM point = getPoint3dm(pa, where);
      m2 = point.m;
    }
    if (m1 >= m2)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Trajectory must be valid");
      return false;
    }
    m1 = m2;
  }
  return true;
}

/**
 * @brief Return a temporal point discrete sequence from a PostGIS trajectory
 * geometry/geography
 * @details The M coordinates of the trajectory encode the timestamps
 * transformed into Unix epoch.
 */
static TSequence *
geomeas_tpointseq_disc(const LWGEOM *geom, bool hasz)
{
  /* Verify that the trajectory is valid */
  if (! ensure_valid_trajectory(geom, hasz, true))
    return NULL;

  /* Geometry is a MULTIPOINT */
  LWCOLLECTION *coll = lwgeom_as_lwcollection(geom);
  uint32_t npoints = coll->ngeoms;
  TInstant **instants = palloc(sizeof(TInstant *) * npoints);
  for (uint32_t i = 0; i < npoints; i++)
    instants[i] = geomeas_tpointinst_iter((LWPOINT *) coll->geoms[i]);
  return tsequence_make_free(instants, npoints, true, true, DISCRETE,
    NORMALIZE);
}

/**
 * @brief Return a PostGIS trajectory transformed into a temporal point sequence
 * @details The trajectory is a geometry/geography where the M coordinates
 * encode the timestamps in Unix epoch.
 * @note Notice that it is not possible to encode step interpolation in
 * PostGIS and thus sequences obtained will be either discrete or linear.
 */
static TSequence *
geomeas_tpointseq_linear(const LWGEOM *geom, bool hasz, bool geodetic)
{
  /* Verify that the trajectory is valid */
  if (! ensure_valid_trajectory(geom, hasz, false))
    return NULL;
  /* Geometry is a LINESTRING */
  LWLINE *lwline = lwgeom_as_lwline(geom);
  uint32_t npoints = lwline->points->npoints;
  TInstant **instants = palloc(sizeof(TInstant *) * npoints);
  for (uint32_t i = 0; i < npoints; i++)
  {
    /* Return freshly allocated LWPOINT */
    LWPOINT *lwpoint = lwline_get_lwpoint(lwline, i);
    /* Function lwline_get_lwpoint lose the geodetic flag if any */
    FLAGS_SET_Z(lwpoint->flags, hasz);
    FLAGS_SET_GEODETIC(lwpoint->flags, geodetic);
    instants[i] = geomeas_tpointinst_iter(lwpoint);
    lwpoint_free(lwpoint);
  }
  /* The resulting sequence assumes linear interpolation */
  return tsequence_make_free(instants, npoints, true, true, LINEAR, NORMALIZE);
}

/**
 * @brief Return a temporal point sequence set from a PostGIS trajectory
 * geometry/geography whose M coordinates encode the timestamps
 * @details The M coordinates encode the timestamps in Unix epoch.
 * @note With respect to functions #geomeas_tpointseq_disc and
 * #geomeas_tpointseq_linear, there is no validation of the trajectory since
 * it is more elaborated to be done. Nevertheless, erroneous geometries where
 * the timestamps are not increasing will be detected by the constructor of
 * the sequence set.
 */
static TSequenceSet *
geomeas_tpointseqset(const LWGEOM *geom, bool hasz, bool geodetic)
{
  /* Geometry is a MULTILINESTRING or a COLLECTION composed of (MULTI)POINT and
   * (MULTI)LINESTRING */
  LWCOLLECTION *coll = lwgeom_as_lwcollection(geom);
  int ngeoms = coll->ngeoms;
  int totalgeoms = 0;
  for (int i = 0; i < ngeoms; i++)
  {
    LWGEOM *geom1 = coll->geoms[i];
    if (geom1->type != POINTTYPE && geom1->type != MULTIPOINTTYPE &&
        geom1->type != LINETYPE && geom1->type != MULTILINETYPE)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Component geometry/geography must be of type (Multi)Point(Z)M or (Multi)Linestring(Z)M");
      return NULL;
    }
    if (geom1->type == POINTTYPE || geom1->type == LINETYPE)
      totalgeoms++;
    else /* geom1->type == MULTIPOINTTYPE || geom1->type == MULTILINETYPE */
      totalgeoms += lwgeom_as_lwcollection(geom1)->ngeoms;
  }

  TSequence **sequences = palloc(sizeof(TSequence *) * totalgeoms);
  int nseqs = 0;
  for (int i = 0; i < ngeoms; i++)
  {
    LWGEOM *geom1 = coll->geoms[i];
    if (geom1->type == POINTTYPE)
    {
      TInstant *inst1 = geomeas_tpointinst(geom1);
      /* The resulting sequence assumes linear interpolation */
      sequences[nseqs++] = tinstant_to_tsequence_free(inst1, LINEAR);
    }
    else if (geom1->type == LINETYPE)
      sequences[nseqs++] = geomeas_tpointseq_linear(geom1, hasz, geodetic);
    else /* geom1->type == MULTIPOINTTYPE || geom1->type == MULTILINETYPE */
    {
      LWCOLLECTION *coll1 = lwgeom_as_lwcollection(geom1);
      int ngeoms1 = coll1->ngeoms;
      for (int j = 0; j < ngeoms1; j++)
      {
        const LWGEOM *geom2 = coll1->geoms[j];
        if (geom2->type == POINTTYPE)
        {
          TInstant *inst2 = geomeas_tpointinst(geom2);
          /* The resulting sequence assumes linear interpolation */
          sequences[nseqs++] = tinstant_to_tsequence_free(inst2, LINEAR);
        }
        else /* geom2->type == LINETYPE */
          sequences[nseqs++] = geomeas_tpointseq_linear(geom2, hasz, geodetic);
      }
    }
  }
  /* It is necessary to sort the sequences */
  tseqarr_sort(sequences, nseqs);
  /* The resulting sequence set assumes linear interpolation */
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE_NO);
}

/**
 * @ingroup meos_geo_conversion
 * @brief Return a geometry/geography with M measure encoding timestamps
 * transformed to a temporal point
 * @param[in] gs Geometry
 * @csqlfn #Geomeas_to_tpoint()
 */
Temporal *
geomeas_to_tpoint(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_empty(gs) || ! ensure_has_M_geo(gs))
    return NULL;

  bool hasz = (bool) FLAGS_GET_Z(gs->gflags);
  bool geodetic = (bool) FLAGS_GET_GEODETIC(gs->gflags);
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  Temporal *result = NULL;
  if (geom->type == POINTTYPE)
    result = (Temporal *) geomeas_tpointinst(geom);
  else if (geom->type == MULTIPOINTTYPE)
    result = (Temporal *) geomeas_tpointseq_disc(geom, hasz);
  else if (geom->type == LINETYPE)
    result = (Temporal *) geomeas_tpointseq_linear(geom, hasz, geodetic);
  else if (geom->type == MULTILINETYPE || geom->type == COLLECTIONTYPE)
    result = (Temporal *) geomeas_tpointseqset(geom, hasz, geodetic);
  else
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "Invalid geometry type for trajectory");
  lwgeom_free(geom);
  return result;
}

/*****************************************************************************
 * Mapbox Vector Tile functions for temporal points.
 *****************************************************************************/

/**
 * @brief Return a temporal point with consecutive equal points removed
 * @note The equality test is done only on the X and Y dimensions
 */
static TSequence *
tpointseq_remove_repeated_points(const TSequence *seq, double tolerance,
  int min_points)
{
  /* No-op on short inputs */
  if (seq->count <= min_points)
    return tsequence_copy(seq);

  double tolsq = tolerance * tolerance;
  double dsq = FLT_MAX;

  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  instants[0] = (TInstant *) TSEQUENCE_INST_N(seq, 0);
  const POINT2D *last = tpointinst_point2d(instants[0]);
  int npoints = 1;
  for (int i = 1; i < seq->count; i++)
  {
    bool last_point = (i == seq->count - 1);
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    const POINT2D *pt = tpointinst_point2d(inst);

    /* Don't drop points if we are running short of points */
    if (seq->count - i > min_points - npoints)
    {
      if (tolerance > 0.0)
      {
        /* Only drop points that are within our tolerance */
        dsq = distance2d_sqr_pt_pt(last, pt);
        /* Allow any point but the last one to be dropped */
        if (! last_point && dsq <= tolsq)
          continue;
      }
      else
      {
        /* At tolerance zero, only skip exact dupes */
        if (FP_EQUALS(pt->x, last->x) && FP_EQUALS(pt->y, last->y))
          continue;
      }

      /* Got to last point, and it's not very different from
       * the point that preceded it. We want to keep the last
       * point, not the second-to-last one, so we pull our write
       * index back one value */
      if (last_point && npoints > 1 && tolerance > 0.0 && dsq <= tolsq)
      {
        npoints--;
      }
    }

    /* Save the point */
    instants[npoints++] = (TInstant *) inst;
    last = pt;
  }
  /* Construct the result */
  TSequence *result = tsequence_make(instants, npoints, seq->period.lower_inc,
    seq->period.upper_inc, MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE);
  pfree(instants);
  return result;
}

/**
 * @brief Return a temporal point with consecutive equal points removed
 * @note The equality test is done only on the X and Y dimensions
 */
static TSequenceSet *
tpointseqset_remove_repeated_points(const TSequenceSet *ss, double tolerance,
  int min_points)
{
  /* Singleton sequence set */
  if (ss->count == 1)
  {
    TSequence *seq1 = tpointseq_remove_repeated_points(
      TSEQUENCESET_SEQ_N(ss, 0), tolerance, min_points);
    return tsequence_to_tsequenceset_free(seq1);
  }

  /* No-op on short inputs */
  if (ss->totalcount <= min_points)
    return tsequenceset_copy(ss);

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int npoints = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    /* Don't drop sequences if we are running short of points */
    if (ss->totalcount - npoints > min_points)
    {
      /* Minimum number of points set to 2 */
      sequences[i] = tpointseq_remove_repeated_points(seq, tolerance, 2);
      npoints += sequences[i]->count;
    }
    else
    {
      /* Save the sequence */
      sequences[i] = tsequence_copy(seq);
    }
  }
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @brief Return a temporal point with consecutive equal points removed
 * @note The equality test is done only on the X and Y dimensions
 */
static Temporal *
tpoint_remove_repeated_points(const Temporal *temp, double tolerance,
  int min_points)
{
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tinstant_copy((TInstant *) temp);
    case TSEQUENCE:
      return (Temporal *) tpointseq_remove_repeated_points(
        (TSequence *) temp, tolerance, min_points);
    default: /* TSEQUENCESET */
      return (Temporal *) tpointseqset_remove_repeated_points(
        (TSequenceSet *) temp, tolerance, min_points);
  }
}

/*****************************************************************************
 * Grid functions
 *****************************************************************************/

/**
 * @brief Return in the last argument a temporal point snapped to a grid
 * specification
 */
static void
point_grid(Datum value, bool hasz, const gridspec *grid, POINT4D *p)
{
  /* Read and round point */
  datum_point4d(value, p);
  if (grid->xsize > 0)
    p->x = rint((p->x - grid->ipx) / grid->xsize) * grid->xsize + grid->ipx;
  if (grid->ysize > 0)
    p->y = rint((p->y - grid->ipy) / grid->ysize) * grid->ysize + grid->ipy;
  if (hasz && grid->zsize > 0)
    p->z = rint((p->z - grid->ipz) / grid->zsize) * grid->zsize + grid->ipz;
  return;
}

/**
 * @brief Return a temporal point instant snapped to a grid specification
 */
static TInstant *
tpointinst_grid(const TInstant *inst, const gridspec *grid)
{
  bool hasz = MEOS_FLAGS_GET_Z(inst->flags);
  if (grid->xsize == 0 && grid->ysize == 0 && (hasz ? grid->zsize == 0 : 1))
    return tinstant_copy(inst);

  int32_t srid = tspatialinst_srid(inst);
  POINT4D p;
  point_grid(tinstant_value_p(inst), hasz, grid, &p);
  /* Write rounded values into the next instant */
  LWPOINT *lwpoint = hasz ?
    lwpoint_make3dz(srid, p.x, p.y, p.z) : lwpoint_make2d(srid, p.x, p.y);
  GSERIALIZED *gs = geo_serialize((LWGEOM *) lwpoint);
  lwpoint_free(lwpoint);
  /* Construct the result */
  return tinstant_make_free(PointerGetDatum(gs), T_TGEOMPOINT, inst->t);
}

/**
 * @brief Return true if two temporal instants snapped to a grid are at the same
 * position of a tile, which has no Z dimension
 */
static bool
tpointinst_grid_eq(const TInstant *inst1, const TInstant *inst2)
{
  return point_eq((const double *) tpointinst_point2d(inst1),
    (const double *) tpointinst_point2d(inst2), 2);
}

/**
 * @brief Return the instantaneous sequence of a temporal point sequence whose
 * instants all snap to one point, or NULL if its period holds no microsecond
 * @details Its time is the first microsecond the period of the sequence holds
 * @param[in] inst First instant snapped to the grid
 * @param[in] seq Temporal point sequence
 */
static TSequence *
tpointseq_grid_point(const TInstant *inst, const TSequence *seq)
{
  TimestampTz t;
  if (! tstz_bounds_whole_us(inst->t, TSEQUENCE_INST_N(seq, seq->count - 1)->t,
      seq->period.lower_inc, seq->period.upper_inc, &t, NULL))
    return NULL;
  return tinstant_to_tsequence_free(
    tinstant_make(tinstant_value_p(inst), T_TGEOMPOINT, t),
    MEOS_FLAGS_GET_INTERP(seq->flags));
}

/**
 * @brief Return a temporal point sequence snapped to a grid specification, or
 * NULL if its instants all snap to one point and its period holds no
 * microsecond
 * @details An instant snapped to the point of the instant kept before it is
 * dropped. The sequence is at that point from the instant kept, so it includes
 * its end when its last instant is dropped.
 */
static TSequence *
tpointseq_grid(const TSequence *seq, const gridspec *grid)
{
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int ninsts = 0;
  bool upper_inc = true;
  for (int i = 0; i < seq->count; i++)
  {
    TInstant *inst = tpointinst_grid(TSEQUENCE_INST_N(seq, i), grid);
    if (ninsts > 0 && tpointinst_grid_eq(instants[ninsts - 1], inst))
    {
      pfree(inst);
      continue;
    }
    instants[ninsts++] = inst;
    if (i == seq->count - 1)
      upper_inc = seq->period.upper_inc;
  }

  /* Construct the result */
  if (ninsts > 1)
    return tsequence_make_free(instants, ninsts, seq->period.lower_inc,
      upper_inc, MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE);
  TSequence *result = tpointseq_grid_point(instants[0], seq);
  pfree_array((void **) instants, ninsts);
  return result;
}

/**
 * @brief Return the seconds from the Unix epoch of a timestamp
 * @details Rounds towards negative infinity the microseconds from the Unix
 * epoch #timestamptz_to_unix_us gives, so that the sub-second remainder of a
 * timestamp before the Unix epoch is dropped the same way as that of one after
 * it, keeping the mapping monotonic
 */
static int64
timestamptz_unix_seconds(TimestampTz t)
{
  int64 us = timestamptz_to_unix_us(t);
  int64 s = us / USECS_PER_SEC;
  if (us % USECS_PER_SEC != 0 && us < 0)
    s -= 1;
  return s;
}

/**
 * @brief Return a temporal point with linear interpolation snapped to a grid
 * specification, a stop separating two sequences
 * @details A vector tile cannot repeat a vertex, so the consecutive instants
 * snapped to one point, a stop, end a sequence at the first of them and begin
 * the next one at the last. A stop within one second, the unit of the times of
 * a tile, keeps its first instant alone. A stop that starts the sequence leaves
 * its last instant and one that ends it leaves its first instant. A sequence
 * whose instants all snap to one point answers as #tpointseq_grid_point.
 * @param[in] seq Temporal point sequence
 * @param[in] grid Grid specification
 * @param[out] result Array of at most as many sequences as the instants of the
 * sequence
 * @return Number of sequences
 */
static int
tpointseq_grid_stops(const TSequence *seq, const gridspec *grid,
  TSequence **result)
{
  TInstant **snapped = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    snapped[i] = tpointinst_grid(TSEQUENCE_INST_N(seq, i), grid);

  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int ninsts = 0, nseqs = 0;
  bool lower_inc = seq->period.lower_inc, upper_inc = true;
  /* Each iteration takes the instants from first to last snapped to a point */
  for (int first = 0, last; first < seq->count; first = last + 1)
  {
    last = first;
    while (last + 1 < seq->count &&
        tpointinst_grid_eq(snapped[first], snapped[last + 1]))
      last++;
    bool at_start = (first == 0), at_end = (last == seq->count - 1);
    bool stop = timestamptz_unix_seconds(snapped[first]->t) !=
      timestamptz_unix_seconds(snapped[last]->t);
    /* A stop at the start leaves the instant at which the point moves on */
    if (stop && at_start && ! at_end)
    {
      instants[ninsts++] = snapped[last];
      lower_inc = true;
      continue;
    }
    instants[ninsts++] = snapped[first];
    if (! at_end && ! stop)
      continue;
    /* The sequence ends here: at a stop, or with the temporal point */
    if (at_end && first == last)
      upper_inc = seq->period.upper_inc;
    TSequence *piece = (ninsts == 1) ?
      tpointseq_grid_point(instants[0], seq) : tsequence_make(instants, ninsts,
        lower_inc, upper_inc, LINEAR, NORMALIZE);
    if (piece)
      result[nseqs++] = piece;
    ninsts = 0;
    if (! at_end)
    {
      instants[ninsts++] = snapped[last];
      lower_inc = true;
    }
  }
  pfree(instants);
  pfree_array((void **) snapped, seq->count);
  return nseqs;
}

/**
 * @brief Return a temporal point sequence set snapped to a grid specification,
 * or NULL if no sequence is left
 * @details The sequences #tpointseq_grid answers are kept
 */
static TSequenceSet *
tpointseqset_grid(const TSequenceSet *ss, const gridspec *grid)
{
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    TSequence *seq = tpointseq_grid(TSEQUENCESET_SEQ_N(ss, i), grid);
    if (seq)
      sequences[nseqs++] = seq;
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @brief Return a temporal point snapped to a grid specification, or NULL if no
 * instant is left
 * @details Only the X, Y, and possible Z dimensions are gridded, the timestamp
 * is kept unmodified. Two consecutive instants falling on the same grid cell
 * are collapsed into one single instant or, when the stops are kept, separate
 * two sequences as stated in #tpointseq_grid_stops. The subtypes dispatch as in
 * #tpoint_remove_repeated_points.
 * @param[in] temp Temporal point
 * @param[in] grid Grid specification
 * @param[in] stops True when the stops are kept. Only used for linear
 * interpolation, the only one where dropping a repeated point changes the
 * positions between the instants kept.
 */
static Temporal *
tpoint_grid(const Temporal *temp, const gridspec *grid, bool stops)
{
  assert(temptype_subtype(temp->subtype));
  if (stops && MEOS_FLAGS_LINEAR_INTERP(temp->flags))
  {
    int count;
    const TSequence **seqs = temporal_sequences_p(temp, &count);
    int totalcount = 0;
    for (int i = 0; i < count; i++)
      totalcount += seqs[i]->count;
    TSequence **sequences = palloc(sizeof(TSequence *) * totalcount);
    int nseqs = 0;
    for (int i = 0; i < count; i++)
      nseqs += tpointseq_grid_stops(seqs[i], grid, &sequences[nseqs]);
    pfree(seqs);
    if (nseqs == 1)
    {
      Temporal *result = (Temporal *) sequences[0];
      pfree(sequences);
      return result;
    }
    return (Temporal *) tsequenceset_make_free(sequences, nseqs, NORMALIZE);
  }
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tpointinst_grid((TInstant *) temp, grid);
    case TSEQUENCE:
      return (Temporal *) tpointseq_grid((TSequence *) temp, grid);
    default: /* TSEQUENCESET */
      return (Temporal *) tpointseqset_grid((TSequenceSet *) temp, grid);
  }
}

/*****************************************************************************/

/**
 * @brief Return a temporal point transformed into vector tile coordinate
 * space
 * @param[in] tpoint Temporal point
 * @param[in] box Geometric bounds of the tile contents without buffer
 * @param[in] extent Tile extent in tile coordinate space
 * @param[in] buffer Buffer distance in tile coordinate space
 * @param[in] clip_geom True if temporal point should be clipped
 * @param[in] syncdist True when the point is simplified in step with time, so
 * its position at every time and its stops are kept to the resolution of the
 * tile, false when it is simplified by the shape of its path alone
 */
static Temporal *
tpoint_mvt(const Temporal *tpoint, const STBox *box, uint32_t extent,
  uint32_t buffer, bool clip_geom, bool syncdist)
{
  /* The tile coordinate space is integer, as in PostGIS ST_AsMVTGeom */
  gridspec grid;
  memset(&grid, 0, sizeof(gridspec));
  grid.xsize = grid.ysize = 1;
  double width = box->xmax - box->xmin;
  double height = box->ymax - box->ymin;
  double resx, resy, res, fx, fy;

  resx = width / extent;
  resy = height / extent;
  res = (resx < resy ? resx : resy) / 2;
  fx = extent / width;
  fy = -(extent / height);

  /* Remove all non-essential points (under the output resolution). Without
   * linear interpolation the snapping below removes them, which keeps the time
   * at which the point reaches a position. With the synchronized distance the
   * simplification alone removes them, which keeps the stops */
  Temporal *tpoint1 = MEOS_FLAGS_LINEAR_INTERP(tpoint->flags) && ! syncdist ?
    tpoint_remove_repeated_points(tpoint, res, 2) : temporal_copy(tpoint);
  Temporal *tpoint2 = temporal_douglas_peucker_simplify(tpoint1, res,
    syncdist);
  pfree(tpoint1);

  /* Transform into tile coordinate space */
  Temporal *tpoint3 = tgeo_affine(tpoint2, fx, 0, 0, 0, fy, 0, 0, 0, 1,
    -box->xmin * fx, -box->ymax * fy, 0);
  pfree(tpoint2);

  /* Snap to integer precision, removing consecutive duplicate points */
  Temporal *tpoint4 = tpoint_grid(tpoint3, &grid, syncdist);
  pfree(tpoint3);
  if (! clip_geom || ! tpoint4)
    return tpoint4;

  /* Clip temporal point taking into account the buffer, keeping a point on
   * the border as PostGIS ST_AsMVTGeom does */
  double max = (double) extent + (double) buffer;
  double min = -(double) buffer;
  int32_t srid = tspatial_srid(tpoint);
  STBox clip_box;
  stbox_set(true, false, false, srid, min, max, min, max, 0, 0, NULL,
    &clip_box);
  Temporal *tpoint5 = tgeo_restrict_stbox(tpoint4, &clip_box, BORDER_INC,
    REST_AT);
  pfree(tpoint4);
  if (tpoint5 == NULL)
    return NULL;
  /* We need to grid again the result of the clipping */
  Temporal *result = tpoint_grid(tpoint5, &grid, syncdist);
  pfree(tpoint5);
  return result;
}

/*****************************************************************************
 * Decouple the points and the timestamps of a temporal point.
 * With respect to the trajectory functions, e.g., #tpoint_trajectory,
 * the resulting geometry is not optimized in order to maintain the
 * composing points of the geometry and the associated timestamps synchronized
 *****************************************************************************/

/**
 * @brief Decouple the points and the timestamptz values of a temporal point
 * instant
 * @param[in] inst Temporal point
 * @param[out] timesarr Array of timestamps encoded in Unix epoch
 * @param[out] count Number of elements in the output array
 * @note The function does not remove consecutive points/instants that are equal
 * @note The timestamps are returned in Unix epoch
 */
static GSERIALIZED *
tpointinst_decouple(const TInstant *inst, int64 **timesarr, int *count)
{
  int64 *times = palloc(sizeof(int64));
  times[0] = timestamptz_unix_seconds(inst->t);
  *timesarr = times;
  *count = 1;
  return DatumGetGserializedP(tinstant_value(inst));
}

/**
 * @brief Decouple the points and the timestamptz values of a temporal point
 * sequence (iterator function)
 * @param[in] seq Temporal point
 * @param[out] times Array of timestamps
 * @note The function does not remove consecutive points/instants that are equal
 * @note The timestamps are returned in Unix epoch
 */
static LWGEOM *
tpointseq_decouple_iter(const TSequence *seq, int64 *times)
{
  assert(seq); assert(times);
  /* General case */
  LWGEOM **points = palloc(sizeof(LWGEOM *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    const GSERIALIZED *gs = DatumGetGserializedP(tinstant_value_p(inst));
    points[i] = lwgeom_from_gserialized(gs);
    times[i] = timestamptz_unix_seconds(inst->t);
  }
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  LWGEOM *result = lwpointarr_make_trajectory(points, seq->count, interp);
  if (interp == LINEAR)
  {
    for (int i = 0; i < seq->count; i++)
      lwpoint_free((LWPOINT *) points[i]);
    pfree(points);
  }
  return result;
}

/**
 * @brief Decouple the points and the timestamptz values of a temporal point
 * sequence
 * @param[in] seq Temporal point
 * @param[out] timesarr Array of timestamps encoded in Unix epoch
 * @param[out] count Number of elements in the output array
 * @note The function does not remove consecutive points/instants that are equal
 * @note The timestamps are returned in Unix epoch
 */
static GSERIALIZED *
tpointseq_decouple(const TSequence *seq, int64 **timesarr, int *count)
{
  assert(seq); assert(timesarr); assert(count);
  int64 *times = palloc(sizeof(int64) * seq->count);
  LWGEOM *geom = tpointseq_decouple_iter(seq, times);
  GSERIALIZED *result = geo_serialize(geom);
  *timesarr = times;
  *count = seq->count;
  lwgeom_free(geom);
  return result;
}

/**
 * @brief Decouple the points and the timestamptz values of a temporal point
 * sequence set
 * @details A vector tile cannot encode a geometry collection. As PostGIS
 * `ST_AsMVTGeom` keeps the components of the highest dimension of a
 * collection (`lwgeom_to_basic_type` in its `mvt.c`), the result is a line
 * or a multiline composed of the sequences with more than one instant, each
 * one decoupled by #tpointseq_decouple_iter, when the interpolation is linear
 * and there is such a sequence, and a multipoint composed of every instant
 * otherwise
 * @param[in] ss Temporal point
 * @param[out] timesarr Array of timestamps encoded in Unix epoch
 * @param[out] count Number of elements in the output array
 * @note The function does not remove consecutive points/instants that are equal
 * @note The timestamps are returned in Unix epoch
 */
static GSERIALIZED *
tpointseqset_decouple(const TSequenceSet *ss, int64 **timesarr, int *count)
{
  assert(ss); assert(timesarr); assert(count);
  /* Singleton sequence set */
  if (ss->count == 1)
    return tpointseq_decouple(TSEQUENCESET_SEQ_N(ss, 0), timesarr, count);

  /* General case */
  bool lines = false;
  if (MEOS_FLAGS_LINEAR_INTERP(ss->flags))
  {
    for (int i = 0; i < ss->count; i++)
    {
      if (TSEQUENCESET_SEQ_N(ss, i)->count > 1)
      {
        lines = true;
        break;
      }
    }
  }
  LWGEOM **geoms = palloc(sizeof(LWGEOM *) * ss->totalcount);
  int64 *times = palloc(sizeof(int64) * ss->totalcount);
  int ngeoms = 0, ntimes = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    if (lines)
    {
      /* An instant beside the lines has a lower dimension */
      if (seq->count == 1)
        continue;
      geoms[ngeoms++] = tpointseq_decouple_iter(seq, &times[ntimes]);
      ntimes += seq->count;
    }
    else
    {
      for (int j = 0; j < seq->count; j++)
      {
        const TInstant *inst = TSEQUENCE_INST_N(seq, j);
        geoms[ngeoms++] = lwgeom_from_gserialized(
          DatumGetGserializedP(tinstant_value_p(inst)));
        times[ntimes++] = timestamptz_unix_seconds(inst->t);
      }
    }
  }
  LWGEOM *geom;
  if (ngeoms == 1)
  {
    geom = geoms[0];
    pfree(geoms);
  }
  else
    /* The collection takes the ownership of the array and its elements */
    geom = (LWGEOM *) lwcollection_construct(
      lines ? MULTILINETYPE : MULTIPOINTTYPE, geoms[0]->srid, NULL,
      (uint32_t) ngeoms, geoms);
  GSERIALIZED *result = geo_serialize(geom);
  *timesarr = times;
  *count = ntimes;
  lwgeom_free(geom);
  return result;
}

/**
 * @brief Decouple the points and the timestamptz values of a temporal point
 * @param[in] temp Temporal point
 * @param[out] timesarr Array of timestamps encoded in Unix epoch
 * @param[out] count Number of elements in the output array
 * @note The function does not remove consecutive points/instants that are equal
 * @note The timestamps are returned in Unix epoch
 */
static GSERIALIZED *
tpoint_decouple(const Temporal *temp, int64 **timesarr, int *count)
{
  assert(temp); assert(timesarr); assert(count);
  assert(tpoint_type(temp->temptype));
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tpointinst_decouple((TInstant *) temp, timesarr, count);
    case TSEQUENCE:
      return tpointseq_decouple((TSequence *) temp, timesarr, count);
    default: /* TSEQUENCESET */
      return tpointseqset_decouple((TSequenceSet *) temp, timesarr, count);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_conversion
 * @brief Return a temporal point transformed to Mapbox Vector Tile format
 * @param[in] temp Temporal point
 * @param[in] bounds Bounds
 * @param[in] extent Extent
 * @param[in] buffer Buffer
 * @param[in] clip_geom True when the geometry is clipped
 * @param[in] syncdist True when the Synchronized Distance is used to simplify
 * the temporal point to the resolution of the tile, false when the
 * spatial-only distance is used. Only used for linear interpolation.
 * @param[out] timesarr Array of timestamps in Unix time, one per point of the
 * geometry
 * @param[out] count Number of elements in the output array
 * @return The geometry encoding the temporal point in the tile, or `NULL`
 * when the temporal point has no representation in the tile
 * @csqlfn #Tpoint_as_mvtgeom()
 */
GSERIALIZED *
tpoint_as_mvtgeom(const Temporal *temp, const STBox *bounds, int32 extent,
  int32 buffer, bool clip_geom, bool syncdist, int64 **timesarr, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL); VALIDATE_NOT_NULL(bounds, NULL);
  VALIDATE_NOT_NULL(timesarr, NULL);
  if (bounds->xmax - bounds->xmin <= 0 || bounds->ymax - bounds->ymin <= 0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Mapbox Vector Tiles: Geometric bounds are too small");
    return NULL;
  }
  if (extent <= 0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Mapbox Vector Tiles: Extent must be greater than 0");
    return NULL;
  }

  /* Contrary to what is done in PostGIS we do not use the following filter
   * to enable the visualization of temporal points with instant subtype.
   * PostGIS filtering adapted to MobilityDB would be as follows.

  / * Bounding box test to drop geometries smaller than the resolution * /
  STBox box;
  tspatial_set_stbox(temp, &box);
  double tpoint_width = box.xmax - box.xmin;
  double tpoint_height = box.ymax - box.ymin;
  / * We use half of the square height and width as limit: We use this
   * and not area so it works properly with lines * /
  double bounds_width = ((bounds->xmax - bounds->xmin) / extent) / 2.0;
  double bounds_height = ((bounds->ymax - bounds->ymin) / extent) / 2.0;
  if (tpoint_width < bounds_width && tpoint_height < bounds_height)
  {
    return NULL;
  }
  */

  Temporal *temp1 = tpoint_mvt(temp, bounds, extent, buffer, clip_geom,
    syncdist);
  if (! temp1)
    return NULL;

  /* Decouple the geometry and the timestamps */
  GSERIALIZED *result = tpoint_decouple(temp1, timesarr, count);
  pfree(temp1);
  return result;
}

/*****************************************************************************
 * Length functions
 *****************************************************************************/

/**
 * @brief Return the length traversed by a temporal geometry point sequence
 * @pre The temporal point has linear interpolation
 */
static double
tpointseq_length_2d(const TSequence *seq)
{
  /* Four segments per iteration, then one at a time, added in their order */
  TPointSeqReader r;
  tpointseq_reader_init(&r, seq);
  const POINT2D *p1 = (const POINT2D *) tpointseq_reader_point(&r, 0);
  double x1 = p1->x, y1 = p1->y, result = 0.0;
  int i = 1;
  for (; i + 3 < seq->count; i += 4)
  {
    const POINT2D *pa = (const POINT2D *) tpointseq_reader_point(&r, i);
    const POINT2D *pb = (const POINT2D *) tpointseq_reader_point(&r, i + 1);
    const POINT2D *pc = (const POINT2D *) tpointseq_reader_point(&r, i + 2);
    const POINT2D *pd = (const POINT2D *) tpointseq_reader_point(&r, i + 3);
    double xa = pa->x, ya = pa->y, xb = pb->x, yb = pb->y;
    double xc = pc->x, yc = pc->y, xd = pd->x, yd = pd->y;
    result += sqrt( ((x1 - xa) * (x1 - xa)) + ((y1 - ya) * (y1 - ya)) );
    result += sqrt( ((xa - xb) * (xa - xb)) + ((ya - yb) * (ya - yb)) );
    result += sqrt( ((xb - xc) * (xb - xc)) + ((yb - yc) * (yb - yc)) );
    result += sqrt( ((xc - xd) * (xc - xd)) + ((yc - yd) * (yc - yd)) );
    x1 = xd;
    y1 = yd;
  }
  for (; i < seq->count; i++)
  {
    const POINT2D *p2 = (const POINT2D *) tpointseq_reader_point(&r, i);
    result += sqrt( ((x1 - p2->x) * (x1 - p2->x)) +
      ((y1 - p2->y) * (y1 - p2->y)) );
    x1 = p2->x;
    y1 = p2->y;
  }
  return result;
}

/**
 * @brief Return the length traversed by a temporal geometry point sequence
 * @pre The temporal point has linear interpolation
 */
static double
tpointseq_length_3d(const TSequence *seq)
{
  /* Two segments per iteration, added in their order, as
   * #tpointseq_length_2d adds them */
  TPointSeqReader r;
  tpointseq_reader_init(&r, seq);
  const POINT3DZ *p1 = (const POINT3DZ *) tpointseq_reader_point(&r, 0);
  double x1 = p1->x, y1 = p1->y, z1 = p1->z, result = 0.0;
  int i = 1;
  for (; i + 1 < seq->count; i += 2)
  {
    const POINT3DZ *pa = (const POINT3DZ *) tpointseq_reader_point(&r, i);
    const POINT3DZ *pb = (const POINT3DZ *) tpointseq_reader_point(&r, i + 1);
    double xa = pa->x, ya = pa->y, za = pa->z,
      xb = pb->x, yb = pb->y, zb = pb->z;
    result += sqrt( ((x1 - xa) * (x1 - xa)) + ((y1 - ya) * (y1 - ya)) +
      ((z1 - za) * (z1 - za)) );
    result += sqrt( ((xa - xb) * (xa - xb)) + ((ya - yb) * (ya - yb)) +
      ((za - zb) * (za - zb)) );
    x1 = xb;
    y1 = yb;
    z1 = zb;
  }
  if (i < seq->count)
  {
    const POINT3DZ *p2 = (const POINT3DZ *) tpointseq_reader_point(&r, i);
    result += sqrt( ((x1 - p2->x) * (x1 - p2->x)) +
      ((y1 - p2->y) * (y1 - p2->y)) + ((z1 - p2->z) * (z1 - p2->z)) );
  }
  return result;
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the length traversed by a temporal point sequence
 * @param[in] seq Temporal sequence
 * @param[in] spheroid True when measuring a temporal geography point on the
 * spheroid, false on the sphere, as #geog_length reads it
 * @csqlfn #Tpoint_length()
 */
double
tpointseq_length(const TSequence *seq, bool spheroid)
{
  assert(seq); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  if (seq->count == 1)
    return 0;

  if (! MEOS_FLAGS_GET_GEODETIC(seq->flags))
  {
    return MEOS_FLAGS_GET_Z(seq->flags) ?
      tpointseq_length_3d(seq) : tpointseq_length_2d(seq);
  }
  else
  {
    /* We are sure that the trajectory is a line, set the flag to do not
     * apply the unary union function to remove redundant part of the geometry,
     * e.g., when the temporal point traverses a line segment more than once */
    GSERIALIZED *traj = tpointseq_linear_trajectory(seq, UNARY_UNION_NO);
    double result = geog_length(traj, spheroid);
    pfree(traj);
    return result;
  }
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the length traversed by a temporal point sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] spheroid True when measuring a temporal geography point on the
 * spheroid, false on the sphere, as #geog_length reads it
 * @csqlfn #Tpoint_length()
 */
double
tpointseqset_length(const TSequenceSet *ss, bool spheroid)
{
  assert(ss); assert(tpoint_type(ss->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(ss->flags));
  double result = 0.0;
  for (int i = 0; i < ss->count; i++)
  {
    /* The length of a geography is -1.0 where it raises an error */
    double length = tpointseq_length(TSEQUENCESET_SEQ_N(ss, i), spheroid);
    if (length < 0.0)
      return -1.0;
    result += length;
  }
  return result;
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the length traversed by a temporal point sequence (set)
 * @param[in] temp Temporal point
 * @param[in] spheroid True when measuring a temporal geography point on the
 * spheroid, false on the sphere, as #geog_length reads it
 * @note A length is never negative, so -1.0 states an error
 * @errval -1.0
 * @csqlfn #Tpoint_length()
 */
double
tpoint_length(const Temporal *temp, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, -1.0);

  assert(temptype_subtype(temp->subtype));
  if (! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return 0.0;
  else if (temp->subtype == TSEQUENCE)
    return tpointseq_length((TSequence *) temp, spheroid);
  else /* TSEQUENCESET */
    return tpointseqset_length((TSequenceSet *) temp, spheroid);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the speed of a temporal point sequence (set)
 * @param[in] temp Temporal point
 * @param[in] spheroid True when measuring a temporal geography point on the
 * spheroid, false on the sphere, as #geog_length reads it
 * @details The derivative of the cumulative length, dispatched on the subtype
 * as #temporal_derivative dispatches it, with the model of the earth
 * @errval NULL
 * @csqlfn #Tpoint_speed()
 */
Temporal *
tpoint_speed(const Temporal *temp, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);
  if (! ensure_linear_interp(temp->flags))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return NULL;
    case TSEQUENCE:
      return (Temporal *) tsequence_derivative((TSequence *) temp, spheroid);
    default: /* TSEQUENCESET */
      return (Temporal *) tsequenceset_derivative((TSequenceSet *) temp,
        spheroid);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the cumulative length traversed by a temporal point sequence
 * @param[in] seq Temporal sequence
 * @param[in] prevlength Previous length to be added to the current sequence
 * @param[in] spheroid True when measuring a temporal geography point on the
 * spheroid, false on the sphere, as #geog_length reads it
 * @pre The sequence has linear interpolation
 * @csqlfn #Tpoint_cumulative_length()
 */
TSequence *
tpointseq_cumulative_length(const TSequence *seq, double prevlength,
  bool spheroid)
{
  assert(seq); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    TInstant *inst = tinstant_make(Float8GetDatum(prevlength), T_TFLOAT,
      TSEQUENCE_INST_N(seq, 0)->t);
    return tinstant_to_tsequence_free(inst, LINEAR);
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  Datum value1 = tinstant_value_p(inst1);
  double length = prevlength;
  instants[0] = tinstant_make(Float8GetDatum(length), T_TFLOAT, inst1->t);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    Datum value2 = tinstant_value_p(inst2);
    if (! datum_point_eq(value1, value2))
      length += DatumGetFloat8(datum_pt_distance(value1, value2, seq->flags,
        spheroid));
    instants[i] = tinstant_make(Float8GetDatum(length), T_TFLOAT, inst2->t);
    value1 = value2;
  }
  return tsequence_make_free(instants, seq->count, seq->period.lower_inc,
    seq->period.upper_inc, LINEAR, NORMALIZE);
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the cumulative length traversed by a temporal point sequence
 * set
 * @param[in] ss Temporal sequence set
 * @param[in] spheroid True when measuring a temporal geography point on the
 * spheroid, false on the sphere, as #geog_length reads it
 * @csqlfn #Tpoint_cumulative_length()
 */
TSequenceSet *
tpointseqset_cumulative_length(const TSequenceSet *ss, bool spheroid)
{
  assert(ss); assert(tpoint_type(ss->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(ss->flags));
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  double length = 0;
  for (int i = 0; i < ss->count; i++)
  {
    sequences[i] = tpointseq_cumulative_length(TSEQUENCESET_SEQ_N(ss, i),
      length, spheroid);
    /* sequences[i] may have less sequences than composing sequence due to
     * normalization */
    const TInstant *end = TSEQUENCE_INST_N(sequences[i], sequences[i]->count - 1);
    length = DatumGetFloat8(tinstant_value_p(end));
  }
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE_NO);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the cumulative length traversed by a temporal point
 * @param[in] temp Temporal point
 * @param[in] spheroid True when measuring a temporal geography point on the
 * spheroid, false on the sphere, as #geog_length reads it
 * @errval NULL
 * @csqlfn #Tpoint_cumulative_length()
 */
Temporal *
tpoint_cumulative_length(const Temporal *temp, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  if (! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return temporal_from_base_temp(Float8GetDatum(0.0), T_TFLOAT, temp);
  else if (temp->subtype == TSEQUENCE)
    return (Temporal *) tpointseq_cumulative_length((TSequence *) temp, 0,
      spheroid);
  else /* TSEQUENCESET */
    return (Temporal *) tpointseqset_cumulative_length((TSequenceSet *) temp,
      spheroid);
}

/*****************************************************************************
 * Time-weighed centroid for temporal geometry points
 *****************************************************************************/

/**
 * @brief Return a temporal point sequence split into temporal float sequences
 * for each of its coordinates (iterator function)
 */
void
tpointseq_twcentroid_iter(const TSequence *seq, bool hasz, interpType interp,
  TSequence **seqx, TSequence **seqy, TSequence **seqz)
{
  TInstant **instantsx = palloc(sizeof(TInstant *) * seq->count);
  TInstant **instantsy = palloc(sizeof(TInstant *) * seq->count);
  TInstant **instantsz = hasz ?
    palloc(sizeof(TInstant *) * seq->count) : NULL;

  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    POINT4D p;
    datum_point4d(tinstant_value_p(inst), &p);
    instantsx[i] = tinstant_make(Float8GetDatum(p.x), T_TFLOAT, inst->t);
    instantsy[i] = tinstant_make(Float8GetDatum(p.y), T_TFLOAT, inst->t);
    if (hasz)
      instantsz[i] = tinstant_make(Float8GetDatum(p.z), T_TFLOAT, inst->t);
  }
  *seqx = tsequence_make_free(instantsx, seq->count, seq->period.lower_inc,
    seq->period.upper_inc, interp, NORMALIZE);
  *seqy = tsequence_make_free(instantsy, seq->count, seq->period.lower_inc,
    seq->period.upper_inc, interp, NORMALIZE);
  if (hasz)
    *seqz = tsequence_make_free(instantsz, seq->count, seq->period.lower_inc,
      seq->period.upper_inc, interp, NORMALIZE);
  return;
}

/**
 * @brief Return the time-weighed centroid of the sequences of a temporal
 * geography point
 * @details The centroid is the direction of the mean of the positions on the
 * unit sphere, as #geog_centroid answers it, each weighed by the time spent at
 * it. Between two instants the point moves along a great circle at a constant
 * angular speed, so the mean over an arc of angle `w` is its middle position
 * times `sin(w/2) / (w/2)`. Only the time weighs the positions, so the answer
 * depends on no earth model. The height is the mean height over time. The
 * positions count equally when no time elapses, as #tnumberseqset_twavg states
 * for a number.
 */
static GSERIALIZED *
tgeogpointseqarr_twcentroid(const TSequence **sequences, int count)
{
  assert(count > 0);
  const TSequence *seq = sequences[0];
  int32_t srid = tspatial_srid((Temporal *) seq);
  bool hasz = MEOS_FLAGS_GET_Z(seq->flags);
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  double duration = 0.0;
  if (interp != DISCRETE)
    for (int i = 0; i < count; i++)
      duration += (double) (DatumGetTimestampTz(sequences[i]->period.upper) -
        DatumGetTimestampTz(sequences[i]->period.lower));
  double x = 0.0, y = 0.0, z = 0.0, height = 0.0, weight = 0.0;
  bool moves = false;
  POINT4D first;
  datum_point4d(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)), &first);
  for (int i = 0; i < count; i++)
  {
    seq = sequences[i];
    for (int j = 0; j < seq->count; j++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, j);
      POINT4D p;
      datum_point4d(tinstant_value_p(inst), &p);
      double time = 1.0, arc = 1.0;
      if (duration > 0.0)
      {
        /* A value lasts until the next instant, so the last one has no time */
        if (j == seq->count - 1)
          break;
        const TInstant *next = TSEQUENCE_INST_N(seq, j + 1);
        time = (double) (next->t - inst->t);
        if (interp == LINEAR)
        {
          POINT4D p1 = p, p2;
          GEOGRAPHIC_POINT g1, g2;
          datum_point4d(tinstant_value_p(next), &p2);
          geographic_point_init(p1.x, p1.y, &g1);
          geographic_point_init(p2.x, p2.y, &g2);
          double half = sphere_distance(&g1, &g2) / 2.0;
          if (half > 0.0)
          {
            interpolate_point4d_spheroid(&p1, &p2, &p, NULL, 0.5);
            arc = sin(half) / half;
          }
          else
            p.z = (p1.z + p2.z) / 2.0;
        }
      }
      if (p.x != first.x || p.y != first.y)
        moves = true;
      GEOGRAPHIC_POINT g;
      POINT3D q;
      geographic_point_init(p.x, p.y, &g);
      geog2cart(&g, &q);
      x += q.x * arc * time;
      y += q.y * arc * time;
      z += q.z * arc * time;
      height += p.z * time;
      weight += time;
    }
  }
  /* A point that stays at one position has it as centroid, as it is stated */
  double lon = moves ? rad2deg(atan2(y, x)) : first.x;
  double lat = moves ? rad2deg(atan2(z, hypot(x, y))) : first.y;
  return geopoint_make(lon, lat, hasz ? height / weight : 0.0, hasz, true,
    srid);
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the time-weighed centroid of a temporal point sequence
 * @param[in] seq Temporal sequence
 * @csqlfn #Tpoint_twcentroid()
 */
GSERIALIZED *
tpointseq_twcentroid(const TSequence *seq)
{
  assert(seq); assert(tpoint_type(seq->temptype));
  if (MEOS_FLAGS_GET_GEODETIC(seq->flags))
    return tgeogpointseqarr_twcentroid(&seq, 1);
  int32_t srid = tspatial_srid((Temporal *) seq);
  bool hasz = MEOS_FLAGS_GET_Z(seq->flags);
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  TSequence *seqx, *seqy, *seqz;
  tpointseq_twcentroid_iter(seq, hasz, interp, &seqx, &seqy, &seqz);
  double twavgx = tnumberseq_twavg(seqx);
  double twavgy = tnumberseq_twavg(seqy);
  double twavgz = (hasz) ? tnumberseq_twavg(seqz) : 0.0;
  GSERIALIZED *result = geopoint_make(twavgx, twavgy, twavgz, hasz, false, srid);
  pfree(seqx); pfree(seqy);
  if (hasz)
    pfree(seqz);
  return result;
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the time-weighed centroid of a temporal point sequence set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tpoint_twcentroid()
 */
GSERIALIZED *
tpointseqset_twcentroid(const TSequenceSet *ss)
{
  assert(ss); assert(tpoint_type(ss->temptype));
  if (MEOS_FLAGS_GET_GEODETIC(ss->flags))
  {
    const TSequence **sequences = tsequenceset_sequences_p(ss);
    GSERIALIZED *result = tgeogpointseqarr_twcentroid(sequences, ss->count);
    pfree(sequences);
    return result;
  }
  int32_t srid = tspatial_srid((Temporal *) ss);
  bool hasz = MEOS_FLAGS_GET_Z(ss->flags);
  interpType interp = MEOS_FLAGS_GET_INTERP(ss->flags);
  TSequence **sequencesx = palloc(sizeof(TSequence *) * ss->count);
  TSequence **sequencesy = palloc(sizeof(TSequence *) * ss->count);
  TSequence **sequencesz = hasz ?
    palloc(sizeof(TSequence *) * ss->count) : NULL;
  for (int i = 0; i < ss->count; i++)
    tpointseq_twcentroid_iter(TSEQUENCESET_SEQ_N(ss, i), hasz, interp,
      &sequencesx[i], &sequencesy[i], &sequencesz[i]);
  TSequenceSet *ssx = tsequenceset_make_free(sequencesx, ss->count, NORMALIZE);
  TSequenceSet *ssy = tsequenceset_make_free(sequencesy, ss->count, NORMALIZE);
  TSequenceSet *ssz = hasz ?
    tsequenceset_make_free(sequencesz, ss->count, NORMALIZE) : NULL;

  double twavgx = tnumberseqset_twavg(ssx);
  double twavgy = tnumberseqset_twavg(ssy);
  double twavgz = hasz ? tnumberseqset_twavg(ssz) : 0;
  GSERIALIZED *result = geopoint_make(twavgx, twavgy, twavgz, hasz, false, srid);
  pfree(ssx); pfree(ssy);
  if (hasz)
    pfree(ssz);
  return result;
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the time-weighed centroid of a temporal point
 * @param[in] temp Temporal point
 * @errval NULL
 * @csqlfn #Tpoint_twcentroid()
 */
GSERIALIZED *
tpoint_twcentroid(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return DatumGetGserializedP(tinstant_value((TInstant *) temp));
    case TSEQUENCE:
      return tpointseq_twcentroid((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tpointseqset_twcentroid((TSequenceSet *) temp);
  }
}

/*****************************************************************************
 * Direction
 *****************************************************************************/

/**
 * @brief Return the azimuth of two geometry points
 */
static Datum
datum_geom_azimuth(Datum geom1, Datum geom2)
{
  double result;
  azimuth_pt_pt(DATUM_POINT2D_P(geom1), DATUM_POINT2D_P(geom2), &result);
  return Float8GetDatum(result);
}

/**
 * @brief Return the azimuth two geography points
 */
static Datum
datum_geog_azimuth(Datum geog1, Datum geog2)
{
  const GSERIALIZED *g1 = DatumGetGserializedP(geog1);
  const GSERIALIZED *g2 = DatumGetGserializedP(geog2);
  /* The two points are read in place on their serialized form, as the planar
   * twin above reads them, through views the kernel reads its coordinates
   * from (#gs_lwpoint_view) */
  POINTARRAY pa1, pa2;
  LWPOINT p1, p2;
  gs_lwpoint_view(&p1, &pa1, g1);
  gs_lwpoint_view(&p2, &pa2, g2);

  SPHEROID s;
  spheroid_init(&s, WGS84_MAJOR_AXIS, WGS84_MINOR_AXIS);
  return Float8GetDatum(lwgeom_azumith_spheroid(&p1, &p2, &s));
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the direction of a temporal point sequence
 * @param[in] seq Temporal sequence
 * @param[out] result Azimuth between the first and last point
 * @return True when it is possible to determine the azimuth, i.e., when there
 * are at least two points that are not equal; false, otherwise.
 * @csqlfn #Tpoint_direction()
 */
bool
tpointseq_direction(const TSequence *seq, double *result)
{
  assert(seq); assert(result); assert(tpoint_type(seq->temptype));
  /* Instantaneous sequence */
  if (seq->count == 1)
    return false;

  /* Determine the PostGIS function to call */
  datum_func2 func = MEOS_FLAGS_GET_GEODETIC(seq->flags) ?
    &datum_geog_azimuth : &datum_geom_azimuth;

  /* We are sure that there are at least 2 instants */
  Datum value1 = tinstant_value_p(TSEQUENCE_INST_N(seq, 0));
  Datum value2 = tinstant_value_p(TSEQUENCE_INST_N(seq, seq->count - 1));
  if (datum_point_eq(value1, value2))
    return false;

  *result = DatumGetFloat8(func(value1, value2));
  return true;
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the direction of a temporal point sequence set
 * @param[in] ss Temporal sequence set
 * @param[out] result Azimuth between the first and last point
 * @return True when it is possible to determine the azimuth, i.e., when there
 * are at least two points that are not equal; false, otherwise.
 * @csqlfn #Tpoint_direction()
 */
bool
tpointseqset_direction(const TSequenceSet *ss, double *result)
{
  assert(ss); assert(result); assert(tpoint_type(ss->temptype));
  /* Singleton sequence set */
  if (ss->count == 1)
    return tpointseq_direction(TSEQUENCESET_SEQ_N(ss, 0), result);

  /* Determine the PostGIS function to call */
  datum_func2 func = MEOS_FLAGS_GET_GEODETIC(ss->flags) ?
    &datum_geog_azimuth : &datum_geom_azimuth;

  /* We are sure that there are at least 2 instants */
  const TSequence *seq1 = TSEQUENCESET_SEQ_N(ss, 0);
  const TSequence *seq2 = TSEQUENCESET_SEQ_N(ss, ss->count - 1);
  Datum value1 = tinstant_value_p(TSEQUENCE_INST_N(seq1, 0));
  Datum value2 = tinstant_value_p(TSEQUENCE_INST_N(seq2, seq2->count - 1));
  if (datum_point_eq(value1, value2))
    return false;

  *result = DatumGetFloat8(func(value1, value2));
  return true;
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the direction of a temporal point
 * @param[in] temp Temporal point
 * @param[out] result Azimuth between the first and last point
 * @csqlfn #Tpoint_direction()
 */
bool
tpoint_direction(const Temporal *temp, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, false); VALIDATE_NOT_NULL(result, false);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return false;
    case TSEQUENCE:
      return tpointseq_direction((TSequence *) temp, result);
    default: /* TSEQUENCESET */
      return tpointseqset_direction((TSequenceSet *) temp, result);
  }
}

/*****************************************************************************
 * Temporal azimuth
 *****************************************************************************/

/**
 * @brief Return the temporal azimuth of a temporal geometry point sequence
 * (iterator function)
 * @param[in] seq Temporal value
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 */
static int
tpointseq_azimuth_iter(const TSequence *seq, TSequence **result)
{
  /* Instantaneous sequence */
  if (seq->count == 1)
    return 0;

  /* Determine the PostGIS function to call */
  datum_func2 func = MEOS_FLAGS_GET_GEODETIC(seq->flags) ?
    &datum_geog_azimuth : &datum_geom_azimuth;

  /* We are sure that there are at least 2 instants */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  Datum value1 = tinstant_value_p(inst1);
  int ninsts = 0, nseqs = 0;
  Datum azimuth = 0; /* Make the compiler quiet */
  bool lower_inc = seq->period.lower_inc;
  bool upper_inc = false; /* make compiler quiet */
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    Datum value2 = tinstant_value_p(inst2);
    upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
    if (! datum_point_eq(value1, value2))
    {
      azimuth = func(value1, value2);
      instants[ninsts++] = tinstant_make(azimuth, T_TFLOAT, inst1->t);
    }
    else
    {
      if (ninsts != 0)
      {
        instants[ninsts++] = tinstant_make(azimuth, T_TFLOAT, inst1->t);
        upper_inc = true;
        /* Resulting sequence has step interpolation */
        result[nseqs++] = tsequence_make(instants, ninsts, lower_inc,
          upper_inc, STEP, NORMALIZE);
        for (int j = 0; j < ninsts; j++)
          pfree(instants[j]);
        ninsts = 0;
      }
      lower_inc = true;
    }
    inst1 = inst2;
    value1 = value2;
  }
  if (ninsts != 0)
  {
    instants[ninsts++] = tinstant_make(azimuth, T_TFLOAT, inst1->t);
    /* Resulting sequence has step interpolation */
    result[nseqs++] = tsequence_make(instants, ninsts, lower_inc, upper_inc,
      STEP, NORMALIZE);
    for (int j = 0; j < ninsts; j++)
      pfree(instants[j]);
  }

  pfree(instants);
  return nseqs;
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the temporal azimuth of a temporal geometry point sequence
 * @param[in] seq Temporal sequence
 * @csqlfn #Tpoint_azimuth()
 */
TSequenceSet *
tpointseq_azimuth(const TSequence *seq)
{
  assert(seq); assert(tpoint_type(seq->temptype));
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  int count = tpointseq_azimuth_iter(seq, sequences);
  /* Resulting sequence set has step interpolation */
  return tsequenceset_make_free(sequences, count, NORMALIZE);
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return the temporal azimuth of a temporal geometry point sequence set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tpoint_azimuth()
 */
TSequenceSet *
tpointseqset_azimuth(const TSequenceSet *ss)
{
  assert(ss); assert(tpoint_type(ss->temptype));
  /* Singleton sequence set */
  if (ss->count == 1)
    return tpointseq_azimuth(TSEQUENCESET_SEQ_N(ss, 0));

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->totalcount);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
    nseqs += tpointseq_azimuth_iter(TSEQUENCESET_SEQ_N(ss, i), &sequences[nseqs]);
  /* Resulting sequence set has step interpolation */
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the temporal azimuth of a temporal geometry point
 * @param[in] temp Temporal point
 * @errval NULL
 * @csqlfn #Tpoint_azimuth()
 */
Temporal *
tpoint_azimuth(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  if (! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return NULL;
  else if (temp->subtype == TSEQUENCE)
    return (Temporal *) tpointseq_azimuth((TSequence *) temp);
  else /* TSEQUENCESET */
    return (Temporal *) tpointseqset_azimuth((TSequenceSet *) temp);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the temporal angular difference of a temporal geometry point
 * @param[in] temp Temporal point
 * @csqlfn #Tpoint_angular_difference()
 */
Temporal *
tpoint_angular_difference(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);
  Temporal *tazimuth = tpoint_azimuth(temp);
  Temporal *result = NULL;
  if (tazimuth)
  {
    Temporal *tazimuth_deg = tfloat_degrees(tazimuth, false);
    result = tnumber_angular_difference(tazimuth_deg);
    pfree(tazimuth); pfree(tazimuth_deg);
  }
  return result;
}

/*****************************************************************************
 * Temporal bearing
 *****************************************************************************/

/**
 * @brief Normalize the bearing from -180° to + 180° (in radians) to
 * 0° to 360° (in radians)
 */
static double
alpha(const POINT2D *p1, const POINT2D *p2)
{
  if (p1->x <= p2->x && p1->y <= p2->y)
    return 0.0;
  if ((p1->x < p2->x && p1->y > p2->y) ||
      (p1->x >= p2->x && p1->y > p2->y))
    return M_PI;
  else /* p1->x > p2->x && p1->y <= p2->y */
    return M_PI * 2.0;
}

/**
 * @brief Return the bearing between two geometry points
 */
static Datum
geom_bearing(Datum point1, Datum point2)
{
  const POINT2D *p1 = DATUM_POINT2D_P(point1);
  const POINT2D *p2 = DATUM_POINT2D_P(point2);
  if ((fabs(p1->x - p2->x) <= MEOS_EPSILON) &&
      (fabs(p1->y - p2->y) <= MEOS_EPSILON))
    return Float8GetDatum(0.0);

  if (fabs(p1->y - p2->y) > MEOS_EPSILON)
  {
    double bearing = float8_atan((p1->x - p2->x) / (p1->y - p2->y)) +
      alpha(p1, p2);
    if (fabs(bearing) <= MEOS_EPSILON)
      bearing = 0.0;
    return Float8GetDatum(bearing);
  }
  if (p1->x < p2->x)
    return Float8GetDatum(M_PI / 2.0);
  else
    return Float8GetDatum(M_PI * 3.0 / 2.0);
}

/**
 * @brief Return the bearing between two geography points
 * @details The formulae used are the following:
 * - lat  = sin(Δlong).cos(lat2)
 * - long = cos(lat1).sin(lat2) - sin(lat1).cos(lat2).cos(Δlong)
 * - θ    = atan2(lat, long)
 * @note Derived from https://gist.github.com/jeromer/2005586
 * @note In PostGIS, for geodetic coordinates, X is longitude and Y is latitude
 */
static Datum
geog_bearing(Datum point1, Datum point2)
{
  const POINT2D *p1 = DATUM_POINT2D_P(point1);
  const POINT2D *p2 = DATUM_POINT2D_P(point2);
  if ((fabs(p1->x - p2->x) <= MEOS_EPSILON) &&
      (fabs(p1->y - p2->y) <= MEOS_EPSILON))
    return Float8GetDatum(0.0);

  double lat1 = float8_mul(p1->y, RADIANS_PER_DEGREE);
  double lat2 = float8_mul(p2->y, RADIANS_PER_DEGREE);
  double diffLong = float8_mul(p2->x - p1->x, RADIANS_PER_DEGREE);
  double lat = float8_sin(diffLong) * float8_cos(lat2);
  double lgt = ( float8_cos(lat1) * float8_sin(lat2) ) -
    ( float8_sin(lat1) * float8_cos(lat2) * float8_cos(diffLong) );
  /* Notice that the arguments are inverted, e.g., wrt the atan2 in Python */
  double initial_bearing = float8_atan2(lat, lgt);
  /* Normalize the bearing from -180° to + 180° (in radians) to
   * 0° to 360° (in radians) */
  double bearing = fmod(initial_bearing + M_PI * 2.0, M_PI * 2.0);
  return Float8GetDatum(bearing);
}

/**
 * @brief Select the appropriate bearing function
 */
static inline datum_func2
geo_bearing_fn(int16 flags)
{
  return MEOS_FLAGS_GET_GEODETIC(flags) ? &geog_bearing : &geom_bearing;
}

/**
 * @brief Return 1 or 2 if a temporal point segment and a point are at the
 * minimum bearing during a period, 0 otherwise
 * @details The period is defined by the output timestamps.
 * @param[in] start,end Values defining the segment
 * @param[in] point Geometric/geography point to locate
 * @param[in] lower,upper Timestampts defining the segment
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, which this
 * function does not write, NULL
 * @param[in] cap Number of instants @p tps holds
 * @pre The segment is not constant and has linear interpolation
 */
static int
tpoint_geo_bearing_turnpt(Datum start, Datum end, Datum point,
  TimestampTz lower, TimestampTz upper, TimestampTz *tps, Datum *values UNUSED,
  int cap UNUSED)
{
  assert(! values);
  assert(lower < upper); assert(tps); assert(cap >= 2);
  const POINT2D *p1 = DATUM_POINT2D_P(start);
  const POINT2D *p2 = DATUM_POINT2D_P(end);
  const POINT2D *p = DATUM_POINT2D_P(point);
  const POINT2D *q;
  long double fraction;
  Datum proj = 0; /* make compiler quiet */
  bool geodetic = FLAGS_GET_GEODETIC(DatumGetGserializedP(start)->gflags);
  if (geodetic)
  {
    GEOGRAPHIC_EDGE e, e1;
    GEOGRAPHIC_POINT gp, inter;
    geographic_point_init(p->x, p->y, &gp);
    geographic_point_init(p1->x, p1->y, &(e.start));
    geographic_point_init(p2->x, p2->y, &(e.end));
    if (! edge_contains_coplanar_point(&e, &gp))
      return 0;
    /* Create an edge in the same meridian as p */
    geographic_point_init(p->x, 89.999999, &(e1.start));
    geographic_point_init(p->x, -89.999999, &(e1.end));
    edge_intersection(&e, &e1, &inter);
    proj = PointerGetDatum(geopoint_make(rad2deg(inter.lon),
      rad2deg(inter.lat), 0, false, true, spatial_srid(start, T_GEOMETRY)));
    fraction = pointsegm_locate(start, end, proj, NULL);
    if (fraction < 0.0)
      return 0;
  }
  else
  {
    bool ds = (p1->x - p->x) > 0;
    bool de = (p2->x - p->x) > 0;
    /* If there is not a North passage */
    if (ds == de)
      return 0;
    fraction = (long double)(p->x - p1->x) / (long double)(p2->x - p1->x);
    if (fraction <= MEOS_EPSILON || fraction >= (1.0 - MEOS_EPSILON))
      return 0;
  }
  long double duration = (long double) (upper - lower);
  tps[0] = lower + (TimestampTz) (duration * fraction);
  /* Compute the projected value only for geometries */
  if (! geodetic)
    proj = tsegment_value_at_timestamptz(start, end, T_TGEOMPOINT,
      lower, upper, tps[0]);
  q = DATUM_POINT2D_P(proj);
  /* We add a turning point only if p is to the North of q */
  int result = MEOS_FP_GE(p->y, q->y) ? 1 : 0;
  pfree(DatumGetPointer(proj));
  return result;
}

/**
 * @brief Return 1 if two temporal point segments are at the minimum bearing
 * during a period, 0 otherwise
 * @details The period is defined by the output timestamps.
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] param Additional parameter
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, which this
 * function does not write, NULL
 * @param[in] cap Number of instants @p tps holds
 * @pre The segments are not both constants and are both linear
 * @note This function is currently not available for two temporal geographic
 * points
 */
static int
tpointsegm_bearing_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum param UNUSED, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values UNUSED, int cap UNUSED)
{
  assert(! values);
  assert(lower < upper); assert(tps); assert(cap >= 2);
  assert(! FLAGS_GET_GEODETIC(DatumGetGserializedP(start1)->gflags));
  const POINT2D *sp1 = DATUM_POINT2D_P(start1);
  const POINT2D *ep1 = DATUM_POINT2D_P(end1);
  const POINT2D *sp2 = DATUM_POINT2D_P(start2);
  const POINT2D *ep2 = DATUM_POINT2D_P(end2);
  /* If there is not a North passage, that is, if the difference of the x
   * coordinates of the two points does not change its sign */
  long double dxs = (long double) sp2->x - (long double) sp1->x;
  long double dxe = (long double) ep2->x - (long double) ep1->x;
  if ((dxs > 0) == (dxe > 0))
    return 0;
  /* The difference is linear in time and the signs differ, so the
   * denominator is not zero */
  long double fraction = dxs / (dxs - dxe);
  if (fraction <= MEOS_EPSILON || fraction >= (1.0 - MEOS_EPSILON))
    return 0;

  long double duration = (long double) (upper - lower);
  tps[0] = lower + (TimestampTz) (duration * fraction);
  Datum v1 = tsegment_value_at_timestamptz(start1, end1, T_TGEOMPOINT,
    lower, upper, tps[0]);
  Datum v2 = tsegment_value_at_timestamptz(start2, end2, T_TGEOMPOINT,
    lower, upper, tps[0]);
  /* We add a turning point only if the second point is to the North of the
   * first, where the bearing passes through 0 */
  int result = MEOS_FP_GE(DATUM_POINT2D_P(v2)->y, DATUM_POINT2D_P(v1)->y) ?
    1 : 0;
  pfree(DatumGetPointer(v1)); pfree(DatumGetPointer(v2));
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_accessor
 * @brief Return the temporal bearing between two geometry/geography points
 * @param[in] gs1,gs2 Geometries
 * @param[out] result Result
 * @note The following function could be included in PostGIS one day
 * @csqlfn #Bearing_point_point()
 */
bool
bearing_point_point(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(result, false);
  if (! ensure_valid_geo_geo(gs1, gs2) ||
      ! ensure_point_type(gs1) || ! ensure_point_type(gs2) ||
      ! ensure_has_not_Z_geo(gs1) || ! ensure_has_not_Z_geo(gs2) ||
      gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return false;
  *result = FLAGS_GET_GEODETIC(gs1->gflags) ?
    DatumGetFloat8(geog_bearing(PointerGetDatum(gs1), PointerGetDatum(gs2))) :
    DatumGetFloat8(geom_bearing(PointerGetDatum(gs1), PointerGetDatum(gs2)));
  return true;
}

/**
 * @brief Return the temporal bearing between a temporal point and a point,
 * the point first when `invert` is true
 * @details The public functions #bearing_tpoint_point and
 * #bearing_point_tpoint validate their arguments and call it, one per order
 * of the operands, as #add_float_tfloat and #add_tfloat_float call
 * #arithop_tnumber_number
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @param[in] invert True when the point is the first operand
 */
static Temporal *
bearing_tpoint_point_intl(const Temporal *temp, const GSERIALIZED *gs,
  bool invert)
{
  assert(temp); assert(gs); assert(! gserialized_is_empty(gs));
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) geo_bearing_fn(temp->flags);
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.argtype[1] = temptype_basetype(temp->temptype);
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.invert = invert;
  lfinfo.discont = CONTINUOUS;
  lfinfo.tpfn_base = &tpoint_geo_bearing_turnpt;
  return tfunc_temporal_base(temp, PointerGetDatum(gs), &lfinfo);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the temporal bearing between a temporal point and a point
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @note An empty geometry has no bearing, so the answer is NULL
 * @errval NULL
 * @csqlfn #Bearing_tpoint_point()
 */
Temporal *
bearing_tpoint_point(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpoint_geo(temp, gs) || gserialized_is_empty(gs))
    return NULL;
  return bearing_tpoint_point_intl(temp, gs, INVERT_NO);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the temporal bearing between a point and a temporal point
 * @param[in] gs Geometry
 * @param[in] temp Temporal point
 * @note An empty geometry has no bearing, so the answer is NULL
 * @errval NULL
 * @csqlfn #Bearing_point_tpoint()
 */
Temporal *
bearing_point_tpoint(const GSERIALIZED *gs, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpoint_geo(temp, gs) || gserialized_is_empty(gs))
    return NULL;
  return bearing_tpoint_point_intl(temp, gs, INVERT);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the temporal bearing between two temporal points
 * @param[in] temp1,temp2 Temporal points
 * @errval NULL
 * @csqlfn #Bearing_tpoint_tpoint()
 */
Temporal *
bearing_tpoint_tpoint(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpoint_tpoint(temp1, temp2))
    return NULL;

  /* Fill the lifted structure */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) geo_bearing_fn(temp1->flags);
  lfinfo.argtype[0] = lfinfo.argtype[1] = temp1->temptype;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp1->flags) ||
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  lfinfo.tpfn_temp = lfinfo.reslinear ? &tpointsegm_bearing_turnpt : NULL;
  return tfunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return the distance on the spheroid between two geography points
 */
static double
geog_distance_points(const POINT2D *p1, const POINT2D *p2)
{
  /* Code taken from ptarray_distance_spheroid function in lwgeodetic.c */

  GEOGRAPHIC_POINT g1, g2;
  geographic_point_init(p1->x, p1->y, &g1);
  geographic_point_init(p2->x, p2->y, &g2);

  SPHEROID s;
  spheroid_init(&s, WGS84_MAJOR_AXIS, WGS84_MINOR_AXIS);

  /* Sphere special case, axes equal */
  double distance = s.radius * sphere_distance(&g1, &g2);
  if ( s.a == s.b )
    return distance;
  /* Below tolerance, actual distance isn't of interest */
  else if ( distance < 0.95 * FP_TOLERANCE )
    return distance;
  /* Close or greater than tolerance, get the real answer to be sure */
  else
    return spheroid_distance(&g1, &g2, &s);
}

/**
 * @brief Return the distance between two points, read on the spheroid for
 * geodetic coordinates and in the plane otherwise
 * @details A value for the bound of #stopwindow_within, which decides nothing
 * alone: in the plane it is `sqrt(dx*dx + dy*dy)`, within two units in the
 * last place of the distance and an absolute 2^-536 where a square
 * underflows, and infinite where a square overflows
 */
static double
points_distance(const POINT2D *p1, const POINT2D *p2, bool geodetic)
{
  if (geodetic)
    return geog_distance_points(p1, p2);
  double dx = p2->x - p1->x, dy = p2->y - p1->y;
  return sqrt(dx * dx + dy * dy);
}

/**
 * @brief Return true when two points lie farther apart than a distance
 * @details In the plane this is the exact sign of the squared distance less
 * the square of the distance (#point_within_distance_sign), so that no
 * rounded distance decides it; on the spheroid it reads the distance there
 * @param[in] p1,p2 Points
 * @param[in] dist Distance
 * @param[in] geodetic True when the coordinates are geodetic
 */
static bool
points_beyond(const POINT2D *p1, const POINT2D *p2, double dist,
  bool geodetic)
{
  if (geodetic)
    return geog_distance_points(p1, p2) > dist;
  return point_within_distance_sign(p1->x, p1->y, p2->x, p2->y, dist) > 0;
}

/**
 * @brief Return true when a point lies farther than a distance from one of a
 * set of points
 * @details A set grows by one point at a time as long as the window it
 * measures keeps its start, and the enlarged set has two points farther apart
 * than the distance when the set had two or when the added point lies that far
 * from one of it: a pair that does not involve the added point is one the set
 * already answered for. Reading it this way costs the size of the set per
 * instant, where reading every pair again costs its square
 * @param[in] points Points
 * @param[in] npoints Number of points
 * @param[in] p Point
 * @param[in] dist Distance
 * @param[in] geodetic True when the coordinates are geodetic
 */
static bool
point_any_beyond(const POINT2D *points, uint32_t npoints, const POINT2D *p,
  double dist, bool geodetic)
{
  assert(points); assert(p);
  for (uint32_t i = 0; i < npoints; i++)
  {
    if (points_beyond(&points[i], p, dist, geodetic))
      return true;
  }
  return false;
}

/**
 * @brief Return the points a temporal sequence with a spatial point base type
 * takes, in the order of its instants
 * @details The point of a circular buffer is its centre and that of a pose
 * its position
 * @param[in] seq Temporal sequence
 * @errval NULL
 */
static POINT2D *
tspatialseq_points(const TSequence *seq)
{
  assert(seq);
  POINT2D *result = palloc(sizeof(POINT2D) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    Datum value = tinstant_value_p(TSEQUENCE_INST_N(seq, i));
    if (tpoint_type(seq->temptype))
      result[i] = *GSERIALIZED_POINT2D_P(DatumGetGserializedP(value));
#if CBUFFER
    else if (seq->temptype == T_TCBUFFER)
      result[i] = *cbuffer_point2d_p(DatumGetCbufferP(value));
#endif
#if NPOINT
    else if (seq->temptype == T_TNPOINT)
    {
      GSERIALIZED *gs = npoint_to_geompoint(DatumGetNpointP(value));
      if (! gs)
      {
        pfree(result);
        return NULL;
      }
      result[i] = *GSERIALIZED_POINT2D_P(gs);
      pfree(gs);
    }
#endif
#if POSE
    else if (seq->temptype == T_TPOSE)
    {
      const Pose *pose = DatumGetPoseP(value);
      result[i].x = pose->data[0];
      result[i].y = pose->data[1];
    }
#endif
    else
    {
      pfree(result);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Sequence must have a spatial point base type");
      return NULL;
    }
  }
  return result;
}

/* Margin, relative to the maximum distance, by which the bound on the diameter
 * of a stop window stays below it to decide alone: it covers the rounding of
 * the two distances the bound adds */
#define STOPS_REL_MARGIN 1.0e-9
/* Margin, in the units of the coordinates, covering in addition the absolute
 * error of a planar distance whose squares underflow (#points_distance) */
#define STOPS_ABS_MARGIN 0x1p-535
/* Margin, in meters, covering in addition the accuracy of a distance read on
 * the spheroid */
#define STOPS_GEOD_MARGIN 1.0e-2

/**
 * @brief Distances read for the window of instants a stop is sought in
 * @details The window runs over the points of the sequence from a start to an
 * end. Its diameter, the greatest distance between two of its points, is
 * bounded by the distances from its first point, the anchor: by the triangle
 * inequality no two points are farther apart than the sum of the two
 * greatest. Whether a point lies beyond the maximum distance from another is
 * read on its exact sign (#points_beyond), and each reading is kept with the
 * window it was made for, so that a window keeping its start extends it by
 * the instants it reaches
 */
typedef struct
{
  const POINT2D *points; /**< Points of the sequence */
  bool geodetic;         /**< True when distances are read on the spheroid */
  double maxdist;        /**< Greatest diameter of a stop */
  double margin;         /**< Margin by which a bound stays below @p maxdist */
  int reach_start;       /**< Anchor the reaches are read from */
  int reach_end;         /**< Last point the reaches account for */
  double reach1;         /**< Greatest distance from the anchor */
  double reach2;         /**< Second greatest distance from the anchor */
  bool reach_beyond;     /**< True when a point lies beyond @p maxdist from
                              the anchor */
  int diam_start;        /**< First point the pairs account for */
  int diam_end;          /**< Last point the pairs account for */
  bool diam_beyond;      /**< True when two points lie farther apart than
                              @p maxdist */
} StopWindow;

/**
 * @brief Extend the two greatest distances from the anchor of a stop window,
 * and whether a point lies beyond the maximum distance from it, to its end
 * @param[in,out] win Stop window
 * @param[in] start,end Indexes of the first and last points of the window
 */
static void
stopwindow_reach(StopWindow *win, int start, int end)
{
  if (win->reach_start != start)
  {
    win->reach_start = win->reach_end = start;
    win->reach1 = win->reach2 = 0.0;
    win->reach_beyond = false;
  }
  for (int i = win->reach_end + 1; i <= end; i++)
  {
    double d = points_distance(&win->points[start], &win->points[i],
      win->geodetic);
    if (d > win->reach1)
    {
      win->reach2 = win->reach1;
      win->reach1 = d;
    }
    else if (d > win->reach2)
      win->reach2 = d;
    if (! win->reach_beyond)
      win->reach_beyond = points_beyond(&win->points[start], &win->points[i],
        win->maxdist, win->geodetic);
  }
  win->reach_end = end;
}

/**
 * @brief Extend to its end whether two points of a stop window lie farther
 * apart than the maximum distance, reading every pair of its points
 * @details A window enlarged by one point has such a pair when it had one or
 * when the added point lies that far from one of its points
 * (#point_any_beyond)
 * @param[in,out] win Stop window
 * @param[in] start,end Indexes of the first and last points of the window
 */
static void
stopwindow_pairs(StopWindow *win, int start, int end)
{
  if (win->diam_start != start)
  {
    win->diam_start = win->diam_end = start;
    win->diam_beyond = false;
  }
  for (int i = win->diam_end + 1; i <= end && ! win->diam_beyond; i++)
    win->diam_beyond = point_any_beyond(win->points + start,
      (uint32_t) (i - start), &win->points[i], win->maxdist, win->geodetic);
  win->diam_end = end;
}

/**
 * @brief Return true when the diameter of a stop window does not exceed the
 * maximum distance
 * @details Two points farther apart than the maximum distance settle the
 * answer, which a single exact sign shows for an object on the move. The sum
 * of the two greatest distances from the anchor settles it when it stays
 * below the maximum distance by the margin, which it does for an object at
 * rest. Only a window between the two reads every pair of its points, so the
 * answer is always the one the exact signs of the pairs give
 * @param[in,out] win Stop window
 * @param[in] start,end Indexes of the first and last points of the window
 */
static bool
stopwindow_within(StopWindow *win, int start, int end)
{
  if ((win->reach_start != start || win->reach_end != end - 1) &&
      points_beyond(&win->points[start], &win->points[end], win->maxdist,
        win->geodetic))
    return false;
  stopwindow_reach(win, start, end);
  if (win->reach_beyond)
    return false;
  if (win->reach1 + win->reach2 <= win->maxdist - win->margin)
    return true;
  stopwindow_pairs(win, start, end);
  return ! win->diam_beyond;
}

/**
 * @brief Return the subsequences where the temporal value stays within an area
 * with a given maximum size for at least the specified duration
 * @details This is an iterator function.
 * @param[in] seq Temporal sequence
 * @param[in] maxdist Maximum distance
 * @param[in] mintunits Minimum duration
 * @param[out] result Resulting sequences
 * @pre The temporal sequence is not instantaneous
 */
int
tpointseq_stops_iter(const TSequence *seq, double maxdist, int64 mintunits,
  TSequence **result)
{
  assert(seq); assert(seq->count > 1);
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  assert(tpoint_type(seq->temptype) || seq->temptype == T_TNPOINT
#if CBUFFER
    || seq->temptype == T_TCBUFFER
#endif
#if POSE
    || seq->temptype == T_TPOSE
#endif
    );

  bool geodetic = MEOS_FLAGS_GET_GEODETIC(seq->flags);
  /* The points the sequence takes, read once: the window is the slice of them
   * the two indexes below delimit */
  POINT2D *points = tspatialseq_points(seq);
  if (! points)
    return 0;

  StopWindow win;
  win.points = points;
  win.geodetic = geodetic;
  win.maxdist = maxdist;
  win.margin = maxdist * STOPS_REL_MARGIN +
    (geodetic ? STOPS_GEOD_MARGIN : STOPS_ABS_MARGIN);
  win.reach_start = win.reach_end = -1;
  win.reach1 = win.reach2 = 0.0;
  win.reach_beyond = false;
  win.diam_start = win.diam_end = -1;
  win.diam_beyond = false;

  /* The window runs from the start to the end instant and grows while the
   * value stays within the area. When the value leaves the area at the end
   * instant, the instants before it are the longest stay beginning at the
   * start. A stay of two instants or more lasting the minimum duration is a
   * stop, and the search resumes at the end instant. A shorter stay is not,
   * and no stop begins at the start, so the window gives up its first
   * instants until it lies within the area again: a stay beginning at any
   * later instant is then examined whole. A stop takes the bound of the
   * sequence at the first or the last instant, which the sequence may
   * exclude, and holds every other instant it spans. */
  int start = 0, nseqs = 0;
  for (int end = 1; end < seq->count; end++)
  {
    if (stopwindow_within(&win, start, end))
      continue;
    if (end - 1 > start && TSEQUENCE_INST_N(seq, end - 1)->t -
        TSEQUENCE_INST_N(seq, start)->t >= mintunits)
    {
      result[nseqs++] = tsequence_subseq(seq, start, end - 1,
        (start == 0) ? seq->period.lower_inc : true, true);
      start = end;
      continue;
    }
    do
      start++;
    while (start < end && ! stopwindow_within(&win, start, end));
  }
  pfree(points);

  /* The window reaching the last instant lies within the area */
  int last = seq->count - 1;
  if (last > start && TSEQUENCE_INST_N(seq, last)->t -
      TSEQUENCE_INST_N(seq, start)->t >= mintunits)
    result[nseqs++] = tsequence_subseq(seq, start, last,
      (start == 0) ? seq->period.lower_inc : true, seq->period.upper_inc);
  return nseqs;
}

/*****************************************************************************
 * Non self-intersecting (a.k.a. simple) functions
 *****************************************************************************/

/**
 * @brief Return a temporal point sequence with discrete or step
 * interpolation split into an array of non self-intersecting fragments
 * @param[in] seq Temporal point
 * @param[out] count Number of elements in the resulting array
 * @return Boolean array determining the instant numbers at which the
 * discrete sequence must be split
 * @pre The temporal point has at least 2 instants
 */
static bool *
tpointseq_discstep_find_splits(const TSequence *seq, int *count)
{
  assert(! MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  assert(seq->count > 1);
  /* bitarr is an array of bool for collecting the splits */
  bool *bitarr = palloc0(sizeof(bool) * seq->count);
  int numsplits = 0;
  int start = 0, end = seq->count - 1;
  /* Do not account for the last instant of a sequence with step interpolation
   * and exclusive upper bound, since its last two instants have equal value */
  if (! seq->period.upper_inc)
    end--;
  while (start < end)
  {
    /* Find intersections in the piece defined by start and end in a
     * breadth-first search */
    int j = start, k = start + 1;
    Datum value1 = tinstant_value_p(TSEQUENCE_INST_N(seq, j));
    Datum value2 = tinstant_value_p(TSEQUENCE_INST_N(seq, k));
    while (true)
    {
      if (datum_point_eq(value1, value2))
      {
        /* Set the new start */
        bitarr[k] = true;
        numsplits++;
        start = k;
        break;
      }
      if (j < k - 1)
      {
        j++;
        value1 = tinstant_value_p(TSEQUENCE_INST_N(seq, j));
      }
      else
      {
        k++;
        if (k > end)
          break;
        j = start;
        value1 = tinstant_value_p(TSEQUENCE_INST_N(seq, j));
        value2 = tinstant_value_p(TSEQUENCE_INST_N(seq, k));
      }
    }
    if (k > end)
      break;
  }
  *count = numsplits;
  return bitarr;
}

/**
 * @brief Return a temporal point sequence with linear interpolation split into
 * an array of non self-intersecting fragments
 * @note The function works only on 2D even if the input points are in 3D
 * @param[in] seq Temporal point
 * @param[out] count Number of elements in the resulting array
 * @return Boolean array determining the instant numbers at which the
 * sequence must be split
 * @pre The input sequence has at least 3 instants
 */
static bool *
tpointseq_linear_find_splits(const TSequence *seq, int *count)
{
  assert(seq->count >= 2);
  const POINT2D **points = palloc(sizeof(POINT2D *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    points[i] = tpointinst_point2d(TSEQUENCE_INST_N(seq, i));
  bool *result = pointarr_find_splits(points, seq->count, count);
  pfree(points);
  return result;
}

/*****************************************************************************
 * Functions for testing whether a temporal point is simple and for spliting
 * a temporal point into an array of temporal points that are simple.
 * A temporal point is simple if all its components are non self-intersecting.
 * - a temporal point instant is simple
 * - a temporal point discrete sequence is simple if it is non
 *   self-intersecting
 * - a temporal point continuous sequence is simple if it is non
 *   self-intersecting and do not have stationary segments
 * - a temporal point sequence set is simple if every composing sequence is
 *   simple even if two composing sequences intersect
 *****************************************************************************/

/**
 * @brief Return true if a temporal point does not self-intersect
 * @param[in] seq Temporal point
 * @pre The temporal point sequence has discrete or step interpolation
 */
static bool
tpointseq_discstep_is_simple(const TSequence *seq)
{
  assert(seq->count > 1);
  Datum *points = palloc(sizeof(Datum) * seq->count);
  /* Add the last value only if inclusive upper bound */
  int count = 0;
  for (int i = 0; i < seq->count - 1; i++)
    points[count++] = tinstant_value_p(TSEQUENCE_INST_N(seq, i));
  if (seq->period.upper_inc)
    points[count++] = tinstant_value_p(TSEQUENCE_INST_N(seq, seq->count - 1));
  datumarr_sort(points, count, temptype_basetype(seq->temptype));
  bool found = false;
  for (int i = 1; i < count; i++)
  {
    if (datum_point_eq(points[i - 1], points[i]))
    {
      found = true;
      break;
    }
  }
  pfree(points);
  return ! found;
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return true if a temporal point does not self-intersect
 * @param[in] seq Temporal point
 * @csqlfn #Tpoint_is_simple()
 */
bool
tpointseq_is_simple(const TSequence *seq)
{
  assert(seq); assert(tpoint_type(seq->temptype));
  /* Instantaneous sequence */
  if (seq->count == 1)
    return true;

  if (! MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    return tpointseq_discstep_is_simple(seq);

  int numsplits;
  bool *splits = tpointseq_linear_find_splits(seq, &numsplits);
  pfree(splits);
  return (numsplits == 0);
}

/**
 * @ingroup meos_internal_geo_accessor
 * @brief Return true if a temporal point does not self-intersect
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tpoint_is_simple()
 */
bool
tpointseqset_is_simple(const TSequenceSet *ss)
{
  assert(ss); assert(tpoint_type(ss->temptype));
  bool result = true;
  for (int i = 0; i < ss->count; i++)
  {
    result &= tpointseq_is_simple(TSEQUENCESET_SEQ_N(ss, i));
    if (! result)
      break;
  }
  return result;
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return true if a temporal point does not self-intersect
 * @param[in] temp Temporal point
 * @csqlfn #Tpoint_is_simple()
 */
bool
tpoint_is_simple(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, false);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return true;
    case TSEQUENCE:
      return tpointseq_is_simple((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tpointseqset_is_simple((TSequenceSet *) temp);
  }
}

/*****************************************************************************/

/**
 * @brief Return a temporal point discrete sequence split into an array of non
 * self-intersecting fragments
 * @param[in] seq Temporal point
 * @param[in] splits Bool array stating the splits
 * @param[in] count Number of elements in the resulting array
 * @pre The sequence has at least two instants
 */
static TSequence **
tpointseq_disc_split(const TSequence *seq, bool *splits, int count)
{
  assert(seq); assert(splits); assert(seq->count > 1);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  TSequence **result = palloc(sizeof(TSequence *) * count);
  /* Create the splits */
  int start = 0, nseqs = 0;
  while (start < seq->count)
  {
    int end = start + 1;
    while (end < seq->count && ! splits[end])
      end++;
    /* Construct piece from start to end */
    for (int j = 0; j < end - start; j++)
      instants[j] = (TInstant *) TSEQUENCE_INST_N(seq, j + start);
    result[nseqs++] = tsequence_make(instants, end - start, true, true,
      DISCRETE, NORMALIZE_NO);
    /* Continue with the next split */
    start = end;
  }
  pfree(instants);
  return result;
}

/**
 * @brief Return a temporal point split into an array of non self-intersecting
 * fragments
 * @param[in] seq temporal point sequence
 * @param[in] splits Bool array stating the splits
 * @param[in] count Number of elements in the resulting array
 * @note This function is called for each sequence of a sequence set
 */
static TSequence **
tpointseq_cont_split(const TSequence *seq, bool *splits, int count)
{
  assert(seq); assert(splits); assert(seq->count > 2);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  bool linear = MEOS_FLAGS_LINEAR_INTERP(seq->flags);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  TSequence **result = palloc(sizeof(TSequence *) * count);
  /* Create the splits */
  int start = 0, nseqs = 0;
  while (start < seq->count - 1)
  {
    int end = start + 1;
    while (end < seq->count - 1 && ! splits[end])
      end++;
    /* Construct fragment from start to end inclusive */
    for (int j = 0; j <= end - start; j++)
      instants[j] = (TInstant *) TSEQUENCE_INST_N(seq, j + start);
    bool lower_inc1 = (start == 0) ? seq->period.lower_inc : true;
    bool upper_inc1 = (end == seq->count - 1) ?
      seq->period.upper_inc && ! splits[seq->count - 1] : false;
    /* The last two values of sequences with step interpolation and
     * exclusive upper bound must be equal */
    bool tofree = false;
    if (! linear && ! upper_inc1 &&
      ! datum_point_eq(tinstant_value_p(instants[end - start - 1]),
      tinstant_value_p(instants[end - start])))
    {
      Datum value = tinstant_value_p(instants[end - start - 1]);
      TimestampTz t = (instants[end - start])->t;
      instants[end - start] = tinstant_make(value, seq->temptype, t);
      tofree = true;
      upper_inc1 = false;
    }
    result[nseqs++] = tsequence_make(instants, end - start + 1, lower_inc1,
      upper_inc1, linear ? LINEAR : STEP, NORMALIZE_NO);
    if (tofree)
      /* Free the last instant created for the step interpolation */
      pfree(instants[end - start]);
    /* Continue with the next split */
    start = end;
  }
  if (nseqs < count)
  {
    /* Construct last fragment containing the last instant of sequence */
    if (seq->count - start > 1 || seq->period.upper_inc)
    {
      instants[0] = (TInstant *) TSEQUENCE_INST_N(seq, seq->count - 1);
      result[nseqs++] = tsequence_make(instants, seq->count - start, true,
        seq->period.upper_inc, linear, NORMALIZE_NO);
    }
  }
  pfree(instants);
  return result;
}

/**
 * @ingroup meos_internal_geo_transf
 * @brief Return a temporal point sequence split into an array of non
 * self-intersecting fragments
 * @param[in] seq temporal point sequence
 * @param[out] count Number of elements in the resulting array
 * @note This function is called for each sequence of a sequence set
 * @csqlfn #Tpoint_make_simple()
 */
TSequence **
tpointseq_make_simple(const TSequence *seq, int *count)
{
  assert(seq); assert(count); assert(tpoint_type(seq->temptype));
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  TSequence **result;
  /* Special cases when the input sequence has 1 or 2 instants */
  if ((interp == DISCRETE && seq->count == 1) ||
      (interp != DISCRETE && seq->count <= 2))
  {
    result = palloc(sizeof(TSequence *));
    result[0] = tsequence_copy(seq);
    *count = 1;
    return result;
  }

  int numsplits;
  bool *splits = (interp == LINEAR) ?
    tpointseq_linear_find_splits(seq, &numsplits) :
    tpointseq_discstep_find_splits(seq, &numsplits);
  if (numsplits == 0)
  {
    result = palloc(sizeof(TSequence *));
    result[0] = tsequence_copy(seq);
    *count = 1;
    pfree(splits);
    return result;
  }

  result = (interp == DISCRETE) ?
    tpointseq_disc_split(seq, splits, numsplits + 1) :
    tpointseq_cont_split(seq, splits, numsplits + 1);
  *count = numsplits + 1;
  pfree(splits);
  return result;
}

/**
 * @ingroup meos_internal_geo_transf
 * @brief Return a temporal point sequence set split into an array of non
 * self-intersecting fragments
 * @param[in] ss Temporal point sequence set
 * @param[out] count Number of elements in the output array
 * @csqlfn #Tpoint_make_simple()
 */
TSequence **
tpointseqset_make_simple(const TSequenceSet *ss, int *count)
{
  assert(ss); assert(count); assert(tpoint_type(ss->temptype));
  /* Singleton sequence set */
  if (ss->count == 1)
    return tpointseq_make_simple(TSEQUENCESET_SEQ_N(ss, 0), count);

  /* General case */
  TSequence ***sequences = palloc0(sizeof(TSequence **) * ss->count);
  int *nseqs = palloc0(sizeof(int) * ss->count);
  int totalseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    sequences[i] = tpointseq_make_simple(TSEQUENCESET_SEQ_N(ss, i), &nseqs[i]);
    totalseqs += nseqs[i];
  }
  assert(totalseqs > 0);
  *count = totalseqs;
  return tseqarr2_to_tseqarr(sequences, nseqs, ss->count, totalseqs);
}

/**
 * @ingroup meos_geo_transf
 * @brief Return a temporal point split into an array of non self-intersecting
 * fragments
 * @param[in] temp Temporal point
 * @param[out] count Number of elements in the output array
 * @see #tpointseq_make_simple
 * @see #tpointseqset_make_simple
 * @csqlfn #Tpoint_make_simple()
 */
Temporal **
tpoint_make_simple(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
    {
      Temporal **result = palloc0(sizeof(TInstant *));
      result[0] = (Temporal *) tinstant_copy((TInstant *) temp);
      *count = 1;
      return result;
    }
    case TSEQUENCE:
      return (Temporal **) tpointseq_make_simple((TSequence *) temp, count);
    default: /* TSEQUENCESET */
      return (Temporal **) tpointseqset_make_simple((TSequenceSet *) temp, count);
  }
}

/*****************************************************************************/
