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
 * @brief Box holding the transform of every position of a box
 * @details The image of a box is no box, and its extremes are not those of the
 * corners. A transformation is taken apart into the three maps below, each of
 * which answers a box holding the image of a box.
 *
 * - From a projected system to its longitudes and latitudes, and back. A
 *   coordinate of the image has no extreme inside the box, the projection being
 *   one to one and smooth there, and along an edge it has one only at an end or
 *   where the edge is tangent to an axis of the other system. For the
 *   projections of #PJRegionKind these positions are known: the central
 *   meridian and the equator, the meridians a multiple of a right angle off the
 *   central one, or the pole.
 * - From the longitudes and latitudes of one datum to those of another. PROJ
 *   keeps several operations and picks one for each position, so the box holds
 *   the displacement of every operation whose area meets it, and of the one
 *   for a position in no area. A displacement is sampled, and its box takes
 *   half the spread of the samples on each side.
 *
 * Any other transformation is sampled along the edges of the box, whose image
 * takes on each side the largest second difference of the samples: the error of
 * the chord of a smooth curve is an eighth of it, and a jump between two
 * operations is no larger. Where an extreme may be inside the box, which is so
 * for geocentric coordinates, and where the map ends within the box, lines
 * through the box are sampled as well, up to the end of the map.
 */

#include "geo/pj_region.h"

/* C */
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
/* PROJ */
#include <proj.h>
/* MEOS */
#include <meos.h>
#include <meos_internal_geo.h>
#include "geo/tspatial.h"

/* Part of a bound by which the results of PROJ are rounded outward */
#define PJ_REGION_ROUND 1e-11
/* Intervals of an edge of a box whose transformation is sampled */
#define PJ_REGION_EDGE 20
/* Intervals of a side of a box between the lines sampled through it */
#define PJ_REGION_LINES 10
/* Halvings of an interval where the map ends */
#define PJ_REGION_HALVINGS 40
/* Intervals of a side of a box where a change of datum is sampled */
#define PJ_REGION_DATUM 6
/* Longitudes at which a box is asked whether it holds a pole, when its
 * transformation is sampled */
#define PJ_REGION_POLE 36
/* The same where the map ends within the box */
#define PJ_REGION_RIM 360
/* Part of a right angle by which a position beside a pole is off it */
#define PJ_REGION_BESIDE 1e-8
/* Largest longitude from the central meridian, in degrees, for which the
 * series of a transverse projection are read */
#define PJ_REGION_TM_REACH 80.0
/* Part of a right angle beyond which a latitude is about a pole, a tenth of a
 * degree from it */
#define PJ_REGION_NEAR_POLE (1.0 - 0.1 / 90.0)
/* Displacement in longitude of a change of datum, in degrees, which is
 * reached about a pole alone */
#define PJ_REGION_ABOUT_POLE 0.1

/* The projections whose extremes along the edges of a box are known */
typedef enum
{
  PJ_REGION_NONE,         /* any other system */
  PJ_REGION_LONLAT,       /* longitudes and latitudes */
  PJ_REGION_CYLINDRICAL,  /* x read from the longitude, y from the latitude */
  PJ_REGION_TRANSVERSE,   /* symmetric about the meridian and the equator */
  PJ_REGION_CONIC,        /* the meridians are lines meeting at a point */
  PJ_REGION_POLAR,        /* the same with the whole turn about the pole */
} PJRegionKind;

/* One of the two systems of a transformation */
typedef struct
{
  PJRegionKind kind;
  PJ *base;       /* its longitudes and latitudes */
  PJ *proj;       /* from these to the system, NULL when it is their own */
  double turn;    /* whole turn in the unit of its longitudes, 0 in a map */
  double pm;      /* longitude of its prime meridian */
  double lon0;    /* central meridian */
  double n;       /* turn of a meridian in the map for one degree, conic ones */
  double apex;    /* y of the point where the meridians meet, conic ones */
} PJRegionSystem;

struct PJRegion
{
  PJRegionSystem from;
  PJRegionSystem to;
  bool same;            /* the two systems have one datum */
  bool inside;          /* the image of a box may have extremes inside it */
  int count;            /* operations between the two systems */
  PJ **ops;
  GBOX *areas;          /* area of each in the first system */
  int outside;          /* the one for a position in no area, -1 when none */
};

/*****************************************************************************
 * Positions and boxes
 *****************************************************************************/

/**
 * @brief Transform a position, returning false when PROJ answers none
 */
static bool
pj_region_point(PJ *pj, PJ_DIRECTION dir, POINT3D in, POINT3D *out)
{
  PJ_COORD c = proj_trans(pj, dir, proj_coord(in.x, in.y, in.z, 0));
  *out = (POINT3D) {c.xyz.x, c.xyz.y, c.xyz.z};
  if (isfinite(out->x) && isfinite(out->y) && isfinite(out->z))
    return true;
  proj_errno_reset(pj);
  return false;
}

/**
 * @brief Return the difference of two longitudes in the half turn about 0
 */
static double
pj_region_turn(double d)
{
  return d - 360.0 * rint(d / 360.0);
}

/**
 * @brief Set a box to hold nothing
 */
static void
pj_region_empty(GBOX *box)
{
  gbox_init(box);
  FLAGS_SET_Z(box->flags, 1);
  box->xmin = box->ymin = box->zmin = INFINITY;
  box->xmax = box->ymax = box->zmax = -INFINITY;
  return;
}

/**
 * @brief Move the X and Y bounds of a box outward by the rounding of PROJ
 */
static void
pj_region_round(GBOX *box)
{
  gbox_expand_xyzm(box,
    PJ_REGION_ROUND * fmax(fabs(box->xmin), fabs(box->xmax)),
    PJ_REGION_ROUND * fmax(fabs(box->ymin), fabs(box->ymax)), 0, 0);
  return;
}

/**
 * @brief Make a box of longitudes and latitudes hold every longitude, and the
 * poles when they are within it
 */
static void
pj_region_every_longitude(GBOX *box, const bool *pole)
{
  box->xmin = -180.0;
  box->xmax = 180.0;
  if (pole[0])
    box->ymin = -90.0;
  if (pole[1])
    box->ymax = 90.0;
  return;
}

/*****************************************************************************
 * Systems
 *****************************************************************************/

/**
 * @brief Return a transformation taking x before y, destroying the one given
 * @errval NULL
 */
static PJ *
pj_region_normalize(PJ_CONTEXT *ctx, PJ *pj)
{
  if (! pj)
    return NULL;
  PJ *result = proj_normalize_for_visualization(ctx, pj);
  proj_destroy(pj);
  return result;
}

/**
 * @brief Return the kind of a projection from the code EPSG gives its method
 */
static PJRegionKind
pj_region_method(int code)
{
  switch (code)
  {
    case 9804: /* Mercator (variant A) */
    case 9805: /* Mercator (variant B) */
    case 1044: /* Mercator (variant C) */
    case 1024: /* Popular Visualisation Pseudo Mercator */
    case 1028: /* Equidistant Cylindrical */
    case 1029: /* Equidistant Cylindrical (Spherical) */
    case 9834: /* Lambert Cylindrical Equal Area (Spherical) */
    case 9835: /* Lambert Cylindrical Equal Area */
      return PJ_REGION_CYLINDRICAL;
    case 9807: /* Transverse Mercator */
    case 9808: /* Transverse Mercator (South Orientated) */
    case 9806: /* Cassini-Soldner */
      return PJ_REGION_TRANSVERSE;
    case 9801: /* Lambert Conic Conformal (1SP) */
    case 1102: /* Lambert Conic Conformal (1SP variant B) */
    case 9802: /* Lambert Conic Conformal (2SP) */
    case 9803: /* Lambert Conic Conformal (2SP Belgium) */
    case 1051: /* Lambert Conic Conformal (2SP Michigan) */
    case 9822: /* Albers Equal Area */
      return PJ_REGION_CONIC;
    case 9810: /* Polar Stereographic (variant A) */
    case 9829: /* Polar Stereographic (variant B) */
    case 9830: /* Polar Stereographic (variant C) */
      return PJ_REGION_POLAR;
    default:
      return PJ_REGION_NONE;
  }
}

/**
 * @brief Read the longitude the parameters of a projection state, in degrees
 */
static bool
pj_region_central_meridian(PJ_CONTEXT *ctx, const PJ *op, double *lon0)
{
  bool found = false;
  int count = proj_coordoperation_get_param_count(ctx, op);
  for (int i = 0; i < count; i++)
  {
    const char *name = NULL;
    double value, conv;
    if (proj_coordoperation_get_param(ctx, op, i, &name, NULL, NULL, &value,
        NULL, &conv, NULL, NULL, NULL, NULL) && name &&
        strncmp(name, "Longitude of", 12) == 0)
    {
      *lon0 = value * conv * 180.0 / M_PI;
      found = true;
    }
  }
  return found;
}

/**
 * @brief Set the turn of the meridians of a conic projection and the point
 * where they meet
 * @details The central meridian is a vertical line of the map and the one a
 * degree off it a line turned by #PJRegionSystem.n degrees
 */
static bool
pj_region_conic(PJRegionSystem *s)
{
  POINT3D a, b, c, d;
  if (! pj_region_point(s->proj, PJ_FWD, (POINT3D) {s->lon0, 10, 0}, &a) ||
      ! pj_region_point(s->proj, PJ_FWD, (POINT3D) {s->lon0, 11, 0}, &b) ||
      ! pj_region_point(s->proj, PJ_FWD, (POINT3D) {s->lon0 + 1, 10, 0}, &c) ||
      ! pj_region_point(s->proj, PJ_FWD, (POINT3D) {s->lon0 + 1, 11, 0}, &d))
    return false;
  double turn = atan2(d.y - c.y, d.x - c.x) -
    atan2(b.y - a.y, b.x - a.x);
  s->n = fabs(pj_region_turn(turn * 180.0 / M_PI));
  s->apex = c.y + (a.x - c.x) * (d.y - c.y) / (d.x - c.x);
  return s->n > 0 && isfinite(s->apex);
}

/**
 * @brief Return the whole turn in the unit of the axes of a geographic system,
 * 360 for degrees and 400 for grads
 */
static double
pj_region_whole_turn(PJ_CONTEXT *ctx, const PJ *crs)
{
  PJ *cs = proj_crs_get_coordinate_system(ctx, crs);
  double conv = 0.0;
  bool found = cs && proj_cs_get_axis_info(ctx, cs, 0, NULL, NULL, NULL, &conv,
    NULL, NULL, NULL) && conv > 0.0;
  proj_destroy(cs);
  double result = found ? 2.0 * M_PI / conv : 360.0;
  return fabs(result - 360.0) < 1e-6 ? 360.0 : result;
}

/**
 * @brief Return the longitude of the prime meridian of a geographic system
 * from Greenwich, in degrees
 */
static double
pj_region_prime_meridian(PJ_CONTEXT *ctx, const PJ *crs)
{
  double result = 0.0, conv = 0.0;
  PJ *meridian = proj_get_prime_meridian(ctx, crs);
  if (! meridian || ! proj_prime_meridian_get_parameters(ctx, meridian, &result,
      &conv, NULL))
    result = 0.0;
  proj_destroy(meridian);
  return result * conv * 180.0 / M_PI;
}

/**
 * @brief Read a system of a transformation
 * @param[in] ctx PROJ context
 * @param[in] crs System, may be NULL
 * @param[out] s Result, of the kind #PJ_REGION_NONE when it is any other
 */
static void
pj_region_system(PJ_CONTEXT *ctx, const PJ *crs, PJRegionSystem *s)
{
  memset(s, 0, sizeof(PJRegionSystem));
  s->kind = PJ_REGION_NONE;
  PJ_TYPE type = crs ? proj_get_type(crs) : PJ_TYPE_UNKNOWN;
  if (type == PJ_TYPE_GEOGRAPHIC_2D_CRS || type == PJ_TYPE_GEOGRAPHIC_3D_CRS)
  {
    s->base = proj_clone(ctx, crs);
    if (! s->base)
      return;
    s->turn = pj_region_whole_turn(ctx, crs);
    s->pm = pj_region_prime_meridian(ctx, crs);
    if (s->turn == 360.0)
      s->kind = PJ_REGION_LONLAT;
    return;
  }
  if (type != PJ_TYPE_PROJECTED_CRS)
    return;

  /* The projection and its central meridian */
  PJ *op = proj_crs_get_coordoperation(ctx, crs);
  const char *code = NULL;
  PJRegionKind kind = PJ_REGION_NONE;
  if (op && proj_coordoperation_get_method_info(ctx, op, NULL, NULL, &code) &&
      code)
    kind = pj_region_method(atoi(code));
  if (kind != PJ_REGION_NONE &&
      ! pj_region_central_meridian(ctx, op, &s->lon0))
    kind = PJ_REGION_NONE;
  proj_destroy(op);
  if (kind == PJ_REGION_NONE)
    return;

  s->base = proj_get_source_crs(ctx, crs);
  if (! s->base || proj_get_type(s->base) != PJ_TYPE_GEOGRAPHIC_2D_CRS)
    return;
  s->proj = pj_region_normalize(ctx,
    proj_create_crs_to_crs_from_pj(ctx, s->base, crs, NULL, NULL));
  s->pm = pj_region_prime_meridian(ctx, s->base);
  if (! s->proj || ! proj_degree_input(s->proj, PJ_FWD))
    return;
  if (kind == PJ_REGION_POLAR)
    s->n = 1.0;
  else if (kind == PJ_REGION_CONIC && ! pj_region_conic(s))
    return;
  s->kind = kind;
  return;
}

/*****************************************************************************
 * From longitudes and latitudes to a projected system, and back
 *****************************************************************************/

/**
 * @brief Set a box of a projected system to hold the image of a box of
 * longitudes and latitudes
 * @return False when the box is outside what is known of the projection
 */
static bool
pj_region_project(const PJRegionSystem *s, const GBOX *box, GBOX *result)
{
  double xs[12] = {box->xmin, box->xmax}, ys[3] = {box->ymin, box->ymax, 0};
  int nx = 2, ny = (box->ymin < 0 && box->ymax > 0) ? 3 : 2;
  /* The central meridian in the turn of the box */
  double mid = (box->xmin + box->xmax) / 2;
  double lon0 = mid + pj_region_turn(s->lon0 - mid);
  double reach = fmax(fabs(box->xmin - lon0), fabs(box->xmax - lon0));
  if (reach > (s->kind == PJ_REGION_TRANSVERSE ? PJ_REGION_TM_REACH :
      s->kind == PJ_REGION_POLAR ? 360.0 : 180.0))
    return false;
  if (s->kind == PJ_REGION_TRANSVERSE && lon0 > box->xmin && lon0 < box->xmax)
    xs[nx++] = lon0;
  if (s->kind == PJ_REGION_CONIC || s->kind == PJ_REGION_POLAR)
  {
    for (int k = -4; k <= 4; k++)
    {
      double x = lon0 + k * 90.0 / s->n;
      if (x > box->xmin && x < box->xmax)
        xs[nx++] = x;
    }
  }
  pj_region_empty(result);
  for (int i = 0; i < nx; i++)
  {
    for (int j = 0; j < ny; j++)
    {
      POINT3D p;
      if (! pj_region_point(s->proj, PJ_FWD, (POINT3D) {xs[i], ys[j], 0}, &p))
        return false;
      gbox_merge_point3d(&p, result);
    }
  }
  pj_region_round(result);
  result->zmin = box->zmin;
  result->zmax = box->zmax;
  return true;
}

/**
 * @brief Set a box of longitudes and latitudes to hold the positions of a box
 * of a projected system
 * @details The longitudes follow one another from the central meridian, so
 * those past the antimeridian are beyond 180 or -180
 * @return False when the box is outside what is known of the projection
 */
static bool
pj_region_unproject(const PJRegionSystem *s, const GBOX *box, GBOX *result)
{
  double xs[3] = {box->xmin, box->xmax}, ys[3] = {box->ymin, box->ymax};
  POINT3D c, e, poles[2];
  int nx = 2, ny = 2;
  bool all = false, known[2], pole[2];
  if (! pj_region_point(s->proj, PJ_FWD, (POINT3D) {s->lon0, 0, 0}, &c))
    return false;
  double x0 = c.x, y0 = c.y;
  bool central = x0 >= box->xmin && x0 <= box->xmax;
  for (int i = 0; i < 2; i++)
  {
    known[i] = s->kind != PJ_REGION_CYLINDRICAL && pj_region_point(s->proj,
      PJ_FWD, (POINT3D) {s->lon0, i ? 90 : -90, 0}, &poles[i]);
    poles[i].z = box->zmin;
    pole[i] = known[i] && gbox_contains_point3d(box, &poles[i]);
  }
  if (s->kind == PJ_REGION_CYLINDRICAL)
  {
    /* The map is a turn wide, and past its edge comes its other side */
    if (! pj_region_point(s->proj, PJ_FWD, (POINT3D) {s->lon0 + 90, 0, 0}, &e))
      return false;
    double half = 2 * fabs(e.x - x0) * (1 - PJ_REGION_ROUND);
    all = box->xmin < x0 - half || box->xmax > x0 + half;
  }
  else if (s->kind == PJ_REGION_POLAR)
  {
    /* The projection is about the pole nearer to the equator in the map */
    if (! known[0] && ! known[1])
      return false;
    int i = ! known[0] || (known[1] &&
      fabs(poles[1].y - c.y) < fabs(poles[0].y - c.y));
    y0 = poles[i].y;
    /* The edge where the longitudes pass from 180 to -180 is across the pole
     * from the central meridian */
    all = central && ((box->ymin - y0) * (c.y - y0) < 0 ||
      (box->ymax - y0) * (c.y - y0) < 0);
  }
  else if (s->kind == PJ_REGION_CONIC)
  {
    /* The map is a sector of 180 n degrees on each side of the central
     * meridian, and past it comes its other side */
    y0 = s->apex;
    double down = c.y < y0 ? -1.0 : 1.0, turn = 0.0;
    for (int i = 0; i < 4; i++)
      turn = fmax(turn, fabs(atan2(xs[i & 1] - x0, down * (ys[i >> 1] - y0))));
    all = turn * 180.0 / M_PI >= 180.0 * s->n * (1 - PJ_REGION_ROUND) ||
      (central && (down * (box->ymin - y0) <= 0 ||
        down * (box->ymax - y0) <= 0));
  }
  if (s->kind != PJ_REGION_CYLINDRICAL)
  {
    if (x0 > box->xmin && x0 < box->xmax)
      xs[nx++] = x0;
    if (y0 > box->ymin && y0 < box->ymax)
      ys[ny++] = y0;
  }

  pj_region_empty(result);
  for (int i = 0; i < nx; i++)
  {
    for (int j = 0; j < ny; j++)
    {
      POINT3D p;
      /* The point within the box where both cross is on no edge */
      if (i == 2 && j == 2)
        continue;
      if (! pj_region_point(s->proj, PJ_INV, (POINT3D) {xs[i], ys[j], 0}, &p))
        return false;
      p.x = pj_region_turn(p.x - s->lon0);
      if (s->kind == PJ_REGION_TRANSVERSE && fabs(p.x) > PJ_REGION_TM_REACH &&
          ! pole[0] && ! pole[1])
        return false;
      p.x += s->lon0;
      gbox_merge_point3d(&p, result);
    }
  }
  pj_region_round(result);
  result->ymin = fmax(result->ymin, -90.0);
  result->ymax = fmin(result->ymax, 90.0);
  if (all || pole[0] || pole[1])
    pj_region_every_longitude(result, pole);
  result->zmin = box->zmin;
  result->zmax = box->zmax;
  return true;
}

/*****************************************************************************
 * From one datum to another
 *****************************************************************************/

/**
 * @brief Set the operations PROJ picks from between the two systems, each with
 * its area in the first one
 */
static void
pj_region_operations(PJ_CONTEXT *ctx, const PJ *from, const PJ *to,
  PJRegion *region)
{
  PJ_OPERATION_FACTORY_CONTEXT *factory =
    proj_create_operation_factory_context(ctx, NULL);
  if (! factory)
    return;
  /* As proj_create_crs_to_crs does, a grid being read from the network when
   * that is enabled. It may list operations whose grid is missing as well, and
   * passes over them */
  proj_operation_factory_context_set_spatial_criterion(ctx, factory,
    PROJ_SPATIAL_CRITERION_PARTIAL_INTERSECTION);
  proj_operation_factory_context_set_grid_availability_use(ctx, factory,
    proj_context_is_network_enabled(ctx) ?
      PROJ_GRID_AVAILABILITY_KNOWN_AVAILABLE :
      PROJ_GRID_AVAILABILITY_DISCARD_OPERATION_IF_MISSING_GRID);
  PJ_OBJ_LIST *list = proj_create_operations(ctx, from, to, factory);
  int count = list ? proj_list_get_count(list) : 0;
  region->ops = palloc0(sizeof(PJ *) * (count + 1));
  region->areas = palloc0(sizeof(GBOX) * (count + 1));
  for (int i = 0; i < count; i++)
  {
    PJ *op = proj_list_get(ctx, list, i);
    GBOX *area = &region->areas[region->count];
    double w, s, e, n;
    area->xmin = area->ymin = -INFINITY;
    area->xmax = area->ymax = INFINITY;
    /* PROJ states an unknown bound by -1000, and an area across the
     * antimeridian by a west bound beyond the east one. Such an area and that
     * of the whole world are left without bounds, so they meet every box */
    if (op && proj_get_area_of_use(ctx, op, &w, &s, &e, &n, NULL) &&
        w > -1000.0 && w < e && e - w < 360.0)
    {
      /* The area is in longitudes from Greenwich, and a system counts its own
       * from its prime meridian */
      GBOX lonlat = {0}, map;
      lonlat.xmin = w - region->from.pm; lonlat.ymin = s;
      lonlat.xmax = e - region->from.pm; lonlat.ymax = n;
      if (region->from.kind == PJ_REGION_LONLAT)
        *area = lonlat;
      else if (pj_region_project(&region->from, &lonlat, &map))
        *area = map;
    }
    bool grid = op && proj_coordoperation_get_grid_used_count(ctx, op) > 0;
    op = pj_region_normalize(ctx, op);
    if (! op)
      continue;
    /* PROJ takes the first one that reads no grid for a position in no area */
    if (! grid && region->outside < 0)
      region->outside = region->count;
    region->ops[region->count++] = op;
  }
  proj_list_destroy(list);
  proj_operation_factory_context_destroy(factory);
  return;
}

/**
 * @brief Extend a box of displacements by a box of samples of them, widened by
 * half its length on each side
 */
static void
pj_region_widen(GBOX *spread, GBOX *moves)
{
  gbox_expand_xyzm(spread, (spread->xmax - spread->xmin) / 2,
    (spread->ymax - spread->ymin) / 2, (spread->zmax - spread->zmin) / 2, 0);
  gbox_merge(spread, moves);
  return;
}

/**
 * @brief Extend the displacements of a change of datum by those of an operation
 * @details PROJ does not undo a projection exactly, its inverse of the
 * cylindrical equal-area one being a millimetre off. A displacement is thus
 * taken from the position the inverse of the first projection answers, and what
 * the inverse of the second one leaves is kept beside it. About a pole a
 * displacement takes any longitude, which is told and not measured.
 * @param[in] region Transformation
 * @param[in] op Operation
 * @param[in] box Box of longitudes, latitudes and heights
 * @param[in,out] moves Least and largest displacements
 * @param[in,out] rest Least and largest remains in the second system
 * @param[in,out] around Set when the displacements take every longitude
 * @return False when the operation leaves a position without an answer
 */
static bool
pj_region_displacement(const PJRegion *region, PJ *op, const GBOX *box,
  GBOX *moves, GBOX *rest, bool *around)
{
  GBOX spread, left;
  bool result = true;
  double shift = pj_region_turn(region->from.pm - region->to.pm);
  pj_region_empty(&spread);
  pj_region_empty(&left);
  int nz = box->zmin < box->zmax ? 2 : 1;
  for (int i = 0; i <= PJ_REGION_DATUM; i++)
  {
    for (int j = 0; j <= PJ_REGION_DATUM; j++)
    {
      for (int k = 0; k < nz; k++)
      {
        POINT3D p = {
          box->xmin + (box->xmax - box->xmin) * i / PJ_REGION_DATUM,
          box->ymin + (box->ymax - box->ymin) * j / PJ_REGION_DATUM,
          k ? box->zmax : box->zmin}, q = p, r;
        /* PROJ picks another operation where this one answers nothing */
        if ((region->from.proj &&
             (! pj_region_point(region->from.proj, PJ_FWD, p, &q) ||
              ! pj_region_point(region->from.proj, PJ_INV, q, &p))) ||
            ! pj_region_point(op, PJ_FWD, q, &q))
        {
          result = false;
          continue;
        }
        if (region->to.proj)
        {
          POINT3D map = q;
          if (! pj_region_point(region->to.proj, PJ_INV, map, &q) ||
              ! pj_region_point(region->to.proj, PJ_FWD, q, &r))
          {
            result = false;
            continue;
          }
          r = (POINT3D) {map.x - r.x, map.y - r.y, map.z - r.z};
          gbox_merge_point3d(&r, &left);
        }
        double lon = pj_region_turn(q.x - p.x - shift);
        if (fabs(lon) > PJ_REGION_ABOUT_POLE)
        {
          *around = true;
          lon = 0.0;
        }
        q = (POINT3D) {shift + lon, q.y - p.y, q.z - p.z};
        gbox_merge_point3d(&q, &spread);
      }
    }
  }
  if (spread.xmin > spread.xmax)
    return false;
  pj_region_widen(&spread, moves);
  if (region->to.proj)
    pj_region_widen(&left, rest);
  return result;
}

/**
 * @brief Return true when an area meets a box of the first system, and set
 * the last argument when it is known to hold the whole of it
 * @details PROJ reads a longitude stated beyond 180 or -180 in the turn of the
 * area
 */
static bool
pj_region_meets(const PJRegion *region, const GBOX *area, const GBOX *box,
  bool *whole)
{
  bool result = false;
  int turns = region->from.kind == PJ_REGION_LONLAT ? 1 : 0;
  for (int k = -turns; k <= turns; k++)
  {
    GBOX turned = *box;
    turned.xmin += 360.0 * k;
    turned.xmax += 360.0 * k;
    if (gbox_overlaps_2d(area, &turned))
      result = true;
    if (isfinite(area->xmin) && gbox_contains_2d(area, &turned))
      *whole = true;
  }
  return result;
}

/**
 * @brief Set a box of longitudes and latitudes of the second datum to hold the
 * positions of a box of those of the first one
 * @param[in] region Transformation
 * @param[in] source Box in the first system, as the areas are
 * @param[in] box Box of longitudes and latitudes
 * @param[out] result Result
 * @param[out] rest What to add to the image of the result in the second system
 * @return False when no operation answers a position of the box
 */
static bool
pj_region_datum(const PJRegion *region, const GBOX *source, const GBOX *box,
  GBOX *result, GBOX *rest)
{
  *result = *box;
  gbox_init(rest);
  if (region->same)
    return true;
  GBOX moves;
  pj_region_empty(&moves);
  if (region->to.proj)
    pj_region_empty(rest);
  /* PROJ takes the operation for a position in no area as well for one that no
   * other operation answers */
  bool covered = false, outside = false, around = false;
  for (int i = 0; i < region->count; i++)
  {
    bool whole = false;
    if (! pj_region_meets(region, &region->areas[i], source, &whole))
      continue;
    if (pj_region_displacement(region, region->ops[i], box, &moves, rest,
        &around) && whole)
      covered = true;
    outside |= (i == region->outside);
  }
  if (! covered && ! outside && region->outside >= 0)
    pj_region_displacement(region, region->ops[region->outside], box, &moves,
      rest, &around);
  if (moves.xmin > moves.xmax)
    return false;
  result->xmin += moves.xmin; result->xmax += moves.xmax;
  result->ymin += moves.ymin; result->ymax += moves.ymax;
  result->zmin += moves.zmin; result->zmax += moves.zmax;
  pj_region_round(result);
  result->ymin = fmax(result->ymin, -90.0);
  result->ymax = fmin(result->ymax, 90.0);
  /* About a pole a displacement takes every longitude */
  if (around || result->ymin < -PJ_REGION_NEAR_POLE * 90.0 ||
      result->ymax > PJ_REGION_NEAR_POLE * 90.0)
  {
    result->xmin = fmin(result->xmin, -180.0);
    result->xmax = fmax(result->xmax, 180.0);
  }
  return true;
}

/*****************************************************************************
 * Any other transformation
 *****************************************************************************/

/**
 * @brief Transform a position as #point4d_transf_pj does, returning false when
 * PROJ answers none
 */
static bool
pj_region_transform(const LWPROJ *pj, POINT3D in, POINT3D *out)
{
  POINT4D p = {in.x, in.y, in.z, 0};
  if (point4d_transf_errno(&p, true, pj))
    return false;
  *out = (POINT3D) {p.x, p.y, p.z};
  return isfinite(p.x) && isfinite(p.y) && isfinite(p.z);
}

/* The image of a box as the samples of a transformation state it */
typedef struct
{
  const LWPROJ *pj;
  double turn;      /* whole turn in the unit of the result, 0 in a map */
  GBOX box;         /* box of the samples */
  POINT3D margin;   /* largest second differences of the samples */
  bool all;         /* the longitudes pass over the end of the turn */
  bool cut;         /* the map ends within the box */
} PJRegionSample;

/**
 * @brief Extend the samples by the last position of the map from a position in
 * it to one past its end
 */
static void
pj_region_border(PJRegionSample *s, POINT3D in, POINT3D past)
{
  POINT3D p;
  for (int i = 0; i < PJ_REGION_HALVINGS; i++)
  {
    POINT3D mid = {(in.x + past.x) / 2, (in.y + past.y) / 2,
      (in.z + past.z) / 2};
    if (pj_region_transform(s->pj, mid, &p))
      in = mid;
    else
      past = mid;
  }
  if (pj_region_transform(s->pj, in, &p))
    gbox_merge_point3d(&p, &s->box);
  return;
}

/**
 * @brief Extend the samples by the image of a segment, and the margins by its
 * second differences
 */
static void
pj_region_segment(PJRegionSample *s, POINT3D a, POINT3D b)
{
  POINT3D q[3], last = a;
  int run = 0;
  for (int i = 0; i <= PJ_REGION_EDGE; i++)
  {
    double t = (double) i / PJ_REGION_EDGE;
    POINT3D p = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
      a.z + (b.z - a.z) * t};
    q[0] = q[1];
    q[1] = q[2];
    if (! pj_region_transform(s->pj, p, &q[2]))
    {
      s->cut = true;
      if (run > 0)
        pj_region_border(s, last, p);
      run = 0;
      last = p;
      continue;
    }
    if (run == 0 && i > 0)
      pj_region_border(s, p, last);
    last = p;
    gbox_merge_point3d(&q[2], &s->box);
    run++;
    if (run > 1 && s->turn > 0 && fabs(q[2].x - q[1].x) > s->turn / 2)
      s->all = true;
    if (run > 2)
    {
      s->margin.x = fmax(s->margin.x, fabs(q[0].x - 2 * q[1].x + q[2].x));
      s->margin.y = fmax(s->margin.y, fabs(q[0].y - 2 * q[1].y + q[2].y));
      s->margin.z = fmax(s->margin.z, fabs(q[0].z - 2 * q[1].z + q[2].z));
    }
  }
  return;
}

/**
 * @brief Extend the samples by those of the lines of a box along each of its
 * axes, its edges when there is one interval between them
 */
static void
pj_region_lines(PJRegionSample *s, const GBOX *box, int count)
{
  const double lo[3] = {box->xmin, box->ymin, box->zmin};
  double hi[3] = {box->xmax, box->ymax, box->zmax};
  for (int k = 0; k < 3; k++)
  {
    /* The line along the axis k at a place of the two others */
    int u = (k + 1) % 3, v = (k + 2) % 3;
    if (lo[k] == hi[k])
      continue;
    for (int i = 0; i <= (lo[u] < hi[u] ? count : 0); i++)
    {
      for (int j = 0; j <= (lo[v] < hi[v] ? count : 0); j++)
      {
        double a[3];
        a[k] = lo[k];
        a[u] = i == count ? hi[u] : lo[u] + (hi[u] - lo[u]) * i / count;
        a[v] = j == count ? hi[v] : lo[v] + (hi[v] - lo[v]) * j / count;
        POINT3D start = {a[0], a[1], a[2]};
        a[k] = hi[k];
        pj_region_segment(s, start, (POINT3D) {a[0], a[1], a[2]});
      }
    }
  }
  return;
}

/**
 * @brief Return true when a box holds a pole, which is a line in the map of
 * many projections, so the pole is asked for at several longitudes, more of
 * them where the end of the map may be that line, and beside it as well, since
 * an azimuthal projection answers none at the antipode of its center
 */
static bool
pj_region_sample_pole(const PJRegionSample *s, const GBOX *box, double lat)
{
  LWPROJ back = *s->pj;
  back.pipeline_is_forward = ! s->pj->pipeline_is_forward;
  int count = s->cut ? PJ_REGION_RIM : PJ_REGION_POLE;
  for (int i = 0; i < 2 * count; i++)
  {
    POINT3D p;
    double lon = s->turn * (i / 2) / count - s->turn / 2;
    if (pj_region_transform(&back,
          (POINT3D) {lon, i % 2 ? lat * (1 - PJ_REGION_BESIDE) : lat, 0}, &p))
    {
      p.z = box->zmin;
      if (gbox_contains_point3d(box, &p))
        return true;
    }
  }
  return false;
}

/**
 * @brief Set a box to hold the image of a box under any transformation, as far
 * as samples of it state it
 * @details What a transformation made from a pipeline is made of is unknown, so
 * lines through the box are sampled, and the result is in longitudes and
 * latitudes when PROJ states that it is in degrees
 */
static bool
pj_region_sample(const PJRegion *region, const LWPROJ *pj, const GBOX *box,
  GBOX *result)
{
  PJ_DIRECTION dir = pj->pipeline_is_forward ? PJ_FWD : PJ_INV;
  PJRegionSample s;
  memset(&s, 0, sizeof(PJRegionSample));
  s.pj = pj;
  s.turn = (region && region->to.turn > 0) ? region->to.turn :
    (proj_angular_output(pj->pj, dir) || proj_degree_output(pj->pj, dir)) ?
    360.0 : 0.0;
  pj_region_empty(&s.box);
  pj_region_lines(&s, box, 1);
  if (s.cut || ! region || region->inside)
    pj_region_lines(&s, box, PJ_REGION_LINES);
  double half = s.turn / 2, right = s.turn / 4;
  bool south = s.turn > 0 && pj_region_sample_pole(&s, box, -right);
  bool north = s.turn > 0 && pj_region_sample_pole(&s, box, right);
  if (s.box.xmin > s.box.xmax)
  {
    /* The map lies between the lines, and a pole alone is known to be in it */
    if (! south && ! north)
      return false;
    s.box.ymin = -right; s.box.ymax = right;
    s.box.zmin = box->zmin; s.box.zmax = box->zmax;
    south = north = true;
  }
  *result = s.box;
  gbox_expand_xyzm(result, s.margin.x, s.margin.y, s.margin.z, 0);
  if (s.turn > 0)
  {
    result->ymin = south ? -right : fmax(result->ymin, -right);
    result->ymax = north ? right : fmin(result->ymax, right);
    /* About a pole a change of datum takes every longitude, and an end of the
     * map over most of the turn may be the meridian where it is cut. No margin
     * is taken past the ends of the turn */
    if (s.all || result->ymin < -PJ_REGION_NEAR_POLE * right ||
        result->ymax > PJ_REGION_NEAR_POLE * right ||
        (s.cut && result->xmax - result->xmin > 1.5 * half) ||
        result->xmin < -half || result->xmax > half)
    {
      half *= 1 + PJ_REGION_ROUND;
      result->xmin = fmin(s.box.xmin, -half);
      result->xmax = fmax(s.box.xmax, half);
    }
  }
  return true;
}

/*****************************************************************************
 * Interface
 *****************************************************************************/

/**
 * @brief Return the system of a definition as #lwproj_from_str reads it, where
 * a string of parameters is a system and not an operation
 * @errval NULL
 */
static PJ *
pj_region_crs(PJ_CONTEXT *ctx, const char *def)
{
  if (strncmp(def, "+proj=", 6) != 0 || strstr(def, "type=crs"))
    return proj_create(ctx, def);
  char *crs = psprintf("%s +type=crs", def);
  PJ *result = proj_create(ctx, crs);
  pfree(crs);
  return result;
}

/**
 * @brief Return true when a system is a map or longitudes and latitudes, whose
 * transformations take the inside of a box inside the image of its edges
 */
static bool
pj_region_is_plane(const PJ *crs)
{
  PJ_TYPE type = crs ? proj_get_type(crs) : PJ_TYPE_UNKNOWN;
  return type == PJ_TYPE_GEOGRAPHIC_2D_CRS ||
    type == PJ_TYPE_GEOGRAPHIC_3D_CRS || type == PJ_TYPE_PROJECTED_CRS;
}

/**
 * @brief Return what the transformation between two systems is made of
 * @details The systems are read from the definitions #lwproj_from_str makes the
 * transformation from: those #proj_get_source_crs answers from a transformation
 * taking x before y have lost their identifier, from which PROJ chooses the
 * operations it lists
 * @param[in] from_def,to_def Definitions of the two systems
 */
PJRegion *
pj_region_make(const char *from_def, const char *to_def)
{
  assert(from_def); assert(to_def);
  PJ_CONTEXT *ctx = meos_proj_get_context();
  PJ_LOG_LEVEL level = proj_log_level(ctx, PJ_LOG_NONE);
  PJRegion *result = palloc0(sizeof(PJRegion));
  result->outside = -1;
  PJ *from = pj_region_crs(ctx, from_def);
  PJ *to = pj_region_crs(ctx, to_def);
  pj_region_system(ctx, from, &result->from);
  pj_region_system(ctx, to, &result->to);
  if (result->from.kind != PJ_REGION_NONE && result->to.kind != PJ_REGION_NONE)
  {
    result->same = proj_is_equivalent_to(result->from.base, result->to.base,
      PJ_COMP_EQUIVALENT_EXCEPT_AXIS_ORDER_GEOGCRS);
    if (! result->same)
      pj_region_operations(ctx, from, to, result);
  }
  result->inside = ! pj_region_is_plane(from) || ! pj_region_is_plane(to);
  proj_destroy(from);
  proj_destroy(to);
  proj_log_level(ctx, level);
  return result;
}

/**
 * @brief Destroy what a transformation is made of
 */
void
pj_region_destroy(PJRegion *region)
{
  if (! region)
    return;
  for (int i = 0; i < region->count; i++)
    proj_destroy(region->ops[i]);
  proj_destroy(region->from.base);
  proj_destroy(region->from.proj);
  proj_destroy(region->to.base);
  proj_destroy(region->to.proj);
  if (region->ops)
    pfree(region->ops);
  if (region->areas)
    pfree(region->areas);
  pfree(region);
  return;
}

/**
 * @brief Set a box to hold the transform of every position of a box
 * @param[in] region What the transformation is made of, NULL when unknown
 * @param[in] pj Transformation
 * @param[in] hasz True when the box has a Z dimension
 * @param[in] box Box
 * @param[out] result Result
 * @return False when PROJ transforms no position asked of the box
 * @note As #geodstbox_expand_space does for a distance, the result holds the
 * region and its longitudes are one interval
 */
bool
pj_region_box(const PJRegion *region, const LWPROJ *pj, bool hasz,
  const GBOX *box, GBOX *result)
{
  assert(pj); assert(box); assert(result);
  PJ_CONTEXT *ctx = meos_proj_get_context();
  PJ_LOG_LEVEL level = proj_log_level(ctx, PJ_LOG_NONE);
  GBOX source = *box, lonlat, moved, rest;
  /* The bounds are read as coordinates, and so are the areas they are compared
   * with, whether or not the box is geodetic */
  FLAGS_SET_GEODETIC(source.flags, 0);
  if (! hasz)
    source.zmin = source.zmax = 0.0;
  bool found = region && region->from.kind != PJ_REGION_NONE &&
    region->to.kind != PJ_REGION_NONE;
  if (found && region->from.kind == PJ_REGION_LONLAT)
    lonlat = source;
  else if (found)
    found = pj_region_unproject(&region->from, &source, &lonlat);
  found = found && pj_region_datum(region, &source, &lonlat, &moved,
    &rest);
  if (found && region->to.kind == PJ_REGION_LONLAT)
  {
    *result = moved;
    if (moved.xmin < -180.0 || moved.xmax > 180.0)
    {
      /* A longitude of a map is answered from -180 to 180, and one stated
       * beyond them either as it is or in the turn from -180 to 180 */
      bool map = region->from.kind != PJ_REGION_LONLAT;
      double half = region->same ? 180.0 : 180.0 * (1 + PJ_REGION_ROUND);
      result->xmin = map ? -half : fmin(moved.xmin, -half);
      result->xmax = map ? half : fmax(moved.xmax, half);
    }
  }
  else if (found && (found = pj_region_project(&region->to, &moved, result)))
  {
    result->xmin += rest.xmin; result->xmax += rest.xmax;
    result->ymin += rest.ymin; result->ymax += rest.ymax;
  }
  if (! found)
    found = pj_region_sample(region, pj, &source, result);
  proj_log_level(ctx, level);
  return found;
}
