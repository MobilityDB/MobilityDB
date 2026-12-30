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
 * @brief Functions for geometry/geography types corresponding to external
 * PostGIS functions in order to bypass the function manager in @p fmgr.c
 */

#include "geo/geo_funcs.h"
#include "geo/geo_dyadic.h"
#include "geo/postgis_funcs.h"

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
/* GEOS */
#include <geos_c.h>
/* PostgreSQL */
#include <postgres.h>
#include <common/pg_prng.h>
#include <varatt.h>
#include <pgtypes.h>
/* PostGIS */
#include <liblwgeom.h>
#include <liblwgeom_internal.h>
#include <gserialized2.h>
#include <lwgeom_log.h>
#include <intervaltree.h>
#include <lwgeom_geos.h>
#include <measures.h>
#include <measures3d.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/type_util.h"
#include "geo/meos_transform.h"
#include "geo/tgeo.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_spatialfuncs.h"

/* Modified version of PG_PARSER_ERROR */
#if MEOS
#define PG_PARSER_ERROR(lwg_parser_result) \
  do { \
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR, \
      "%s", lwg_parser_result.message); \
  } while(0);
#else
  #include <lwgeom_pg.h>
#endif /* MEOS */

/* Function not exported in liblwgeom.h */
extern int spheroid_init_from_srid(int32_t srid, SPHEROID *s);

/* Functions of lwgeodetic.h, declared here as tgeo_boxops.c declares its own:
 * that header redefines FP_TOLERANCE from 1e-12 to 5e-14, which would change
 * every comparison of this file that reads it */
extern int lwpoly_pt_outside(const LWPOLY *poly, POINT2D *pt_outside);
extern double longitude_degrees_normalize(double lon);
extern double ptarray_length_spheroid(const POINTARRAY *pa,
  const SPHEROID *s);

/**
 * @brief Initialize the earth model on which a geography is measured, the
 * spheroid of the SRID or, when it is not asked for, its sphere
 */
void
geog_measure_spheroid(int32_t srid, bool use_spheroid, SPHEROID *s)
{
  spheroid_init_from_srid(srid, s);
  if (! use_spheroid)
    s->a = s->b = s->radius;
  if (s->a == s->b)
    s->f = s->e_sq = 0.0;
  return;
}

/*****************************************************************************
 * Output functions for GBOX and BOX3D
 * Original MEOS functions
 *****************************************************************************/

#define MAX_LEN_BOX3D    255

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a PostGIS GBOX from the arguments
 * @param[in] hasz True if there is a Z dimension
 * @param[in] hasm True if there is a M dimension
 * @param[in] geodetic True if geodetic
 * @param[in] xmin,ymin,zmin,mmin Minimum bounds for the spatial dimensions
 * @param[in] xmax,ymax,zmax,mmax Maximum bounds for the spatial dimensions
 */
GBOX *
gbox_make(bool hasz, bool hasm, bool geodetic, double xmin, double xmax,
  double ymin, double ymax, double zmin, double zmax, double mmin,
  double mmax)
{
  /* Ensure the validity of the arguments: finite bounds, as #box3d_make
   * reads them; the bounds of a dimension the box lacks are not read */
  if (! ensure_finite(xmin) || ! ensure_finite(xmax) ||
      ! ensure_finite(ymin) || ! ensure_finite(ymax) ||
      ! ensure_finite(zmin) || ! ensure_finite(zmax) ||
      ! ensure_finite(mmin) || ! ensure_finite(mmax))
    return NULL;
  if (! ensure_finite(xmin) || ! ensure_finite(xmax) ||
      ! ensure_finite(ymin) || ! ensure_finite(ymax) ||
      (hasz && (! ensure_finite(zmin) || ! ensure_finite(zmax))) ||
      (hasm && (! ensure_finite(mmin) || ! ensure_finite(mmax))))
    return NULL;

  GBOX *result = gbox_new(lwflags(hasz, hasm, geodetic));
  /* Process X min/max */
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
  if (hasm)
  {
    /* Process M min/max */
    result->mmin = double_zero_canon(Min(mmin, mmax));
    result->mmax = double_zero_canon(Max(mmin, mmax));
  }
  return result;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the string representation of a PostGIS GBOX
 * @param[in] bbox Box
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 */
char *
gbox_out(const GBOX *bbox, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  return cstring_size(gbox_to_string(bbox), size_out);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a PostGIS GBOX from its string representation
 * @param[in] str String
 * @details The format is `GBOX((xmin,ymin),(xmax,ymax))` for two dimensions
 * or `GBOX((xmin,ymin,zmin),(xmax,ymax,zmax))` for three dimensions, the
 * inverse of #gbox_out
 */
GBOX *
gbox_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);

  double xmin, ymin, zmin, xmax, ymax, zmax;
  if (sscanf(str, " GBOX((%lf,%lf,%lf),(%lf,%lf,%lf))",
      &xmin, &ymin, &zmin, &xmax, &ymax, &zmax) == 6)
    return gbox_make(true, false, false, xmin, xmax, ymin, ymax, zmin, zmax,
      0, 0);
  if (sscanf(str, " GBOX((%lf,%lf),(%lf,%lf))",
      &xmin, &ymin, &xmax, &ymax) == 4)
    return gbox_make(false, false, false, xmin, xmax, ymin, ymax, 0, 0, 0, 0);
  meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
    "Could not parse GBOX value: %s", str);
  return NULL;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a PostGIS BOX3D from the arguments
 * @param[in] xmin,ymin,zmin Minimum bounds for the spatial dimension
 * @param[in] xmax,ymax,zmax Maximum bounds for the spatial dimension
 * @param[in] srid SRID
 */
BOX3D *
box3d_make(double xmin, double xmax, double ymin, double ymax, double zmin,
  double zmax, int32 srid)
{
  /* Ensure the validity of the arguments: finite bounds, as #stbox_make
   * reads them */
  if (! ensure_finite(xmin) || ! ensure_finite(xmax) ||
      ! ensure_finite(ymin) || ! ensure_finite(ymax) ||
      ! ensure_finite(zmin) || ! ensure_finite(zmax))
    return NULL;
  if (! ensure_srid_valid(srid) ||
      ! ensure_finite(xmin) || ! ensure_finite(xmax) ||
      ! ensure_finite(ymin) || ! ensure_finite(ymax) ||
      ! ensure_finite(zmin) || ! ensure_finite(zmax))
    return NULL;

  /* Note: zero-fill is required here, just as in heap tuples */
  BOX3D *result = palloc0(sizeof(BOX3D));
  /* Process X min/max */
  result->xmin = double_zero_canon(Min(xmin, xmax));
  result->xmax = double_zero_canon(Max(xmin, xmax));
  /* Process Y min/max */
  result->ymin = double_zero_canon(Min(ymin, ymax));
  result->ymax = double_zero_canon(Max(ymin, ymax));
  /* Process Z min/max */
  result->zmin = double_zero_canon(Min(zmin, zmax));
  result->zmax = double_zero_canon(Max(zmin, zmax));
  /* Process SRID */
  result->srid = srid;
  return result;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the string representation of a PostGIS BOX3D
 * @param[in] bbox Box
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @details The format is `BOX3D(xmin ymin zmin,xmax ymax zmax)`, the one
 * PostGIS gives the @p box3d type it declares, so that a value printed here
 * is read back by a PostgreSQL session and the other way round. As PostGIS
 * does, the Z ordinates are always printed and the SRID never is. PostGIS
 * prints the ordinates with at most #OUT_DEFAULT_DECIMAL_DIGITS decimal
 * digits, which is thus the value of @p maxdd that reproduces its output
 * character for character
 */
char *
box3d_out(const BOX3D *bbox, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  /* Six ordinates of at most #OUT_MAX_BYTES_DOUBLE characters each, the
   * `BOX3D(` prefix, the five separators, the closing parenthesis and the
   * terminating null all fit in #MAX_LEN_BOX3D + 1 characters */
  char buf[MAX_LEN_BOX3D + 1];
  int len = 6;
  memcpy(buf, "BOX3D(", 6);
  len += lwprint_double(bbox->xmin, maxdd, buf + len);
  buf[len++] = ' ';
  len += lwprint_double(bbox->ymin, maxdd, buf + len);
  buf[len++] = ' ';
  len += lwprint_double(bbox->zmin, maxdd, buf + len);
  buf[len++] = ',';
  len += lwprint_double(bbox->xmax, maxdd, buf + len);
  buf[len++] = ' ';
  len += lwprint_double(bbox->ymax, maxdd, buf + len);
  buf[len++] = ' ';
  len += lwprint_double(bbox->zmax, maxdd, buf + len);
  buf[len++] = ')';
  buf[len] = '\0';
  return cstring_size(pstrdup(buf), size_out);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a PostGIS BOX3D from its string representation
 * @param[in] str String
 * @details The format is `BOX3D(xmin ymin zmin,xmax ymax zmax)`, the inverse
 * of #box3d_out and the one PostGIS gives the @p box3d type it declares. As
 * PostGIS does, the Z ordinates may be left out, as in
 * `BOX3D(xmin ymin,xmax ymax)`, in which case they are zero, and the SRID of
 * the result is always unknown
 * @note The format `[SRID=#;]BOX3D((xmin,ymin,zmin),(xmax,ymax,zmax))` written
 * by previous versions of #box3d_out is still accepted, so that a value stored
 * by them can still be read. The two formats are told apart by the character
 * following `BOX3D(`, which is an opening parenthesis in the latter only
 */
BOX3D *
box3d_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);

  double xmin, ymin, zmin, xmax, ymax, zmax;
  /* Format written by PostGIS, with the Z ordinates omitted or not */
  if (sscanf(str, " BOX3D(%lf %lf %lf ,%lf %lf %lf)",
      &xmin, &ymin, &zmin, &xmax, &ymax, &zmax) == 6)
    return box3d_make(xmin, xmax, ymin, ymax, zmin, zmax, SRID_UNKNOWN);
  if (sscanf(str, " BOX3D(%lf %lf ,%lf %lf)", &xmin, &ymin, &xmax, &ymax) == 4)
    return box3d_make(xmin, xmax, ymin, ymax, 0.0, 0.0, SRID_UNKNOWN);

  /* Format written by previous versions of #box3d_out */
  int32_t srid = SRID_UNKNOWN;
  const char *ptr = str;
  /* Optional "SRID=#;" prefix */
  if (pg_strncasecmp(ptr, "SRID=", 5) == 0)
  {
    char *end;
    srid = (int32) strtol(ptr + 5, &end, 10);
    if (end == ptr + 5 || *end != ';')
    {
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Could not parse BOX3D value: %s", str);
      return NULL;
    }
    ptr = end + 1;
  }
  if (sscanf(ptr, " BOX3D((%lf,%lf,%lf),(%lf,%lf,%lf))",
      &xmin, &ymin, &zmin, &xmax, &ymax, &zmax) != 6)
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse BOX3D value: %s", str);
    return NULL;
  }
  return box3d_make(xmin, xmax, ymin, ymax, zmin, zmax, srid);
}

/*****************************************************************************
 * Interval tree functions
 * Functions copied from /postgis/lwgeom_itree.c
 *****************************************************************************/

/**
 * @brief Return the side of a point relative to a segment, 1 on its left, -1
 * on its right and 0 on its line, read exactly (#cross_product_sign)
 * @details The PostGIS function @p itree_segment_side computes the same
 * cross product in doubles, whose rounding can turn its sign for a point a few
 * units in the last place off the segment
 */
static inline int
pip_segment_side(const POINT2D *seg1, const POINT2D *seg2,
  const POINT2D *point)
{
  return cross_product_sign(seg1->x, seg1->y, seg2->x, seg2->y, seg1->x,
    seg1->y, point->x, point->y);
}

/**
 * @brief Return 1 if a point on the line of a segment lies within its
 * bounds, as the PostGIS function @p itree_point_on_segment tests it
 */
static inline int
pip_point_on_segment(const POINT2D *seg1, const POINT2D *seg2,
  const POINT2D *point)
{
  double maxX = FP_MAX(seg1->x, seg2->x);
  double maxY = FP_MAX(seg1->y, seg2->y);
  double minX = FP_MIN(seg1->x, seg2->x);
  double minY = FP_MIN(seg1->y, seg2->y);
  return point->x >= minX && point->x <= maxX &&
    point->y >= minY && point->y <= maxY;
}

/**
 * @brief Return true if a point lies on a segment of a ring, and otherwise add
 * to the winding number of the ring around the point what the segment adds
 * @details The rule is that of the PostGIS function
 * @p itree_point_in_ring_recursive at a leaf of the tree, with the side read
 * exactly (#pip_segment_side)
 */
static inline bool
pip_segment_wind(const POINT2D *seg1, const POINT2D *seg2,
  const POINT2D *point, int *winding_number)
{
  int side = pip_segment_side(seg1, seg2, point);
  /* A point on the boundary of a ring is not contained */
  if (side == 0 && pip_point_on_segment(seg1, seg2, point) == 1)
    return true;
  if ((seg1->y <= point->y) && (point->y < seg2->y) && (side > 0))
    (*winding_number)++;
  else if ((seg2->y <= point->y) && (point->y < seg1->y) && (side < 0))
    (*winding_number)--;
  return false;
}

/**
 * @brief Return true if a point lies on a segment below a node of an interval
 * tree, and otherwise add to the winding number of the ring around the point
 * what those segments add
 * @details The walk is that of the PostGIS function
 * @p itree_point_in_ring_recursive, the segments tested by #pip_segment_wind
 */
static bool
pip_tree_wind(const IntervalTreeNode *node, const POINTARRAY *pa,
  const POINT2D *point, int *winding_number)
{
  /* A node whose range of y does not hold the point tells nothing of it */
  if (! FP_CONTAINS_INCL(node->min, point->y, node->max))
    return false;
  if (node->numChildren == 0)
    return pip_segment_wind(getPoint2d_cp(pa, node->edgeIndex),
      getPoint2d_cp(pa, node->edgeIndex + 1), point, winding_number);
  for (uint32_t i = 0; i < node->numChildren; i++)
  {
    if (pip_tree_wind(node->children[i], pa, point, winding_number))
      return true;
  }
  return false;
}

/**
 * @brief Return the location of a point relative to a ring of an interval tree
 */
static IntervalTreeResult
pip_point_in_tree_ring(const IntervalTree *itree, uint32_t ring,
  const POINT2D *point)
{
  int winding_number = 0;
  const IntervalTreeNode *node = itree->indexes[ring];
  if (node && pip_tree_wind(node, itree->indexArrays[ring], point,
      &winding_number))
    return ITREE_BOUNDARY;
  return (winding_number == 0) ? ITREE_OUTSIDE : ITREE_INSIDE;
}

/**
 * @brief Return the location of a point relative to the polygons of an
 * interval tree, exact at every scale
 * @details The PostGIS function @p itree_point_in_multipolygon answers the
 * same question with the sides of the point read in doubles
 * @param[in] itree Interval tree
 * @param[in] lwpoint Point
 * @param[in,out] shared True where the point is on the boundary of several
 * polygons and inside none: around it they may leave no part of the plane
 * out, which puts it in the interior of their union, or NULL. A polygon
 * enclosing no area holds no part of the plane and is not one of them
 */
static IntervalTreeResult
pip_point_in_tree(const IntervalTree *itree, const LWPOINT *lwpoint,
  bool *shared)
{
  /* An empty or a nonfinite point is within nothing */
  if (lwpoint_is_empty(lwpoint))
    return ITREE_OUTSIDE;
  const POINT2D *point = getPoint2d_cp(lwpoint->point, 0);
  if (! (isfinite(point->x) && isfinite(point->y)))
    return ITREE_OUTSIDE;

  /* The rings are indexed polygon after polygon, the exterior ring first */
  uint32_t first = 0, nbound = 0;
  bool bound = false;
  for (uint32_t p = 0; p < itree->numPolys; p++)
  {
    uint32_t nrings = itree->ringCounts[p];
    IntervalTreeResult loc = ITREE_OUTSIDE;
    /* Outside the exterior ring or inside a hole, the point is outside this
     * polygon, and may be inside another; an empty polygon holds nothing */
    bool inside = nrings > 0;
    for (uint32_t r = 0; r < nrings && inside; r++)
    {
      loc = pip_point_in_tree_ring(itree, first + r, point);
      /* A point on a ring is on the boundary of this polygon, and may be
       * inside another */
      if (loc == ITREE_BOUNDARY)
      {
        bound = true;
        if (itree->numPolys > 1 && (r > 0 ||
            ! ring_encloses_no_area(itree->indexArrays[first])))
          nbound++;
        break;
      }
      inside = (loc == ITREE_INSIDE) == (r == 0);
    }
    if (inside && loc != ITREE_BOUNDARY)
      return ITREE_INSIDE;
    first += nrings;
  }
  if (shared && nbound > 1)
    *shared = true;
  return bound ? ITREE_BOUNDARY : ITREE_OUTSIDE;
}

/**
 * @brief A point must be fully inside (not on boundary) of a polygon to be
 * contained
 * @details A multipoint must have at least one fully contained member and no
 * members outside the polygon to be contained.
 */
bool
itree_pip_contains(const IntervalTree *itree, const LWGEOM *lwpoints,
  bool *shared)
{
  if (lwgeom_get_type(lwpoints) == POINTTYPE)
  {
    return pip_point_in_tree(itree, lwgeom_as_lwpoint(lwpoints), shared) ==
      ITREE_INSIDE;
  }
  else if (lwgeom_get_type(lwpoints) == MULTIPOINTTYPE)
  {
    bool found_completely_inside = false;
    LWMPOINT *mpoint = lwgeom_as_lwmpoint(lwpoints);
    for (uint32_t i = 0; i < mpoint->ngeoms; i++)
    {
      IntervalTreeResult pip_result;
      const LWPOINT* pt = mpoint->geoms[i];

      if (lwpoint_is_empty(pt))
        continue;
      /*
       * We need to find at least one point that's completely inside the
       * polygons (pip_result == 1).  As long as we have one point that's
       * completely inside, we can have as many as we want on the boundary
       * itself. (pip_result == 0)
       */
      pip_result = pip_point_in_tree(itree, pt, shared);

      if (pip_result == ITREE_INSIDE)
        found_completely_inside = true;

      /* No union of the polygons holds the point */
      if (pip_result == ITREE_OUTSIDE)
      {
        *shared = false;
        return false;
      }
    }
    return found_completely_inside;
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "%s got a non-point input", __func__);
    return false;
  }
}

/**
 * @brief If any point in the point/multipoint is outside the polygon, then the
 * polygon does not cover the point/multipoint
 */
bool
itree_pip_covers(const IntervalTree *itree, const LWGEOM *lwpoints)
{
  if (lwgeom_get_type(lwpoints) == POINTTYPE)
  {
    return pip_point_in_tree(itree, lwgeom_as_lwpoint(lwpoints), NULL) !=
      ITREE_OUTSIDE;
  }
  else if (lwgeom_get_type(lwpoints) == MULTIPOINTTYPE)
  {
    LWMPOINT* mpoint = lwgeom_as_lwmpoint(lwpoints);
    for (uint32_t i = 0; i < mpoint->ngeoms; i++)
    {
      const LWPOINT *pt = mpoint->geoms[i];

      if (lwpoint_is_empty(pt))
        continue;

      if (pip_point_in_tree(itree, pt, NULL) == ITREE_OUTSIDE)
        return false;
    }
    return true;
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "%s got a non-point input", __func__);
    return false;
  }
}

/**
 * @brief Return true if a point/multipoint touches the polygons of an interval
 * tree
 * @details A.touches(B) implies that the point/multipoint meets the polygons
 * without any member reaching their interior, that is, at least one member
 * lies on the boundary and none inside.
 */
bool
itree_pip_touches(const IntervalTree *itree, const LWGEOM *lwpoints,
  bool *shared)
{
  if (lwgeom_get_type(lwpoints) == POINTTYPE)
  {
    return pip_point_in_tree(itree, lwgeom_as_lwpoint(lwpoints), shared) ==
      ITREE_BOUNDARY;
  }
  else if (lwgeom_get_type(lwpoints) == MULTIPOINTTYPE)
  {
    bool found_boundary = false;
    LWMPOINT *mpoint = lwgeom_as_lwmpoint(lwpoints);
    for (uint32_t i = 0; i < mpoint->ngeoms; i++)
    {
      const LWPOINT *pt = mpoint->geoms[i];

      if (lwpoint_is_empty(pt))
        continue;

      /*
       * A member inside the polygons makes the interiors meet, which no later
       * member can undo, so the answer is settled. A member on the boundary
       * supplies the required contact, and one outside contributes nothing.
       */
      IntervalTreeResult pip_result = pip_point_in_tree(itree, pt, shared);

      if (pip_result == ITREE_INSIDE)
        return false;

      if (pip_result == ITREE_BOUNDARY)
        found_boundary = true;
    }
    return found_boundary;
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "%s got a non-point input", __func__);
    return false;
  }
}

/**
 * @brief A.intersects(B) implies if any member of the point/multipoint is not
 * outside, then they intersect
 */
bool
itree_pip_intersects(const IntervalTree *itree, const LWGEOM *lwpoints)
{
  if (lwgeom_get_type(lwpoints) == POINTTYPE)
  {
    return pip_point_in_tree(itree, lwgeom_as_lwpoint(lwpoints), NULL) !=
      ITREE_OUTSIDE;
  }
  else if (lwgeom_get_type(lwpoints) == MULTIPOINTTYPE)
  {
    LWMPOINT* mpoint = lwgeom_as_lwmpoint(lwpoints);
    for (uint32_t i = 0; i < mpoint->ngeoms; i++)
    {
      const LWPOINT *pt = mpoint->geoms[i];

      if (lwpoint_is_empty(pt))
        continue;

      if (pip_point_in_tree(itree, pt, NULL) != ITREE_OUTSIDE)
        return true;
    }
    return false;
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "%s got a non-point input", __func__);
    return false;
  }
}

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @ingroup meos_geo_base_constructor
 * @brief Return a copy of a geometry
 * @note The @p gserialized_copy function is not available anymore in
 * PostGIS 3
 */
GSERIALIZED *
geo_copy(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  GSERIALIZED *result = palloc(VARSIZE(gs));
  memcpy(result, gs, VARSIZE(gs));
  return result;
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return the size in bytes of a geometry
 * @details The size is the number of bytes of the flat memory image of the
 * value, which #geo_copy duplicates
 * @param[in] gs Geometry
 * @errval INT_MAX
 * @csqlfn #Geo_mem_size()
 */
int
geo_mem_size(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, INT_MAX);
  return (int) VARSIZE(gs);
}

/**
 * @ingroup meos_geo_base_constructor
 * @brief Return a 2D geometry point constructed from the arguments
 * @csqlfn #Geompoint_make2d()
 */
GSERIALIZED *
geompoint_make2d(int32 srid, double x, double y)
{
  /* Ensure the validity of the arguments */
  if (! ensure_srid_valid(srid) || ! ensure_finite(x) || ! ensure_finite(y))
    return NULL;

  LWPOINT *point = lwpoint_make2d(srid, x, y);
  GSERIALIZED *result = geo_serialize((LWGEOM *) point);
  lwpoint_free(point);
  return result;
}

/**
 * @ingroup meos_geo_base_constructor
 * @brief Return a 2D geography point constructed from the arguments
 */
GSERIALIZED *
geogpoint_make2d(int32 srid, double x, double y)
{
  /* Ensure the validity of the arguments */
  if (! ensure_srid_valid(srid) || ! ensure_finite(x) || ! ensure_finite(y))
    return NULL;

  LWPOINT *point = lwpoint_make2d(srid, x, y);
  FLAGS_SET_GEODETIC(point->flags, true);
  GSERIALIZED *result = geo_serialize((LWGEOM *) point);
  lwpoint_free(point);
  return result;
}

/**
 * @ingroup meos_geo_base_constructor
 * @brief Return a 3D geometry point constructed from the arguments
 * @csqlfn #Geompoint_make3d()
 */
GSERIALIZED *
geompoint_make3d(int32 srid, double x, double y, double z)
{
  /* Ensure the validity of the arguments */
  if (! ensure_srid_valid(srid) || ! ensure_finite(x) || ! ensure_finite(y) ||
      ! ensure_finite(z))
    return NULL;

  LWPOINT *point = lwpoint_make3dz(srid, x, y, z);
  GSERIALIZED *result = geo_serialize((LWGEOM *) point);
  lwpoint_free(point);
  return result;
}

/**
 * @ingroup meos_geo_base_constructor
 * @brief Return a 3D geography point constructed from the arguments
 */
GSERIALIZED *
geogpoint_make3d(int32 srid, double x, double y, double z)
{
  /* Ensure the validity of the arguments */
  if (! ensure_srid_valid(srid) || ! ensure_finite(x) || ! ensure_finite(y) ||
      ! ensure_finite(z))
    return NULL;

  LWPOINT *point = lwpoint_make3dz(srid, x, y, z);
  FLAGS_SET_GEODETIC(point->flags, true);
  GSERIALIZED *result = geo_serialize((LWGEOM *) point);
  lwpoint_free(point);
  return result;
}

/*****************************************************************************
 * Functions borrowed from gserialized.c
 *****************************************************************************/

/**
 * @ingroup meos_geo_base_srid
 * @brief Get the SRID of a geometry/geography
 * @param[in] gs Geometry
 * @errval SRID_INVALID
 * @csqlfn #Geo_srid()
 */
int32
geo_srid(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, SRID_INVALID);
  return gserialized_get_srid(gs);
}

/**
 * @ingroup meos_geo_base_srid
 * @brief Set the SRID of a geometry/geography
 * @details The invalid SRID is refused, as #cbuffer_set_srid refuses it; any
 * other SRID is clamped into the range of the reference systems as PostGIS
 * clamps it, a negative SRID reading as the unknown SRID 0
 * @param[in] gs Geometry
 * @param[in] srid SRID
 * @csqlfn #Geo_set_srid()
 */
GSERIALIZED *
geo_set_srid(const GSERIALIZED *gs, int32 srid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_srid_valid(srid))
    return NULL;
  GSERIALIZED *result = geo_copy(gs);
  gserialized_set_srid(result, srid);
  return result;
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return true if a geometry/geography is empty
 * @param[in] gs Geometry
 * @csqlfn #Geo_is_empty()
 */
bool
geo_is_empty(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, false);
  return gserialized_is_empty(gs);
}

/*****************************************************************************
 * Functions adapted from lwgeom_box.c
 *****************************************************************************/

/**
 * @brief Create a geometry from a BOX2D
 * @note PostGIS function: @p BOX2D_to_LWGEOM(PG_FUNCTION_ARGS). With respect
 * to the original function, we also set the SRID which is passed as an
 * additional argument
 */
LWGEOM *
box2d_to_lwgeom(GBOX *box, int32_t srid)
{
  POINT4D pt;
  LWGEOM *result;

  /*
   * Alter BOX2D cast so that a valid geometry is always
   * returned depending upon the size of the BOX2D. The
   * code makes the following assumptions:
   *     - If the BOX2D is a single point then return a
   *     POINT geometry
   *     - If the BOX2D represents either a horizontal or
   *     vertical line, return a LINESTRING geometry
   *     - Otherwise return a POLYGON
   */

  if ( (box->xmin == box->xmax) && (box->ymin == box->ymax) )
  {
    /* Construct and serialize point */
    LWPOINT *point = lwpoint_make2d(srid, box->xmin, box->ymin);
    /* MobilityDB: The above function does not set the geodetic flag */
    FLAGS_SET_GEODETIC(point->flags, FLAGS_GET_GEODETIC(box->flags));
    result = lwpoint_as_lwgeom(point);
  }
  else if ( (box->xmin == box->xmax) || (box->ymin == box->ymax) )
  {
    LWLINE *line;

    /* Assign coordinates to point array */
    pt.x = box->xmin;
    pt.y = box->ymin;
    POINTARRAY *pa = ptarray_construct_empty(0, 0, 2);
    ptarray_append_point(pa, &pt, LW_TRUE);
    pt.x = box->xmax;
    pt.y = box->ymax;
    ptarray_append_point(pa, &pt, LW_TRUE);

    /* Construct and serialize linestring */
    line = lwline_construct(srid, NULL, pa);
    /* MobilityDB: The above function does not set the geodetic flag */
    FLAGS_SET_GEODETIC(line->flags, FLAGS_GET_GEODETIC(box->flags));
    result = lwline_as_lwgeom(line);
  }
  else
  {
    POINT4D points[4];
    LWPOLY *poly;

    /* Initialize the 4 vertices of the polygon */
    points[0] = (POINT4D) { box->xmin, box->ymin, 0.0, 0.0 };
    points[1] = (POINT4D) { box->xmin, box->ymax, 0.0, 0.0 };
    points[2] = (POINT4D) { box->xmax, box->ymax, 0.0, 0.0 };
    points[3] = (POINT4D) { box->xmax, box->ymin, 0.0, 0.0 };

    /* Construct polygon */
    poly = lwpoly_construct_rectangle(LW_FALSE, LW_FALSE, &points[0],
      &points[1], &points[2], &points[3]);
    lwgeom_set_srid(lwpoly_as_lwgeom(poly), srid);
    /* MobilityDB: The above function does not set the geodetic flag */
    FLAGS_SET_GEODETIC(poly->flags, FLAGS_GET_GEODETIC(box->flags));
    result = lwpoly_as_lwgeom(poly);
  }

  return result;
}

/*****************************************************************************
 * Functions adapted from lwgeom_box3d.c
 *****************************************************************************/

/**
 * @brief Return the polygon of four corners of a box, numbered by
 * #box3d_corners
 */
static LWGEOM *
box3d_face(POINT4D *corner, const int idx[4])
{
  return lwpoly_as_lwgeom(lwpoly_construct_rectangle(LW_TRUE, LW_FALSE,
    &corner[idx[0]], &corner[idx[1]], &corner[idx[2]], &corner[idx[3]]));
}

/**
 * @brief Set the eight corners of a box: the corners 0 to 3 turn about the
 * bottom from the minimum, (xmin, ymin), (xmin, ymax), (xmax, ymax),
 * (xmax, ymin), and 4 to 7 about the top in the same order, so that corner 6
 * is the maximum
 */
static void
box3d_corners(const BOX3D *box, POINT4D *corner)
{
  const double x[2] = {box->xmin, box->xmax}, y[2] = {box->ymin, box->ymax};
  static const int cx[4] = {0, 0, 1, 1}, cy[4] = {0, 1, 1, 0};
  for (int k = 0; k < 4; k++)
  {
    corner[k] = (POINT4D){x[cx[k]], y[cy[k]], box->zmin, 0.0};
    corner[k + 4] = (POINT4D){x[cx[k]], y[cy[k]], box->zmax, 0.0};
  }
}

/**
 * @brief Create a geometry from a @p BOX3D
 * @details The geometry is valid whatever the size of the box: a point where
 * the box is one, a line where it is flat in two dimensions, a polygon where
 * it is flat in one, and a polyhedral surface, a solid, otherwise; the point
 * is the minimum corner, the line goes from it to the maximum one, and the
 * polygon and the faces of the solid are built from the corners of
 * #box3d_corners
 * @note PostGIS function: @p BOX3D_to_LWGEOM(PG_FUNCTION_ARGS)
 */
LWGEOM *
box3d_to_lwgeom(BOX3D *box)
{
  /* The faces of the solid, each from its corners, and the polygon of a box
   * flat in X, in Y and in Z */
  static const int solid[6][4] = {{0, 1, 2, 3}, {4, 7, 6, 5}, {0, 4, 5, 1},
    {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 5, 6, 2}};
  static const int flat[3][4] = {{0, 1, 5, 4}, {0, 3, 7, 4}, {0, 1, 2, 3}};
  bool fx = box->xmin == box->xmax, fy = box->ymin == box->ymax,
    fz = box->zmin == box->zmax;
  int nflat = (int) fx + (int) fy + (int) fz;

  LWGEOM *result;
  if (nflat >= 2)
  {
    /* A point, or a line from the minimum corner to the maximum one */
    POINTARRAY *pa = ptarray_construct_empty(LW_TRUE, LW_FALSE, 5);
    POINT4D pt = {box->xmin, box->ymin, box->zmin, 0.0};
    ptarray_append_point(pa, &pt, LW_TRUE);
    if (nflat == 3)
      result = lwpoint_as_lwgeom(lwpoint_construct(SRID_UNKNOWN, NULL, pa));
    else
    {
      pt = (POINT4D){box->xmax, box->ymax, box->zmax, 0.0};
      ptarray_append_point(pa, &pt, LW_TRUE);
      result = lwline_as_lwgeom(lwline_construct(SRID_UNKNOWN, NULL, pa));
    }
    lwgeom_set_srid(result, box->srid);
    return result;
  }
  POINT4D corner[8];
  box3d_corners(box, corner);
  if (nflat == 1)
    result = box3d_face(corner, flat[fx ? 0 : (fy ? 1 : 2)]);
  else
  {
    LWGEOM **geoms = lwalloc(sizeof(LWGEOM *) * 6);
    for (int i = 0; i < 6; i++)
      geoms[i] = box3d_face(corner, solid[i]);
    result = (LWGEOM *) lwcollection_construct(POLYHEDRALSURFACETYPE,
      SRID_UNKNOWN, NULL, 6, geoms);
    FLAGS_SET_SOLID(result->flags, 1);
  }
  lwgeom_set_srid(result, box->srid);
  return result;
}

/*****************************************************************************
 * Functions adapted from lwgeom_functions_basic.c
 *****************************************************************************/

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return true if a geometry is unitary, that is, not a collection
 * @details A geometry is unitary when it is a non-empty point, line string,
 * polygon, curve polygon, compound curve, circular string, or triangle. An
 * empty geometry is not unitary.
 * @note Derived from PostGIS function: @p lwgeom_is_unitary(const LWGEOM *geom)
 */
bool
geo_is_unitary(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, false);
  if (gserialized_is_empty(gs))
    return false;

  switch (gserialized_get_type(gs))
  {
    case POINTTYPE:
    case LINETYPE:
    case POLYGONTYPE:
    case CURVEPOLYTYPE:
    case COMPOUNDTYPE:
    case CIRCSTRINGTYPE:
    case TRIANGLETYPE:
      return true;
    default:
      return false;
  }
}

/*****************************************************************************
 * Measures read on the serialized form
 *****************************************************************************/

/**
 * @brief The 2D measures #geo_walk_measure reads on a serialized geometry
 */
typedef enum
{
  WALK_AREA,
  WALK_LENGTH,
  WALK_PERIMETER,
} WalkMeasure;

/**
 * @brief The outcome of #geo_walk_measure
 */
typedef enum
{
  WALK_DONE,   /**< The measure is read on the serialized form */
  WALK_CURVE,  /**< The geometry holds a curve, measured deserialized */
  WALK_ERROR,  /**< The serialized form holds no geometry type */
} WalkStatus;

/**
 * @brief Return the length of a segment whose largest difference of
 * coordinates lies outside 2^-500 to 2^500
 * @details The differences are scaled by the power of two that brings the
 * largest into [1, 2), which is exact but where a difference far below the
 * largest underflows, below the rounding of the length, so the squares
 * neither overflow nor underflow, and the length is scaled back. A difference
 * of two coordinates exceeding the largest double is taken from their halves,
 * which are exact, and the length doubled. A length exceeding the largest
 * double is infinite, which the measure tests (#geom_measure)
 * @param[in] frm, to Coordinates of the ends
 * @param[in] hasz True when the Z coordinates are measured
 */
static pg_noinline double
segment_length_far(const double *frm, const double *to, bool hasz)
{
  double dx = to[0] - frm[0], dy = to[1] - frm[1];
  double dz = hasz ? to[2] - frm[2] : 0.0;
  int half = 0;
  if (! isfinite(dx) || ! isfinite(dy) || ! isfinite(dz))
  {
    dx = to[0] / 2 - frm[0] / 2;
    dy = to[1] / 2 - frm[1] / 2;
    dz = hasz ? to[2] / 2 - frm[2] / 2 : 0.0;
    half = 1;
  }
  double m = Max(Max(fabs(dx), fabs(dy)), fabs(dz));
  if (m == 0.0)
    return 0.0;
  int k = ilogb(m);
  dx = ldexp(dx, - k);
  dy = ldexp(dy, - k);
  dz = ldexp(dz, - k);
  return ldexp(sqrt((dx * dx) + (dy * dy) + (dz * dz)), k + half);
}

/**
 * @brief Return the 2D length of a ring or a line of serialized coordinates
 * @details Mirrors #ptarray_length_2d term by term, in the same order, on the
 * coordinates read in place rather than through a point array, for a segment
 * whose largest difference of coordinates lies within 2^-500 to 2^500 or is
 * 0, where the squares neither overflow nor underflow; any other segment is
 * measured scaled (#segment_length_far)
 * @param[in] c Coordinates of the ring or the line
 * @param[in] npoints Number of points
 * @param[in] ndims Number of coordinates of a point
 */
static pg_attribute_always_inline double
ring_length_2d(const double *c, uint32_t npoints, uint32_t ndims)
{
  if (npoints < 2)
    return 0.0;
  double dist = 0.0;
  const double *end = c + (size_t) npoints * ndims;
  for (const double *frm = c, *to = c + ndims; to < end; frm = to, to += ndims)
  {
    double dx = frm[0] - to[0], dy = frm[1] - to[1];
    double m = Max(fabs(dx), fabs(dy));
    dist += (m <= 0x1p500 && (m >= 0x1p-500 || m == 0.0)) ?
      sqrt((dx * dx) + (dy * dy)) : segment_length_far(frm, to, false);
  }
  return dist;
}

/**
 * @brief Return the 3D length of a line of serialized coordinates
 * @details Mirrors #ptarray_length term by term, in the same order, on the
 * coordinates read in place rather than through a point array, measuring a
 * segment as #ring_length_2d measures it
 * @param[in] c Coordinates of the line
 * @param[in] npoints Number of points
 * @param[in] ndims Number of coordinates of a point
 */
static double
line_length_3d(const double *c, uint32_t npoints, uint32_t ndims)
{
  if (npoints < 2)
    return 0.0;
  double dist = 0.0;
  const double *end = c + (size_t) npoints * ndims;
  for (const double *frm = c, *to = c + ndims; to < end; frm = to, to += ndims)
  {
    double dx = frm[0] - to[0], dy = frm[1] - to[1], dz = frm[2] - to[2];
    double m = Max(Max(fabs(dx), fabs(dy)), fabs(dz));
    dist += (m <= 0x1p500 && (m >= 0x1p-500 || m == 0.0)) ?
      sqrt((dx * dx) + (dy * dy) + (dz * dz)) :
      segment_length_far(frm, to, true);
  }
  return dist;
}

/**
 * @brief Read the measure of the polygon serialized at a position, as
 * #lwpoly_area and #lwpoly_perimeter_2d measure it, without deserializing it
 * @details Each ring is read on the serialized coordinates, its length by
 * #ring_length_2d, the terms of the PostGIS function in their order, and its
 * area added to a running sum (#area_sum_ring), the exterior adding and the
 * holes taking away. A polygon has no length.
 * @param[in] p Position of the polygon in the serialized form
 * @param[in] ndims Number of coordinates of a point
 * @param[in] measure Measure
 * @param[in,out] acc Running sum of the area, for #WALK_AREA
 * @param[out] size Number of bytes the polygon takes
 * @return The perimeter, or 0 for an area, which @p acc holds
 */
static pg_attribute_always_inline double
poly_walk_measure(const uint8_t *p, uint32_t ndims, WalkMeasure measure,
  AreaSum *acc, size_t *size)
{
  uint32_t num;
  memcpy(&num, p + 4, 4);
  /* The serialized form stores the coordinates as doubles aligned on 8 bytes,
   * as the point arrays of PostGIS read them */
  const void *coords = gs_poly_coords(p, num);
  const double *pts = coords;
  double value = 0.0;
  for (uint32_t i = 0; i < num; i++)
  {
    uint32_t npoints = gs_poly_ring_npoints(p, i);
    if (measure == WALK_PERIMETER)
      value += ring_length_2d(pts, npoints, ndims);
    else if (measure == WALK_AREA)
      area_sum_ring(acc, pts, npoints, ndims, i > 0);
    pts += npoints * ndims;
  }
  *size = (size_t) ((const uint8_t *) pts - p);
  return value;
}

/**
 * @brief Read the measure of the geometry serialized at a position, as
 * #lwgeom_area, #lwgeom_length and #lwgeom_perimeter_2d measure it, without
 * deserializing it
 * @details Each ring is read as a point array referencing the serialized
 * coordinates, so the measure is the one the PostGIS functions compute over
 * the same coordinates in the same order, and a polygon is measured without
 * allocating, and thus freeing, the rings it holds
 * @param[in] p Position of the geometry in the serialized form
 * @param[in] flags Flags of the point arrays
 * @param[in] measure Measure
 * @param[in,out] acc Running sum of the area, for #WALK_AREA, which holds
 * the area in place of @p result
 * @param[out] result Measure of the geometry
 * @param[out] size Number of bytes the geometry takes
 * @return #WALK_CURVE for a geometry holding a curve, which is measured on its
 * deserialized form, and #WALK_ERROR with an error for a type word naming no
 * geometry type
 */
static WalkStatus
geo_walk_measure(const uint8_t *p, lwflags_t flags, WalkMeasure measure,
  AreaSum *acc, double *result, size_t *size)
{
  uint32_t type, num;
  memcpy(&type, p, 4);
  memcpy(&num, p + 4, 4);
  size_t ptsize = (size_t) FLAGS_NDIMS(flags) * sizeof(double);
  *result = 0.0;
  switch (type)
  {
    case POINTTYPE:
      *size = 8 + num * ptsize;
      return WALK_DONE;
    case LINETYPE:
      if (measure == WALK_LENGTH && num)
      {
        /* The length as #lwline_length computes it, in 3D for a line with Z;
         * the serialized form stores the coordinates as doubles aligned on 8
         * bytes, as #poly_walk_measure reads them */
        const void *coords = p + 8;
        const double *c = coords;
        uint32_t ndims = (uint32_t) FLAGS_NDIMS(flags);
        *result = FLAGS_GET_Z(flags) ? line_length_3d(c, num, ndims) :
          ring_length_2d(c, num, ndims);
      }
      *size = 8 + num * ptsize;
      return WALK_DONE;
    case TRIANGLETYPE:
    {
      /* The serialized form stores the coordinates as doubles aligned on 8
       * bytes, as #poly_walk_measure reads them */
      const void *coords = p + 8;
      if (measure == WALK_PERIMETER)
        *result = ring_length_2d(coords, num, (uint32_t) FLAGS_NDIMS(flags));
      else if (measure == WALK_AREA)
        /* The area as #lwtriangle_area computes it, that of its ring */
        area_sum_ring(acc, coords, num, (uint32_t) FLAGS_NDIMS(flags), false);
      *size = 8 + num * ptsize;
      return WALK_DONE;
    }
    case POLYGONTYPE:
      *result = poly_walk_measure(p, (uint32_t) FLAGS_NDIMS(flags), measure,
        acc, size);
      return WALK_DONE;
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case COLLECTIONTYPE:
    case POLYHEDRALSURFACETYPE:
    case TINTYPE:
    {
      double value = 0.0;
      size_t off = 8;
      for (uint32_t i = 0; i < num; i++)
      {
        double sub;
        size_t subsize;
        WalkStatus status = geo_walk_measure(p + off, flags, measure, acc,
          &sub, &subsize);
        if (status != WALK_DONE)
          return status;
        value += sub;
        off += subsize;
      }
      *result = value;
      *size = off;
      return WALK_DONE;
    }
    case CIRCSTRINGTYPE:
    case COMPOUNDTYPE:
    case CURVEPOLYTYPE:
    case MULTICURVETYPE:
    case MULTISURFACETYPE:
      return WALK_CURVE;
    default:
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Unknown geometry type: %d", type);
      return WALK_ERROR;
  }
}

/**
 * @brief Return the length of a geometry holding a curve, as #lwgeom_length
 * measures it, but for a curve polygon, a surface whose length is 0 as the
 * one of a polygon, as #lwgeom_length_2d measures it
 */
static double
lwgeom_length_lines(const LWGEOM *geom)
{
  switch (geom->type)
  {
    case LINETYPE:
      return lwline_length((LWLINE *) geom);
    case CIRCSTRINGTYPE:
      return lwcircstring_length((LWCIRCSTRING *) geom);
    case COMPOUNDTYPE:
      return lwcompound_length((LWCOMPOUND *) geom);
    case POINTTYPE:
    case POLYGONTYPE:
    case TRIANGLETYPE:
    case CURVEPOLYTYPE:
      return 0.0;
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case COLLECTIONTYPE:
    case MULTICURVETYPE:
    case MULTISURFACETYPE:
    case POLYHEDRALSURFACETYPE:
    case TINTYPE:
    {
      double length = 0.0;
      const LWCOLLECTION *col = (const LWCOLLECTION *) geom;
      for (uint32_t i = 0; i < col->ngeoms; i++)
      {
        double sub = lwgeom_length_lines(col->geoms[i]);
        if (sub < 0.0)
          return -1.0;
        length += sub;
      }
      return length;
    }
    default:
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Unknown geometry type: %d", geom->type);
      return -1.0;
  }
}

/**
 * @brief Return the length or the perimeter of a geometry other than a
 * polygon, read on its serialized form by #geo_walk_measure, or on its
 * deserialized form when it holds a curve, as #lwgeom_length_lines and
 * #lwgeom_perimeter_2d measure it
 * @errval -1.0
 */
static double
geom_walk_measure_any(const GSERIALIZED *gs, const uint8_t *p, lwflags_t flags,
  WalkMeasure measure)
{
  double result;
  size_t size;
  WalkStatus status = geo_walk_measure(p, flags, measure, NULL, &result,
    &size);
  if (status == WALK_ERROR)
    return -1.0;
  if (status == WALK_DONE)
    return result;
  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return -1.0;
  result = (measure == WALK_LENGTH) ? lwgeom_length_lines(lwgeom) :
    lwgeom_perimeter_2d(lwgeom);
  lwgeom_free(lwgeom);
  return result;
}

/**
 * @brief Return the length or the perimeter of a geometry read on its
 * serialized form, a polygon by #poly_walk_measure and any other geometry by
 * #geom_walk_measure_any
 * @errval -1.0
 */
static pg_attribute_always_inline double
geom_walk_measure(const GSERIALIZED *gs, WalkMeasure measure)
{
  /* The geometry starts at the type word preceding the number of points */
  const uint8_t *p = gs_geometry_ptr(gs);
  uint32_t type;
  memcpy(&type, p, 4);
  /* A polygon, the geometry most often measured, is read without the walk */
  if (type == POLYGONTYPE)
  {
    size_t size;
    return poly_walk_measure(p, (uint32_t) G2FLAGS_NDIMS(gs->gflags), measure,
      NULL, &size);
  }
  return geom_walk_measure_any(gs, p, gs_walk_flags(gs), measure);
}

/**
 * @brief Return the area of a geometry holding a curve, as #meos_area
 * measures it
 * @details An arc encloses a circular segment, whose area is not a rational
 * of the coordinates, so the area is measured in doubles. Its products of
 * differences of coordinates overflow beyond 2^511 and underflow below
 * 2^-511, so a geometry whose largest coordinate lies outside 2^-500 to 2^500
 * is read scaled by the power of two that brings it to 2^500, exactly or with
 * an error (#geo_scale_pow2), as the analytic distances read far operands
 * (#nad_tpoint_geo_analytic). A power is at most 2^1022, the largest whose
 * inverse is a normal double, which brings a denormal largest coordinate
 * above 2^-52. The area scales back by the square of that power and raises
 * an error where it exceeds the largest double
 * @errval -1.0
 */
static double
geom_area_curve(const GSERIALIZED *gs)
{
  double mag = geo_magnitude(gs);
  int shift = 0;
  GSERIALIZED *scaled = NULL;
  if (mag != 0.0 && (mag < 0x1p-500 || mag > 0x1p500))
  {
    shift = Min(500 - ilogb(mag), DBL_MAX_EXP - 2);
    scaled = geo_scale_pow2(gs, ldexp(1.0, shift));
    if (! scaled)
      return -1.0;
  }
  LWGEOM *lwgeom = lwgeom_from_gserialized(scaled ? scaled : gs);
  if (! lwgeom)
  {
    if (scaled)
      pfree(scaled);
    return -1.0;
  }
  double result = ldexp(meos_area(lwgeom), -2 * shift);
  lwgeom_free(lwgeom);
  if (scaled)
    pfree(scaled);
  return ensure_finite_result(result) ? result : -1.0;
}

/**
 * @brief Return the area of a geometry, the double nearest its exact value
 * for a geometry of straight edges
 * @details The area of a geometry of straight edges is a rational of its
 * coordinates, half the sum of the shoelace sums of its rings, so its answer
 * is the double nearest it, a tie going to the even one, as a distance
 * answers the double nearest it. The rings are read on the serialized form
 * into a compensated sum with a bound on its error (#area_sum_ring), which
 * decides the nearest double wherever the bound stands clear of the
 * midpoints to its neighbours (#area_sum_nearest); elsewhere, as where a
 * product leaves the doubles or the area is 0, the area is summed exactly on
 * the deserialized form (#geom_area_exact). An area beyond the largest double
 * raises an error (#ensure_finite_result). A geometry holding a curve is
 * measured by #geom_area_curve
 * @errval -1.0
 */
static double
geom_area_walk(const GSERIALIZED *gs)
{
  /* The geometry starts at the type word preceding the number of points */
  const uint8_t *p = gs_geometry_ptr(gs);
  uint32_t type;
  memcpy(&type, p, 4);
  AreaSum acc;
  area_sum_init(&acc, gs);
  double result;
  size_t size;
  /* A polygon, the geometry most often measured, is read without the walk */
  if (type == POLYGONTYPE)
    poly_walk_measure(p, (uint32_t) G2FLAGS_NDIMS(gs->gflags), WALK_AREA,
      &acc, &size);
  else
  {
    WalkStatus status = geo_walk_measure(p, gs_walk_flags(gs), WALK_AREA,
      &acc, &result, &size);
    if (status == WALK_ERROR)
      return -1.0;
    if (status == WALK_CURVE)
      return geom_area_curve(gs);
  }
  if (area_sum_nearest(&acc, &result))
    return result;
  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return -1.0;
  bool ok = geom_area_exact(lwgeom, &result);
  lwgeom_free(lwgeom);
  return (ok && ensure_finite_result(result)) ? result : -1.0;
}

/**
 * @brief Return the length or the perimeter of a geometry
 * @details It is walked as it is, each segment measured scaled where its
 * squares would overflow or underflow (#ring_length_2d), and raises an error
 * where it exceeds the largest double (#ensure_finite_result)
 * @errval -1.0
 */
static double
geom_measure(const GSERIALIZED *gs, WalkMeasure measure)
{
  double length = geom_walk_measure(gs, measure);
  if (length < 0.0)
    return -1.0;
  return ensure_finite_result(length) ? length : -1.0;
}

/**
 * @ingroup meos_internal_geo_base_accessor
 * @brief Return the area of a geometry
 * @details Defined by
 *   - area(point) = 0
 *   - area(line) = 0
 *   - area(polygon) = the area it encloses, its holes taken out
 *   - area(curve polygon) = the same, read on its circular arcs (#meos_area)
 *
 * Uses Euclidean 2D computation even if input is 3D. The area of a geometry
 * of straight edges is the double nearest its exact value at every magnitude
 * of its coordinates, a tie going to the even one (#geom_area_walk).
 * @param[in] gs Geometry
 * @note An area is never negative, so -1.0 states an error
 * @errval -1.0
 * @note An empty geometry encloses nothing, so its area is 0. The question has
 * an answer, and #lwgeom_area gives it
 * @note PostGIS function: @p ST_Area(PG_FUNCTION_ARGS)
 */
double
geom_area(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_not_geodetic_geo(gs))
    return -1.0;

  return geom_area_walk(gs);
}

/**
 * @ingroup meos_internal_geo_base_accessor
 * @brief Return the length of a geometry
 * @details Defined by
 *   - length(point) = 0
 *   - length(line) = length of line
 *   - length(polygon) = length(curve polygon) = 0, the length of a surface
 *
 *  Uses Euclidean 3D/2D length depending on input dimensions.
 * @param[in] gs Geometry
 * @note A length is never negative, so -1.0 states an error
 * @errval -1.0
 * @note An empty geometry draws no line, so its length is 0. The question has
 * an answer, and #lwgeom_length gives it
 * @note PostGIS function: @p LWGEOM_length_linestring(PG_FUNCTION_ARGS)
 */
double
geom_length(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_not_geodetic_geo(gs))
    return -1.0;

  return geom_measure(gs, WALK_LENGTH);
}

/**
 * @ingroup meos_internal_geo_base_accessor
 * @brief Return the perimeter of a geometry
 * @details Defined by
 *   - perimeter(point) = 0
 *   - perimeter(line) = 0
 *   - perimeter(polygon) = sum of ring perimeters
 * Uses Euclidian 2D computation even if input is 3D
 * @param[in] gs Geometry
 * @note A perimeter is never negative, so -1.0 states an error
 * @errval -1.0
 * @note An empty geometry bounds no area, so its perimeter is 0. The question
 * has an answer, and #lwgeom_perimeter_2d gives it
 * @note PostGIS function: @p LWGEOM_perimeter2d_poly(PG_FUNCTION_ARGS)
 */
double
geom_perimeter(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_not_geodetic_geo(gs))
    return -1.0;

  return geom_measure(gs, WALK_PERIMETER);
}

/**
 * @brief Return the boundary of a compound curve, that is, its two end points,
 * or an empty multipoint if the curve is closed
 * @details The embedded PostGIS @p lwgeom_boundary does not handle
 * @p COMPOUNDTYPE (it errors on it), while it does handle circular strings; the
 * boundary is computed here from the first point of the first component and the
 * last point of the last component, mirroring the linestring/circularstring case
 */
static LWGEOM *
lwcompound_boundary(const LWGEOM *geom)
{
  int32_t srid = lwgeom_get_srid(geom);
  uint8_t hasz = lwgeom_has_z(geom);
  uint8_t hasm = lwgeom_has_m(geom);
  if (lwgeom_is_closed(geom) || lwgeom_is_empty(geom))
    return (LWGEOM *) lwmpoint_construct_empty(srid, hasz, hasm);
  /* A compound curve is a chain of (circular) lines sharing their end points */
  const LWCOLLECTION *col = (const LWCOLLECTION *) geom;
  const LWLINE *first = (const LWLINE *) col->geoms[0];
  const LWLINE *last = (const LWLINE *) col->geoms[col->ngeoms - 1];
  LWMPOINT *result = lwmpoint_construct_empty(srid, hasz, hasm);
  POINT4D pt;
  getPoint4d_p(first->points, 0, &pt);
  lwmpoint_add_lwpoint(result, lwpoint_make(srid, hasz, hasm, &pt));
  getPoint4d_p(last->points, last->points->npoints - 1, &pt);
  lwmpoint_add_lwpoint(result, lwpoint_make(srid, hasz, hasm, &pt));
  return (LWGEOM *) result;
}

/**
 * @brief Return the boundary of a multisurface, that is, the union of the
 * boundaries of its member surfaces
 * @details The embedded PostGIS @p lwgeom_boundary does not handle
 * @p MULTISURFACETYPE (it errors on it), while it does handle its member curve
 * polygons; the boundaries of the members are collected and homogenized,
 * mirroring the multipolygon case
 */
static LWGEOM *
lwmsurface_boundary(const LWGEOM *geom)
{
  int32_t srid = lwgeom_get_srid(geom);
  uint8_t hasz = lwgeom_has_z(geom);
  uint8_t hasm = lwgeom_has_m(geom);
  const LWCOLLECTION *col = (const LWCOLLECTION *) geom;
  LWCOLLECTION *result =
    lwcollection_construct_empty(COLLECTIONTYPE, srid, hasz, hasm);
  for (uint32_t i = 0; i < col->ngeoms; i++)
    result = lwcollection_add_lwgeom(result, lwgeom_boundary(col->geoms[i]));
  LWGEOM *lwout = lwgeom_homogenize((LWGEOM *) result);
  lwgeom_free((LWGEOM *) result);
  return lwout;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the boundary of a geometry
 * @param[in] gs Geometry
 * @note PostGIS function: @p boundary(PG_FUNCTION_ARGS)
 * @csqlfn #Geom_boundary()
 */
GSERIALIZED *
geom_boundary(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_geodetic_geo(gs))
    return NULL;

  /* Empty.Boundary() == Empty, but of other dimension, so can't shortcut */
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  /* The embedded PostGIS lwgeom_boundary does not support compound curves or
   * multisurfaces; compute their boundary natively */
  LWGEOM *lwresult;
  if (geom->type == COMPOUNDTYPE)
    lwresult = lwcompound_boundary(geom);
  else if (geom->type == MULTISURFACETYPE)
    lwresult = lwmsurface_boundary(geom);
  else
    lwresult = lwgeom_boundary(geom);
  if (! lwresult)
  {
    lwgeom_free(geom);
    return NULL;
  }

  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(geom); lwgeom_free(lwresult);
  return result;
}

/**
 * @brief Read two serialized geometries as liblwgeom geometries, returning
 * false, with neither held, where either cannot be read
 * @param[in] gs1,gs2 Geometries
 * @param[out] geom1,geom2 Their liblwgeom geometries, freed by the caller
 */
bool
geom_lwgeom_pair(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  LWGEOM **geom1, LWGEOM **geom2)
{
  *geom1 = lwgeom_from_gserialized(gs1);
  if (! *geom1)
    return false;
  *geom2 = lwgeom_from_gserialized(gs2);
  if (! *geom2)
  {
    lwgeom_free(*geom1);
    return false;
  }
  return true;
}

/**
 * @ingroup meos_internal_geo_base_spatial
 * @brief Return the shortest 2D line between two geometries
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p LWGEOM_shortestline2d(PG_FUNCTION_ARGS)
 */
GSERIALIZED *
geom_shortestline2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1) ||
      gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return NULL;

  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return NULL;
  LWGEOM *line = lwgeom_closest_line(geom1, geom2);
  lwgeom_free(geom1); lwgeom_free(geom2);
  GSERIALIZED *result = NULL;
  if (! lwgeom_is_empty(line))
    result = geo_serialize(line);
  lwgeom_free(line);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_spatial
 * @brief Return the shortest line between two 3D geometries
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p LWGEOM_shortestline3d(PG_FUNCTION_ARGS)
 */
GSERIALIZED *
geom_shortestline3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1) ||
      gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return NULL;

  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return NULL;
  LWGEOM *line = lwgeom_closest_line_3d(geom1, geom2);
  lwgeom_free(geom1); lwgeom_free(geom2);
  GSERIALIZED *result = NULL;
  if (! lwgeom_is_empty(line))
    result = geo_serialize(line);
  lwgeom_free(line);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_spatial
 * @brief Return the shortest line between two geometries
 * @details The line is computed in 3D when the geometries have Z and in 2D
 * otherwise, as #geo_distance_fn selects the temporal distance, which refuses
 * operands of different dimensions; this is PostGIS @p ST_3DShortestLine when
 * both have Z and @p ST_ShortestLine otherwise
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS functions: @p LWGEOM_shortestline2d(PG_FUNCTION_ARGS),
 * @p LWGEOM_shortestline3d(PG_FUNCTION_ARGS)
 * @note Operands of different dimensions read the dimensions both have
 * @errval NULL
 */
GSERIALIZED *
geom_shortestline(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, NULL); VALIDATE_NOT_NULL(gs2, NULL);
  return FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags) ?
    geom_shortestline3d(gs1, gs2) : geom_shortestline2d(gs1, gs2);
}

/**
 * @brief Return the 2D distance between a point and a line or a polygon,
 * read on the serialized form of the line or the polygon, as the PostGIS
 * functions @p lw_dist2d_point_line and @p lw_dist2d_point_poly measure it
 * @details Each line or ring is read as a point array referencing the
 * serialized coordinates, which the PostGIS functions
 * @p ptarray_contains_point and @p lw_dist2d_pt_ptarray read as they read the
 * rings of the deserialized polygon
 */
static double
pt_linepoly_distance2d(const GSERIALIZED *gpt, const GSERIALIZED *gs)
{
  const POINT2D *p = GSERIALIZED_POINT2D_P(gpt);
  lwflags_t flags = gserialized_get_lwflags(gs);
  FLAGS_SET_BBOX(flags, 0);
  FLAGS_SET_READONLY(flags, 1);
  size_t ptsize = (size_t) FLAGS_NDIMS(flags) * sizeof(double);
  /* The geometry starts at the type word preceding the number of points */
  const uint8_t *g = gs_geometry_ptr(gs);
  uint32_t type, num;
  memcpy(&type, g, 4);
  memcpy(&num, g + 4, 4);
  DISTPTS dl;
  lw_dist2d_distpts_init(&dl, DIST_MIN);
  POINTARRAY pa;
  if (type == LINETYPE)
  {
    gs_ptarray_view(&pa, g + 8, num, flags);
    lw_dist2d_pt_ptarray(p, &pa, &dl);
    return dl.distance;
  }
  /* A polygon, read ring by ring (#gs_poly_coords) */
  const uint8_t *pts = gs_poly_coords(g, num);
  for (uint32_t i = 0; i < num; i++)
  {
    uint32_t npoints = gs_poly_ring_npoints(g, i);
    gs_ptarray_view(&pa, pts, npoints, flags);
    int loc = ptarray_contains_point(&pa, p);
    /* Outside the exterior ring, or inside a hole, the distance is the one to
     * that ring */
    if ((i == 0 && loc == LW_OUTSIDE) || (i > 0 && loc != LW_OUTSIDE))
    {
      lw_dist2d_pt_ptarray(p, &pa, &dl);
      return dl.distance;
    }
    pts += npoints * ptsize;
  }
  /* Inside the polygon */
  return 0.0;
}

/**
 * @brief Return true if a geometry of the type is one of straight edges whose
 * distance #geom_faces_distance2d answers
 */
bool
geom_distance_straight_type(uint32_t type)
{
  return type == POINTTYPE || type == LINETYPE || type == POLYGONTYPE ||
    type == MULTIPOINTTYPE || type == MULTILINETYPE || type == MULTIPOLYGONTYPE;
}

/**
 * @brief Return true if a geometry of the type is a triangle, a TIN or a
 * polyhedral surface, whose 2D distance #geom_distance2d reads in place as
 * the polygons their faces draw (#geom_distance2d_faces)
 */
static bool
geom_distance_faces_type(uint32_t type)
{
  return type == TRIANGLETYPE || type == TINTYPE ||
    type == POLYHEDRALSURFACETYPE;
}

/**
 * @brief Return true if a geometry of the type is one #geom_distance2d reads
 * before deserializing it: one of straight edges
 * (#geom_distance_straight_type), a geometry collection, or a triangle, a TIN
 * or a polyhedral surface (#geom_distance_faces_type)
 */
static bool
geom_distance2d_read_type(uint32_t type)
{
  return geom_distance_straight_type(type) || type == COLLECTIONTYPE ||
    geom_distance_faces_type(type);
}

/**
 * @brief Return the number of segments of a point array: a single point is a
 * segment of no length
 */
static uint32_t
geom_distance_nsegs(const POINTARRAY *pa)
{
  return (pa->npoints <= 1) ? pa->npoints : pa->npoints - 1;
}

/**
 * @brief Return the bytes a point of a point array takes, read once ahead of
 * a loop over its points in place of #getPoint2d_cp at each
 */
static pg_attribute_always_inline size_t
geom_pa_stride(const POINTARRAY *pa)
{
  return sizeof(double) * (size_t) FLAGS_NDIMS(pa->flags);
}

/**
 * @brief Return the coordinates of a point of a point array, given its stride
 * (#geom_pa_stride)
 */
static pg_attribute_always_inline const double *
geom_pa_point(const POINTARRAY *pa, size_t stride, uint32_t i)
{
  return (const double *) (pa->serialized_pointlist + stride * i);
}

/**
 * @brief Return the ends of the segment of rank @p k of a point array, each
 * the coordinates of a point, its x first
 */
static void
geom_distance_seg(const POINTARRAY *pa, uint32_t k, const double **a,
  const double **b)
{
  *a = (const double *) getPoint2d_cp(pa, k);
  *b = (const double *) getPoint2d_cp(pa, (pa->npoints == 1) ? k : k + 1);
}

/**
 * @brief Set the box of a segment, the least and the greatest of its two ends
 * along each coordinate
 * @details Where every coordinate is finite a comparison answers as `fmin`
 * and `fmax` do. A NaN coordinate sets NaN on one side of the box along its
 * axis, which a test of whether two boxes lie apart reads as not apart on
 * that side, as the dwithin walk of the curve model reads it
 * (#geom_curve_parts_within); the distance walks prune by boxes only where
 * every coordinate is finite
 */
static pg_attribute_always_inline void
geom_distance_seg_box(const double *a, const double *b, int ndims,
  double *lo, double *hi)
{
  for (int i = 0; i < ndims; i++)
  {
    bool less = a[i] < b[i];
    lo[i] = less ? a[i] : b[i];
    hi[i] = less ? b[i] : a[i];
  }
}

/** Point arrays of a geometry whose boxes the distance walk holds on the
 * stack */
#define GEOM_DISTANCE_BOXES 32

/**
 * @brief Return true if a point lies inside the region a list of rings bounds,
 * inside the first, the exterior, and outside the others, the holes, the point
 * on none of them
 * @details Each ring is read alone by #point_in_rings_exact, the exterior
 * first and then the holes, as #disc_walk_geom reads them
 * @pre The list holds a ring, as every face read does (#geom_faces_gs_count)
 */
static bool
geom_distance_rings_contain(POINTARRAY *const *rings, uint32_t n,
  const POINT2D *p)
{
  assert(n > 0);
  if (point_in_rings_exact(p, rings, 1) != 1)
    return false;
  for (uint32_t i = 1; i < n; i++)
    if (point_in_rings_exact(p, &rings[i], 1) == 1)
      return false;
  return true;
}

/**
 * @brief Return true if an end is within a distance of a segment, exactly
 * @details Where the coordinates are within a factor 2^400 of 1, the distance
 * in doubles lies within @p margin of the exact one, so an end past the distance
 * by more than that needs no exact sign (#point_segment_offset_sign)
 * @param[in] p,a,b The end and the two ends of the segment
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[in] dist Distance
 * @param[in] margin The margin, negative where no double evaluation is read
 */
static bool
geom_dwithin_end(const double *p, const double *a, const double *b, int ndims,
  double dist, double margin)
{
  if (margin >= 0.0 &&
      (sqrt(point_segment_distance_sqr_approx(p, a, b, ndims)) - margin) *
      (1.0 - 0x1p-50) > dist)
    return false;
  return point_segment_offset_sign(p, a, b, ndims, dist) <= 0;
}

/**
 * @brief Return true if two segments are within a distance, exactly
 * @details A gap along an axis above the distance in doubles lies above it
 * exactly, since rounding is monotone, which passes over a far pair without an
 * exact sign. Two segments are within it where they meet in 2D, or in 3D where
 * their nearest points lie inside both (#segment_interior_offset_sign), or else
 * where an end of one is (#geom_dwithin_end)
 */
static bool
geom_dwithin_segs(const double *a, const double *b, const double *c,
  const double *d, int ndims, double dist)
{
  double big = 0.0;
  for (int k = 0; k < ndims; k++)
  {
    if (fmin(c[k], d[k]) - fmax(a[k], b[k]) > dist ||
        fmin(a[k], b[k]) - fmax(c[k], d[k]) > dist)
      return false;
    big = fmax(big, fmax(fmax(fabs(a[k]), fabs(b[k])),
      fmax(fabs(c[k]), fabs(d[k]))));
  }
  double margin;
  if (! geom_distance_filter(big, &margin))
    margin = -1.0;
  /* A segment of no length is a point, nearest the other segment at itself:
   * that one end answers the pair */
  if (point_eq(a, b, ndims))
    return geom_dwithin_end(a, c, d, ndims, dist, margin);
  if (point_eq(c, d, ndims))
    return geom_dwithin_end(c, a, b, ndims, dist, margin);
  bool inner = (ndims == 2) ?
    linesegm_intersect(a[0], a[1], b[0], b[1], c[0], c[1], d[0],
      d[1]).type != INTERSECT_NONE :
    segment_interior_offset_sign(a, b, c, d, dist) <= 0;
  return inner || geom_dwithin_end(a, c, d, ndims, dist, margin) ||
    geom_dwithin_end(b, c, d, ndims, dist, margin) ||
    geom_dwithin_end(c, a, b, ndims, dist, margin) ||
    geom_dwithin_end(d, a, b, ndims, dist, margin);
}

/** A pair of segments whose distance may be the least, a point being a
 * segment of no length, or a pair of edges one of which at least is an arc,
 * and its place in the walk (#GeomDistanceCands) */
typedef struct
{
  const double *a, *b, *c, *d;   /**< The ends of the two segments */
  uint32_t idx;                  /**< Its place in the walk, which orders
                                      the pairs of equal distance where the
                                      walk sets the pair answering it, 0
                                      otherwise */
  const ExactArc *p, *q;         /**< The arc of the first edge and of the
                                      second, in place of its ends, or NULL
                                      for a point or a segment
                                      (#geom_curve_parts_distance) */
} GeomDistanceCand;

/**
 * @brief The candidates of a distance walk, in two or three coordinates: the
 * pairs of segments its first tier bounds in doubles and keeps, which its
 * second tier answers exactly by increasing lower bound while that bound
 * reaches the distance the answer cannot exceed (#DistCands)
 * @details The walk of two geometries (#geom_distance_walk) and the walk of a
 * disc over a geometry (#geom_distance2d_disc_witness), whose pairs hold the
 * centre as a segment of no length, share it. The answer is the least of the
 * distances less the radius, each the double nearest the exact one, and the
 * pair answering it is the first of the least in the walk
 */
typedef struct
{
  DistCands t;                   /**< The running minimum, first */
  int ndims;                     /**< Number of coordinates, 2 or 3 */
  double big;                    /**< Bound on the magnitude of a coordinate
                                      (#segment_distance_exact_bounded) */
  double cut;                    /**< The cut of a walk asked only whether
                                      a pair is within it */
  bool *within;                  /**< Set where a pair is
                                      (#geom_distance_cands_within) */
  bool found;                    /**< Whether a pair answers the least */
  GeomDistanceCand bestcand;     /**< The pair answering it */
  int bestside;                  /**< The side of its point along its segment
                                      where the pair holds a point
                                      (#linesegm_param_side), 2 before it is
                                      read */
  uint32_t count;                /**< Number of pairs read */
} GeomDistanceCands;

/**
 * @brief Return the least of @p bound and of a distance two geometries reach,
 * found apart from their segments and read with @p arg, as #DistCandsAnswer
 * answers a candidate with its caller's payload (#geom_distance_walk), given
 * the boxes of their point arrays where the walk reads them, NULL otherwise
 */
typedef double (*GeomDistanceUpper)(void *arg, double bound,
  const double *boxes1, const double *boxes2);

static bool geom_distance_cands_held(DistCands *t, const void *payload);

/* Set up the candidates of a walk, @p minhi seeding the least upper bound */
static void
geom_distance_cands_init(GeomDistanceCands *s, int ndims, double r,
  double big, double minhi)
{
  dist_cands_init(&s->t, sizeof(GeomDistanceCand), DIST_MIN, r, minhi);
  s->ndims = ndims;
  s->big = big;
  s->found = false;
  s->bestside = 2;
  s->count = 0;
  return;
}

/* Hold a pair of lower bound @p lo and upper bound @p hi */
static pg_attribute_always_inline void
geom_distance_cands_push(GeomDistanceCands *s, const double *a,
  const double *b, const double *c, const double *d, double lo, double hi,
  uint32_t idx)
{
  GeomDistanceCand *cand = dist_cands_push(&s->t, lo, hi);
  *cand = (GeomDistanceCand) {a, b, c, d, idx, NULL, NULL};
  return;
}

/* Set the point and the segment of a pair one of whose segments has no
 * length, the walk handing such a segment as its two ends at one address;
 * return false where neither is a point, or where the pair holds an arc */
static inline bool
geom_distance_cand_point(const GeomDistanceCand *c, const double **p,
  const double **s0, const double **s1)
{
  if (c->p || c->q)
    return false;
  if (c->a == c->b)
  {
    *p = c->a; *s0 = c->c; *s1 = c->d;
    return true;
  }
  if (c->c == c->d)
  {
    *p = c->c; *s0 = c->a; *s1 = c->b;
    return true;
  }
  return false;
}

/* Answer exactly a pair, the double nearest its distance less the radius, a
 * point and a segment by #point_segment_distance_offset_exact, two
 * segments by #segment_distance_exact_bounded, a point or a segment and an
 * arc by #arc_distance_exact and two arcs by #arcarc_distance_exact, the
 * radius then 0; keep it where it lowers the least found, or equals it at an
 * earlier place in the walk, and return it */
static pg_attribute_always_inline double
geom_distance_cands_answer(GeomDistanceCands *s, const GeomDistanceCand *c)
{
  const double *p, *s0, *s1;
  double v;
  if (c->p && c->q)
    v = arcarc_distance_exact(c->p, c->q);
  else if (c->p || c->q)
  {
    /* The point or the segment, its ends at one address for a point */
    const double *e0 = c->p ? c->c : c->a, *e1 = c->p ? c->d : c->b;
    v = arc_distance_exact(e0, (e0 == e1) ? NULL : e1, c->p ? c->p : c->q);
  }
  else if (geom_distance_cand_point(c, &p, &s0, &s1))
    v = point_segment_distance_offset_exact(p, s0, s1, s->ndims, s->t.r);
  else
  {
    assert(s->t.r == 0.0);
    v = segment_distance_exact_bounded(c->a, c->b, c->c, c->d, s->ndims,
      s->big);
  }
  if (v < s->t.best ||
      (v == s->t.best && s->found && c->idx < s->bestcand.idx))
  {
    s->t.best = v;
    s->bestcand = *c;
    s->bestside = 2;
    s->found = true;
  }
  return v;
}

/* Return the side of the point of the pair answering the walk along its
 * segment (#linesegm_param_side), read once for every pair compared with it */
static inline int
geom_distance_cands_side(GeomDistanceCands *s, const double *bp,
  const double *b0, const double *b1)
{
  if (s->bestside == 2)
    s->bestside = linesegm_param_side(b0, b1, bp, s->ndims);
  return s->bestside;
}

/* Return true where a pair holding a point ties with the pair answering the
 * walk: the same point (#point_eq), and an end of its segment shared with the
 * segment of the answer that is the nearest point to the point of both
 * (#linesegm_param_side, a segment of equal ends being nearest at either), so
 * that both distances are the distance of the point to that end; or the same
 * point and the segment of the answer itself, its ends at the same addresses,
 * as the walk of two geometries holds an end of two segments meeting there
 * once for each (#geom_distance_visit); or the two pairs transposed, the point
 * of each the end of the other's segment nearest the other's point, so that
 * both distances are the distance of the two points. The side of the point
 * of the answer along its segment is read once for every pair compared with
 * it (#geom_distance_cands_side) */
static bool
geom_distance_cands_tie(GeomDistanceCands *s, const GeomDistanceCand *c)
{
  const double *p, *s0, *s1, *bp, *b0, *b1;
  int n = s->ndims;
  if (! s->found || ! geom_distance_cand_point(c, &p, &s0, &s1) ||
      ! geom_distance_cand_point(&s->bestcand, &bp, &b0, &b1))
    return false;
  bool bdeg = point_eq(b0, b1, n), deg = point_eq(s0, s1, n);
  if (! point_eq(p, bp, n))
  {
    int i = point_eq(b0, p, n) ? 0 : (point_eq(b1, p, n) ? 1 : -1);
    int j = point_eq(s0, bp, n) ? 0 : (point_eq(s1, bp, n) ? 1 : -1);
    return i >= 0 && j >= 0 &&
      (bdeg || geom_distance_cands_side(s, bp, b0, b1) == (i ? 1 : -1)) &&
      (deg || linesegm_param_side(s0, s1, p, n) == (j ? 1 : -1));
  }
  if ((s0 == b0 && s1 == b1) || (s0 == b1 && s1 == b0))
    return true;
  for (int i = 0; i < 2; i++)
  {
    const double *e = i ? b1 : b0;
    int j = point_eq(s0, e, n) ? 0 : (point_eq(s1, e, n) ? 1 : -1);
    if (j >= 0 &&
        (bdeg || geom_distance_cands_side(s, bp, b0, b1) == (i ? 1 : -1)) &&
        (deg || linesegm_param_side(s0, s1, p, n) == (j ? 1 : -1)))
      return true;
  }
  return false;
}

/* Answer exactly a pair held, save one tying with the pair answering the
 * walk (#geom_distance_cands_tie), whose distance is the least already, the
 * first of the two in the walk then answering it (#dist_cands_settle) */
static bool
geom_distance_cands_held(DistCands *t, const void *payload)
{
  GeomDistanceCands *s = (GeomDistanceCands *) t;
  const GeomDistanceCand *c = payload;
  if (geom_distance_cands_tie(s, c))
  {
    if (c->idx < s->bestcand.idx)
    {
      s->bestcand = *c;
      s->bestside = 2;
    }
    return false;
  }
  geom_distance_cands_answer(s, c);
  return false;
}

/* Answer whether a pair held is within the cut of a walk asked only that
 * (#geom_dwithin_segs), its exact sign answering: the answer is the cut where
 * one is, which decides the walk (#dist_cands_settle) */
static bool
geom_distance_cands_within(DistCands *t, const void *payload)
{
  GeomDistanceCands *s = (GeomDistanceCands *) t;
  const GeomDistanceCand *c = payload;
  if (! geom_dwithin_segs(c->a, c->b, c->c, c->d, s->ndims, s->cut))
    return false;
  t->best = s->cut;
  *s->within = true;
  return true;
}

static pg_attribute_always_inline bool
geom_distance_visit(const double *a, const double *b, const double *c,
  const double *d, bool overlap, int ndims, bool filter, bool keep,
  double ext, double margin, GeomDistanceCands *s)
{
  /* Outside the range of the filter the pair is answered exactly by the
   * kernel, which scales the coordinates before it tests whether the
   * segments meet: the orientations #linesegm_intersect computes on them
   * overflow beyond 2^512 */
  if (! filter && ! keep)
  {
    GeomDistanceCand pair = {a, b, c, d, 0, NULL, NULL};
    return geom_distance_cands_answer(s, &pair) > 0.0;
  }
  if (filter && ndims == 2 && overlap && linesegm_intersect(a[0], a[1], b[0],
      b[1], c[0], c[1], d[0], d[1]).type != INTERSECT_NONE)
    return false;
  double lo = 0.0, hi = 0.0;
  int side = -1;
  if (! filter)
  {
    hi = INFINITY;
    side = 1;
  }
  else if (ndims == 3)
  {
    /* The interval of the squared distance of GTE's closest parameters and
     * of the Frank-Wolfe gap (#segment_distance_range), its roots moved out
     * past their rounding */
    double uu[3], vv[3], la = 0.0, lc = 0.0;
    for (int k = 0; k < 3; k++)
    {
      uu[k] = b[k] - a[k];
      vv[k] = d[k] - c[k];
      la += uu[k] * uu[k];
      lc += vv[k] * vv[k];
    }
    double lo2, hi2;
    if (segment_distance_range(a, uu, la, c, vv, lc, 3, ext, &lo2, &hi2))
    {
      lo = sqrt(lo2) * (1.0 - 0x1p-50);
      hi = sqrt(hi2) * (1.0 + 0x1p-50);
      side = 1;
    }
  }
  /* Two segments in 2D that do not meet are nearest at an end of one of them,
   * so each end is held with the other segment by its own bounds, as
   * #segment_distance_unscaled holds the four, and is answered as a point and
   * a segment (#geom_distance_cand_point); an end of two segments of the walk
   * held twice with one segment ties (#geom_distance_cands_tie) */
  if (side < 0 && ndims == 2 && ! keep && a != b && c != d)
  {
    const double *pt[4][3] = {{a, c, d}, {b, c, d}, {c, a, b}, {d, a, b}};
    for (int i = 0; i < 4; i++)
    {
      double e = sqrt(point_segment_distance_sqr_approx(pt[i][0], pt[i][1],
        pt[i][2], 2));
      double elo = ival_fmax((e - margin) * (1.0 - 0x1p-50), 0.0);
      if (elo > dist_cands_bound(&s->t))
        continue;
      geom_distance_cands_push(s, pt[i][0], pt[i][0], pt[i][1], pt[i][2],
        elo, (e + margin) * (1.0 + 0x1p-50), 0);
    }
    return true;
  }
  if (side <= 0)
  {
    double e = sqrt(ival_fmin(
      ival_fmin(point_segment_distance_sqr_approx(a, c, d, ndims),
        point_segment_distance_sqr_approx(b, c, d, ndims)),
      ival_fmin(point_segment_distance_sqr_approx(c, a, b, ndims),
        point_segment_distance_sqr_approx(d, a, b, ndims))));
    hi = (e + margin) * (1.0 + 0x1p-50);
    lo = (side < 0) ?
      ival_fmax((e - margin) * (1.0 - 0x1p-50), 0.0) : 0.0;
  }
  if (lo > dist_cands_bound(&s->t))
    return true;
  geom_distance_cands_push(s, a, b, c, d, lo, hi, 0);
  return true;
}

/**
 * @brief Return the double nearest the least distance of two segments, one
 * of each of two lists of point arrays, in two or three coordinates
 * @details A point is a segment of no length. Rounding is monotone, so the
 * least of the doubles nearest the distances of the pairs is the double
 * nearest the least distance. The search runs in two tiers, as a correctly
 * rounded function does: first, every pair whose boxes lie no farther apart
 * than the least upper bound found is bounded in doubles
 * (#geom_distance_visit), which keeps the pairs whose lower bound reaches it,
 * and two segments that meet answer 0; then the pairs kept, by increasing
 * lower bound, are each answered as the double nearest their distance while
 * their lower bound reaches the least found (#dist_cands_settle),
 * the tier the walk of a disc shares. Every bound only passes over pairs, so
 * no rounded value decides the answer
 * @param[in] arr1,n1 Point arrays of the first geometry and their number
 * @param[in] arr2,n2 Point arrays of the second geometry and their number
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[in] bounds Where not NULL, a bound on the magnitude of every
 * coordinate and a bound on every difference of two of them, which spare the
 * walk its pass over the coordinates (#geom_distance3d_exact)
 * @param[in] cut Where not NULL, a distance the answer is only compared with
 * (#geom_dwithin2d_exact). It seeds the least upper bound, so a pair whose lower
 * bound lies above it is passed over, and the walk stops at an upper bound below
 * it: the answer is then the double nearest the distance where that double is
 * at most @p cut with no upper bound below it, and otherwise a value on the same
 * side of @p cut as the distance
 * @param[in,out] within Where not NULL, with @p cut, set to true where two
 * segments are within @p cut exactly (#geom_dwithin_segs), the answer then
 * being @p cut; each pair kept is then answered by that exact sign alone, not
 * by its distance, and the answer is above @p cut where none is within it. A
 * pair kept is the only one whose distance can reach @p cut, so no other is
 * read
 * @param[in] upper,arg Where not NULL, a distance the two geometries reach
 * found apart (#GeomDistanceUpper), read with @p arg once the pairs are
 * bounded and before any is answered: it lowers the least upper bound of the
 * pairs, so a pair whose lower bound lies above it is never answered, and the
 * answer is then the double nearest the least distance of two segments where
 * that distance is at most the distance found, and otherwise a value not
 * below it
 * @return DBL_MAX where a list holds no point, an infinity where the distance
 * exceeds the largest double
 */
static pg_attribute_always_inline double
geom_distance_walk(const POINTARRAY *const *arr1, uint32_t n1,
  const POINTARRAY *const *arr2, uint32_t n2, int ndims,
  const double *bounds, const double *cut, bool *within,
  GeomDistanceUpper upper, void *arg)
{
  /* Two single segments, a point being one of no length, are the kernel's
   * own question */
  const double *a, *b, *c, *d;
  if (n1 == 1 && n2 == 1 && geom_distance_nsegs(arr1[0]) == 1 &&
      geom_distance_nsegs(arr2[0]) == 1)
  {
    geom_distance_seg(arr1[0], 0, &a, &b);
    geom_distance_seg(arr2[0], 0, &c, &d);
    /* Asked only whether they are within the cut, the exact sign answers */
    if (within)
    {
      *within = geom_dwithin_segs(a, b, c, d, ndims, *cut);
      return *within ? *cut : INFINITY;
    }
    return segment_distance_exact(a, b, c, d, ndims);
  }

  /* The largest magnitude of a coordinate and whether every one is finite
   * (#geom_coord_scan), and the box of the two geometries */
  double big = 0.0, z = 0.0;
  double lo[3] = {INFINITY, INFINITY, INFINITY},
    hi[3] = {-INFINITY, -INFINITY, -INFINITY};
  for (int g = 0; g < 2 && ! bounds; g++)
  {
    const POINTARRAY *const *arr = g ? arr2 : arr1;
    uint32_t n = g ? n2 : n1;
    for (uint32_t k = 0; k < n; k++)
    {
      size_t st = geom_pa_stride(arr[k]);
      for (uint32_t v = 0; v < arr[k]->npoints; v++)
      {
        const double *p = geom_pa_point(arr[k], st, v);
        geom_coord_scan(p, ndims, &big, &z);
        geom_box_extend(lo, hi, p, ndims);
      }
    }
  }
  bool finite = (z == 0.0);
  /* The extent of the two geometries along their coordinates, moved up past
   * its rounding, bounds every difference of two coordinates, which the
   * bounds of a pair of segments read (#segment_distance_range) */
  double ext = 0.0;
  if (bounds)
  {
    big = bounds[0];
    ext = bounds[1];
  }
  else
  {
    if (finite)
      for (int dim = 0; dim < ndims; dim++)
        if (hi[dim] - lo[dim] > ext)
          ext = hi[dim] - lo[dim];
    ext *= 1.0 + 0x1p-50;
    if (! isfinite(ext))
      ext = 0.0;
  }
  double margin;
  bool filter = geom_distance_filter(big, &margin);

  /* With several point arrays, the box of each, its least coordinates then
   * its greatest, which passes over a pair of arrays at once */
  double boxstack[2][GEOM_DISTANCE_BOXES][6], *boxes[2] = {NULL, NULL};
  if (finite && (n1 > 1 || n2 > 1))
    for (int g = 0; g < 2; g++)
    {
      const POINTARRAY *const *arr = g ? arr2 : arr1;
      uint32_t n = g ? n2 : n1;
      boxes[g] = (n > GEOM_DISTANCE_BOXES) ?
        palloc(sizeof(double) * 6 * n) : &boxstack[g][0][0];
      for (uint32_t k = 0; k < n; k++)
      {
        double *box = &boxes[g][6 * k];
        for (int dim = 0; dim < ndims; dim++)
        {
          box[dim] = INFINITY;
          box[3 + dim] = -INFINITY;
        }
        size_t st = geom_pa_stride(arr[k]);
        for (uint32_t v = 0; v < arr[k]->npoints; v++)
          geom_box_extend(box, box + 3, geom_pa_point(arr[k], st, v), ndims);
      }
    }

  /* First tier: the bounds of every pair whose boxes lie no farther apart
   * than the least upper bound found, the pairs whose lower bound reaches it
   * kept */
  GeomDistanceCands s;
  geom_distance_cands_init(&s, ndims, 0.0, big, cut ? *cut : INFINITY);
  bool overlap, meet = false, pairs = false, decided = false;
  for (uint32_t k1 = 0; k1 < n1 && ! meet && ! decided; k1++)
    for (uint32_t k2 = 0; k2 < n2 && ! meet && ! decided; k2++)
    {
      if (arr1[k1]->npoints > 0 && arr2[k2]->npoints > 0)
        pairs = true;
      /* Two point arrays whose boxes lie beyond the least found hold no
       * nearer pair */
      if (boxes[0])
      {
        double up = dist_cands_bound(&s.t);
        /* The overlap it states is set again before each pair reads it */
        const double *b1 = &boxes[0][6 * k1], *b2 = &boxes[1][6 * k2];
        if (geom_distance_box_beyond(b1, b1 + 3, b2, b2 + 3, ndims,
            geom_distance_bound_sqr(up), &overlap))
          continue;
      }
      uint32_t m1 = geom_distance_nsegs(arr1[k1]);
      uint32_t m2 = geom_distance_nsegs(arr2[k2]);
      for (uint32_t l1 = 0; l1 < m1 && ! meet && ! decided; l1++)
      {
        geom_distance_seg(arr1[k1], l1, &a, &b);
        double blo[3], bhi[3];
        if (finite)
          geom_distance_seg_box(a, b, ndims, blo, bhi);
        for (uint32_t l2 = 0; l2 < m2 && ! meet && ! decided; l2++)
        {
          geom_distance_seg(arr2[k2], l2, &c, &d);
          /* The gap of the boxes against the square of the least found moved
           * up past its rounding; a coordinate not finite leaves every pair
           * to the visit */
          overlap = true;
          if (finite)
          {
            double up = dist_cands_bound(&s.t);
            if (geom_distance_box_beyond(blo, bhi, c, d, ndims,
                geom_distance_bound_sqr(up), &overlap))
              continue;
          }
          meet = ! geom_distance_visit(a, b, c, d, overlap, ndims, filter,
            within != NULL, ext, margin, &s);
          decided = cut && dist_cands_bound(&s.t) < *cut;
        }
      }
    }

  /* Second tier: the pairs kept, by increasing lower bound, each answered
   * exactly while its lower bound reaches the least found */
  if (meet)
  {
    s.t.best = 0.0;
    if (within)
      *within = true;
  }
  else if (decided)
    s.t.best = dist_cands_bound(&s.t);
  else if (within)
  {
    /* Asked only whether a pair is within the cut, its exact sign answers,
     * the answer being the cut where one is and above it otherwise */
    s.cut = *cut;
    s.within = within;
    dist_cands_settle(&s.t, &geom_distance_cands_within, -INFINITY,
      -INFINITY);
  }
  else
  {
    /* A distance the geometries reach, found apart below the least upper
     * bound of the pairs, is the bound the pairs start from */
    if (upper)
    {
      double u = upper(arg, dist_cands_bound(&s.t), boxes[0], boxes[1]);
      if (u < s.t.minhi)
        s.t.minhi = u;
    }
    dist_cands_settle(&s.t, &geom_distance_cands_held,
      cut ? *cut : -INFINITY, 0.0);
  }
  double best = s.t.best;
  dist_cands_free(&s.t);
  for (int g = 0; g < 2; g++)
    if (boxes[g] && boxes[g] != &boxstack[g][0][0])
      pfree(boxes[g]);
  /* A list holding no point leaves no pair, while a pair whose distance
   * exceeds the largest double answers an infinity */
  return pairs ? best : DBL_MAX;
}

/**
 * @brief Return true if a geometry of the type is one of points and segments
 * whose 3D distance #geom_distance3d_exact answers
 */
static bool
geom_distance3d_straight_type(uint32_t type)
{
  return type == POINTTYPE || type == LINETYPE || type == MULTIPOINTTYPE ||
    type == MULTILINETYPE;
}

/**
 * @brief A face of a geometry in 3D, a polygon or a triangle all of whose
 * vertices lie exactly in one plane, which three of them span
 * @details The face is the region its rings bound in that plane, holes
 * included, read by the parity of the crossings of a ray (#geom_face_inside)
 */
typedef struct
{
  POINTARRAY *const *rings;  /**< Rings, the exterior first */
  uint32_t nrings;           /**< Number of rings */
  const double *a, *b, *c;   /**< Three vertices spanning the plane */
  int axis;                  /**< An axis the normal is not parallel to */
  int naxis;                 /**< The axis the normal lies along, or -1 */
  double lo[3], hi[3];       /**< Box of the vertices: x, y and z where the
                              *   plane is read (#geom_face_plane), x and y
                              *   where the 2D inside test reads the face
                              *   (#geom_face_box) */
  bool boxed;                /**< Whether #geom_face_box has set the box on
                              *   x and y */
} GeomFace;

/** Point arrays and faces a geometry holds on the stack, beyond which they
 * are allocated */
#define GEOM_FACES_ARRAYS 16
#define GEOM_FACES_FACES 4

/**
 * @brief The point arrays and the faces of a geometry, read in place on its
 * serialized form (#geom_faces_init), the one reading of its readers in 2D
 * and 3D: #geom_distance3d_exact, #geom_distance2d_faces,
 * #geom_dwithin2d_exact, #geom_dwithin3d_faces and
 * #geom_point_intersects3d_faces
 * @details The point arrays reference the serialized coordinates, as
 * #geo_walk_measure reads them, held with the faces in the arrays on the
 * stack of the structure until they outgrow them
 */
typedef struct
{
  const POINTARRAY **arrs;   /**< Points, lines and rings */
  uint32_t narrs, caparrs;   /**< Their number and the capacity */
  GeomFace *faces;           /**< Faces */
  uint32_t nfaces, capfaces; /**< Their number and the capacity */
  POINTARRAY *pas;           /**< The point arrays themselves */
  POINTARRAY **rings;        /**< The rings of the faces, in order */
  uint32_t npas, nrings;     /**< Their numbers */
  const POINTARRAY *arrstack[GEOM_FACES_ARRAYS];
  POINTARRAY pastack[GEOM_FACES_ARRAYS];
  POINTARRAY *ringstack[GEOM_FACES_ARRAYS];
  GeomFace facestack[GEOM_FACES_FACES];
} GeomFaces;

static bool geom_faces_init(GeomFaces *gf, const GSERIALIZED *gs,
  bool flat);
static void geom_faces_free(GeomFaces *gf);

/**
 * @brief Return the double nearest the distance of two geometries of points
 * and segments, 3D, read on their serialized form
 * (#geom_distance_walk, #geom_faces_init)
 * @param[in] gs1,gs2 Geometries with Z of the types
 * #geom_distance3d_straight_type admits, not empty
 * @param[in] cut Distance at which the walk stops, as #geom_distance_walk reads
 * it @nullable
 */
static double
geom_distance3d_exact(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  const double *cut, bool *within)
{
  GeomFaces faces[2];
  /* A geometry of points and segments holds no face, so its reading cannot
   * fail */
  geom_faces_init(&faces[0], gs1, false);
  geom_faces_init(&faces[1], gs2, false);
  /* The boxes the serialized geometries carry, rounded outward to floats,
   * bound every coordinate, each finite (#ensure_finite_geo). A float holds
   * 24 bits and no magnitude below 2^-149, so the boxes are read only where
   * they are tight: their largest magnitude within 2^100 of 1 and their
   * extent at least 2^-20 of it, the rounding of a float then at most an
   * eighth of the extent. Elsewhere, or where either box is missing or not
   * finite, the walk reads the coordinates themselves; two single segments,
   * which the walk answers at once, read no box */
  GBOX box[2];
  double bounds[2];
  const double *pbounds = NULL;
  bool single = faces[0].narrs == 1 && faces[1].narrs == 1 &&
    geom_distance_nsegs(faces[0].arrs[0]) == 1 &&
    geom_distance_nsegs(faces[1].arrs[0]) == 1;
  if (! single && gserialized_fast_gbox_p(gs1, &box[0]) == LW_SUCCESS &&
      gserialized_fast_gbox_p(gs2, &box[1]) == LW_SUCCESS &&
      FLAGS_GET_Z(box[0].flags) && FLAGS_GET_Z(box[1].flags))
  {
    double big = 0.0, ext = 0.0;
    const double lo[2][3] = {{box[0].xmin, box[0].ymin, box[0].zmin},
      {box[1].xmin, box[1].ymin, box[1].zmin}};
    const double hi[2][3] = {{box[0].xmax, box[0].ymax, box[0].zmax},
      {box[1].xmax, box[1].ymax, box[1].zmax}};
    bool ok = true;
    for (int c = 0; c < 3; c++)
    {
      for (int g = 0; g < 2; g++)
      {
        ok = ok && isfinite(lo[g][c]) && isfinite(hi[g][c]);
        if (fabs(lo[g][c]) > big)
          big = fabs(lo[g][c]);
        if (fabs(hi[g][c]) > big)
          big = fabs(hi[g][c]);
      }
      double e = ((hi[0][c] > hi[1][c]) ? hi[0][c] : hi[1][c]) -
        ((lo[0][c] < lo[1][c]) ? lo[0][c] : lo[1][c]);
      if (e > ext)
        ext = e;
    }
    ext *= 1.0 + 0x1p-50;
    if (ok && isfinite(ext) && big >= 0x1p-100 && big <= 0x1p100 &&
        ext >= 0x1p-20 * big)
    {
      bounds[0] = big;
      bounds[1] = ext;
      pbounds = bounds;
    }
  }
  double best = geom_distance_walk(
    (const POINTARRAY *const *) faces[0].arrs, faces[0].narrs,
    (const POINTARRAY *const *) faces[1].arrs, faces[1].narrs, 3, pbounds, cut,
    within, NULL, NULL);
  geom_faces_free(&faces[0]);
  geom_faces_free(&faces[1]);
  return best;
}

/**
 * @brief State of the in-place walk of #geom_distance2d_disc_witness
 */
typedef struct
{
  const double *c;     /**< Centre */
  POINT2D centre;      /**< Centre, as a point */
  double r;            /**< Radius */
  bool filter;         /**< Whether the double evaluation filters */
  double margin;       /**< Margin of the double evaluation */
  GeomDistanceCands s; /**< Candidates, each the centre and a segment, and the
                            least found */
  double thr2;         /**< Square the double evaluation is compared with */
  double xl, xr, yl, yr; /**< Window of the centre plus or minus the reach */
  double *seg;         /**< Ends of the segment answering it @nullable */
  bool *inside;        /**< Whether a polygon holds the centre @nullable */
} DiscWalk;

/* Narrow the window and the threshold of the walk to a distance @p reach of
 * the centre that the answer cannot exceed */
static void
disc_walk_narrow(DiscWalk *w, double reach)
{
  if (w->filter)
    w->thr2 = geom_distance_bound_sqr(reach + w->margin);
  double h = reach + 4.0 * DBL_EPSILON * (fabs(w->c[0]) + fabs(w->c[1]) +
    reach) + DBL_MIN;
  w->xl = w->c[0] - h; w->xr = w->c[0] + h;
  w->yl = w->c[1] - h; w->yr = w->c[1] + h;
  return;
}

/* Answer exactly the segment at place @p idx of the walk; return true where
 * it answers the walk, its distance lowering the least found or equalling it
 * at an earlier place (#geom_distance_cands_answer) */
static bool
disc_walk_answer(DiscWalk *w, const POINT2D *a, const POINT2D *b,
  uint32_t idx)
{
  GeomDistanceCand c = {w->c, w->c, (const double *) a, (const double *) b,
    idx, NULL, NULL};
  geom_distance_cands_answer(&w->s, &c);
  return w->s.found && w->s.bestcand.idx == idx;
}

/* Read a segment the window keeps, a point being a segment of no length.
 * Where the double evaluation filters, the segment is passed over where its
 * squared distance in doubles lies beyond the threshold; otherwise its
 * distance in doubles, within the margin of the exact one, bounds it, and
 * the segment is held as a candidate while its lower bound reaches the
 * distance the answer cannot exceed, its upper bound narrowing the window
 * (#dist_cands_settle answers them). A segment the disc may meet, and every
 * segment where the double evaluation does not filter, is answered at once.
 * Return true where the window narrows */
static bool
disc_walk_read(DiscWalk *w, const POINT2D *a, const POINT2D *b)
{
  uint32_t idx = w->s.count++;
  if (! w->filter)
  {
    if (! disc_walk_answer(w, a, b, idx))
      return false;
    disc_walk_narrow(w, w->s.t.best + w->r);
    return true;
  }
  double d2 = point_segment_distance_sqr_approx((const double *) &w->centre,
    (const double *) a, (const double *) b, 2);
  if (d2 > w->thr2)
    return false;
  double e = sqrt(d2);
  double lo = (e - w->margin) * (1.0 - 0x1p-50);
  /* The disc may meet the segment: answered at once, so that the walk stops
   * at the first segment it meets */
  if (lo <= w->r)
  {
    if (! disc_walk_answer(w, a, b, idx))
      return false;
    disc_walk_narrow(w, ival_fmin(w->s.t.minhi, w->s.t.best + w->r));
    return true;
  }
  if (lo > dist_cands_bound(&w->s.t))
    return false;
  double hi = (e + w->margin) * (1.0 + 0x1p-50), minhi = w->s.t.minhi;
  geom_distance_cands_push(&w->s, w->c, w->c, (const double *) a,
    (const double *) b, lo, hi, idx);
  if (! (hi < minhi))
    return false;
  disc_walk_narrow(w, ival_fmin(hi, w->s.t.best + w->r));
  return true;
}

/* Read the segments of a line or a ring of @p npoints serialized
 * coordinates: a segment whose two ends lie beyond one side of the window is
 * passed over, and a NaN makes each comparison false and passes over no
 * segment. Where @p inring is not NULL, the even-odd crossings of the
 * rightward ray from the centre are counted on every segment before it is
 * passed over, as #point_in_rings_exact counts them, each end compared
 * with the centre once. The window is read from locals, refreshed only where a
 * segment lowers the least found, and the walk stops where it reaches 0 */
static pg_attribute_always_inline void
disc_walk_points(DiscWalk *w, const double *pts, uint32_t npoints, size_t st,
  bool *inring)
{
  if (npoints == 0)
    return;
  if (npoints == 1)
  {
    if (w->s.t.best > 0.0)
      disc_walk_read(w, (const POINT2D *) pts, (const POINT2D *) pts);
    return;
  }
  const double cx = w->c[0], cy = w->c[1];
  double xl = w->xl, xr = w->xr, yl = w->yl, yr = w->yr;
  const double *q = pts, *end = pts + (size_t) (npoints - 1) * st;
  bool above = q[1] > cy, par = false;
  for (; q < end; q += st)
  {
    const double *n = q + st;
    bool nabove = n[1] > cy;
    if (inring && above != nabove)
    {
      /* One end lies above the centre, so the segment rises where the end
       * it reaches does */
      int side = cross_product_sign(q[0], q[1], n[0], n[1], q[0], q[1], cx,
        cy);
      if (nabove ? side > 0 : side < 0)
        par = ! par;
    }
    above = nabove;
    if ((q[0] > xr && n[0] > xr) || (q[0] < xl && n[0] < xl) ||
        (q[1] > yr && n[1] > yr) || (q[1] < yl && n[1] < yl))
      continue;
    if (disc_walk_read(w, (const POINT2D *) q, (const POINT2D *) n))
    {
      if (! (w->s.t.best > 0.0))
        break;
      xl = w->xl; xr = w->xr; yl = w->yl; yr = w->yr;
    }
  }
  if (inring)
    *inring = par;
  return;
}

/* Read the geometry serialized at @p p, a point, a line, a polygon or a
 * collection of them, as #geo_walk_measure reads it, setting in @p size the
 * number of bytes it takes, and stopping where the least distance reaches 0.
 * The centre lies inside a polygon where it lies inside its shell and in none
 * of its holes, each ring read by #disc_walk_points */
static void
disc_walk_geom(DiscWalk *w, const uint8_t *p, uint32_t ndims, size_t *size)
{
  uint32_t type, num;
  memcpy(&type, p, 4);
  memcpy(&num, p + 4, 4);
  size_t st = ndims;
  if (type == POINTTYPE || type == LINETYPE)
  {
    /* The coordinates as doubles aligned on 8 bytes, as #poly_walk_measure
     * reads them */
    const void *coords = p + 8;
    disc_walk_points(w, coords, num, st, NULL);
    *size = 8 + (size_t) num * st * sizeof(double);
    return;
  }
  if (type == POLYGONTYPE || type == TRIANGLETYPE)
  {
    const double *pts;
    bool inpoly = false;
    if (type == TRIANGLETYPE)
    {
      /* A polygon of one ring, its points serialized as those of a line */
      const void *coords = p + 8;
      pts = coords;
      disc_walk_points(w, pts, num, st, &inpoly);
      pts += (size_t) num * st;
    }
    else
    {
      const void *coords = gs_poly_coords(p, num);
      pts = coords;
      for (uint32_t k = 0; k < num; k++)
      {
        uint32_t npoints = gs_poly_ring_npoints(p, k);
        bool inring = false;
        if (w->s.t.best > 0.0)
          disc_walk_points(w, pts, npoints, st, &inring);
        /* Inside the shell and outside every hole */
        inpoly = (k == 0) ? inring : (inpoly && ! inring);
        pts += (size_t) npoints * st;
      }
    }
    /* The disc meets a polygon or a triangle holding its centre, the
     * segment answering it being the one found before */
    if (inpoly)
      dist_cands_settle(&w->s.t, &geom_distance_cands_held, -INFINITY,
        0.0);
    if (inpoly && w->s.t.best > 0.0)
    {
      w->s.t.best = 0.0;
      if (w->inside)
        *w->inside = true;
    }
    *size = (size_t) ((const uint8_t *) pts - p);
    return;
  }
  /* A multipoint, a multiline or a multipolygon */
  /* A TIN and a polyhedral surface, the collections of their faces */
  size_t off = 8;
  for (uint32_t i = 0; i < num && w->s.t.best > 0.0; i++)
  {
    size_t sub;
    disc_walk_geom(w, p + off, ndims, &sub);
    off += sub;
  }
  *size = off;
  return;
}

/**
 * @brief Return the double nearest the distance of a geometry of straight
 * edges or of faces to the disc of centre @p c and radius @p r, 2D, or -1 for
 * a geometry of another type
 * @details A triangle is read as a polygon of one ring, and a TIN and a
 * polyhedral surface as the collections of their faces. The disc of
 * #geom_faces_distance2d: the distance of the centre to
 * the geometry less the radius, 0 where the disc meets the geometry. Each
 * segment, a point being a segment of no length, answers the double nearest
 * its distance less the radius (#point_segment_distance_offset_exact), and
 * rounding is monotone, so the least of these doubles is the answer. The
 * coordinates are read in place in one pass. The search starts from the
 * first segment and passes over a segment whose two ends lie beyond one side
 * of the window of the centre plus or minus the radius plus the least found,
 * widened past the rounding of its bounds, or whose squared distance in
 * doubles, within a few units in the last place of the largest coordinate of
 * the exact one where the coordinates are within a factor 2^400 of 1 (read
 * from the box of the geometry), lies farther than that by 2^-40 of that
 * coordinate. A segment the search keeps, where the disc cannot meet it, is
 * bounded by that distance in doubles and answered exactly only where its
 * lower bound reaches the least upper bound found, by increasing lower bound,
 * as #geom_distance_walk answers its pairs; the segment answering the
 * distance is the first of the least. The disc meets a polygon whose interior
 * holds its centre,
 * decided exactly by the even-odd crossings of its rings, counted in the same
 * pass as #point_in_rings_exact counts them
 *
 * The segment answering the distance, where @p seg is not NULL, is the first
 * whose distance less the radius is the least, its ends in @p seg as
 * `ax, ay, bx, by`, a point being a segment of no length; @p inside is true
 * where the answer is 0 because a polygon or a triangle holds the centre, the
 * segment then being the one found before. #geom_distance2d_disc asks for the
 * distance alone
 * @param[in] c Centre, two coordinates
 * @param[in] r Radius, not negative
 * @param[in] gs Geometry, not empty
 * @param[out] seg Ends of the segment @nullable
 * @param[out] inside Whether a polygon holds the centre @nullable
 * @return DBL_MAX where the geometry holds no point, an infinity where the
 * distance exceeds the largest double
 */
double
geom_distance2d_disc_witness(const double *c, double r, const GSERIALIZED *gs,
  double *seg, bool *inside)
{
  if (inside)
    *inside = false;
  uint32_t type = gserialized_get_type(gs);
  if (! geom_distance_straight_type(type) && ! geom_distance_faces_type(type))
    return -1.0;
  DiscWalk w;
  w.c = c;
  w.centre.x = c[0]; w.centre.y = c[1];
  w.r = r;
  w.seg = seg;
  w.inside = inside;
  /* The largest magnitude of a coordinate, which sizes the margin of the
   * double evaluation, read from the box of the geometry, whose bounds are
   * rounded outward save beyond the largest float, where a bound is that
   * float and so bounds nothing (#area_box_unit), the magnitude then being
   * unbounded; comparisons leave it as it is on a NaN, where the exact kernel
   * answers */
  double big = fmax(fabs(c[0]), fabs(c[1]));
  GBOX box;
  if (gserialized_get_gbox_p(gs, &box) == LW_SUCCESS)
  {
    const double m[4] = {fabs(box.xmin), fabs(box.xmax), fabs(box.ymin),
      fabs(box.ymax)};
    for (int j = 0; j < 4; j++)
      if (m[j] > big)
        big = m[j];
    if (big >= (double) FLT_MAX)
      big = INFINITY;
  }
  else
    big = INFINITY;
  w.filter = geom_distance_filter(big, &w.margin);
  /* No distance found yet: the window and the threshold pass the first
   * segment, which seeds the search */
  geom_distance_cands_init(&w.s, 2, r, big, INFINITY);
  w.thr2 = INFINITY;
  w.xl = w.yl = -INFINITY;
  w.xr = w.yr = INFINITY;
  size_t size;
  disc_walk_geom(&w, gs_geometry_ptr(gs), (uint32_t) G2FLAGS_NDIMS(gs->gflags),
    &size);
  dist_cands_settle(&w.s.t, &geom_distance_cands_held, -INFINITY, 0.0);
  if (seg && w.s.found)
  {
    seg[0] = w.s.bestcand.c[0]; seg[1] = w.s.bestcand.c[1];
    seg[2] = w.s.bestcand.d[0]; seg[3] = w.s.bestcand.d[1];
  }
  /* A segment read beyond the largest double answers an infinity */
  if (w.s.count > 0 && w.s.t.best == INFINITY)
  {
    dist_cands_free(&w.s.t);
    return INFINITY;
  }
  return dist_cands_answer(&w.s.t);
}

static bool geom_distance2d_faces(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2, double *result);

static bool geom_distance2d_curves(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2, double *result);

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the distance between two geometries
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p ST_Distance(PG_FUNCTION_ARGS)
 * @note The answer is the double nearest the exact distance
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
geom_distance2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  /* The Z dimension is not verified: this is the function selected for mixed
   * 2D/3D arguments, which are answered on their common dimensions */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return -1.0;

  /* Two geometries of straight edges: the double nearest their distance, read
   * in place on the serialized form. A geometry collection is one where its
   * members are, and is measured below otherwise (#geom_faces_init). A
   * triangle, a TIN and a polyhedral surface are read in place as the
   * polygons their faces draw (#geom_distance_faces_type) */
  uint32_t stype1 = gserialized_get_type(gs1);
  uint32_t stype2 = gserialized_get_type(gs2);
  if (geom_distance2d_read_type(stype1) && geom_distance2d_read_type(stype2))
  {
    double result = 0.0;
    bool straight = true;
    if (stype1 == POINTTYPE && stype2 == POINTTYPE)
      result = point_distance_exact(
        (const double *) GSERIALIZED_POINT2D_P(gs1),
        (const double *) GSERIALIZED_POINT2D_P(gs2), 2);
    /* A point and a geometry of straight edges or of faces: the disc of
     * radius 0 at the point, read in one pass over the geometry in place */
    else if (stype1 == POINTTYPE && stype2 != COLLECTIONTYPE)
      result = geom_distance2d_disc(
        (const double *) GSERIALIZED_POINT2D_P(gs1), 0.0, gs2);
    else if (stype2 == POINTTYPE && stype1 != COLLECTIONTYPE)
      result = geom_distance2d_disc(
        (const double *) GSERIALIZED_POINT2D_P(gs2), 0.0, gs1);
    /* Any other pair, a geometry collection included, is read in place, with
     * no geometry deserialized (#geom_distance2d_faces) */
    else
      straight = geom_distance2d_faces(gs1, gs2, &result);
    if (straight)
    {
      /* The double nearest a distance of finite coordinates is infinite where
       * the distance leaves the doubles (#ensure_finite_result) */
      if (! ensure_finite_result(result))
        return -1.0;
      return result;
    }
  }

  /* Fast path: the distance between two points is computed from their
   * coordinates with the primitive that the general computation reaches, which
   * avoids deserializing the geometries. This keeps the deserialization out of
   * the temporal-distance hot path, where the lifting loop computes the
   * distance for every synchronized pair of instants */
  if (gserialized_get_type(gs1) == POINTTYPE &&
      gserialized_get_type(gs2) == POINTTYPE)
  {
    DISTPTS dl;
    lw_dist2d_distpts_init(&dl, DIST_MIN);
    lw_dist2d_pt_pt(GSERIALIZED_POINT2D_P(gs1), GSERIALIZED_POINT2D_P(gs2),
      &dl);
    return dl.distance;
  }
  /* A point and a line or a polygon are measured on the serialized form of the
   * line or the polygon, with the primitives the general computation reaches */
  uint32_t type1 = gserialized_get_type(gs1);
  uint32_t type2 = gserialized_get_type(gs2);
  if (type1 == POINTTYPE && (type2 == LINETYPE || type2 == POLYGONTYPE))
    return pt_linepoly_distance2d(gs1, gs2);
  if (type2 == POINTTYPE && (type1 == LINETYPE || type1 == POLYGONTYPE))
    return pt_linepoly_distance2d(gs2, gs1);

  /* Any other pair, a geometry carrying an arc among them: the double nearest
   * their distance, read in place, with no geometry deserialized
   * (#geom_distance2d_curves) */
  double result = 0.0;
  if (! geom_distance2d_curves(gs1, gs2, &result) ||
      ! ensure_finite_result(result))
    return -1.0;
  return result;
}

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the maximum distance between two geometries
 * @details The maximum distance is the distance between the two points, one
 * on each geometry, that are farthest from each other
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p ST_MaxDistance(PG_FUNCTION_ARGS)
 * @note A geometry carrying a circular arc is not supported, since the
 * underlying computation implements the maximum only for straight edges, so
 * the operands have no answer
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
geom_max_distance2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return -1.0;

  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return -1.0;
  double maxdist = (lwgeom_has_arc(geom1) || lwgeom_has_arc(geom2)) ?
    -1.0 : lwgeom_maxdistance2d(geom1, geom2);
  lwgeom_free(geom1);
  lwgeom_free(geom2);
  return maxdist;
}

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the maximum distance between two geometries in 3D
 * @details The maximum distance is the distance between the two points, one
 * on each geometry, that are farthest from each other
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p ST_3DMaxDistance(PG_FUNCTION_ARGS)
 * @note A geometry carrying a circular arc is not supported, since the
 * underlying computation implements the maximum only for straight edges, so
 * the operands have no answer
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
geom_max_distance3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return -1.0;

  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return -1.0;
  double maxdist = (lwgeom_has_arc(geom1) || lwgeom_has_arc(geom2)) ?
    -1.0 : lwgeom_maxdistance3d(geom1, geom2);
  lwgeom_free(geom1);
  lwgeom_free(geom2);
  return maxdist;
}

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the maximum distance between two geometries
 * @details The maximum distance is measured in 3D when the geometries have Z
 * and in 2D otherwise, refusing geometries of different dimensions, as
 * #geom_distance measures the distance; this is PostGIS @p ST_3DMaxDistance
 * when both have Z and @p ST_MaxDistance otherwise
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS functions: @p ST_MaxDistance(PG_FUNCTION_ARGS),
 * @p ST_3DMaxDistance(PG_FUNCTION_ARGS)
 * @note Operands of different dimensions read the dimensions both have
 * @note A geometry carrying a circular arc is not supported, since the
 * underlying computation implements the maximum only for straight edges, so
 * the operands have no answer
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
geom_max_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, -1.0); VALIDATE_NOT_NULL(gs2, -1.0);
  return FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags) ?
    geom_max_distance3d(gs1, gs2) : geom_max_distance2d(gs1, gs2);
}

static bool geom_distance3d_faces(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2, double *result);

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the 3D distance between two geometries
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p ST_3DDistance(PG_FUNCTION_ARGS)
 * @note The answer is the double nearest the exact distance
 * @note A geometry with no Z has any Z, so the answer is the distance in 2D, as
 * in PostGIS
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
geom_distance3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  /* The Z dimension is not verified: PostGIS function
   * #lwgeom_mindistance3d_tolerance reduces to its 2D counterpart when one of
   * the geometries has no Z, regarding the missing value as any value */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return -1.0;
  if (! FLAGS_GET_Z(gs1->gflags) || ! FLAGS_GET_Z(gs2->gflags))
    return geom_distance2d(gs1, gs2);

  /* Two geometries with Z of points and segments: the double nearest their 3D
   * distance, two points from their coordinates without deserializing them */
  uint32_t ztype1 = gserialized_get_type(gs1);
  uint32_t ztype2 = gserialized_get_type(gs2);
  if (FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags) &&
      geom_distance3d_straight_type(ztype1) &&
      geom_distance3d_straight_type(ztype2))
  {
    double result = (ztype1 == POINTTYPE && ztype2 == POINTTYPE) ?
      point_distance_exact((const double *) GSERIALIZED_POINT3DZ_P(gs1),
        (const double *) GSERIALIZED_POINT3DZ_P(gs2), 3) :
      geom_distance3d_exact(gs1, gs2, NULL, NULL);
    /* The double nearest a distance of finite coordinates is infinite where
     * the distance leaves the doubles, as #geom_distance2d raises it */
    if (! ensure_finite_result(result))
      return -1.0;
    return result;
  }

  /* Fast path: the distance between two points with Z is computed from their
   * coordinates with the primitive that the general computation reaches, which
   * avoids deserializing the geometries */
  if (gserialized_get_type(gs1) == POINTTYPE && 
      gserialized_get_type(gs2) == POINTTYPE)
  {
    DISTPTS3D dl;
    memset(&dl, 0, sizeof(DISTPTS3D));
    dl.mode = DIST_MIN;
    dl.distance = DBL_MAX;
    dl.tolerance = 0.0;
    dl.twisted = -1;
    lw_dist3d_pt_pt(GSERIALIZED_POINT3DZ_P(gs1), GSERIALIZED_POINT3DZ_P(gs2),
      &dl);
    return dl.distance;
  }

  /* Two geometries of points, segments and faces lying exactly in a plane,
   * a solid among them: the double nearest their distance */
  double faces;
  if (geom_distance3d_faces(gs1, gs2, &faces))
    return ensure_finite_result(faces) ? faces : -1.0;

  /* A polygon not lying in a plane, a solid inside a collection or an arc */
  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return -1.0;
  double mindist = lwgeom_mindistance3d(geom1, geom2);
  lwgeom_free(geom1); lwgeom_free(geom2);
  return mindist;
}

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the distance between two geometries
 * @details The distance is measured in 3D when the geometries have Z and in
 * 2D otherwise, as #geo_distance_fn selects the temporal distance, which
 * refuses operands of different dimensions; this is PostGIS @p ST_3DDistance
 * when both have Z and @p ST_Distance otherwise
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS functions: @p ST_Distance(PG_FUNCTION_ARGS),
 * @p ST_3DDistance(PG_FUNCTION_ARGS)
 * @note Operands of different dimensions read the dimensions both have
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
geom_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, -1.0); VALIDATE_NOT_NULL(gs2, -1.0);
  return FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags) ?
    geom_distance3d(gs1, gs2) : geom_distance2d(gs1, gs2);
}

static bool geom_is_solid(const GSERIALIZED *gs);
static bool geom_dwithin3d_faces(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2, double dist, bool *result);
static bool geom_point_intersects3d_faces(const GSERIALIZED *point,
  const GSERIALIZED *gs, bool *result);

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the 3D geometries intersect
 * @details Two geometries with Z of points, segments and faces lying exactly
 * in a plane are answered exactly on their serialized form, as
 * #geom_dwithin3d answers them at a distance of 0 (#geom_dwithin3d_faces):
 * the distance of liblwgeom rounds to 0 for a point that misses a face by less
 * than a unit in the last place. A solid holds what lies inside it, which the
 * test of liblwgeom, #lwgeom_solid_contains_lwgeom, reads by clipping the
 * solid at the first point of the other geometry alone. A point and a geometry
 * that is no solid are read with no walk of the distance
 * (#geom_point_intersects3d_faces). A polygon not lying in a plane and an arc
 * read the distance of liblwgeom at 0
 * @param[in] gs1,gs2 Geometries
 * @pre The arguments are valid, as #geom_intersects3d ensures
 */
bool
geom_intersects3d_intl(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  assert(ensure_valid_geo_geo(gs1, gs2));
  assert(ensure_not_geodetic_geo(gs1));
  /* An empty geometry intersects nothing */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return false;

  /* Two geometries with Z of points, segments and faces lying exactly in a
   * plane are answered on their serialized form, with no LWGEOM */
  if (FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags))
  {
    bool within = false, exact;
    if (gserialized_get_type(gs1) == POINTTYPE && ! geom_is_solid(gs2))
      exact = geom_point_intersects3d_faces(gs1, gs2, &within);
    else if (gserialized_get_type(gs2) == POINTTYPE && ! geom_is_solid(gs1))
      exact = geom_point_intersects3d_faces(gs2, gs1, &within);
    else
      exact = geom_dwithin3d_faces(gs1, gs2, 0.0, &within);
    if (exact)
      return within;
  }

  void *ent1, *ent2;
  LWGEOM *made1, *made2;
  const LWGEOM *geom1 = relate_ctx_borrow_geom(gs1, &ent1, &made1);
  const LWGEOM *geom2 = relate_ctx_borrow_geom(gs2, &ent2, &made2);
  /* A kept geometry is read in the context that keeps it, as a relationship
   * reads it (#relate_ctx_borrow): liblwgeom attaches boxes to the geometry
   * it measures and to its parts, and they must live as long as the entry */
  MeosMemory *previous = meos_memory_switch(relate_ctx_memory());
  double mindist = (geom1 && geom2) ?
    lwgeom_mindistance3d_tolerance((LWGEOM *) geom1, (LWGEOM *) geom2, 0.0) :
    DBL_MAX;
  meos_memory_switch(previous);
  relate_ctx_return_geom(ent1); relate_ctx_return_geom(ent2);
  if (made1) lwgeom_free(made1);
  if (made2) lwgeom_free(made2);
  /* empty geometries cases should be right handled since return from
     underlying functions should be DBL_MAX which causes false as answer */
  return (mindist == 0.0);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the 3D geometries intersect
 * @details The answer is that of #geom_intersects3d_intl once the arguments
 * are valid
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p ST_3DIntersects(PG_FUNCTION_ARGS)
 */
bool
geom_intersects3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  /* The Z dimension is not verified: PostGIS function
   * #lwgeom_mindistance3d_tolerance reduces to its 2D counterpart when one of
   * the geometries has no Z, regarding the missing value as any value */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return false;
  return geom_intersects3d_intl(gs1, gs2);
}

static bool geom_dwithin2d_exact(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2, double dist, bool *result);

/**
 * @brief Return true if two geometries of points and segments are within a
 * distance, exactly, in 3D
 * @details The double nearest their distance decides where it differs from the
 * distance, since rounding is monotone, and the walk that finds it stops once
 * the answer is known (#geom_distance_walk). Where it equals the distance, their
 * distance is at most the distance exactly where two of their segments are
 * within it (#geom_dwithin_segs)
 * @param[in] gs1,gs2 Geometries with Z of the types
 * #geom_distance3d_straight_type admits, not empty
 * @param[in] dist Distance, finite and not negative
 */
static bool
geom_dwithin3d_exact(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist)
{
  bool within = false;
  double nearest = geom_distance3d_exact(gs1, gs2, &dist, &within);
  return (nearest != dist) ? nearest < dist : within;
}

/**
 * @brief A point, a segment or an arc of a geometry read into its parts, its
 * points referencing the serialized coordinates (#geom_curve_run_step)
 */
typedef struct
{
  int npoints;          /**< 1 for a point, 2 for a segment, 3 for an arc */
  const double *a, *b;  /**< The point, its two ends at one address, the ends
                             of the segment, or the start and the end of the
                             arc */
  const double *m;      /**< The middle of an arc of three points, NULL
                             otherwise */
  ExactArc arc;         /**< The arc, its circle read only where
                             #geom_curve_edge_circle reads it */
  bool circle;          /**< Whether the circle of the arc is read */
  double box[4];        /**< A box holding it: least x and y at @p box, greatest
                             x and y at @p box + 2 (#geom_box_extend) */
} GeomCurveEdge;

/**
 * @brief A point array of a geometry read into its parts, in place: the points
 * of a point, a line, a circular string, a triangle or a ring, or of a member
 * of a compound curve
 */
typedef struct
{
  const double *pts;    /**< Coordinates of its first point, on the
                             serialized form */
  uint32_t npoints;     /**< Number of its points, at least one */
  uint32_t ndims;       /**< Doubles a point takes */
  bool arcs;            /**< Whether it is a circular string */
  double box[4];        /**< A box holding its edges, as #GeomCurveEdge holds
                             one */
  GeomCurveEdge *edges; /**< Its edges, NULL until stepped
                             (#geom_curve_run_edges) */
  uint32_t nedges;      /**< Number of its edges */
} GeomCurveRun;

/** A part of a geometry, the point arrays of a surface all of its rings */
typedef struct
{
  uint32_t first;    /**< Its first point array */
  uint32_t n;        /**< Number of its point arrays */
  bool surface;      /**< Whether it holds the region its rings bound */
  double box[4];     /**< A box holding its point arrays */
} GeomCurvePart;

/** The point arrays and the parts of a geometry (#geom_curve_parts_init) */
typedef struct
{
  GeomCurveRun *runs;
  uint32_t nruns, capruns;
  GeomCurvePart *parts;
  uint32_t nparts, capparts;
  uint64_t npoints;  /**< Number of the points of its point arrays */
  GeomCurveEdge *edges; /**< The edges of its point arrays stepped, room for
                             as many as their points, NULL until one is
                             (#geom_curve_run_edges) */
  uint64_t nedges;   /**< Number of the edges stepped */
  bool boxed;        /**< Whether their boxes are read
                          (#geom_curve_parts_boxes) */
} GeomCurveParts;

/**
 * @brief Set an edge to the segment from @p a to @p b, a point where its ends
 * are one
 */
static inline void
geom_curve_edge_seg(GeomCurveEdge *e, const double *a, const double *b)
{
  bool one = (a[0] == b[0] && a[1] == b[1]);
  e->npoints = one ? 1 : 2;
  e->a = a;
  e->b = one ? a : b;
  e->m = NULL;
  geom_distance_seg_box(a, b, 2, e->box, e->box + 2);
  return;
}

/**
 * @brief Set an edge to the arc from @p s through @p m to @p e, the half
 * circle from @p s to @p e where @p m is NULL, its circle left unread where
 * the discs on its chords hold it (#exact_arc_chord_box) and read otherwise
 * with the box holding it (#exact_arc_set)
 */
static inline void
geom_curve_edge_arc(GeomCurveEdge *edge, const double *s, const double *m,
  const double *e)
{
  edge->npoints = 3;
  edge->a = s;
  edge->b = e;
  edge->m = m;
  edge->circle = ! (m && exact_arc_chord_box(s, m, e, edge->box));
  exact_arc_set(&edge->arc, s, m, e, edge->circle ? edge->box : NULL);
  return;
}

/**
 * @brief Read the circle of an arc edge in doubles, once (#exact_arc_bound)
 */
static inline void
geom_curve_edge_circle(GeomCurveEdge *e)
{
  if (e->npoints == 3 && ! e->circle)
  {
    double box[4];
    exact_arc_bound(&e->arc, box);
    e->circle = true;
  }
  return;
}

/**
 * @brief Return the number of steps of a point array, each one edge or the
 * two edges of #geom_curve_run_step
 */
static inline uint32_t
geom_curve_run_nsteps(const GeomCurveRun *r)
{
  if (r->npoints == 1)
    return 1;
  return r->arcs ? (r->npoints - 1) / 2 : r->npoints - 1;
}

/**
 * @brief Set the edges of the step of rank @p i of a point array and return
 * their number, one or two
 * @details As #emit_arc_edge reads a circular string: three points returning
 * to the first are the full circle on the diameter from the first to the
 * second, its two halves, and three on one line are the two segments between
 * them, the side of the middle read exactly (#cross_product_sign)
 */
static int
geom_curve_run_step(const GeomCurveRun *r, uint32_t i, GeomCurveEdge *e)
{
  size_t nd = r->ndims;
  if (r->npoints == 1)
  {
    geom_curve_edge_seg(&e[0], r->pts, r->pts);
    return 1;
  }
  if (! r->arcs)
  {
    const double *p = r->pts + nd * i;
    geom_curve_edge_seg(&e[0], p, p + nd);
    return 1;
  }
  const double *p = r->pts + nd * 2 * i, *q = p + nd, *s = q + nd;
  if (p[0] == s[0] && p[1] == s[1])
  {
    if (p[0] == q[0] && p[1] == q[1])
    {
      geom_curve_edge_seg(&e[0], p, q);
      return 1;
    }
    geom_curve_edge_arc(&e[0], p, NULL, q);
    geom_curve_edge_arc(&e[1], q, NULL, p);
    return 2;
  }
  if (cross_product_sign(p[0], p[1], q[0], q[1], p[0], p[1], s[0], s[1]) == 0)
  {
    geom_curve_edge_seg(&e[0], p, q);
    geom_curve_edge_seg(&e[1], q, s);
    return 2;
  }
  geom_curve_edge_arc(&e[0], p, q, s);
  return 1;
}

/**
 * @brief Return the edges of a point array of a geometry, stepped once
 * (#geom_curve_run_step) into the array of its geometry
 * @details A point array of @p n points has at most @p n edges: one for a
 * point, @p n - 1 for a line, and at most two for each two points after the
 * first of a circular string, so the array of a geometry holds as many edges
 * as its point arrays hold points
 */
static GeomCurveEdge *
geom_curve_run_edges(GeomCurveParts *gp, GeomCurveRun *r)
{
  if (r->edges)
    return r->edges;
  if (! gp->edges)
    gp->edges = palloc(sizeof(GeomCurveEdge) * gp->npoints);
  r->edges = gp->edges + gp->nedges;
  uint32_t n = geom_curve_run_nsteps(r);
  for (uint32_t i = 0; i < n; i++)
    r->nedges += (uint32_t) geom_curve_run_step(r, i, r->edges + r->nedges);
  gp->nedges += r->nedges;
  assert(gp->nedges <= gp->npoints);
  return r->edges;
}

/**
 * @brief Add a point array of @p npoints points of @p ndims coordinates at
 * @p coords to the parts of a geometry, none where it holds no point
 * @details The coordinates are those of the serialized form, which stores
 * them as doubles aligned on 8 bytes
 */
static void
geom_curve_add_points(GeomCurveParts *gp, const void *coords,
  uint32_t npoints, uint32_t ndims, bool arcs)
{
  if (npoints == 0)
    return;
  gp->npoints += npoints;
  if (gp->nruns == gp->capruns)
  {
    gp->capruns = gp->capruns ? 2 * gp->capruns : 16;
    gp->runs = gp->runs ?
      repalloc(gp->runs, sizeof(GeomCurveRun) * gp->capruns) :
      palloc(sizeof(GeomCurveRun) * gp->capruns);
  }
  GeomCurveRun *r = &gp->runs[gp->nruns++];
  r->pts = coords;
  r->npoints = npoints;
  r->ndims = ndims;
  r->arcs = arcs && npoints > 1;
  r->edges = NULL;
  r->nedges = 0;
  return;
}

/**
 * @brief Add a part to a geometry, its point arrays those from @p first on,
 * none where it has none, and the box holding them
 */
static void
geom_curve_part_add(GeomCurveParts *gp, uint32_t first, bool surface)
{
  if (gp->nruns == first)
    return;
  if (gp->nparts == gp->capparts)
  {
    gp->capparts = gp->capparts ? 2 * gp->capparts : 8;
    gp->parts = gp->parts ?
      repalloc(gp->parts, sizeof(GeomCurvePart) * gp->capparts) :
      palloc(sizeof(GeomCurvePart) * gp->capparts);
  }
  GeomCurvePart *part = &gp->parts[gp->nparts++];
  part->first = first;
  part->n = gp->nruns - first;
  part->surface = surface;
  return;
}

/**
 * @brief Read the boxes of the point arrays and of the parts of a geometry,
 * once: a straight point array is held by the box of its points and a
 * circular string by those of its edges, stepped (#geom_curve_run_edges)
 */
static void
geom_curve_parts_boxes(GeomCurveParts *gp)
{
  if (gp->boxed)
    return;
  for (uint32_t k = 0; k < gp->nruns; k++)
  {
    GeomCurveRun *r = &gp->runs[k];
    r->box[0] = r->box[1] = INFINITY;
    r->box[2] = r->box[3] = -INFINITY;
    if (! r->arcs)
    {
      for (uint32_t i = 0; i < r->npoints; i++)
        geom_box_extend(r->box, r->box + 2, r->pts + (size_t) r->ndims * i,
          2);
      continue;
    }
    const GeomCurveEdge *e = geom_curve_run_edges(gp, r);
    for (uint32_t i = 0; i < r->nedges; i++)
    {
      geom_box_extend(r->box, r->box + 2, e[i].box, 2);
      geom_box_extend(r->box, r->box + 2, e[i].box + 2, 2);
    }
  }
  for (uint32_t i = 0; i < gp->nparts; i++)
  {
    GeomCurvePart *part = &gp->parts[i];
    part->box[0] = part->box[1] = INFINITY;
    part->box[2] = part->box[3] = -INFINITY;
    for (uint32_t k = part->first; k < part->first + part->n; k++)
    {
      geom_box_extend(part->box, part->box + 2, gp->runs[k].box, 2);
      geom_box_extend(part->box, part->box + 2, gp->runs[k].box + 2, 2);
    }
  }
  gp->boxed = true;
  return;
}

/**
 * @brief Free the point arrays and the parts of a geometry
 */
static void
geom_curve_parts_free(GeomCurveParts *gp)
{
  if (gp->runs)
    pfree(gp->runs);
  if (gp->parts)
    pfree(gp->parts);
  if (gp->edges)
    pfree(gp->edges);
  return;
}

/**
 * @brief Return true if a curve serialized at @p p, a line, a circular string
 * or a compound curve, is read in place, adding its point arrays to the parts
 * of a geometry (#geom_curve_add_points) and setting in @p size the bytes it
 * takes
 */
static bool
geom_curve_add_curve(GeomCurveParts *gp, const uint8_t *p, uint32_t ndims,
  size_t *size)
{
  uint32_t type, num;
  gs_part_head(p, &type, &num);
  if (type == LINETYPE || type == CIRCSTRINGTYPE)
  {
    geom_curve_add_points(gp, p + 8, num, ndims, type == CIRCSTRINGTYPE);
    *size = 8 + (size_t) num * ndims * sizeof(double);
    return true;
  }
  if (type != COMPOUNDTYPE)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR, "Unknown curve type: %s",
      lwtype_name(type));
    return false;
  }
  size_t off = 8;
  for (uint32_t i = 0; i < num; i++)
  {
    size_t sub;
    if (! geom_curve_add_curve(gp, p + off, ndims, &sub))
      return false;
    off += sub;
  }
  *size = off;
  return true;
}

/**
 * @brief Return true if a geometry serialized at @p p is read in place into
 * its parts, the members of its collections, setting in @p size the bytes it
 * takes
 * @details A point, a line, a circular string, a compound curve, a polygon, a
 * triangle, a curve polygon and the collections of these, a TIN and a
 * polyhedral surface among them, every coordinate referenced on the
 * serialized form as #geom_faces_gs_read references it; a part holding no
 * point adds none
 * @return False for a geometry holding an unknown type, with an error raised
 */
static bool
geom_curve_parts(GeomCurveParts *gp, const uint8_t *p, uint32_t ndims,
  size_t *size)
{
  uint32_t type, num;
  gs_part_head(p, &type, &num);
  size_t ptsize = (size_t) ndims * sizeof(double);
  uint32_t first = gp->nruns;
  bool surface = false;
  switch (type)
  {
    case POINTTYPE:
    case TRIANGLETYPE:
      geom_curve_add_points(gp, p + 8, num, ndims, false);
      *size = 8 + (size_t) num * ptsize;
      surface = (type == TRIANGLETYPE);
      break;
    case LINETYPE:
    case CIRCSTRINGTYPE:
    case COMPOUNDTYPE:
      if (! geom_curve_add_curve(gp, p, ndims, size))
        return false;
      break;
    case POLYGONTYPE:
    {
      const uint8_t *pts = gs_poly_coords(p, num);
      for (uint32_t k = 0; k < num; k++)
      {
        uint32_t npoints = gs_poly_ring_npoints(p, k);
        geom_curve_add_points(gp, pts, npoints, ndims, false);
        pts += (size_t) npoints * ptsize;
      }
      *size = (size_t) (pts - p);
      surface = true;
      break;
    }
    case CURVEPOLYTYPE:
    {
      size_t off = 8;
      for (uint32_t k = 0; k < num; k++)
      {
        size_t sub;
        if (! geom_curve_add_curve(gp, p + off, ndims, &sub))
          return false;
        off += sub;
      }
      *size = off;
      surface = true;
      break;
    }
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case MULTICURVETYPE:
    case MULTISURFACETYPE:
    case POLYHEDRALSURFACETYPE:
    case TINTYPE:
    case COLLECTIONTYPE:
    {
      size_t off = 8;
      for (uint32_t k = 0; k < num; k++)
      {
        size_t sub;
        if (! geom_curve_parts(gp, p + off, ndims, &sub))
          return false;
        off += sub;
      }
      *size = off;
      return true;
    }
    default:
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR, "Unknown geometry type: %s",
        lwtype_name(type));
      return false;
  }
  geom_curve_part_add(gp, first, surface);
  return true;
}

/**
 * @brief Return true if a serialized geometry is read in place into its parts
 * (#geom_curve_parts), as #geom_faces_init reads it into its point arrays and
 * its faces
 * @return False for a geometry holding an unknown type, with an error raised
 */
static bool
geom_curve_parts_init(GeomCurveParts *gp, const GSERIALIZED *gs)
{
  memset(gp, 0, sizeof(GeomCurveParts));
  /* Room for a point array in each 40 bytes of the serialized form, a
   * header of 8 bytes and two points of two doubles, grown where the
   * geometry holds more (#geom_curve_add_points) */
  gp->capruns = (uint32_t) (VARSIZE(gs) / 40) + 1;
  gp->runs = palloc(sizeof(GeomCurveRun) * gp->capruns);
  size_t size;
  return geom_curve_parts(gp, gs_geometry_ptr(gs),
    (uint32_t) FLAGS_NDIMS(gs_walk_flags(gs)), &size);
}

/**
 * @brief Return true where two boxes lie farther apart than a distance along
 * an axis: their gap in doubles lies above it exactly, since rounding is
 * monotone (#geom_dwithin_segs)
 */
static inline bool
geom_curve_box_apart(const double *b1, const double *b2, double dist)
{
  return b2[0] - b1[2] > dist || b1[0] - b2[2] > dist ||
    b2[1] - b1[3] > dist || b1[1] - b2[3] > dist;
}

/**
 * @brief Return true if two edges of the parts of geometries are within a
 * distance, exactly, the circle of each arc read (#geom_curve_edge_circle)
 */
static bool
geom_curve_edges_within(const GeomCurveEdge *e, const GeomCurveEdge *f,
  double dist)
{
  if (e->npoints > f->npoints)
  {
    const GeomCurveEdge *t = e;
    e = f;
    f = t;
  }
  if (f->npoints == 3)
  {
    if (e->npoints == 3)
      return arcarc_within_exact(&e->arc, &f->arc, dist);
    return arc_within_exact(e->a, (e->npoints == 2) ? e->b : NULL, &f->arc,
      dist);
  }
  if (e->npoints == 1)
    return point_segment_offset_sign(e->a, f->a, (f->npoints == 2) ? f->b : f->a,
      2, dist) <= 0;
  return geom_dwithin_segs(e->a, e->b, f->a, f->b, 2, dist);
}

/**
 * @brief Return true if a point lies inside a surface whose boundary does not
 * reach it: the crossings of a ray along every ring are odd
 */
static bool
geom_curve_part_holds(GeomCurveParts *gp, const GeomCurvePart *part,
  const double *p)
{
  /* The region the rings bound lies inside the box of their edges */
  if (! (p[0] >= part->box[0] && p[0] <= part->box[2] &&
         p[1] >= part->box[1] && p[1] <= part->box[3]))
    return false;
  /* An arc is read by its points alone, its circle left unread, and a line
   * or a ring by its points in place */
  bool parity = false;
  for (uint32_t k = part->first; k < part->first + part->n; k++)
  {
    GeomCurveRun *r = &gp->runs[k];
    if (! r->arcs)
    {
      for (uint32_t i = 0; i + 1 < r->npoints; i++)
      {
        const double *a = r->pts + (size_t) r->ndims * i;
        parity ^= point_segm_ray_parity(p, a, a + r->ndims);
      }
      continue;
    }
    const GeomCurveEdge *e = geom_curve_run_edges(gp, r);
    for (uint32_t i = 0; i < r->nedges; i++)
    {
      if (e[i].npoints == 3)
        parity ^= point_arc_ray_parity(p, &e[i].arc);
      else if (e[i].npoints == 2)
        parity ^= point_segm_ray_parity(p, e[i].a, e[i].b);
    }
  }
  return parity;
}

/**
 * @brief Return true if the first point of a point array of one geometry lies
 * inside a surface of the other (#geom_curve_part_holds)
 * @details Each such point is a point of its geometry, so one inside makes the
 * distance 0; where no edge of one meets the other, a part of one lies inside
 * a surface of the other exactly where its first point does. The points of
 * the geometry of more points are read first, against the surfaces of the
 * other, whose boxes are read for it (#geom_curve_parts_boxes)
 */
static bool
geom_curve_parts_inside(GeomCurveParts *g1, GeomCurveParts *g2)
{
  GeomCurveParts *g[2] = {g1, g2};
  if (g2->npoints > g1->npoints)
  {
    g[0] = g2;
    g[1] = g1;
  }
  for (int k = 0; k < 2; k++)
  {
    const GeomCurveParts *pts = g[k];
    GeomCurveParts *surfs = g[1 - k];
    bool any = false;
    for (uint32_t j = 0; j < surfs->nparts && ! any; j++)
      any = surfs->parts[j].surface;
    if (! any)
      continue;
    geom_curve_parts_boxes(surfs);
    for (uint32_t i = 0; i < pts->nruns; i++)
      for (uint32_t j = 0; j < surfs->nparts; j++)
      {
        const GeomCurvePart *part = &surfs->parts[j];
        if (part->surface && geom_curve_part_holds(surfs, part,
            pts->runs[i].pts))
          return true;
      }
  }
  return false;
}

/**
 * @brief Return true if two geometries read into their parts are within a
 * distance, exactly
 * @details Where no edge of one is within the distance of an edge of the other,
 * no part of one meets a part of the other, so a part of one lies inside a
 * surface of the other exactly where its first point does
 * (#geom_curve_parts_inside)
 */
static bool
geom_curve_parts_within(GeomCurveParts *g1, GeomCurveParts *g2, double dist)
{
  geom_curve_parts_boxes(g1);
  geom_curve_parts_boxes(g2);
  for (uint32_t k1 = 0; k1 < g1->nruns; k1++)
  {
    GeomCurveRun *r1 = &g1->runs[k1];
    for (uint32_t k2 = 0; k2 < g2->nruns; k2++)
    {
      GeomCurveRun *r2 = &g2->runs[k2];
      if (geom_curve_box_apart(r1->box, r2->box, dist))
        continue;
      GeomCurveEdge *e = geom_curve_run_edges(g1, r1);
      GeomCurveEdge *f = geom_curve_run_edges(g2, r2);
      for (uint32_t i = 0; i < r1->nedges; i++)
      {
        if (geom_curve_box_apart(e[i].box, r2->box, dist))
          continue;
        for (uint32_t j = 0; j < r2->nedges; j++)
        {
          if (geom_curve_box_apart(e[i].box, f[j].box, dist))
            continue;
          geom_curve_edge_circle(&e[i]);
          geom_curve_edge_circle(&f[j]);
          if (geom_curve_edges_within(&e[i], &f[j], dist))
            return true;
        }
      }
    }
  }
  return geom_curve_parts_inside(g1, g2);
}

/**
 * @brief Answer whether two geometries carrying arcs are within a distance,
 * exactly, read in place into their parts (#geom_curve_parts_init)
 * @param[in] gs1,gs2 Geometries, not empty
 * @param[in] dist Distance, finite and not negative
 * @param[out] result The answer
 * @return False for a geometry holding an unknown type, with an error raised
 */
static bool
geom_dwithin_curves(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist, bool *result)
{
  GeomCurveParts g1, g2;
  bool ok = geom_curve_parts_init(&g1, gs1);
  ok = geom_curve_parts_init(&g2, gs2) && ok;
  if (ok)
    *result = geom_curve_parts_within(&g1, &g2, dist);
  geom_curve_parts_free(&g1);
  geom_curve_parts_free(&g2);
  return ok;
}

/**
 * @brief Set in @p pts the points of an edge that lie on it, its ends and the
 * middle of an arc of three points, and return their number
 */
static inline int
geom_curve_edge_points(const GeomCurveEdge *e, const double *pts[3])
{
  pts[0] = e->a;
  pts[1] = e->b;
  pts[2] = e->m;
  if (e->npoints < 3)
    return e->npoints;
  return e->m ? 3 : 2;
}

/**
 * @brief Return false where two edges of the parts of geometries meet, one at
 * least an arc, and otherwise hold the pair with the bounds of its distance in
 * doubles where its lower bound reaches the least upper bound found
 * @details An edge and an arc are no nearer than the edge is to the circle of
 * the arc (#arc_distance_lower), and two arcs no nearer than
 * #arcarc_distance_lower tells; neither pair is farther than the least
 * distance of a point of one lying on it to the other, an end or the middle
 * of an arc. Where the lower bound is 0, whether they meet is decided exactly
 * (#geom_curve_edges_within). Outside the range of the filter the pair is held
 * with no bound, and answered exactly (#geom_distance_cands_answer)
 * @param[in] e,f The edges
 * @param[in] filter Whether the coordinates are within the range of the filter
 * @param[in] margin The margin of the rounding of a distance in doubles
 * @param[in] overlap Whether the boxes of the edges overlap
 * @param[in,out] s The candidates
 */
static bool
geom_curve_edges_visit(const GeomCurveEdge *e, const GeomCurveEdge *f,
  bool filter, double margin, bool overlap, GeomDistanceCands *s)
{
  /* An arc of the pair and the other edge, an arc too where both are */
  bool two = (e->npoints == 3 && f->npoints == 3);
  const GeomCurveEdge *a = (e->npoints == 3) ? e : f;
  const GeomCurveEdge *o = (a == e) ? f : e;
  double lo = 0.0, hi = INFINITY;
  if (filter)
  {
    double low;
    bool bounded = two ? arcarc_distance_lower(&a->arc, &o->arc, &low) :
      arc_distance_lower(o->a, (o->npoints == 2) ? o->b : NULL, &a->arc,
        &low);
    lo = bounded ? low : 0.0;
    /* The points on the arc against the point or the segment of the other
     * edge, or against each point on the other arc, with the margin of
     * #geom_distance_visit */
    const double *ap[3], *op[3];
    int na = geom_curve_edge_points(a, ap), no = geom_curve_edge_points(o, op);
    double d2 = INFINITY;
    for (int i = 0; i < na; i++)
      for (int j = 0; j < (two ? no : 1); j++)
        d2 = ival_fmin(d2, point_segment_distance_sqr_approx(ap[i], op[j],
          two ? op[j] : op[no - 1], 2));
    hi = (sqrt(d2) + margin) * (1.0 + 0x1p-50);
  }
  if (lo == 0.0 && overlap && geom_curve_edges_within(e, f, 0.0))
    return false;
  if (lo > dist_cands_bound(&s->t))
    return true;
  GeomDistanceCand *c = dist_cands_push(&s->t, lo, hi);
  *c = (GeomDistanceCand) {e->a, e->b, f->a, f->b, 0,
    (e->npoints == 3) ? &e->arc : NULL, (f->npoints == 3) ? &f->arc : NULL};
  return true;
}

/**
 * @brief Return the double nearest the distance in 2D of two geometries read
 * into their parts
 * @details The geometries meet where a point of one lies inside a surface of
 * the other (#geom_curve_parts_inside), read first, or where two of their edges
 * meet. Otherwise their distance is the least distance of two edges, one of
 * each, found as #geom_distance_walk finds that of two geometries of straight
 * edges, with its candidates: first, every pair whose boxes lie no farther
 * apart than the least upper bound found is bounded in doubles, two straight
 * edges as the walk bounds them (#geom_distance_visit) and any other pair by
 * #geom_curve_edges_visit, which keeps the pairs whose lower bound reaches it;
 * then the pairs kept, by increasing lower bound, are each answered as the
 * double nearest their distance (#geom_distance_cands_answer) while their
 * lower bound reaches the least found. Rounding is monotone, so the least of
 * the doubles nearest the distances of the pairs is the double nearest the
 * least distance, and every bound only passes over pairs
 * @return DBL_MAX where a geometry holds no point, an infinity where the
 * distance exceeds the largest double
 */
static double
geom_curve_parts_distance(GeomCurveParts *g1, GeomCurveParts *g2)
{
  if (g1->nruns == 0 || g2->nruns == 0)
    return DBL_MAX;
  if (geom_curve_parts_inside(g1, g2))
    return 0.0;
  geom_curve_parts_boxes(g1);
  geom_curve_parts_boxes(g2);
  /* The largest magnitude of a coordinate and whether every one is finite
   * (#geom_coord_scan) */
  double big = 0.0, z = 0.0;
  const GeomCurveParts *g[2] = {g1, g2};
  for (int k = 0; k < 2; k++)
    for (uint32_t i = 0; i < g[k]->nruns; i++)
    {
      const GeomCurveRun *r = &g[k]->runs[i];
      for (uint32_t v = 0; v < r->npoints; v++)
        geom_coord_scan(r->pts + (size_t) r->ndims * v, 2, &big, &z);
    }
  bool finite = (z == 0.0);
  double margin;
  bool filter = geom_distance_filter(big, &margin) && finite;
  GeomDistanceCands s;
  geom_distance_cands_init(&s, 2, 0.0, big, INFINITY);
  bool meet = false;
  for (uint32_t k1 = 0; k1 < g1->nruns && ! meet; k1++)
  {
    GeomCurveRun *r1 = &g1->runs[k1];
    for (uint32_t k2 = 0; k2 < g2->nruns && ! meet; k2++)
    {
      GeomCurveRun *r2 = &g2->runs[k2];
      bool overlap = true;
      if (finite && geom_distance_box_beyond(r1->box, r1->box + 2, r2->box,
          r2->box + 2, 2, geom_distance_bound_sqr(dist_cands_bound(&s.t)),
          &overlap))
        continue;
      GeomCurveEdge *e = geom_curve_run_edges(g1, r1);
      GeomCurveEdge *f = geom_curve_run_edges(g2, r2);
      for (uint32_t i = 0; i < r1->nedges && ! meet; i++)
        for (uint32_t j = 0; j < r2->nedges && ! meet; j++)
        {
          overlap = true;
          if (finite && geom_distance_box_beyond(e[i].box, e[i].box + 2,
              f[j].box, f[j].box + 2, 2,
              geom_distance_bound_sqr(dist_cands_bound(&s.t)), &overlap))
            continue;
          if (e[i].npoints < 3 && f[j].npoints < 3)
            /* A point is a segment of no length, its two ends at one
             * address */
            meet = ! geom_distance_visit(e[i].a, e[i].b, f[j].a, f[j].b,
              overlap, 2, filter, false, 0.0, margin, &s);
          else
          {
            geom_curve_edge_circle(&e[i]);
            geom_curve_edge_circle(&f[j]);
            meet = ! geom_curve_edges_visit(&e[i], &f[j], filter, margin,
              overlap, &s);
          }
        }
    }
  }
  if (meet)
    s.t.best = 0.0;
  else
    dist_cands_settle(&s.t, &geom_distance_cands_held, -INFINITY, 0.0);
  double best = s.t.best;
  dist_cands_free(&s.t);
  return best;
}

/**
 * @brief Return true if two geometries are read in place into their parts
 * (#geom_curve_parts_init), setting in @p result the double nearest their
 * distance in 2D (#geom_curve_parts_distance)
 * @param[in] gs1,gs2 Geometries, not empty
 * @param[out] result The distance, DBL_MAX where a geometry holds no point
 */
static bool
geom_distance2d_curves(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double *result)
{
  GeomCurveParts g1, g2;
  bool ok = geom_curve_parts_init(&g1, gs1);
  ok = geom_curve_parts_init(&g2, gs2) && ok;
  if (ok)
    *result = geom_curve_parts_distance(&g1, &g2);
  geom_curve_parts_free(&g1);
  geom_curve_parts_free(&g2);
  return ok;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries are within a distance
 * @details Two geometries are answered exactly: the answer is that of their
 * exact distance, whatever double that distance rounds to. Those of straight
 * edges and of faces, a triangle, a TIN and a polyhedral surface, and the
 * collections of these, are read in place by the walk of the distance, as
 * #geom_distance2d reads them (#geom_dwithin2d_exact), and those carrying an
 * arc edge by edge (#geom_dwithin_curves)
 * @param[in] gs1,gs2 Geometries
 * @param[in] dist Distance
 * @pre The arguments are valid, as #geom_dwithin2d ensures
 */
bool
geom_dwithin2d_intl(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist)
{
  assert(ensure_finite(dist));
  assert(ensure_valid_geo_geo(gs1, gs2));
  assert(ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8));
  /* An empty geometry is within no distance of anything */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return false;

  /* Two points are answered from their coordinates without deserializing
   * them, as #geom_distance2d measures them */
  uint32_t stype1 = gserialized_get_type(gs1);
  uint32_t stype2 = gserialized_get_type(gs2);
  if (stype1 == POINTTYPE && stype2 == POINTTYPE)
  {
    const double *p = (const double *) GSERIALIZED_POINT2D_P(gs1);
    const double *q = (const double *) GSERIALIZED_POINT2D_P(gs2);
    return point_segment_offset_sign(p, q, q, 2, dist) <= 0;
  }

  /* Two geometries of straight edges or of faces, a collection of them
   * included, are read in place, with no geometry deserialized, as
   * #geom_distance2d reads them (#geom_dwithin2d_exact) */
  bool result = false;
  if (geom_distance2d_read_type(stype1) && geom_distance2d_read_type(stype2) &&
      geom_dwithin2d_exact(gs1, gs2, dist, &result))
    return result;

  /* Any other pair, a geometry carrying an arc among them, is read in place,
   * with no geometry deserialized (#geom_dwithin_curves) */
  if (! geom_dwithin_curves(gs1, gs2, dist, &result))
    result = false;
  return result;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries are within a distance
 * @details The answer is that of #geom_dwithin2d_intl once the arguments are
 * valid
 * @param[in] gs1,gs2 Geometries
 * @param[in] dist Distance
 * @note PostGIS function: @p LWGEOM_dwithin(PG_FUNCTION_ARGS)
 */
bool
geom_dwithin2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist)
{
  /* Ensure the validity of the arguments */
  /* The Z dimension is not verified: this is the function selected for mixed
   * 2D/3D arguments, which are answered on their common dimensions */
  if (! ensure_finite(dist) || ! ensure_valid_geo_geo(gs1, gs2) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return false;
  return geom_dwithin2d_intl(gs1, gs2, dist);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries are within a distance
 * @details The distance is measured in 3D when both geometries have Z and in
 * 2D otherwise, as #geo_dwithin_fn selects it for the temporal dwithin at
 * every instant; this is PostGIS @p ST_3DDWithin when both have Z and
 * @p ST_DWithin otherwise
 * @param[in] gs1,gs2 Geometries
 * @param[in] dist Distance
 * @note PostGIS functions: @p LWGEOM_dwithin(PG_FUNCTION_ARGS),
 * @p LWGEOM_dwithin3d(PG_FUNCTION_ARGS)
 */
bool
geom_dwithin(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, false); VALIDATE_NOT_NULL(gs2, false);
  if (! ensure_finite(dist))
    return false;
  return FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags) ?
    geom_dwithin3d(gs1, gs2, dist) : geom_dwithin2d(gs1, gs2, dist);
}

/** The origin and the unit vectors of the axes, as points */
static const double GEOM_FACE_ORIGIN[3] = {0.0, 0.0, 0.0};
static const double GEOM_FACE_AXIS[3][3] = {{1.0, 0.0, 0.0},
  {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};

/**
 * @brief Append a point array to those of a geometry
 */
static inline void
geom_faces_add_array(GeomFaces *gf, const POINTARRAY *pa)
{
  if (gf->narrs == gf->caparrs)
  {
    gf->caparrs *= 2;
    if (gf->arrs == gf->arrstack)
    {
      const POINTARRAY **arrs = palloc(sizeof(POINTARRAY *) * gf->caparrs);
      memcpy(arrs, gf->arrstack, sizeof(POINTARRAY *) * gf->narrs);
      gf->arrs = arrs;
    }
    else
      gf->arrs = repalloc(gf->arrs, sizeof(POINTARRAY *) * gf->caparrs);
  }
  gf->arrs[gf->narrs++] = pa;
  return;
}

/**
 * @brief Start the box of the vertices of a face, empty on its first
 * @p ndims coordinates (#geom_face_box, #geom_face_plane)
 */
static inline void
geom_face_box_start(GeomFace *face, int ndims)
{
  for (int k = 0; k < ndims; k++)
  {
    face->lo[k] = INFINITY;
    face->hi[k] = -INFINITY;
  }
  return;
}

/**
 * @brief Extend the box of the vertices of a face by a vertex, on its first
 * @p ndims coordinates (#geom_face_box, #geom_face_plane)
 */
static pg_attribute_always_inline void
geom_face_box_add(GeomFace *face, const double *v, int ndims)
{
  geom_box_extend(face->lo, face->hi, v, ndims);
  return;
}

/**
 * @brief Set the box of the vertices of a face on its first @p ndims
 * coordinates
 * @pre The face has a ring (#geom_faces_gs_count)
 */
static void
geom_face_box_rings(GeomFace *face, int ndims)
{
  assert(face->nrings > 0);
  geom_face_box_start(face, ndims);
  POINTARRAY *const *rings = face->rings;
  size_t st = geom_pa_stride(rings[0]);
  for (uint32_t r = 0; r < face->nrings; r++)
    for (uint32_t i = 0; i < rings[r]->npoints; i++)
      geom_face_box_add(face, geom_pa_point(rings[r], st, i), ndims);
  return;
}

/**
 * @brief Set the box on x and y of the vertices of a face, once, where the 2D
 * inside test reads the face (#geom_faces_inside2d)
 * @pre The face has a ring (#geom_faces_gs_count)
 */
static void
geom_face_box(GeomFace *face)
{
  if (face->boxed)
    return;
  face->boxed = true;
  geom_face_box_rings(face, 2);
  return;
}

/**
 * @brief Return 1 if the rings of a face lie exactly in one plane, which three
 * of their vertices span, setting the plane of the face, 0 where they all lie
 * on one line, and -1 where a vertex lies off the plane
 * @details The first vertex, the first one differing from it, and the first
 * one off the line of these two span the plane: a vertex lies off that line
 * exactly where a component of the cross product is not zero
 * (#vector_cross_signs). Every other vertex then lies in the plane exactly
 * where its orientation with the three is zero (#vector_triple_sign). Rings
 * whose vertices all lie on one line bound no region and form no face; their
 * segments are read as segments
 * @pre The face has a ring (#geom_faces_gs_count)
 */
static int
geom_face_plane(GeomFace *face)
{
  assert(face->nrings > 0);
  POINTARRAY *const *rings = face->rings;
  uint32_t nrings = face->nrings;
  const double *a = NULL, *b = NULL, *c = NULL;
  int sn[3] = {0, 0, 0};
  size_t st = geom_pa_stride(rings[0]);
  for (uint32_t r = 0; r < nrings && ! c; r++)
    for (uint32_t i = 0; i < rings[r]->npoints && ! c; i++)
    {
      const double *v = geom_pa_point(rings[r], st, i);
      if (! a)
        a = v;
      else if (! b)
      {
        if (! point_eq(v, a, 3))
          b = v;
      }
      else
      {
        vector_cross_signs(a, b, a, v, sn);
        if (sn[0] || sn[1] || sn[2])
          c = v;
      }
    }
  if (! c)
    return 0;

  face->a = a; face->b = b; face->c = c;
  geom_face_box_start(face, 3);
  /* The normal formed once, at the first vertex not spanning the plane, where
   * it is held exactly (#plane_normal_exact), each such vertex then read
   * against it (#plane_normal_offset_sign); a triangle forms none */
  double nrm[3];
  int nexact = -1;
  /* A normal along an axis, the exact signs of its components having one not
   * zero (#vector_cross_signs), lies across that axis: a vertex is in the
   * plane exactly where its coordinate on the axis is that of the first,
   * which the normal held exactly or not reads alike */
  int naxis = -1;
  if ((sn[0] != 0) + (sn[1] != 0) + (sn[2] != 0) == 1)
    naxis = (sn[0] != 0) ? 0 : ((sn[1] != 0) ? 1 : 2);
  for (uint32_t r = 0; r < nrings; r++)
    for (uint32_t i = 0; i < rings[r]->npoints; i++)
    {
      const double *v = geom_pa_point(rings[r], st, i);
      /* Across an axis, one coordinate tells, the spanning vertices
       * included */
      if (naxis >= 0)
      {
        if (v[naxis] != a[naxis])
          return -1;
      }
      else
      {
        /* The three vertices spanning the plane, and a vertex equal to one
         * of them as the last of a ring is to its first, lie in it */
        bool span = false;
        for (int k = 0; k < 3 && ! span; k++)
        {
          const double *s = (k == 0) ? a : ((k == 1) ? b : c);
          span = point_eq(v, s, 3);
        }
        if (! span)
        {
          if (nexact < 0)
            nexact = plane_normal_exact(a, b, c, nrm) ? 1 : 0;
          int s = nexact ? plane_normal_offset_sign(nrm, a, v) : 2;
          if (s == 2)
            s = vector_triple_sign(a, b, a, c, a, v);
          if (s != 0)
            return -1;
        }
      }
      geom_face_box_add(face, v, 3);
    }
  /* The normal has a component that is not zero; an axis other than its own
   * is one the normal is not parallel to */
  int k = (sn[2] != 0) ? 2 : ((sn[1] != 0) ? 1 : 0);
  face->axis = (k + 1) % 3;
  face->naxis = naxis;
  return 1;
}

/**
 * @brief Append a face of a geometry, its plane read in 3D once its segments
 * do not answer (#geom_faces_planes), and the box of its vertices set where a
 * reading needs it: on x and y in 2D (#geom_face_box), on x, y and z in 3D
 * with its plane (#geom_face_plane)
 */
static void
geom_faces_add_face(GeomFaces *gf, POINTARRAY *const *rings, uint32_t nrings)
{
  GeomFace *face = &gf->faces[gf->nfaces++];
  face->rings = rings;
  face->nrings = nrings;
  face->boxed = false;
  return;
}

/**
 * @brief Return true if the faces of a geometry in 3D lie each exactly in a
 * plane, setting their planes and dropping those whose rings lie on one line
 * (#geom_face_plane)
 */
static bool
geom_faces_planes(GeomFaces *gf)
{
  uint32_t n = 0;
  for (uint32_t i = 0; i < gf->nfaces; i++)
  {
    int s = geom_face_plane(&gf->faces[i]);
    if (s < 0)
      return false;
    if (s > 0)
      gf->faces[n++] = gf->faces[i];
  }
  gf->nfaces = n;
  return true;
}

/**
 * @brief Return true if a serialized geometry is a solid, bounded by a
 * polyhedral surface or by a TIN
 */
static bool
geom_is_solid(const GSERIALIZED *gs)
{
  uint32_t type = gserialized_get_type(gs);
  return (type == POLYHEDRALSURFACETYPE || type == TINTYPE) &&
    FLAGS_GET_SOLID(gserialized_get_lwflags(gs));
}

/**
 * @brief Return the copy of a geometry that is a closed polyhedral surface in
 * 3D flagged as the solid it bounds, and NULL where the geometry is kept as
 * it is
 * @details A closed polyhedral surface bounds a volume, as #lwgeom_dimension
 * answers, and the body of a temporal rigid geometry is that volume, so a
 * point inside it meets the body. A body given as the surface alone takes the
 * solid flag here, from the closedness of the surface (#lwgeom_is_closed),
 * whose edges are matched by their exact coordinates. A geometry flagged
 * already is kept, so a body given as a solid and a value rebuilt from another
 * one do not test it again
 * @param[in] gs Geometry
 */
GSERIALIZED *
geom_solid_from_closed(const GSERIALIZED *gs)
{
  assert(gs);
  if (gserialized_get_type(gs) != POLYHEDRALSURFACETYPE ||
      ! FLAGS_GET_Z(gs->gflags) ||
      FLAGS_GET_SOLID(gserialized_get_lwflags(gs)))
    return NULL;
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  GSERIALIZED *result = NULL;
  if (lwgeom_is_closed(geom))
  {
    FLAGS_SET_SOLID(geom->flags, 1);
    result = geo_serialize(geom);
  }
  lwgeom_free(geom);
  return result;
}

/**
 * @brief Count the point arrays and the faces of a geometry in 3D serialized
 * at @p p, setting in @p size the bytes it takes; return false for a type
 * #geom_faces_gs_read does not read, a solid inside a collection of a geometry
 * flagged as a solid (@p solid) among them
 * @details A polygon or a triangle with no ring adds no face, a triangle with
 * no point having none, so that a geometry holding one answers as the same
 * geometry without it, and every face read has a ring. The point array of a
 * triangle with no point is still counted and read, holding no point, which
 * every reader of the arrays skips
 */
static bool
geom_faces_gs_count(const uint8_t *p, size_t ptsize, bool solid,
  uint32_t *narrs, uint32_t *nfaces, size_t *size)
{
  uint32_t type, num;
  memcpy(&type, p, 4);
  memcpy(&num, p + 4, 4);
  switch (type)
  {
    case POINTTYPE:
    case LINETYPE:
    case TRIANGLETYPE:
      (*narrs)++;
      /* A triangle with no point has no ring and adds no face */
      if (type == TRIANGLETYPE && num > 0)
        (*nfaces)++;
      *size = 8 + (size_t) num * ptsize;
      return true;
    case POLYGONTYPE:
    {
      size_t off = (size_t) (gs_poly_coords(p, num) - p);
      for (uint32_t k = 0; k < num; k++)
        off += (size_t) gs_poly_ring_npoints(p, k) * ptsize;
      *narrs += num;
      /* A polygon with no ring adds no face */
      if (num > 0)
        (*nfaces)++;
      *size = off;
      return true;
    }
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case POLYHEDRALSURFACETYPE:
    case TINTYPE:
    case COLLECTIONTYPE:
    {
      size_t off = 8;
      for (uint32_t i = 0; i < num; i++)
      {
        size_t sub;
        /* A solid inside a collection is not read */
        if (solid && type == COLLECTIONTYPE)
        {
          uint32_t subtype;
          memcpy(&subtype, p + off, 4);
          if (subtype == POLYHEDRALSURFACETYPE || subtype == TINTYPE)
            return false;
        }
        if (! geom_faces_gs_count(p + off, ptsize, solid, narrs, nfaces,
            &sub))
          return false;
        off += sub;
      }
      *size = off;
      return true;
    }
    default:
      return false;
  }
}

/* A point array of the geometry, referencing its serialized coordinates */
static inline POINTARRAY *
geom_faces_gs_array(GeomFaces *gf, const uint8_t *pts, uint32_t npoints,
  lwflags_t flags)
{
  POINTARRAY *pa = &gf->pas[gf->npas++];
  gs_ptarray_view(pa, pts, npoints, flags);
  geom_faces_add_array(gf, pa);
  return pa;
}

/**
 * @brief Return the point array of a point, a line or a triangle serialized
 * at @p p, read in place and appended to those of a geometry, setting in
 * @p size the bytes it takes
 */
static pg_attribute_always_inline POINTARRAY *
geom_faces_gs_points(GeomFaces *gf, const uint8_t *p, size_t ptsize,
  lwflags_t flags, size_t *size)
{
  uint32_t num;
  memcpy(&num, p + 4, 4);
  *size = 8 + (size_t) num * ptsize;
  return geom_faces_gs_array(gf, p + 8, num, flags);
}

/**
 * @brief Return true if a geometry serialized at @p p is one of points,
 * segments and faces, appending its point arrays and its faces, read in
 * place, and setting in @p size the bytes it takes
 * @details A point, a line, a polygon, a triangle, and the collections of
 * these, a TIN and a polyhedral surface among them, as #geom_faces_gs_count
 * counts them, their faces appended and their planes read later
 * (#geom_faces_planes)
 */
static bool
geom_faces_gs_read(GeomFaces *gf, const uint8_t *p, size_t ptsize,
  lwflags_t flags, size_t *size)
{
  uint32_t type, num;
  memcpy(&type, p, 4);
  memcpy(&num, p + 4, 4);
  switch (type)
  {
    case POINTTYPE:
    case LINETYPE:
    case TRIANGLETYPE:
    {
      POINTARRAY *pa = geom_faces_gs_points(gf, p, ptsize, flags, size);
      /* A triangle with no point has no ring and adds no face, as
       * #geom_faces_gs_count counts it */
      if (type != TRIANGLETYPE || num == 0)
        return true;
      POINTARRAY **ring = &gf->rings[gf->nrings++];
      *ring = pa;
      geom_faces_add_face(gf, ring, 1);
      return true;
    }
    case POLYGONTYPE:
    {
      const uint8_t *pts = gs_poly_coords(p, num);
      uint32_t first = gf->nrings;
      for (uint32_t k = 0; k < num; k++)
      {
        uint32_t npoints = gs_poly_ring_npoints(p, k);
        gf->rings[gf->nrings++] = geom_faces_gs_array(gf, pts, npoints, flags);
        pts += (size_t) npoints * ptsize;
      }
      *size = (size_t) (pts - p);
      /* A polygon with no ring adds no face, as #geom_faces_gs_count counts
       * it. Its rings would start at the slot the next ring read fills, as
       * the ring of a polygon or a triangle following it does. With no ring
       * after it, no ring writes that slot: it is unwritten where the rings
       * read fall short of the slots of the array, and one past the array
       * where they fill it, past the rings on the stack, inside the structure
       * over its faces, for exactly #GEOM_FACES_ARRAYS point arrays, and past
       * the array allocated for more */
      if (num > 0)
        geom_faces_add_face(gf, &gf->rings[first], num);
      return true;
    }
    default:
    {
      /* A collection, as #geom_faces_gs_count admits it */
      size_t off = 8;
      for (uint32_t i = 0; i < num; i++)
      {
        size_t sub;
        if (! geom_faces_gs_read(gf, p + off, ptsize, flags, &sub))
          return false;
        off += sub;
      }
      *size = off;
      return true;
    }
  }
}

/**
 * @brief Return true if a serialized geometry is one of points, segments and
 * faces, reading its point arrays and its faces in place (#geom_faces_gs_read)
 * @details A point, a line, and a multipoint or a multiline whose members fit
 * the arrays on the stack are read at once. The point arrays and the faces of
 * any other geometry are counted (#geom_faces_gs_count), so that the arrays
 * holding them, and the rings a face references, are sized once. The faces
 * of a solid are those of its surface, and its inside is read apart
 * (#geom_faces_solid_contains). A geometry carrying an arc is not read, nor,
 * in 3D, a solid inside a collection. Whether the vertices of a face lie
 * exactly in one plane is read later, only where the segments do not answer
 * (#geom_faces_planes)
 * @param[out] gf Point arrays and faces
 * @param[in] gs Geometry
 * @param[in] flat Whether the geometry is read in 2D, where a solid is the
 * faces of its surface, one inside a collection included
 */
static bool
geom_faces_init(GeomFaces *gf, const GSERIALIZED *gs, bool flat)
{
  gf->arrs = gf->arrstack;
  gf->pas = gf->pastack;
  gf->rings = gf->ringstack;
  gf->faces = gf->facestack;
  gf->narrs = gf->npas = gf->nrings = gf->nfaces = 0;
  gf->caparrs = GEOM_FACES_ARRAYS;
  gf->capfaces = GEOM_FACES_FACES;
  lwflags_t flags = gs_walk_flags(gs);
  size_t ptsize = (size_t) FLAGS_NDIMS(flags) * sizeof(double);
  const uint8_t *p = gs_geometry_ptr(gs);
  uint32_t narrs = 0, nfaces = 0;
  size_t size;
  /* A point, a line, and a multipoint or a multiline whose members fit the
   * arrays on the stack hold no ring and no face, so they are read without
   * counting them first, a point or a line by its one point array */
  uint32_t type, num;
  memcpy(&type, p, 4);
  memcpy(&num, p + 4, 4);
  if (type == POINTTYPE || type == LINETYPE)
  {
    geom_faces_gs_points(gf, p, ptsize, flags, &size);
    return true;
  }
  if ((type == MULTIPOINTTYPE || type == MULTILINETYPE) &&
      num <= GEOM_FACES_ARRAYS)
    return geom_faces_gs_read(gf, p, ptsize, flags, &size);
  bool solid = ! flat && FLAGS_GET_SOLID(gserialized_get_lwflags(gs));
  if (! geom_faces_gs_count(p, ptsize, solid, &narrs, &nfaces, &size))
    return false;
  if (narrs > GEOM_FACES_ARRAYS)
  {
    gf->arrs = palloc(sizeof(POINTARRAY *) * narrs);
    gf->pas = palloc(sizeof(POINTARRAY) * narrs);
    gf->rings = palloc(sizeof(POINTARRAY *) * narrs);
    gf->caparrs = narrs;
  }
  if (nfaces > GEOM_FACES_FACES)
  {
    gf->faces = palloc(sizeof(GeomFace) * nfaces);
    gf->capfaces = nfaces;
  }
  return geom_faces_gs_read(gf, p, ptsize, flags, &size);
}

/**
 * @brief Free the arrays of the point arrays and of the faces of a geometry
 */
static void
geom_faces_free(GeomFaces *gf)
{
  if (gf->arrs != gf->arrstack)
    pfree(gf->arrs);
  if (gf->pas != gf->pastack)
    pfree(gf->pas);
  if (gf->rings != gf->ringstack)
    pfree(gf->rings);
  if (gf->faces != gf->facestack)
    pfree(gf->faces);
  return;
}

/**
 * @brief Return true if a point of one geometry lies inside a face of the
 * other read in 2D, given that no segment of one meets the other: a part does
 * exactly where its first point does
 * @details The first point of every point array is read, the rings of a
 * polygon included: each is a point of its geometry, so one inside a face of
 * the other makes the distance 0, and the first point of every part is among
 * them (#geom_distance_rings_contain). A face is read only for a point inside
 * the box of its vertices on x and y (#geom_face_box)
 */
static bool
geom_faces_inside2d(GeomFaces *g1, GeomFaces *g2)
{
  for (int g = 0; g < 2; g++)
  {
    const GeomFaces *pts = g ? g2 : g1;
    GeomFaces *faces = g ? g1 : g2;
    for (uint32_t i = 0; i < pts->narrs; i++)
    {
      if (pts->arrs[i]->npoints == 0)
        continue;
      const POINT2D *q = getPoint2d_cp(pts->arrs[i], 0);
      for (uint32_t j = 0; j < faces->nfaces; j++)
      {
        GeomFace *f = &faces->faces[j];
        geom_face_box(f);
        if (q->x < f->lo[0] || q->x > f->hi[0] || q->y < f->lo[1] ||
            q->y > f->hi[1])
          continue;
        if (geom_distance_rings_contain(f->rings, f->nrings, q))
          return true;
      }
    }
  }
  return false;
}

/**
 * @brief Return the double nearest the distance in 2D of two geometries read
 * in place as point arrays and faces (#geom_faces_init)
 * @details The geometries meet where two of their segments do or where a
 * point of one lies inside a face of the other (#geom_faces_inside2d), and
 * their distance is otherwise the least distance of two segments, one of each
 * (#geom_distance_walk). A face is read as the polygon its rings draw on the
 * x and y coordinates
 * @param[in] g1,g2 Point arrays and faces
 * @param[in] cut Where not NULL, a distance the answer is only compared with
 * (#geom_distance_walk)
 * @param[in,out] within As #geom_distance_walk reads it @nullable
 */
static pg_attribute_always_inline double
geom_faces_distance2d(GeomFaces *g1, GeomFaces *g2,
  const double *cut, bool *within)
{
  double best = geom_distance_walk(
    (const POINTARRAY *const *) g1->arrs, g1->narrs,
    (const POINTARRAY *const *) g2->arrs, g2->narrs, 2, NULL, cut, within,
    NULL, NULL);
  /* Where no segment meets the other geometry, a point of one inside a face
   * of the other makes the distance 0 */
  if (! (best == 0.0 || best == DBL_MAX || (cut && best < *cut)) &&
      geom_faces_inside2d(g1, g2))
    best = 0.0;
  return best;
}

/**
 * @brief Return true if two geometries are of points, segments and faces,
 * read in place (#geom_faces_init), setting in @p result the double nearest
 * their distance in 2D
 * @details The distance is that of #geom_faces_distance2d. A face is read
 * as the polygon its rings draw on the x and y coordinates, those of a solid
 * included, one inside a collection too
 * @param[in] gs1,gs2 Geometries, not empty
 * @param[out] result The distance, DBL_MAX where a geometry holds no point
 */
static bool
geom_distance2d_faces(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double *result)
{
  GeomFaces g1, g2;
  bool ok = geom_faces_init(&g1, gs1, true);
  ok = geom_faces_init(&g2, gs2, true) && ok;
  if (ok)
    *result = geom_faces_distance2d(&g1, &g2, NULL, NULL);
  geom_faces_free(&g1);
  geom_faces_free(&g2);
  return ok;
}

/**
 * @brief Return true if two geometries of points, segments and faces are read
 * in place (#geom_faces_init), setting in @p result whether they are within a
 * distance, exactly, in 2D
 * @details The double nearest their distance decides where it differs from the
 * distance, since rounding is monotone, and the walk that finds it stops once
 * the answer is known (#geom_faces_distance2d). It equals the distance where
 * two of their segments are within it (#geom_dwithin_segs), and is 0 where a
 * point of one lies inside a face of the other, which the kernel has read
 * where no segment is within the distance
 * @param[in] gs1,gs2 Geometries of the types #geom_distance2d_read_type
 * admits, not empty
 * @param[in] dist Distance, finite and not negative
 * @param[out] result The answer
 */
static bool
geom_dwithin2d_exact(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist, bool *result)
{
  GeomFaces g1, g2;
  bool ok = geom_faces_init(&g1, gs1, true);
  ok = geom_faces_init(&g2, gs2, true) && ok;
  if (ok)
  {
    bool within = false;
    double nearest = geom_faces_distance2d(&g1, &g2, &dist, &within);
    *result = (nearest != dist) ? nearest < dist : (within || nearest == 0.0);
  }
  geom_faces_free(&g1);
  geom_faces_free(&g2);
  return ok;
}


/**
 * @brief Return true if a line meets the inside of a face, given that it
 * crosses the plane of the face
 * @details The line passes through @p p, and through @p q where @p q is not
 * NULL, or along the normal of the face otherwise. Where it crosses the plane
 * at `X`, a plane `Pi` through the line, holding the direction `w` of the line
 * and an axis `e`, meets the face plane along a line through `X`; the side of
 * a vertex `u` of `Pi` is the sign of `det(w, e, u - p)`, and an edge `uv`
 * crossing `Pi` crosses that line on the side of `X` the sign of
 * `det(w, u - p, v - p)` tells, read against the direction of the crossing. The
 * crossings on one side, counted with half-open edges, are odd exactly where
 * `X` lies inside the rings, holes included. No point is constructed: each sign
 * is of degree at most four in the coordinates (#vector_triple_sign,
 * #plane_cross_dot_sign). A crossing on the boundary of the face may be read
 * either way: the segments of the face then meet the other geometry, which the
 * walk over the segments answers
 * @param[in] f Face
 * @param[in] p,q Points of the line, @p q @nullable
 */
static bool
geom_face_inside(const GeomFace *f, const double *p, const double *q)
{
  /* A face across an axis, its normal along that axis: the foot of a point
   * lies inside it where the point lies inside its rings read on the two other
   * axes, the parity of the edges a ray along the first of them crosses, each
   * crossing read by the side of the point of the edge (#cross_product_sign) */
  if (! q && f->naxis >= 0)
  {
    int i = (f->naxis + 1) % 3, k = (f->naxis + 2) % 3, cnt = 0;
    for (uint32_t r = 0; r < f->nrings; r++)
    {
      const POINTARRAY *pa = f->rings[r];
      if (pa->npoints < 2)
        continue;
      size_t st = geom_pa_stride(pa);
      const double *u = geom_pa_point(pa, st, 0);
      for (uint32_t m = 1; m < pa->npoints; m++)
      {
        const double *v = geom_pa_point(pa, st, m);
        bool up = (u[k] <= p[k] && v[k] > p[k]),
          down = (v[k] <= p[k] && u[k] > p[k]);
        if (up || down)
        {
          int o = cross_product_sign(u[i], u[k], v[i], v[k], u[i], u[k],
            p[i], p[k]);
          if ((up && o > 0) || (down && o < 0))
            cnt++;
        }
        u = v;
      }
    }
    return (cnt & 1) != 0;
  }
  int j = f->axis;
  if (q)
  {
    /* The largest difference of the two points is not zero, so the line is
     * not parallel to the axis after it */
    double m = -1.0;
    for (int k = 0; k < 3; k++)
    {
      double dk = fabs(q[k] - p[k]);
      if (dk > m && q[k] != p[k])
      {
        m = dk;
        j = (k + 1) % 3;
      }
    }
  }
  const double *e = GEOM_FACE_AXIS[j];
  int count = 0;
  for (uint32_t r = 0; r < f->nrings; r++)
  {
    const POINTARRAY *pa = f->rings[r];
    if (pa->npoints < 2)
      continue;
    size_t st = geom_pa_stride(pa);
    const double *u = geom_pa_point(pa, st, 0);
    int su = q ? vector_triple_sign(p, q, GEOM_FACE_ORIGIN, e, p, u) :
      plane_cross_dot_sign(f->a, f->b, f->c, GEOM_FACE_ORIGIN, e, p, u);
    for (uint32_t i = 1; i < pa->npoints; i++)
    {
      const double *v = geom_pa_point(pa, st, i);
      int sv = q ? vector_triple_sign(p, q, GEOM_FACE_ORIGIN, e, p, v) :
        plane_cross_dot_sign(f->a, f->b, f->c, GEOM_FACE_ORIGIN, e, p, v);
      bool up = (su <= 0 && sv > 0), down = (sv <= 0 && su > 0);
      if (up || down)
      {
        int o = q ? vector_triple_sign(p, q, p, u, p, v) :
          plane_cross_dot_sign(f->a, f->b, f->c, p, u, p, v);
        if ((up && o > 0) || (down && o < 0))
          count++;
      }
      u = v;
      su = sv;
    }
  }
  return (count & 1) != 0;
}

/**
 * @brief Return true if no point of a box, its least coordinates @p lo and its
 * greatest @p hi, has its foot on the plane of a face inside the face within a
 * distance of it
 * @details Across an axis the foot of a point is the point on the two other
 * axes, outside the face where it lies outside its box; and a gap of the box
 * to the box of the face along an axis above the distance puts every point
 * farther than it, the gap rounded once lying above a double only where the
 * gap does, rounding being monotone. A box of one point is that point
 */
static inline bool
geom_face_box_beyond(const GeomFace *f, const double *lo, const double *hi,
  double dist)
{
  for (int j = 0; j < 3; j++)
  {
    if (f->naxis >= 0 && j != f->naxis)
    {
      if (hi[j] < f->lo[j] || lo[j] > f->hi[j])
        return true;
    }
    else if (f->lo[j] - hi[j] > dist || lo[j] - f->hi[j] > dist)
      return true;
  }
  return false;
}

/**
 * @brief Return true if the foot of a point on the plane of a face lies inside
 * the face and the point lies within a distance of that plane
 * @details The point lies within the distance of the plane exactly
 * (#plane_point_offset_sign), and its foot inside the face (#geom_face_inside).
 * A point beyond the face, as its box of one point reads it
 * (#geom_face_box_beyond), is passed over
 */
static pg_attribute_always_inline bool
geom_face_point_within(const GeomFace *f, const double *p, double dist)
{
  if (geom_face_box_beyond(f, p, p, dist))
    return false;
  /* A plane across an axis reads the gap on that axis (#axis_offset_sign) */
  int s = (f->naxis >= 0) ?
    axis_offset_sign(p[f->naxis], f->a[f->naxis], dist) :
    plane_point_offset_sign(f->a, f->b, f->c, p, dist);
  return s <= 0 && geom_face_inside(f, p, NULL);
}

/* The side of the plane of a face on which a point lies: -1, 0 or 1 */
static inline int
geom_face_side(const GeomFace *f, const double *p)
{
  return vector_triple_sign(f->a, f->b, f->a, f->c, f->a, p);
}

/**
 * @brief Return true if a segment crosses the plane of a face strictly inside
 * the face
 * @details The ends lie strictly on either side of the plane
 * (#vector_triple_sign) and the segment meets the inside of the face
 * (#geom_face_inside). Boxes that do not overlap pass over the pair, a
 * comparison of coordinates
 */
static pg_attribute_always_inline bool
geom_face_segment_cross(const GeomFace *f, const double *p, const double *q)
{
  for (int k = 0; k < 3; k++)
    if (Max(p[k], q[k]) < f->lo[k] || Min(p[k], q[k]) > f->hi[k])
      return false;
  return geom_face_side(f, p) * geom_face_side(f, q) < 0 &&
    geom_face_inside(f, p, q);
}

/**
 * @brief Return true if a vertex of one geometry lies within a distance of the
 * plane of a face of the other with its foot inside the face
 * (#geom_face_point_within) where @p within is asked, or a segment of one
 * crosses a face of the other strictly inside it (#geom_face_segment_cross)
 * where @p cross is asked, each segment read at the vertex that ends it
 * @details The walk stops at the first vertex or segment so found. The flags
 * are constants at each caller, which the inlining specializes
 * @param[in] g1 Geometry whose faces are read, its planes read
 * @param[in] g2 Geometry whose vertices and segments are read
 * @param[in] dist Distance
 * @param[in] within Whether to read the vertices within the distance
 * @param[in] cross Whether to read the segments crossing a face
 */
static pg_attribute_always_inline bool
geom_faces_walk(const GeomFaces *g1, const GeomFaces *g2, double dist,
  bool within, bool cross)
{
  for (uint32_t i = 0; i < g1->nfaces; i++)
  {
    const GeomFace *f = &g1->faces[i];
    for (uint32_t k = 0; k < g2->narrs; k++)
    {
      const POINTARRAY *pa = g2->arrs[k];
      size_t st = geom_pa_stride(pa);
      for (uint32_t v = 0; v < pa->npoints; v++)
      {
        const double *p = geom_pa_point(pa, st, v);
        if (within && geom_face_point_within(f, p, dist))
          return true;
        if (cross && v > 0 &&
            geom_face_segment_cross(f, geom_pa_point(pa, st, v - 1), p))
          return true;
      }
    }
  }
  return false;
}

/** A vertex of one geometry and a face of the other its foot lies inside
 * (#GeomFacesCands) */
typedef struct
{
  const GeomFace *f;         /**< The face */
  const double *p;           /**< The vertex */
} GeomFaceCand;

/**
 * @brief The vertices of two geometries in 3D over the inside of a face of the
 * other, the candidates of their distance that the segments do not read
 * (#DistCands), as #GeomDistanceCands holds the pairs of segments
 */
typedef struct
{
  DistCands t;               /**< The running minimum, first */
  const GeomFaces *g1, *g2;  /**< The geometries, their planes read */
  bool read;                 /**< Whether the vertices are read */
} GeomFacesCands;

/**
 * @brief Hold each vertex of one geometry whose foot on the plane of a face of
 * the other lies inside the face (#geom_face_inside), by the bounds in doubles
 * of its distance to the plane, where its lower bound reaches the least upper
 * bound held
 * @details The bounds of a face across an axis are the difference of the
 * coordinates on that axis moved out past its rounding, and otherwise
 * #plane_point_distance_range, and the foot is read only where the lower bound
 * reaches the least upper bound. A point array whose box, or a vertex, lies
 * beyond a face is passed over (#geom_face_box_beyond). A foot on the boundary
 * of the face lies on one of its segments, at the same distance
 * @param[in,out] u Candidates
 * @param[in] g1 Geometry whose faces are read, its planes read
 * @param[in] g2 Geometry whose vertices are read
 * @param[in] boxes Boxes of the point arrays of @p g2, as #geom_distance_walk
 * reads them, NULL where it does not
 */
static void
geom_faces_vertices_hold(GeomFacesCands *u, const GeomFaces *g1,
  const GeomFaces *g2, const double *boxes)
{
  for (uint32_t i = 0; i < g1->nfaces; i++)
  {
    const GeomFace *f = &g1->faces[i];
    for (uint32_t k = 0; k < g2->narrs; k++)
    {
      if (boxes && geom_face_box_beyond(f, &boxes[6 * k], &boxes[6 * k + 3],
          dist_cands_bound(&u->t)))
        continue;
      const POINTARRAY *pa = g2->arrs[k];
      size_t st = geom_pa_stride(pa);
      for (uint32_t v = 0; v < pa->npoints; v++)
      {
        const double *p = geom_pa_point(pa, st, v);
        double up = dist_cands_bound(&u->t);
        if (geom_face_box_beyond(f, p, p, up))
          continue;
        double lo = 0.0, hi = INFINITY;
        if (f->naxis >= 0)
        {
          double d = fabs(p[f->naxis] - f->a[f->naxis]);
          lo = d * (1.0 - 0x1p-50);
          hi = d * (1.0 + 0x1p-50);
        }
        else if (! plane_point_distance_range(f->a, f->b, f->c, p, &lo, &hi))
        {
          lo = 0.0;
          hi = INFINITY;
        }
        if (lo > up || ! geom_face_inside(f, p, NULL))
          continue;
        GeomFaceCand *c = dist_cands_push(&u->t, lo, hi);
        *c = (GeomFaceCand) {f, p};
      }
    }
  }
  return;
}

/**
 * @brief Hold the vertices of two geometries over the inside of a face of the
 * other below @p bound (#geom_faces_vertices_hold), and return the least of
 * @p bound and of their upper bounds, as #geom_distance_walk reads a
 * #GeomDistanceUpper
 * @param[in,out] arg Candidates, a #GeomFacesCands
 * @param[in] bound Distance the geometries reach
 * @param[in] boxes1,boxes2 Boxes of the point arrays of the geometries, NULL
 * where the walk does not read them
 */
static double
geom_faces_upper(void *arg, double bound, const double *boxes1,
  const double *boxes2)
{
  GeomFacesCands *u = (GeomFacesCands *) arg;
  if (bound < u->t.minhi)
    u->t.minhi = bound;
  geom_faces_vertices_hold(u, u->g1, u->g2, boxes2);
  geom_faces_vertices_hold(u, u->g2, u->g1, boxes1);
  u->read = true;
  return u->t.minhi;
}

/**
 * @brief Answer exactly a vertex held over a face (#GeomFaceCand), its
 * distance to a face across an axis the difference of the coordinates on that
 * axis, rounded once, and to any other face the double nearest its distance to
 * the plane (#plane_point_distance_exact), as #geom_distance_cands_held answers
 * a pair of segments (#dist_cands_settle)
 */
static bool
geom_faces_cands_held(DistCands *t, const void *payload)
{
  const GeomFaceCand *c = payload;
  const GeomFace *f = c->f;
  double d = (f->naxis >= 0) ? fabs(c->p[f->naxis] - f->a[f->naxis]) :
    plane_point_distance_exact(f->a, f->b, f->c, c->p);
  if (d < t->best)
    t->best = d;
  return false;
}

/**
 * @brief Return true if a segment of one geometry crosses a face of the other
 * strictly inside it (#geom_faces_walk)
 */
static bool
geom_faces_segments_cross(const GeomFaces *g1, const GeomFaces *g2)
{
  return geom_faces_walk(g1, g2, 0.0, false, true);
}

/**
 * @brief Return true if a vertex of one geometry is within a distance of a face
 * of the other, or a segment of one crosses a face of the other
 * (#geom_faces_walk)
 */
static bool
geom_faces_meet(const GeomFaces *g1, const GeomFaces *g2, double dist)
{
  return geom_faces_walk(g1, g2, dist, true, true);
}

/**
 * @brief Return 1 if a point lies inside the solid a closed surface of faces
 * bounds, 0 if it lies outside, and -1 where no ray of
 * #GEOM_SOLID_RAY decides, the point lying on none of the faces
 * @details A point outside the box of the faces lies outside the solid.
 * Otherwise, the parity of the faces a segment from the point to a point past
 * the box crosses strictly inside, as #geom_face_inside reads the parity of
 * the edges of a ring. The segment crosses the plane of a face only where its
 * two ends lie strictly on either side of it (#vector_triple_sign), and meets
 * an edge `uv` of that face only where its two ends, `u` and `v` are four
 * coplanar points: a direction for which no such edge is coplanar crosses each
 * face it meets at a point inside it, and the next direction is taken
 * otherwise. The end past the box is a double the direction leads to, and
 * every sign is read on the segment it ends, so no point is constructed that
 * a sign depends on. The liblwgeom test,
 * #lwgeom_solid_contains_lwgeom, clips the solid at the height of the point,
 * which constructs vertices, and retries at a boundary after a random skew
 * @param[in] g Faces of a closed surface
 * @param[in] p Point lying on none of the faces
 */
static int
geom_faces_solid_point(const GeomFaces *g, const double *p)
{
  /* The box of the faces: a point outside it lies outside the solid */
  double lo[3] = {DBL_MAX, DBL_MAX, DBL_MAX}, hi[3] = {-DBL_MAX, -DBL_MAX, -DBL_MAX};
  for (uint32_t i = 0; i < g->nfaces; i++)
    for (int k = 0; k < 3; k++)
    {
      lo[k] = Min(lo[k], g->faces[i].lo[k]);
      hi[k] = Max(hi[k], g->faces[i].hi[k]);
    }
  for (int k = 0; k < 3; k++)
    if (p[k] < lo[k] || p[k] > hi[k])
      return 0;
  double len = 1.0;
  for (int k = 0; k < 3; k++)
    len += hi[k] - lo[k];
  for (int r = 0; r < GEOM_SOLID_RAYS; r++)
  {
    const double *d = GEOM_SOLID_RAY[r];
    double q[3];
    for (int k = 0; k < 3; k++)
      q[k] = p[k] + 2.0 * len * d[k];
    /* The segment meets an edge of a face only where it crosses the plane of
     * the face strictly, the point lying on no face and the end past the box
     * on none: an edge of that face coplanar with the segment may hold the
     * crossing, and the next direction is taken. A vertex repeated is an edge
     * of no length, coplanar with every segment, and holds none */
    bool generic = true;
    int count = 0;
    for (uint32_t i = 0; i < g->nfaces && generic; i++)
    {
      const GeomFace *f = &g->faces[i];
      bool apart = false;
      for (int k = 0; k < 3 && ! apart; k++)
        apart = Max(p[k], q[k]) < f->lo[k] || Min(p[k], q[k]) > f->hi[k];
      if (apart)
        continue;
      int sp = vector_triple_sign(f->a, f->b, f->a, f->c, f->a, p);
      int sq = vector_triple_sign(f->a, f->b, f->a, f->c, f->a, q);
      if (sp * sq >= 0)
        continue;
      for (uint32_t j = 0; j < f->nrings && generic; j++)
      {
        const POINTARRAY *pa = f->rings[j];
        for (uint32_t v = 1; v < pa->npoints && generic; v++)
        {
          const double *a = (const double *) getPoint2d_cp(pa, v - 1);
          const double *b = (const double *) getPoint2d_cp(pa, v);
          if (! point_eq(a, b, 3) &&
              vector_triple_sign(p, q, p, a, p, b) == 0)
            generic = false;
        }
      }
      if (generic && geom_face_inside(f, p, q))
        count++;
    }
    if (! generic)
      continue;
    return count & 1;
  }
  return -1;
}

/**
 * @brief Return 1 if a part of a geometry lies inside the solid a closed
 * surface of faces bounds, 0 if none does, and -1 where a ray decides none,
 * the two meeting at no point (#geom_faces_meet)
 * @details A geometry that meets no face of the solid lies, part by part,
 * wholly inside or wholly outside it, so the first point of each point array
 * decides its part (#geom_faces_solid_point). The liblwgeom test reads the
 * first point of the geometry alone, which a part inside past a part outside
 * escapes
 * @param[in] solid Faces of a closed surface
 * @param[in] g Point arrays of the other geometry
 */
static int
geom_faces_solid_contains(const GeomFaces *solid, const GeomFaces *g)
{
  for (uint32_t k = 0; k < g->narrs; k++)
  {
    const POINTARRAY *pa = g->arrs[k];
    if (pa->npoints == 0)
      continue;
    int in = geom_faces_solid_point(solid,
      (const double *) getPoint2d_cp(pa, 0));
    if (in != 0)
      return in;
  }
  return 0;
}

/**
 * @brief Return true if a point lies on a segment of a point array, exactly
 * @details A box of a segment not holding the point passes over it, a
 * comparison of coordinates; the distance of the point to the segment is
 * otherwise zero exactly where #point_segment_offset_sign answers 0
 */
static bool
geom_point_on_array(const double *p, const POINTARRAY *pa)
{
  if (pa->npoints == 0)
    return false;
  const double *u = (const double *) getPoint2d_cp(pa, 0);
  if (pa->npoints == 1)
    return point_eq(p, u, 3);
  for (uint32_t i = 1; i < pa->npoints; i++)
  {
    const double *v = (const double *) getPoint2d_cp(pa, i);
    bool inbox = true;
    for (int d = 0; d < 3 && inbox; d++)
      inbox = p[d] >= Min(u[d], v[d]) && p[d] <= Max(u[d], v[d]);
    if (inbox && point_segment_offset_sign(p, u, v, 3, 0.0) <= 0)
      return true;
    u = v;
  }
  return false;
}

/**
 * @brief Return true if a point meets a geometry of points, segments and faces
 * lying exactly in a plane, exactly
 * @details A face and its rings lie in its plane, so a point meets them only
 * where it lies in that plane (#vector_triple_sign) and in the box of the
 * face: it then meets the face where it lies inside its rings
 * (#geom_face_inside) or on one of them, whose boundary the parity may read
 * either way. A point array that is no ring of a face is read as segments
 * (#geom_point_on_array)
 * @param[in] p Point with Z
 * @param[in] g Points, segments and faces of the other geometry
 */
static bool
geom_point_meets_faces(const double *p, const GeomFaces *g)
{
  for (uint32_t i = 0; i < g->nfaces; i++)
  {
    const GeomFace *f = &g->faces[i];
    bool inbox = true;
    for (int d = 0; d < 3 && inbox; d++)
      inbox = p[d] >= f->lo[d] && p[d] <= f->hi[d];
    if (! inbox || vector_triple_sign(f->a, f->b, f->a, f->c, f->a, p) != 0)
      continue;
    if (geom_face_inside(f, p, NULL))
      return true;
    for (uint32_t r = 0; r < f->nrings; r++)
      if (geom_point_on_array(p, f->rings[r]))
        return true;
  }
  for (uint32_t k = 0; k < g->narrs; k++)
  {
    const POINTARRAY *pa = g->arrs[k];
    bool ring = false;
    for (uint32_t i = 0; i < g->nfaces && ! ring; i++)
      for (uint32_t r = 0; r < g->faces[i].nrings && ! ring; r++)
        ring = g->faces[i].rings[r] == pa;
    if (! ring && geom_point_on_array(p, pa))
      return true;
  }
  return false;
}

/**
 * @brief Return true if the boxes of the points of two geometries in 3D lie
 * farther apart along an axis than a distance, exactly
 * @details Every point of a face lies in the box of its vertices, so two
 * geometries whose boxes lie farther apart are not within the distance,
 * whatever their faces are. A gap above the distance in doubles, moved up
 * past its rounding, lies above it exactly, as #geom_face_point_within reads it
 */
static bool
geom_faces_boxes_beyond(const GeomFaces *g1, const GeomFaces *g2, double dist)
{
  double lo[2][3], hi[2][3];
  for (int g = 0; g < 2; g++)
  {
    const GeomFaces *gf = g ? g2 : g1;
    for (int k = 0; k < 3; k++)
    {
      lo[g][k] = INFINITY;
      hi[g][k] = -INFINITY;
    }
    for (uint32_t i = 0; i < gf->narrs; i++)
    {
      const POINTARRAY *pa = gf->arrs[i];
      size_t st = geom_pa_stride(pa);
      for (uint32_t v = 0; v < pa->npoints; v++)
      {
        const double *p = geom_pa_point(pa, st, v);
        for (int k = 0; k < 3; k++)
        {
          if (p[k] < lo[g][k])
            lo[g][k] = p[k];
          if (p[k] > hi[g][k])
            hi[g][k] = p[k];
        }
      }
    }
  }
  double bound = dist * (1.0 + 0x1p-50) + 0x1p-1060;
  for (int k = 0; k < 3; k++)
    if (lo[1][k] - hi[0][k] > bound || lo[0][k] - hi[1][k] > bound)
      return true;
  return false;
}

/**
 * @brief Return true if a point and a geometry with Z of points, segments and
 * faces lying exactly in a plane intersect, exactly, setting the answer in the
 * last argument, and false where the geometry is not of these
 * (#geom_faces_init)
 * @details Both are read in place on their serialized form, the point by its
 * coordinates (#GSERIALIZED_POINT3DZ_P)
 * @param[in] point Point with Z, not empty
 * @param[in] gs Geometry with Z, not empty, no solid
 * @param[out] result Answer
 */
static bool
geom_point_intersects3d_faces(const GSERIALIZED *point, const GSERIALIZED *gs,
  bool *result)
{
  GeomFaces g;
  /* The planes of the faces, which the point is read against, are read
   * once the faces are (#geom_faces_planes) */
  bool ok = geom_faces_init(&g, gs, false) && geom_faces_planes(&g);
  if (ok)
    *result = geom_point_meets_faces(
      (const double *) GSERIALIZED_POINT3DZ_P(point), &g);
  geom_faces_free(&g);
  return ok;
}

/**
 * @brief Return true if the boxes two serialized geometries in 3D carry lie
 * farther apart along an axis than a distance, exactly
 * @details A box is read in place where the serialized form holds one, its
 * bounds rounded outward, or from a point; a geometry carrying neither, or of
 * a type that may hold an arc, answers false, as does a box holding a NaN
 * or a bound at the largest float, which a coordinate beyond it rounds to.
 * The gap of boxes rounded outward is at most the gap of the geometries, so a
 * gap above the distance in doubles, moved up past its rounding, lies above
 * it exactly
 */
static bool
geom_faces_gs_beyond(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist)
{
  double lo[2][3], hi[2][3];
  for (int g = 0; g < 2; g++)
  {
    const GSERIALIZED *gs = g ? gs2 : gs1;
    const uint8_t *p = gs_geometry_ptr(gs);
    uint32_t type;
    memcpy(&type, p, 4);
    /* Only types that hold no arc: a geometry carrying one is not answered
     * here (#geom_faces_gs_count) */
    if (type == POINTTYPE)
    {
      /* The coordinates follow the type and the number of points, read as
       * the type is */
      double pt[3];
      memcpy(pt, p + 8, sizeof(pt));
      for (int k = 0; k < 3; k++)
        lo[g][k] = hi[g][k] = pt[k];
    }
    else if ((type == LINETYPE || type == POLYGONTYPE ||
        type == TRIANGLETYPE || type == MULTIPOINTTYPE ||
        type == MULTILINETYPE || type == MULTIPOLYGONTYPE ||
        type == TINTYPE || type == POLYHEDRALSURFACETYPE) &&
        G2FLAGS_GET_BBOX(gs->gflags))
    {
      /* The box precedes the geometry, after the extended flags, as
       * #gs_geometry_ptr reads it: least then greatest x, y and z */
      float box[6];
      memcpy(box, (const uint8_t *) gs->data +
        (G2FLAGS_GET_EXTENDED(gs->gflags) ? 8 : 0), sizeof(box));
      for (int k = 0; k < 3; k++)
      {
        /* A bound at the largest float may stand for a coordinate beyond it,
         * where the box tells nothing */
        if (! (fabsf(box[2 * k]) < FLT_MAX && fabsf(box[2 * k + 1]) < FLT_MAX))
          return false;
        lo[g][k] = (double) box[2 * k];
        hi[g][k] = (double) box[2 * k + 1];
      }
    }
    else
      return false;
  }
  double bound = dist * (1.0 + 0x1p-50) + 0x1p-1060;
  for (int k = 0; k < 3; k++)
    if (lo[1][k] - hi[0][k] > bound || lo[0][k] - hi[1][k] > bound)
      return true;
  return false;
}

/**
 * @brief Return 1 if a part of one of two geometries lies inside a solid the
 * other is, 0 if none does, and -1, raising an error, where no ray decides
 * (#geom_faces_solid_contains)
 * @param[in] gs1,gs2 Geometries, read for whether each is a solid
 * @param[in] g1,g2 Their faces, the planes read (#geom_faces_planes)
 */
static int
geom_faces_solids_contain(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  const GeomFaces *g1, const GeomFaces *g2)
{
  int in = 0;
  if (geom_is_solid(gs1))
    in = geom_faces_solid_contains(g1, g2);
  if (in == 0 && geom_is_solid(gs2))
    in = geom_faces_solid_contains(g2, g1);
  if (in < 0)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "No ray decides whether a geometry lies inside a solid");
    return -1;
  }
  return in;
}

/**
 * @brief Return true if two geometries with Z of points, segments and faces
 * lying exactly in a plane are within a distance, exactly, setting the answer
 * in the last argument, and false where a geometry is not of these
 * (#geom_faces_init)
 * @details Two such geometries are nearest at two points of their segments, at
 * a vertex of one and its foot inside a face of the other, or meet where a
 * segment of one crosses a face of the other: two points inside two faces are
 * nearest only where the faces are parallel, and the distance is then also
 * reached at the boundary of one of them. The segments are read by the walk of
 * the distance with the distance as its cut (#geom_distance_walk), as
 * #geom_dwithin3d_exact reads them, and the faces by exact signs
 * (#geom_faces_meet), both read in place on the serialized form
 * (#geom_faces_init). Segments within the distance answer before the planes
 * of the faces are read (#geom_faces_planes): their points belong to the
 * geometries whatever the faces are; so do boxes farther apart than the
 * distance (#geom_faces_boxes_beyond)
 * @param[in] gs1,gs2 Geometries with Z, not empty
 * @param[in] dist Distance, finite and not negative
 * @param[out] result Answer
 */
static bool
geom_dwithin3d_faces(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist, bool *result)
{
  /* Boxes the geometries carry farther apart than the distance answer before
   * any of their points is read, a solid lying in its box too */
  if (geom_faces_gs_beyond(gs1, gs2, dist))
  {
    *result = false;
    return true;
  }
  GeomFaces g1, g2;
  bool ok = geom_faces_init(&g1, gs1, false);
  ok = geom_faces_init(&g2, gs2, false) && ok;
  if (ok)
  {
    bool within = false;
    double nearest = geom_distance_walk(
      (const POINTARRAY *const *) g1.arrs, g1.narrs,
      (const POINTARRAY *const *) g2.arrs, g2.narrs, 3, NULL, &dist, &within,
      NULL, NULL);
    if (nearest != dist)
      *result = nearest < dist;
    else
      *result = within;
    /* Segments within the distance answer whatever the faces are; the planes
     * of the faces are read only past them */
    /* Boxes farther apart than the distance hold no meeting of faces, and
     * neither geometry inside the other */
    bool planes = false;
    bool beyond = ! *result && nearest != DBL_MAX &&
      geom_faces_boxes_beyond(&g1, &g2, dist);
    if (! *result && nearest != DBL_MAX && ! beyond)
    {
      ok = geom_faces_planes(&g1) && geom_faces_planes(&g2);
      planes = true;
      if (ok)
        *result = geom_faces_meet(&g1, &g2, dist) ||
          geom_faces_meet(&g2, &g1, dist);
    }
    /* A solid also holds what lies inside it, read on the planes of its
     * faces, which the segments may have left unread */
    int in = 0;
    if (ok && ! *result && ! beyond &&
        (geom_is_solid(gs1) || geom_is_solid(gs2)))
    {
      if (! planes)
        ok = geom_faces_planes(&g1) && geom_faces_planes(&g2);
      if (ok)
        in = geom_faces_solids_contain(gs1, gs2, &g1, &g2);
    }
    if (in < 0)
    {
      geom_faces_free(&g1);
      geom_faces_free(&g2);
      *result = false;
      return true;
    }
    *result = *result || in > 0;
  }
  geom_faces_free(&g1);
  geom_faces_free(&g2);
  return ok;
}

/**
 * @brief Return true if two geometries with Z are of points, segments and
 * faces lying exactly in a plane, setting in the last argument the double
 * nearest their distance, and false where a geometry is not of these
 * (#geom_faces_init, #geom_faces_planes)
 * @details Two such geometries are nearest at two points of their segments, at
 * a vertex of one and its foot inside a face of the other, or meet where a
 * segment of one crosses a face of the other, as #geom_dwithin3d_faces reads
 * them: two points inside two faces are nearest only where the faces are
 * parallel, and the distance is then also reached at the boundary of one of
 * them. Rounding is monotone, so the least of the doubles nearest the
 * distances of these pairs is the double nearest the least distance, as
 * #geom_distance_walk reads the segments and #geom_faces_cands_held the
 * vertices. A segment crossing a face answers 0 (#geom_faces_segments_cross).
 * The faces are read before any pair is answered exactly: the vertices over
 * the inside of a face are held by the bounds in doubles of their distance
 * (#geom_faces_upper) once the pairs of segments are bounded, and the least
 * upper bound of all is the bound their exact answers start from, so a pair
 * or a vertex farther than it is never answered. A solid also holds what lies
 * inside it, at a distance of 0 (#geom_faces_solids_contain)
 * @param[in] gs1,gs2 Geometries with Z, not empty
 * @param[out] result The double nearest their distance, -1 where an error is
 * raised
 */
static bool
geom_distance3d_faces(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double *result)
{
  GeomFaces g1, g2;
  bool ok = geom_faces_init(&g1, gs1, false);
  ok = geom_faces_init(&g2, gs2, false) && ok;
  if (ok)
  {
    /* The faces are read before any pair of segments is answered exactly: a
     * segment crossing a face answers 0, and a vertex over the inside of a
     * face bounds the distance, so that a pair of segments whose lower bound
     * lies above it is never answered (#geom_faces_upper). Where a face does
     * not lie in a plane, the segments still answer where they meet */
    bool planes = geom_faces_planes(&g1) && geom_faces_planes(&g2);
    double best;
    if (planes && (geom_faces_segments_cross(&g1, &g2) ||
        geom_faces_segments_cross(&g2, &g1)))
      best = 0.0;
    else
    {
      GeomFacesCands u = {.g1 = &g1, .g2 = &g2, .read = false};
      dist_cands_init(&u.t, sizeof(GeomFaceCand), DIST_MIN, 0.0,
        INFINITY);
      best = geom_distance_walk(
        (const POINTARRAY *const *) g1.arrs, g1.narrs,
        (const POINTARRAY *const *) g2.arrs, g2.narrs, 3, NULL, NULL, NULL,
        planes ? &geom_faces_upper : NULL, &u);
      if (best > 0.0 && best != DBL_MAX)
      {
        ok = planes;
        /* The vertices held, by increasing lower bound, each answered
         * exactly while it reaches the least found */
        if (ok)
        {
          if (! u.read)
            geom_faces_upper(&u, best, NULL, NULL);
          u.t.best = best;
          dist_cands_settle(&u.t, &geom_faces_cands_held, -INFINITY, 0.0);
          best = u.t.best;
        }
      }
      dist_cands_free(&u.t);
    }
    int in = (ok && best > 0.0 && best != DBL_MAX) ?
      geom_faces_solids_contain(gs1, gs2, &g1, &g2) : 0;
    if (in < 0)
    {
      geom_faces_free(&g1);
      geom_faces_free(&g2);
      *result = -1.0;
      return true;
    }
    if (in > 0)
      best = 0.0;
    *result = best;
  }
  geom_faces_free(&g1);
  geom_faces_free(&g2);
  return ok;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries are within a distance
 * @details Two geometries with Z of points and segments are answered exactly:
 * the answer is that of their exact distance, whatever double that distance
 * rounds to (#geom_dwithin3d_exact), and so are two geometries with Z of
 * points, segments, triangles, TINs, and polygons and polyhedral surfaces
 * whose faces lie exactly in a plane (#geom_dwithin3d_faces). Two geometries
 * of which one has no Z are answered on their common dimensions
 * (#geom_dwithin2d_intl)
 * @param[in] gs1,gs2 Geometries
 * @param[in] dist Distance
 * @pre The arguments are valid, as #geom_dwithin3d ensures
 */
bool
geom_dwithin3d_intl(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist)
{
  assert(ensure_finite(dist));
  assert(ensure_valid_geo_geo(gs1, gs2));
  assert(ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8));
  /* An empty geometry is within no distance of anything */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return false;

  if (! FLAGS_GET_Z(gs1->gflags) || ! FLAGS_GET_Z(gs2->gflags))
    return geom_dwithin2d_intl(gs1, gs2, dist);

  /* Two geometries of points and segments are answered exactly, two points
   * from their coordinates without deserializing them */
  uint32_t type1 = gserialized_get_type(gs1);
  uint32_t type2 = gserialized_get_type(gs2);
  if (type1 == POINTTYPE && type2 == POINTTYPE)
  {
    const double *p = (const double *) GSERIALIZED_POINT3DZ_P(gs1);
    const double *q = (const double *) GSERIALIZED_POINT3DZ_P(gs2);
    return point_segment_offset_sign(p, q, q, 3, dist) <= 0;
  }
  if (geom_distance3d_straight_type(type1) &&
      geom_distance3d_straight_type(type2))
    return geom_dwithin3d_exact(gs1, gs2, dist);

  bool result;
  if (geom_dwithin3d_faces(gs1, gs2, dist, &result))
    return result;
  /* A polygon not lying in a plane, a solid inside a collection or an arc */
  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return false;
  double mindist = lwgeom_mindistance3d_tolerance(geom1, geom2, dist);
  /*empty geometries cases should be right handled since return from
   underlying functions should be DBL_MAX which causes false as answer*/
  result = (dist >= mindist);
  lwgeom_free(geom1); lwgeom_free(geom2);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries are within a distance
 * @details The answer is that of #geom_dwithin3d_intl once the arguments are
 * valid
 * @param[in] gs1,gs2 Geometries
 * @param[in] dist Distance
 * @note PostGIS function: @p LWGEOM_dwithin3d(PG_FUNCTION_ARGS)
 */
bool
geom_dwithin3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist)
{
  /* Ensure the validity of the arguments */
  /* The Z dimension is not verified: a geometry with no Z regards the missing
   * value as any value, so the two are answered in 2D */
  if (! ensure_finite(dist) || ! ensure_valid_geo_geo(gs1, gs2) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return false;
  return geom_dwithin3d_intl(gs1, gs2, dist);
}

/*****************************************************************************
 * Periods during which a point moving in 3D is within a distance of a geometry
 *****************************************************************************/

/**
 * @brief Geometry in 3D that a moving point is read against
 * (#geom_motion3d_make)
 */
typedef struct
{
  GeomFaces gf;              /**< Its points, segments and faces, those on a
                                  line left out */
  Motion3DPart *parts;       /**< Its segments and points, then its faces */
  int nsegms, nparts;        /**< Number of segments and points, and of parts */
  double (*fitted)[2][3];    /**< Point and normal of the plane fitted to a face
                                  whose vertices are not in one, or NULL */
  bool flat;                 /**< Whether each face lies in one plane */
  bool solid;                /**< Whether it is the solid its faces bound */
  double box[6];             /**< Its three least coordinates, then its three
                                  greatest */
} GeomMotion3D;

/* The side of the plane a moving point reads of a face on which a point lies:
 * -1, 0 or 1 */
static int
motion3d_face_side(const GeomMotion3D *g, const Motion3DPart *f,
  const double *p)
{
  const double zero[3] = { 0.0, 0.0, 0.0 };
  return f->nrm ? point_segment_dot_sign_inputs(p, f->a, zero, f->nrm, 3) :
    geom_face_side(&g->gf.faces[f->face], p);
}

/* Whether a moving point whose segment crosses the plane it reads of a face is
 * inside the face there (#geom_face_inside, #point_motion_face_crossed) */
static bool
motion3d_face_crossed(const GeomMotion3D *g, const Motion3DPart *f,
  const double *c0, const double *c1)
{
  return f->nrm ? point_motion_face_crossed(c0, c1, f->a, f->b, f->c, f->nrm,
    f->axis, f->rings, f->nrings) :
    geom_face_inside(&g->gf.faces[f->face], c0, c1);
}

/* A list of periods in microseconds, growing as they are added */
typedef struct
{
  int64 (*p)[2];
  int count, size;
} PeriodList;

static void
period_list_add(PeriodList *list, int64 lo, int64 hi)
{
  if (list->count == list->size)
  {
    list->size = list->size ? 2 * list->size : 32;
    list->p = list->p ? repalloc(list->p, sizeof(int64) * 2 * list->size) :
      palloc(sizeof(int64) * 2 * list->size);
  }
  list->p[list->count][0] = lo;
  list->p[list->count++][1] = hi;
  return;
}

/* Sort the periods and merge those that no whole microsecond separates. A
 * period that holds no whole microsecond, [n + 1, n], is kept: the point is
 * within the distance between the microseconds n and n + 1, so the list still
 * shows that something may change there */
static void
period_list_merge(PeriodList *list)
{
  if (list->count < 2)
    return;
  qsort(list->p, list->count, sizeof(int64) * 2, period_cmp);
  int n = 0;
  for (int i = 1; i < list->count; i++)
  {
    if (list->p[i][0] <= list->p[n][1] + 1)
      list->p[n][1] = Max(list->p[n][1], list->p[i][1]);
    else
    {
      n++;
      list->p[n][0] = list->p[i][0];
      list->p[n][1] = list->p[i][1];
    }
  }
  list->count = n + 1;
  return;
}

/**
 * @brief Free a geometry a moving point is read against
 */
void
geom_motion3d_free(void *ctx)
{
  GeomMotion3D *g = (GeomMotion3D *) ctx;
  geom_faces_free(&g->gf);
  if (g->parts)
    pfree(g->parts);
  if (g->fitted)
    pfree(g->fitted);
  pfree(g);
  return;
}

/* Set the part of a face, or return false where no plane is read of it. The
 * box of a face in one plane is set with its plane (#geom_face_plane). A plane
 * is fitted by liblwgeom to the exterior ring of a face whose vertices
 * do not lie in one (#define_plane), as #geom_dwithin3d_intl reads such a
 * face. The inside of the face on that plane is read along an axis and passes
 * the rings there, so the box of the part is open along it */
static bool
geom_motion3d_face(GeomFace *face, bool flat, double fitted[2][3],
  Motion3DPart *part)
{
  memset(part, 0, sizeof(Motion3DPart));
  part->a = face->a;
  part->b = face->b;
  part->c = face->c;
  part->axis = face->axis;
  part->rings = face->rings;
  part->nrings = face->nrings;
  int open = 0;
  if (! flat)
  {
    PLANE3D pl;
    if (! define_plane(face->rings[0], &pl))
      return false;
    double *point = fitted[0], *nrm = fitted[1];
    point[0] = pl.pop.x; point[1] = pl.pop.y; point[2] = pl.pop.z;
    nrm[0] = pl.pv.x; nrm[1] = pl.pv.y; nrm[2] = pl.pv.z;
    int m = 0;
    for (int k = 1; k < 3; k++)
      if (fabs(nrm[k]) >= fabs(nrm[m]))
        m = k;
    if (nrm[m] == 0.0)
      return false;
    part->a = point;
    part->nrm = nrm;
    part->axis = (m + 1) % 3;
    open = m;
    geom_face_box_rings(face, 3);
  }
  memcpy(part->lo, face->lo, sizeof(part->lo));
  memcpy(part->hi, face->hi, sizeof(part->hi));
  if (! flat)
  {
    part->lo[open] = -INFINITY;
    part->hi[open] = INFINITY;
  }
  return true;
}

/**
 * @brief Return a geometry in 3D prepared to be read against a moving point
 * (#geom_motion3d_dwithin_periods, #geom_motion3d_ea_within), or NULL for one
 * that is not of points, segments and faces (#geom_faces_init): a geometry with
 * an arc, or with a solid inside a collection
 * @param[in] gs Geometry, which the result references
 * @pre The geometry has Z and is not empty
 */
void *
geom_motion3d_make(const GSERIALIZED *gs)
{
  assert(gs); assert(FLAGS_GET_Z(gs->gflags));
  GeomMotion3D *g = palloc0(sizeof(GeomMotion3D));
  g->solid = geom_is_solid(gs);
  g->flat = true;
  for (int k = 0; k < 6; k++)
    g->box[k] = (k < 3) ? INFINITY : -INFINITY;
  GeomFaces *gf = &g->gf;
  if (! geom_faces_init(gf, gs, false))
  {
    geom_motion3d_free(g);
    return NULL;
  }
  uint32_t n = gf->nfaces;
  for (uint32_t i = 0; i < gf->narrs; i++)
    n += gf->arrs[i]->npoints;
  g->parts = palloc0(sizeof(Motion3DPart) * Max(n, 1));
  /* The segments and the points, and the first one of each point array */
  int *first = palloc(sizeof(int) * Max(gf->npas, 1));
  for (uint32_t i = 0; i < gf->narrs; i++)
  {
    const POINTARRAY *pa = gf->arrs[i];
    size_t st = geom_pa_stride(pa);
    first[pa - gf->pas] = g->nsegms;
    for (uint32_t v = (pa->npoints == 1) ? 0 : 1; v < pa->npoints; v++)
    {
      Motion3DPart *part = &g->parts[g->nsegms++];
      part->b = geom_pa_point(pa, st, v);
      part->a = (pa->npoints == 1) ? part->b : geom_pa_point(pa, st, v - 1);
      part->face = -1;
      memcpy(part->lo, part->a, sizeof(part->lo));
      memcpy(part->hi, part->a, sizeof(part->hi));
      geom_box_extend(part->lo, part->hi, part->b, 3);
      geom_box_extend(g->box, &g->box[3], part->lo, 3);
      geom_box_extend(g->box, &g->box[3], part->hi, 3);
    }
  }
  g->nparts = g->nsegms;
  /* The faces, those whose rings lie on one line being their segments alone */
  uint32_t nfaces = 0;
  for (uint32_t i = 0; i < gf->nfaces; i++)
  {
    int s = geom_face_plane(&gf->faces[i]);
    if (s == 0)
      continue;
    gf->faces[nfaces] = gf->faces[i];
    if (s < 0)
    {
      g->flat = false;
      if (! g->fitted)
        g->fitted = palloc(sizeof(double[2][3]) * gf->nfaces);
    }
    Motion3DPart *part = &g->parts[g->nparts];
    if (! geom_motion3d_face(&gf->faces[nfaces], s > 0,
          (s > 0) ? NULL : g->fitted[nfaces], part))
      continue;
    part->face = (int) nfaces++;
    /* Its edges, the segments of its rings */
    for (uint32_t r = 0; r < part->nrings; r++)
    {
      Motion3DPart *edge = &g->parts[first[part->rings[r] - gf->pas]];
      for (uint32_t v = 1; v < part->rings[r]->npoints; v++)
        (edge++)->face = g->nparts;
    }
    g->nparts++;
  }
  pfree(first);
  gf->nfaces = nfaces;
  return g;
}

/* Whether a point moving linearly in 3D is inside a solid at the microsecond m
 * of its segment of D microseconds, at which it is on no face. A filter: the
 * position in doubles is within 2^-48 of the magnitudes it combines, and where
 * the box of no face comes that near it, no face stands between it and the
 * exact one, so #geom_faces_solid_point answers for both; an end of the segment
 * is held exactly. Any other position is read exactly
 * (#point_motion_solid_inside) */
static bool
geom_motion3d_solid_inside(const GeomMotion3D *g, const double *c0,
  const double *c1, int64 D, int64 m)
{
  double p[3];
  bool clear = g->flat;
  if (m == 0 || m == D)
    memcpy(p, (m == 0) ? c0 : c1, sizeof(p));
  else
  {
    double lo[3], hi[3], f = (double) m / (double) D;
    for (int k = 0; k < 3; k++)
    {
      double err = 0x1p-48 * (fabs(c0[k]) + fabs(c1[k]));
      p[k] = c0[k] + f * (c1[k] - c0[k]);
      lo[k] = p[k] - err;
      hi[k] = p[k] + err;
      clear = clear && isfinite(lo[k]) && isfinite(hi[k]);
    }
    for (int i = g->nsegms; i < g->nparts && clear; i++)
      clear = motion3d_boxes_beyond(lo, hi, g->parts[i].lo, g->parts[i].hi,
        0.0);
  }
  int inside = clear ? geom_faces_solid_point(&g->gf, p) : -1;
  return (inside >= 0) ? inside == 1 :
    point_motion_solid_inside(c0, c1, D, m, g->parts, g->nparts, g->box);
}

/**
 * @brief Return true if a point moving linearly in 3D over a segment is ever,
 * or always, within a distance of a geometry, decided exactly over continuous
 * time (#motion3d_ea_within)
 * @details A point farther than the distance from every part is inside a solid
 * throughout or never, so its start tells (#geom_motion3d_solid_inside)
 * @param[in] ctx Geometry (#geom_motion3d_make)
 * @param[in] c0,c1 Point at the start and at the end
 * @param[in] dist Distance, finite and not negative
 * @param[in] ever True for ever, false for always
 * @param[in] lower_inc,upper_inc Whether the segment holds its start and its
 * end
 */
bool
geom_motion3d_ea_within(const void *ctx, const double *c0, const double *c1,
  double dist, bool ever, bool lower_inc, bool upper_inc)
{
  assert(ctx); assert(dist >= 0.0);
  const GeomMotion3D *g = (const GeomMotion3D *) ctx;
  double lo[3], hi[3];
  memcpy(lo, c0, sizeof(lo));
  memcpy(hi, c0, sizeof(hi));
  geom_box_extend(lo, hi, c1, 3);
  if (g->solid)
  {
    bool apart = true;
    for (int i = 0; i < g->nparts && apart; i++)
      apart = motion3d_boxes_beyond(lo, hi, g->parts[i].lo, g->parts[i].hi,
        dist);
    if (apart)
      return geom_motion3d_solid_inside(g, c0, c1, 1, 0);
  }
  /* A point whose ends lie strictly on the two sides of a face goes through
   * it, or not, between the bounds, and one whose ends lie strictly on one side
   * does not meet it. At a zero distance the faces, which come after the
   * segments, are then settled unless an end lies in the plane of one */
  int nparts = g->nparts;
  if (ever)
  {
    bool settled = (dist == 0.0 && ! g->solid);
    for (int i = g->nsegms; i < g->nparts; i++)
    {
      const Motion3DPart *f = &g->parts[i];
      if (motion3d_boxes_beyond(lo, hi, f->lo, f->hi, 0.0))
        continue;
      int side = motion3d_face_side(g, f, c0) * motion3d_face_side(g, f, c1);
      if (side < 0 && motion3d_face_crossed(g, f, c0, c1))
        return true;
      settled = settled && side != 0;
    }
    if (settled)
      nparts = g->nsegms;
  }
  return motion3d_ea_within(c0, c1, g->parts, nparts,
    g->solid ? g->box : NULL, dist, ever, lower_inc, upper_inc);
}

/* The motion and the solid the gaps between two periods are read against
 * (#motion3d_gap_inside) */
typedef struct
{
  const GeomMotion3D *g;    /**< Solid */
  const double *c0, *c1;    /**< Ends of the segment */
  int64 D;                  /**< Duration of the segment in microseconds */
} Motion3DGap;

/* Whether a gap, during which the point is on no face, lies inside the solid,
 * read at an end of the segment where it holds one, whose position is exact, and
 * at its middle microsecond elsewhere (#PeriodGapFn) */
static int
motion3d_gap_inside(const void *ctx, int64 n0, int64 n1)
{
  const Motion3DGap *gap = (const Motion3DGap *) ctx;
  return geom_motion3d_solid_inside(gap->g, gap->c0, gap->c1, gap->D,
    (n0 == 0) ? 0 : ((n1 == gap->D) ? gap->D : n0 + (n1 - n0) / 2));
}

/**
 * @brief Return the periods during which a point moving linearly in 3D over a
 * segment of @p D microseconds is within a distance of a geometry
 * @details The distance of the point to a point, to a segment or to a plane is
 * convex over the segment, so the point is within the distance of each of
 * them during one period, dated exactly (#point_motion_dwithin_period_exact,
 * #point_motion_segm_dwithin_period_exact,
 * #point_motion_plane_dwithin_period_exact).
 *
 * Every point and segment of the geometry gives its period, the edges of the
 * faces included. In a gap between these periods, the point is farther than
 * the distance from every edge. While it is within the distance of the plane
 * of a face there, its foot on the plane cannot cross an edge, since it would
 * be within the distance of that edge. So the foot is inside the face
 * throughout or never, and one microsecond tells (#point_motion_face_inside).
 * Where the vertices of a face do not lie in one plane, its edges lie off the
 * plane that is fitted to them, and the instants at which the foot crosses an
 * edge as #wide_foot_in_rings reads it are taken instead
 * (#point_motion_foot_periods).
 *
 * A solid also holds its inside. In a gap that is left, the point does not
 * cross the surface, and one microsecond tells here as well: an end of the
 * segment where the gap reaches one, and its middle otherwise
 * (#geom_motion3d_solid_inside).
 *
 * A period is the whole microseconds it holds, and one that holds none is left
 * out. At a distance of zero, a line the point crosses, a point it passes and
 * a face it goes through are met at one instant, dated to the nearest
 * microsecond (#point_motion_segm_crossing_nearest,
 * #point_motion_plane_crossing_nearest), one dated at a bound belonging to the
 * bound. The edges of a face in whose plane the point moves, and the surface
 * of a solid, bound what the point is in during a period and give no such
 * instant, as the edges of a polygon in 2D (#tpointseq_dwithin_edges).
 * @param[in] ctx Geometry (#geom_motion3d_make)
 * @param[in] c0,c1 Point at the start and at the end
 * @param[in] dist Distance
 * @param[in] D Duration of the segment in microseconds
 * @param[in] lower Timestamp of the start of the segment
 * @param[out] count Number of periods
 * @return Pairs of microseconds from the start of the segment, in order and
 * apart from each other, or NULL where there is none
 * @pre The distance is finite and not negative and `D > 0`
 */
int64 *
geom_motion3d_dwithin_periods(const void *ctx, const double *c0,
  const double *c1, double dist, int64 D, TimestampTz lower, int *count)
{
  assert(ctx); assert(dist >= 0.0); assert(D > 0);
  const GeomMotion3D *g = (const GeomMotion3D *) ctx;
  /* The periods, and the instants at which the point crosses a part */
  PeriodList list = {NULL, 0, 0}, crossings = {NULL, 0, 0};
  bool solid = g->solid, dated = (dist == 0.0 && ! solid);
  int64 n1, n2, m;
  double lo[3], hi[3];
  for (int k = 0; k < 3; k++)
  {
    lo[k] = Min(c0[k], c1[k]);
    hi[k] = Max(c0[k], c1[k]);
  }

  /* The points and the segments, whether an edge is crossed being read once for
   * the edges of a face */
  int owner = -1;
  bool crossed = dated;
  for (int i = 0; i < g->nsegms; i++)
  {
    const Motion3DPart *e = &g->parts[i];
    if (motion3d_boxes_beyond(lo, hi, e->lo, e->hi, dist) ||
        point_motion_segm_dwithin_period_exact(c0, c1, 0.0, 0.0, e->a, e->b, 3,
          dist, D, &n1, &n2) == 0)
      continue;
    period_list_add(&list, n1, n2);
    if (dated && e->face != owner)
    {
      const Motion3DPart *f = &g->parts[Max(e->face, 0)];
      owner = e->face;
      crossed = owner < 0 || motion3d_face_side(g, f, c0) != 0 ||
        motion3d_face_side(g, f, c1) != 0;
    }
    if (crossed && point_motion_segm_crossing_nearest(c0, c1, e->a, e->b, D,
          lower, &m))
      period_list_add(&crossings, m, m);
  }
  period_list_merge(&list);

  /* The inside of the faces, in the gaps between these periods */
  int nedge = list.count;
  for (int i = g->nsegms; i < g->nparts; i++)
  {
    const Motion3DPart *f = &g->parts[i];
    if (motion3d_boxes_beyond(lo, hi, f->lo, f->hi, dist))
      continue;
    int within = point_motion_plane_dwithin_period_exact(c0, c1, f->a, f->b,
      f->c, f->nrm, dist, D, &n1, &n2);
    if (! within)
      continue;
    /* A point that crosses the plane is on it at one instant, which may lie
     * between two microseconds, so the line it follows tells whether it
     * crosses the face there */
    if (dist == 0.0 && within == 1)
    {
      if (motion3d_face_crossed(g, f, c0, c1))
      {
        period_list_add(&list, n1, n2);
        if (dated && point_motion_plane_crossing_nearest(c0, c1, f->a,
              f->b, f->c, f->nrm, D, lower, &m))
          period_list_add(&crossings, m, m);
      }
      continue;
    }
    /* The period holds no whole microsecond, so it is left out in the end, but
     * the point may cross the surface of a solid during it. It is added to
     * split the gap around it */
    if (n1 > n2)
    {
      period_list_add(&list, n1, n2);
      continue;
    }
    /* The edges lie off a fitted plane, so the point is not near the edge its
     * foot crosses, and the crossings of the foot tell */
    if (f->nrm)
    {
      int nfeet;
      int64 *feet = point_motion_foot_periods(c0, c1, D, f->a, f->nrm, f->axis,
        f->rings, f->nrings, &nfeet);
      for (int j = 0; j < nfeet; j++)
      {
        int64 from = Max(feet[2 * j], n1), to = Min(feet[2 * j + 1], n2);
        if (from <= to + 1)
          period_list_add(&list, from, to);
      }
      pfree(feet);
      continue;
    }
    int64 start = 0;
    for (int j = 0; j <= nedge; j++)
    {
      int64 end = (j < nedge) ? list.p[j][0] - 1 : D;
      int64 from = Max(start, n1), to = Min(end, n2);
      if (from <= to && point_motion_face_inside(c0, c1, D,
            from + (to - from) / 2, f->a, f->b, f->c, f->nrm, f->axis,
            f->rings, f->nrings))
        period_list_add(&list, from, to);
      if (j < nedge)
        start = list.p[j][1] + 1;
    }
  }

  /* The inside of a solid, in the gaps that are left, and the instants of the
   * crossings */
  Motion3DGap gap = { g, c0, c1, D };
  int64 *from = palloc(sizeof(int64) * (list.count + 1)),
    *to = palloc(sizeof(int64) * (list.count + 1));
  int nper = within_periods_merge((int64 *) list.p, list.count, D,
    solid ? &motion3d_gap_inside : NULL, &gap, from, to);
  list.count = 0;
  for (int i = 0; i < nper; i++)
    period_list_add(&list, from[i], to[i]);
  pfree(from);
  pfree(to);
  for (int i = 0; i < crossings.count; i++)
    period_list_add(&list, crossings.p[i][0], crossings.p[i][1]);
  if (crossings.p)
    pfree(crossings.p);
  period_list_merge(&list);
  *count = list.count;
  return (int64 *) list.p;
}

/**
 * @ingroup meos_geo_base_transf
 * @brief Reverse vertex order of a geometry
 * @param[in] gs Geometry/geography
 * @note PostGIS function: @p LWGEOM_reverse(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_reverse()
 */
GSERIALIZED *
geo_reverse(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  /* The geometry read from a serialization shares its coordinates, which
   * lwgeom_reverse_in_place rewrites, so it is read from a copy, as in
   * #geo_transform */
  GSERIALIZED *gs1 = geo_copy(gs);
  LWGEOM *geom = lwgeom_from_gserialized(gs1);
  if (! geom)
  {
    pfree(gs1);
    return NULL;
  }
  lwgeom_reverse_in_place(geom);
  GSERIALIZED *result = geo_serialize(geom);
  lwgeom_free(geom);
  pfree(gs1);
  return result;
}

/**
 * @brief Return true if a geography holds a non-empty line or polygon, the
 * values whose densification on the sphere reads the maximum segment length
 * @details The value is walked as #lwgeom_segmentize_sphere walks it, which
 * clones an empty value, a point and a multipoint without reading the length
 */
static bool
lwgeom_has_sphere_segment(const LWGEOM *geom)
{
  if (lwgeom_is_empty(geom))
    return false;
  if (geom->type == LINETYPE || geom->type == POLYGONTYPE)
    return true;
  if (geom->type == MULTILINETYPE || geom->type == MULTIPOLYGONTYPE ||
      geom->type == COLLECTIONTYPE)
  {
    const LWCOLLECTION *col = lwgeom_as_lwcollection(geom);
    for (uint32_t i = 0; i < col->ngeoms; i++)
      if (lwgeom_has_sphere_segment(col->geoms[i]))
        return true;
  }
  return false;
}

/**
 * @ingroup meos_geo_base_transf
 * @brief Return a geometry or a geography densified so that no segment is
 * longer than a distance
 * @details A geometry is densified in the plane, the distance in the units of
 * its spatial reference system, and a geography on the sphere, the distance
 * in meters, chosen by the geodetic flag as #geo_length chooses. A point, a
 * multipoint and an empty value are returned unchanged, and so are a
 * triangle, a TIN and a polyhedral surface of a geometry. A geometry whose
 * densification needs more than @p INT32_MAX segments in an edge returns
 * @p NULL with a notice, as the PostGIS function does
 * @param[in] gs Geometry/geography
 * @param[in] max_seg_length Maximum length of a segment
 * @errval NULL
 * @note PostGIS functions: @p LWGEOM_segmentize2d(PG_FUNCTION_ARGS) and
 * @p geography_segmentize(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_segmentize()
 */
GSERIALIZED *
geo_segmentize(const GSERIALIZED *gs, double max_seg_length)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_finite(max_seg_length))
    return NULL;

  uint32_t type = gserialized_get_type(gs);
  if (FLAGS_GET_GEODETIC(gs->gflags))
  {
    if (type == POINTTYPE || type == MULTIPOINTTYPE || gserialized_is_empty(gs))
      return geo_copy(gs);
    LWGEOM *geom = lwgeom_from_gserialized(gs);
    if (! geom)
      return NULL;
    /* The densification on the sphere refuses a length that is not positive
     * where it reads one; it is refused here, before liblwgeom builds a line
     * over the point array it does not return */
    if (max_seg_length <= 0.0 && lwgeom_has_sphere_segment(geom))
    {
      lwgeom_free(geom);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "geo_segmentize: maximum segment length must be positive");
      return NULL;
    }
    LWGEOM *res = lwgeom_segmentize_sphere(geom, max_seg_length / WGS84_RADIUS);
    lwgeom_free(geom);
    /* The boxes are computed again after the geodetic flag is set */
    lwgeom_set_geodetic(res, true);
    lwgeom_drop_bbox(res);
    GSERIALIZED *result = geog_serialize(res);
    lwgeom_free(res);
    return result;
  }

  if (type == POINTTYPE || type == MULTIPOINTTYPE || type == TRIANGLETYPE ||
      type == TINTYPE || type == POLYHEDRALSURFACETYPE)
    return geo_copy(gs);
  if (max_seg_length <= 0.0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "geo_segmentize: maximum segment length must be positive");
    return NULL;
  }
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  if (lwgeom_is_empty(geom))
  {
    lwgeom_free(geom);
    return geo_copy(gs);
  }
  LWGEOM *res = lwgeom_segmentize2d(geom, max_seg_length);
  if (! res)
  {
    lwgeom_free(geom);
    return NULL;
  }
  /* The box of the input, if any, is the box of its densification */
  if (geom->bbox)
    res->bbox = gbox_copy(geom->bbox);
  GSERIALIZED *result = geom_serialize(res);
  lwgeom_free(geom);
  lwgeom_free(res);
  return result;
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return in the last argument the azimuth of a segment defined by two
 * points
 * @param[in] gs1,gs2 Geometries
 * @param[out] result Result
 * @return Return false on exception (same point)
 * @csqlfn #Geom_azimuth()
 */
bool
geom_azimuth(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double *result)
{
  /* Ensure the validity of the arguments */
  /* The Z dimension is not verified: the azimuth is computed from the 2D
   * coordinates of the points, as PostGIS does */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_null(result) ||
      ! ensure_point_type(gs1) || ! ensure_point_type(gs2) ||
      gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return false;

  POINT2D p1, p2;

  /* Extract first point */
  LWPOINT *point = (LWPOINT *) lwgeom_from_gserialized(gs1);
  if (! point)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR, "Error extracting point");
    return false;
  }
  int32_t srid = point->srid;
  if (!getPoint2d_p(point->point, 0, &p1))
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR, "Error extracting point");
    return false;
  }
  lwpoint_free(point);

  /* Extract second point */
  point = lwgeom_as_lwpoint(lwgeom_from_gserialized(gs2));
  if (! point)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR, "Error extracting point");
    return false;
  }
  if (point->srid != srid)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Operation on mixed SRID geometries");
    return false;
  }
  if (! getPoint2d_p(point->point, 0, &p2))
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR, "Error extracting point");
    return false;
  }
  lwpoint_free(point);

  /* Standard return value for equality case */
  if ((p1.x == p2.x) && (p1.y == p2.y))
  {
    return false;
  }

  /* Compute azimuth */
  if (! azimuth_pt_pt(&p1, &p2, result))
    return false;

  return true;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Collect the array of geometries/geographies into a geo collection
 * @param[in] gsarr Array of geometries/geographies
 * @param[in] nelems Number of elements in the array
 * @note PostGIS function: @p LWGEOM_collect_garray(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_collect_garray()
 */
GSERIALIZED *
geo_collect_garray(GSERIALIZED **gsarr, int nelems)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gsarr, NULL);
  if (! ensure_positive(nelems))
    return NULL;

  uint32 outtype = 0;
  int count = 0;
  int32_t srid = SRID_UNKNOWN;
  GBOX *box = NULL;
  LWGEOM **lwgeoms = palloc(sizeof(LWGEOM *) * nelems);
  for (int i = 0; i < nelems; i++)
  {
    GSERIALIZED *geom = gsarr[i];
    uint32_t intype = gserialized_get_type(geom);
    lwgeoms[count] = lwgeom_from_gserialized(geom);
    /* A geometry the reader refuses, as one whose type word names no type,
     * or whose SRID is not the one of the first, refuses the collection */
    if (! lwgeoms[count] ||
        (count && ! ensure_same_srid(srid, gserialized_get_srid(geom))))
    {
      for (int j = 0; j <= count; j++)
        lwgeom_free(lwgeoms[j]);
      pfree(lwgeoms);
      if (box)
        pfree(box);
      return NULL;
    }
    if (! count)
    {
      /* Get first geometry SRID */
      srid = lwgeoms[count]->srid;

      /* COMPUTE_BBOX WHEN_SIMPLE */
      if (lwgeoms[count]->bbox)
        box = gbox_copy(lwgeoms[count]->bbox);
    }
    else
    {
      /* COMPUTE_BBOX WHEN_SIMPLE */
      if (box)
      {
        if (lwgeoms[count]->bbox)
          gbox_merge(lwgeoms[count]->bbox, box);
        else
        {
          pfree(box);
          box = NULL;
        }
      }
    }
    lwgeom_drop_srid(lwgeoms[count]);
    lwgeom_drop_bbox(lwgeoms[count]);

    /* Output type not initialized */
    if (! outtype)
      outtype = lwtype_get_collectiontype(intype);
    /* Input type not compatible with output */
    /* make output type a collection */
    else if (outtype != COLLECTIONTYPE &&
        lwtype_get_collectiontype(intype) != outtype)
      outtype = COLLECTIONTYPE;

    count++;
  }

  assert(outtype);
  /* MEOS: PostGIS function #lwcollection_construct does not set the GEODETIC
   * flag, which must be set BEFORE serialization since the bounding box of a
   * geodetic value is computed on the unit sphere and occupies 6 floats, while
   * the one of a planar value occupies 2 * ndims floats. The merged box above
   * is a planar one and is thus dropped for geodetic values so that a geodetic
   * box is recomputed at serialization */
  bool geodetic = FLAGS_GET_GEODETIC(gsarr[0]->gflags);
  if (geodetic && box)
  {
    pfree(box); box = NULL;
  }
  LWGEOM *outlwg = (LWGEOM *) lwcollection_construct(outtype, srid, box, count,
    lwgeoms);
  FLAGS_SET_GEODETIC(outlwg->flags, geodetic);
  GSERIALIZED *result = geo_serialize(outlwg);
  lwgeom_free(outlwg);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_spatial
 * @brief Return the one geometry of an array of a single element, and the
 * collection of the elements otherwise
 * @details The trajectories, the traversed areas and the conversions of an
 * array answer a single value as it is, where #geo_collect_garray collects it
 * into a collection of one element, as PostGIS @p ST_Collect does
 * @param[in] gsarr Array of geometries/geographies
 * @param[in] count Number of elements in the array
 */
GSERIALIZED *
geoarr_collect(GSERIALIZED **gsarr, int count)
{
  assert(gsarr); assert(count > 0);
  return count == 1 ? geo_copy(gsarr[0]) : geo_collect_garray(gsarr, count);
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return a line from an array of geometries/geographies
 * @details Array elements that are not points or linestrings are discarded
 * @param[in] gsarr Array of geometries/geographies
 * @param[in] count Number of elements in the array
 * @note PostGIS function: @p LWGEOM_makeline_garray(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_makeline_garray()
 */
GSERIALIZED *
geo_makeline_garray(GSERIALIZED **gsarr, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gsarr, NULL);
  if (! ensure_positive(count))
    return NULL;

  LWGEOM **geoms = palloc(sizeof(LWGEOM *) * count);
  int ngeoms = 0;
  int32_t srid = SRID_UNKNOWN;
  for (int i = 0; i < count; i++)
  {
    uint32_t geotype = gserialized_get_type(gsarr[i]);
    if (geotype != POINTTYPE && geotype != LINETYPE &&
        geotype != MULTIPOINTTYPE)
      continue;
    geoms[ngeoms++] = lwgeom_from_gserialized(gsarr[i]);
    if (! geoms[ngeoms - 1])
    {
      for (int j = 0; j < ngeoms - 1; j++)
        lwgeom_free(geoms[j]);
      pfree(geoms);
      return NULL;
    }
    /* Check SRID homogeneity */
    if (ngeoms == 1)
    {
      /* Get first geometry SRID */
      srid = geoms[ngeoms - 1]->srid;
      /* TODO: also get ZMflags */
    }
    else
    {
      if (! ensure_same_srid(srid, geoms[ngeoms - 1]->srid))
      {
        for (int j = 0; j < ngeoms; j++)
          lwgeom_free(geoms[j]);
        pfree(geoms);
        return NULL;
      }
    }
  }

  /* Return null on 0-points input array */
  if (ngeoms == 0)
  {
    meos_error(NOTICE, MEOS_ERR_INVALID_ARG_VALUE,
      "No points or linestrings in input array");
    pfree(geoms);
    return NULL;
  }
  LWGEOM *outlwg = (LWGEOM *) lwline_from_lwgeom_array(srid, ngeoms, geoms);
  /* MEOS: PostGIS function #lwline_from_lwgeom_array only propagates the Z and
   * M flags. The GEODETIC flag must be set BEFORE serialization, since the
   * bounding box of a geodetic value is computed on the unit sphere and
   * occupies 6 floats, while the one of a planar value occupies 2 * ndims
   * floats. Setting the flag on the serialized value would thus shift the
   * offset at which the geometry data is read */
  FLAGS_SET_GEODETIC(outlwg->flags, FLAGS_GET_GEODETIC(geoms[0]->flags));
  GSERIALIZED *result = geo_serialize(outlwg);
  /* Clean up and return */
  for (int i = 0; i < ngeoms; i++)
    lwgeom_free(geoms[i]);
  pfree(geoms); lwgeom_free(outlwg);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return a MultiPoint containing all the coordinates of a geometry
 * @param[in] gs Geometry/geography
 * @note PostGIS function: @p ST_Points(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_points()
 */
GSERIALIZED *
geo_points(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;
  LWMPOINT *res = lwmpoint_from_lwgeom(lwgeom);
  /* The points are built from the coordinates alone, so those of a geography
   * are flagged again */
  if (FLAGS_GET_GEODETIC(lwgeom->flags))
    lwgeom_set_geodetic(lwmpoint_as_lwgeom(res), true);
  GSERIALIZED *result = geo_serialize(lwmpoint_as_lwgeom(res));
  lwgeom_free(lwgeom); lwmpoint_free(res);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return a point array containing all the coordinates of a geometry
 * @param[in] gs Geometry/geography
 * @param[out] count Number of values in the resulting array
 * @note Derived from PostGIS function: @p ST_Points(PG_FUNCTION_ARGS)
 */
GSERIALIZED **
geo_pointarr(const GSERIALIZED *gs, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;
  LWMPOINT *res = lwmpoint_from_lwgeom(lwgeom);
  /* The points are flagged again as in #geo_points */
  if (FLAGS_GET_GEODETIC(lwgeom->flags))
    lwgeom_set_geodetic(lwmpoint_as_lwgeom(res), true);
  GSERIALIZED **result = palloc(sizeof(GSERIALIZED *) * res->ngeoms);
  for (uint32_t i = 0; i < res->ngeoms; i++)
    result[i] = geo_serialize((LWGEOM *) res->geoms[i]);
  *count = res->ngeoms;
  lwgeom_free(lwgeom);
  lwmpoint_free(res);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the number of points of a geometry
 * @param[in] gs Geometry/geography
 * @note PostGIS function: @p ST_NPoints(PG_FUNCTION_ARGS)
 * @errval -1
 * @csqlfn #Geo_num_points()
 */
int
geo_num_points(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1);

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return -1;
  int npoints = lwgeom_count_vertices(lwgeom);
  lwgeom_free(lwgeom);
  return(npoints);
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the number of composing geometries of a geometry
 * @param[in] gs Geometry/geography
 * @note PostGIS function: @p LWGEOM_numgeometries_collection(PG_FUNCTION_ARGS)
 * @errval -1
 * @csqlfn #Geo_num_geometries()
 */
int
geo_num_geometries(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1);

  int result = 0;
  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return -1;
  if (lwgeom_is_empty(lwgeom))
    result = 0;
  else if (lwgeom_is_unitary(lwgeom))
    result = 1;
  else
  {
    const LWCOLLECTION *col = lwgeom_as_lwcollection(lwgeom);
    result = col->ngeoms;
  }
  lwgeom_free(lwgeom);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return a copy of the n-th composing geometry of a geometry
 * @param[in] gs Geometry/geography
 * @param[in] n Number (1-based)
 * @note PostGIS function: @p LWGEOM_geometryn_collection(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_geometry_n()
 */
GSERIALIZED *
geo_geometry_n(const GSERIALIZED *gs, int n)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;

  /* Empty returns NULL */
  if (lwgeom_is_empty(lwgeom))
  {
    lwgeom_free(lwgeom);
    return NULL;
  }
  /* Unitary geometries just reflect back */
  if (lwgeom_is_unitary(lwgeom))
  {
    lwgeom_free(lwgeom);
    if (n == 1)
      return geo_copy(gs);
    else
      return NULL;
  }

  LWCOLLECTION *coll = lwgeom_as_lwcollection(lwgeom);
  if (! coll)
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Unable to handle type %d in ST_GeometryN", lwgeom->type);

  /* Handle out-of-range index value */
  n -= 1;
  if (n < 0 || n >= (int32) coll->ngeoms)
    return NULL;

  LWGEOM *subgeom = coll->geoms[n];
  subgeom->srid = coll->srid;

  /* COMPUTE_BBOX==TAINTING */
  if (coll->bbox)
    lwgeom_add_bbox(subgeom);

  GSERIALIZED *result = geo_serialize(subgeom);
  lwgeom_free(lwgeom);
  return result;
}

/*****************************************************************************
 * Functions adapted from lwgeom_geos.c
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_base_spatial
 * @brief Return the centroid of a geometry
 * @details The answer carries the ordinates of its input: the centroid is a
 * mean, and a mean is taken in every dimension the geometry states. PostGIS
 * answers a bare point in the plane, since the GEOS centroid it delegates to
 * has no ordinates to give back.
 * @note PostGIS function: @p centroid(PG_FUNCTION_ARGS).
 */
GSERIALIZED *
geom_centroid(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_geodetic_geo(gs))
    return NULL;

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;
  LWGEOM *lwresult = meos_centroid(lwgeom);
  lwgeom_free(lwgeom);
  if (! lwresult)
    return NULL;
  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwresult);
  return result;
}

/**
 * @brief Return true if a geometry is a point
 */
static char
gserialized_is_point(const GSERIALIZED* gs)
{
  assert(gs);
  int type = gserialized_get_type(gs);
  return (type == POINTTYPE || type == MULTIPOINTTYPE);
}

/**
 * @brief Return true if a geometry is a polygon
 */
static char
gserialized_is_poly(const GSERIALIZED* gs)
{
  assert(gs);
  int type = gserialized_get_type(gs);
  return (type == POLYGONTYPE || type == MULTIPOLYGONTYPE);
}

/**
 * @brief Return the location of a point relative to a ring, as the interval
 * tree of PostGIS locates it
 * @details The tree tests each segment of nonzero length and finite
 * coordinates whose range of y covers the one of the point, a segment
 * outside that range contributing neither a boundary nor a winding; the
 * segments are tested here in turn, which a single location does not pay for
 * building the tree for. The side of the point is read exactly
 * (#pip_segment_wind), so the location is the exact one at every scale
 */
static IntervalTreeResult
pip_point_in_ring(const POINTARRAY *pa, const POINT2D *pt)
{
  int winding_number = 0;
  for (uint32_t i = 0; i < pa->npoints - 1; i++)
  {
    const POINT2D *seg1 = getPoint2d_cp(pa, i);
    const POINT2D *seg2 = getPoint2d_cp(pa, i + 1);
    /* A segment of zero length or of a nonfinite coordinate is not indexed */
    if ((seg1->x == seg2->x && seg1->y == seg2->y) ||
        ! (isfinite(seg1->x) && isfinite(seg1->y) && isfinite(seg2->x) &&
           isfinite(seg2->y)))
      continue;
    if (! FP_CONTAINS_INCL(FP_MIN(seg1->y, seg2->y), pt->y,
          FP_MAX(seg1->y, seg2->y)))
      continue;
    if (pip_segment_wind(seg1, seg2, pt, &winding_number))
      return ITREE_BOUNDARY;
  }
  return (winding_number == 0) ? ITREE_OUTSIDE : ITREE_INSIDE;
}

/**
 * @brief Return in the last argument the location of a point relative to the
 * (multi)polygon, read on its serialized form, as the PostGIS function
 * @p itree_point_in_multipolygon locates it
 * @param[in] gpoly (Multi)polygon
 * @param[in] pt Point
 * @param[out] result Location
 * @param[in,out] shared True where the point is on the boundary of several
 * polygons and inside none, as #pip_point_in_tree sets it
 * @return False where a ring has fewer than 4 points, which the interval tree
 * leaves out
 */
static bool
pip_point_in_mpoly(const GSERIALIZED *gpoly, const POINT2D *pt,
  IntervalTreeResult *result, bool *shared)
{
  lwflags_t flags = gserialized_get_lwflags(gpoly);
  FLAGS_SET_BBOX(flags, 0);
  FLAGS_SET_READONLY(flags, 1);
  size_t ptsize = (size_t) FLAGS_NDIMS(flags) * sizeof(double);
  /* The geometry starts at the type word preceding the number of points */
  const uint8_t *p = gs_geometry_ptr(gpoly);
  uint32_t type, npolys;
  memcpy(&type, p, 4);
  if (type == POLYGONTYPE)
    npolys = 1;
  else
  {
    memcpy(&npolys, p + 4, 4);
    p += 8;
  }
  /* The interval tree is built on every ring before any is tested */
  const uint8_t *q = p;
  for (uint32_t k = 0; k < npolys; k++)
  {
    uint32_t nrings;
    memcpy(&nrings, q + 4, 4);
    size_t npoints = 0;
    for (uint32_t r = 0; r < nrings; r++)
    {
      uint32_t n = gs_poly_ring_npoints(q, r);
      if (n < 4)
        return false;
      npoints += n;
    }
    q = gs_poly_coords(q, nrings) + npoints * ptsize;
  }

  POINTARRAY pa;
  pa.flags = flags;
  uint32_t nbound = 0;
  bool bound = false;
  for (uint32_t k = 0; k < npolys; k++)
  {
    uint32_t nrings;
    memcpy(&nrings, p + 4, 4);
    const uint8_t *pts = gs_poly_coords(p, nrings);
    /* An empty polygon contains nothing */
    bool done = false;
    for (uint32_t r = 0; r < nrings; r++)
    {
      uint32_t n = gs_poly_ring_npoints(p, r);
      if (! done)
      {
        gs_ptarray_view(&pa, pts, n, flags);
        IntervalTreeResult loc = pip_point_in_ring(&pa, pt);
        /* On a ring, the point is on the boundary of this polygon, and may be
         * inside another */
        if (loc == ITREE_BOUNDARY)
        {
          bound = done = true;
          if (npolys > 1 && (r > 0 || ! ring_encloses_no_area(&pa)))
            nbound++;
        }
        else if (r == 0)
        {
          /* Outside the exterior ring, the holes are not read */
          if (loc == ITREE_OUTSIDE)
            done = true;
        }
        /* Inside a hole, the point is outside this polygon */
        else if (loc == ITREE_INSIDE)
          done = true;
      }
      pts += n * ptsize;
    }
    /* Inside the exterior ring and outside every hole */
    if (nrings > 0 && ! done)
    {
      *result = ITREE_INSIDE;
      return true;
    }
    p = pts;
  }
  if (nbound > 1)
    *shared = true;
  *result = bound ? ITREE_BOUNDARY : ITREE_OUTSIDE;
  return true;
}

/**
 * @brief Return -1, 0, or 1 depending on whether a (multi)point is completely
 * outside, on the boundary, or completely inside a (multi)polygon
 * @details The function selects the polygon and the point out of the pair
 * whatever order they arrive in, and always answers in the direction of the
 * polygon: whether the polygon intersects, contains, or covers the point. That
 * is the relationship asked for @p INTERSECTS, which is symmetric, in either
 * order. For @p CONTAINS and @p COVERS the caller must place the polygon
 * first, since the reverse direction is a different question. A point on the
 * boundary of several polygons and inside none is in the interior of their
 * union or on its boundary, which the interiors of the two geometries tell,
 * the polygons holding every point asked for
 * @note This function is based PostGIS function @p pip_short_circuit bypassing
 * the cache
 */
bool
meos_point_in_polygon(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  spatialRel rel)
{
  assert(gs1); assert(gs2);
  assert(rel == INTERSECTS || rel == CONTAINS || rel == COVERS ||
    rel == TOUCHES);
  const GSERIALIZED *gpoly = gserialized_is_poly(gs1) ? gs1 : gs2;
  const GSERIALIZED *gpoint = gserialized_is_point(gs1) ? gs1 : gs2;
  const char *patt = (rel == CONTAINS) ? "T********" : "F********";
  bool shared = false;
  /* A single point is located on the serialized polygon, read in place */
  if (gserialized_get_type(gpoint) == POINTTYPE)
  {
    IntervalTreeResult loc = ITREE_OUTSIDE;
    const POINT2D *pt = GSERIALIZED_POINT2D_P(gpoint);
    /* An empty or a nonfinite point is within nothing */
    bool located = gserialized_is_empty(gpoint) ||
      ! (isfinite(pt->x) && isfinite(pt->y)) ||
      pip_point_in_mpoly(gpoly, pt, &loc, &shared);
    if (located)
    {
      if (rel == INTERSECTS || rel == COVERS)
        return loc != ITREE_OUTSIDE;
      if (shared)
        return geom_relate_pattern(gpoly, gpoint, patt);
      if (rel == CONTAINS)
        return loc == ITREE_INSIDE;
      return loc == ITREE_BOUNDARY;
    }
  }
  LWGEOM *poly = lwgeom_from_gserialized(gpoly);
  if (! poly)
    return false;
  LWGEOM *point = lwgeom_from_gserialized(gpoint);
  if (! point)
  {
    lwgeom_free(poly);
    return false;
  }
  IntervalTree *itree = itree_from_lwgeom(poly);
  bool result;
  if (rel == INTERSECTS)
    result = itree_pip_intersects(itree, point);
  else if (rel == CONTAINS)
    result = itree_pip_contains(itree, point, &shared);
  else if (rel == COVERS)
    result = itree_pip_covers(itree, point);
  else /* rel == TOUCHES */
    result = itree_pip_touches(itree, point, &shared);
  itree_free(itree);
  lwgeom_free(point);
  lwgeom_free(poly);
  /* A point inside a polygon settles both */
  if (shared && result == (rel == TOUCHES))
    return geom_relate_pattern(gpoly, gpoint, patt);
  return result;
}

/**
 * @brief Return the type that keeps a pair of geometries from the native engine
 * @details The native engine answers every type #geom_meos_coverage() answers 1
 * for, which is every type the edge decomposition reaches, and a type it
 * declines is answered by nobody.
 * @param[in] geom1,geom2 Geometries the operation is asked about
 */
static uint8_t
geo_unsupported_type(const LWGEOM *geom1, const LWGEOM *geom2)
{
  return geom_meos_coverage(geom1) == 1 ? geom2->type : geom1->type;
}

/**
 * @brief Report that an operation has no answer for a geometry type
 * @param[in] what Noun naming the operation
 * @param[in] type Type the operation has no answer for
 */
static void
geo_error_unsupported_type(const char *what, uint8_t type)
{
  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "The %s of a geometry of type %s is not supported", what,
    lwtype_name(type));
  return;
}

/**
 * @brief Read a geometry into a context of its own, which no entry holds
 * @param[in] gs Serialized geometry
 * @param[out] ctx Its context, NULL where the engine does not cover it
 * @param[out] made The geometry read for it, which the caller releases
 */
static void
relate_ctx_twin(const GSERIALIZED *gs, void **ctx, LWGEOM **made)
{
  *made = lwgeom_from_gserialized(gs);
  *ctx = *made ? relate_ctx_make(*made) : NULL;
  return;
}

/**
 * @brief Borrow the edges of both operands of a relationship
 * @details The cache is asked on the serialized value, so a hit answers
 * without reading anything out of a geometry. Two callers share this because
 * they share the rule below.
 * TWO OPERANDS ARE NEVER THE SAME CONTEXT: where both sides hold the same
 * value the cache answers both with one entry, and the nested calls tell the
 * operands apart by the identity of the geometry they carry
 * (#relate_borrow_edges matches `ops->op[i].geom == geom`), so one entry
 * standing for both makes a pair read as a geometry against itself.
 * One entry answering both is also where the cache has found the two values
 * byte for byte equal (#relate_ctx_same), which a caller answering from that
 * alone asks for through @p same instead of a second context.
 * @param[in] gs1,gs2 The two geometries
 * @param[out] ctx1,ctx2 Their contexts, NULL where the engine covers neither
 * @param[out] ent1,ent2 Entries holding them, NULL where none does
 * @param[out] made1,made2 Geometries read for this call, which it releases
 * @param[out] same Where not NULL, set to true if the two values are one
 * entry, in which case @p ctx2 and @p ent2 are NULL; where NULL, the second
 * geometry is read into a context of its own
 */
static void
relate_ctx_borrow_pair(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  void **ctx1, void **ctx2, void **ent1, void **ent2, LWGEOM **made1,
  LWGEOM **made2, bool *same)
{
  *made1 = *made2 = NULL;
  if (same)
    *same = false;
  *ctx1 = relate_ctx_borrow(gs1, ent1, made1);
  *ctx2 = relate_ctx_borrow(gs2, ent2, made2);
  if (*ctx1 && *ctx1 == *ctx2)
  {
    relate_ctx_return(*ctx2, *ent2);
    *ent2 = NULL;
    if (same)
    {
      *same = true;
      *ctx2 = NULL;
      return;
    }
    relate_ctx_twin(gs2, ctx2, made2);
  }
  return;
}

/**
 * @brief Return true unless a serialized geometry is of a type that carries no
 * arc, read on its type alone
 * @details The types carrying no arc are those #lwgeom_has_arc answers false
 * for without reading a member; a collection may hold an arc, so it is not
 * one of them
 */
bool
gserialized_may_have_arc(const GSERIALIZED *gs)
{
  switch (gserialized_get_type(gs))
  {
    case POINTTYPE:
    case LINETYPE:
    case POLYGONTYPE:
    case TRIANGLETYPE:
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case POLYHEDRALSURFACETYPE:
    case TINTYPE:
      return false;
    default:
      return true;
  }
}

/**
 * @brief Set the box of a serialized geometry, one that holds every point of
 * it, and return false where it has none
 * @details The box stored with a geometry is the one the writer of the value
 * computed, and a PostGIS host boxes an arc on its circumcentre in doubles
 * (#lw_arc_calculate_gbox_cartesian_2d of PostGIS), which reads an arc whose
 * cross product lies below 1e-8 as its chord and misses the top of a flat
 * arc by the rounding of a centre far away: the arc through (0 0), (1 1e-9),
 * (2 0) is stored with the box of its chord, below y = 0. The stored box is
 * read for a geometry of a type that carries no arc
 * (#gserialized_may_have_arc), whose box its vertices bound exactly, and the
 * box of any other is computed from its arcs, as #geo_set_stbox computes it
 * @param[in] gs Serialized geometry
 * @param[out] box Box
 */
bool
gserialized_hold_gbox(const GSERIALIZED *gs, GBOX *box)
{
  if (! gserialized_may_have_arc(gs))
    return gserialized_get_gbox_p(gs, box) == LW_SUCCESS;
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return false;
  bool result = ! lwgeom_is_empty(geom) &&
    lwgeom_calculate_gbox(geom, box) == LW_SUCCESS;
  lwgeom_free(geom);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries satisfy a given spatial relationship,
 * where the function called depend on the third argument
 * @param[in] gs1,gs2 Geometries
 * @param[in] rel Spatial relationship
 * @note PostGIS functions: @p ST_Intersects(PG_FUNCTION_ARGS),
 * @p contains(PG_FUNCTION_ARGS), @p touches(PG_FUNCTION_ARGS)
 */
bool
geom_spatialrel(const GSERIALIZED *gs1, const GSERIALIZED *gs2, spatialRel rel)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return false;

  /* Two values each carrying the box it was serialized with, rounded outward
   * to float, stand apart where those boxes do, and none of the four
   * relationships holds between geometries that share no point. The boxes
   * are read in place, as GEOS reads the envelope a geometry keeps
   * (`RelateNG::hasRequiredEnvelopeInteraction`); a value carries a box only
   * where it is not empty, and a geodetic one carries a geocentric box,
   * which the test below reads instead. The box a host stored for an arc may
   * miss part of it (#gserialized_hold_gbox), so a value that may carry one
   * is boxed by the test below too */
  const float *f1 = gserialized_is_geodetic(gs1) ||
    gserialized_may_have_arc(gs1) ? NULL :
    gserialized_get_float_box_p(gs1, NULL);
  const float *f2 = f1 && ! gserialized_may_have_arc(gs2) ?
    gserialized_get_float_box_p(gs2, NULL) : NULL;
  if (f1 && f2 && (f1[0] > f2[1] || f2[0] > f1[1] || f1[2] > f2[3] ||
      f2[2] > f1[3]))
    return false;

  /* A.Intersects(Empty) == FALSE */
  if ( gserialized_is_empty(gs1) || gserialized_is_empty(gs2) )
    return false;

  /*
   * short-circuit 1: if gs2 bounding box does not overlap
   * gs1 bounding box we can return FALSE.
   */
  GBOX box1, box2;
  memset(&box1, 0, sizeof(GBOX));
  memset(&box2, 0, sizeof(GBOX));
  if (gserialized_hold_gbox(gs1, &box1) && gserialized_hold_gbox(gs2, &box2))
  {
    if (gbox_overlaps_2d(&box1, &box2) == LW_FALSE)
      return false;
    /* A geometry contains or covers another only where its extent covers the
     * other's, which is how GEOS decides these two before reading an edge
     * (RelateNG, requireCovers) and how PostGIS short-circuits ST_Contains.
     * A box read from the serialized value is rounded outward to float and a
     * box peeked from a point is not, so both are rounded the same way first:
     * rounding keeps the order of the bounds, so a cover of the exact extents
     * is a cover of the rounded ones and no true answer is lost. The box of
     * the first geometry only has to hold its extent, which any box does; the
     * box of the second has to be its extent, which it is where its vertices
     * are the whole of it, and is not for an arc, whose box reaches past it
     * by a margin (#lw_arc_calculate_gbox_cartesian_2d), so the test is not
     * taken where the second geometry may carry one */
    if ((rel == CONTAINS || rel == COVERS) && ! gserialized_may_have_arc(gs2))
    {
      gbox_float_round(&box1);
      gbox_float_round(&box2);
      if (gbox_contains_2d(&box1, &box2) == LW_FALSE)
        return false;
    }
  }

  /*
   * short-circuit 2: if the geoms are a (multi)point and a (multi)polygon,
   * call the meos_point_in_polygon function. That function answers in the
   * direction of the polygon, so it settles INTERSECTS, which is symmetric,
   * with the pair in either order, and CONTAINS and COVERS only when the
   * polygon is the first argument. A (multi)point asked to contain or cover a
   * (multi)polygon is a different question and keeps the general path below.
   */
  bool poly_point = gserialized_is_poly(gs1) && gserialized_is_point(gs2);
  if ((rel == INTERSECTS && (poly_point ||
        (gserialized_is_point(gs1) && gserialized_is_poly(gs2)))) ||
      ((rel == CONTAINS || rel == COVERS) && poly_point))
    return meos_point_in_polygon(gs1, gs2, rel);

  /*
   * short-circuit 3: TOUCHES between a (multi)polygon and a (multi)point is
   * decided by the same point-in-polygon test, since the points touch exactly
   * when at least one lies on the boundary and none inside. Touching is
   * symmetric, so either order is accepted.
   */
  if (rel == TOUCHES && (poly_point ||
      (gserialized_is_point(gs1) && gserialized_is_poly(gs2))))
    return meos_point_in_polygon(gs1, gs2, TOUCHES);

  /* The relationship is read from the edges of the two geometries, so a
   * circular arc is met on its own circle rather than on the chords a
   * linearization would put in its place */
  assert(rel == INTERSECTS || rel == CONTAINS || rel == TOUCHES ||
    rel == COVERS);
  /* A geometry asked about many times is read as edges ONCE: the cache is
   * asked on the serialized value first, so a hit answers without reading
   * anything out of either operand. The geometries below exist only where a
   * reading was genuinely needed, and only those are released. */
  void *ent1, *ent2, *ctx1, *ctx2;
  LWGEOM *made1, *made2;
  bool same;
  relate_ctx_borrow_pair(gs1, gs2, &ctx1, &ctx2, &ent1, &ent2, &made1, &made2,
    &same);
  if (same)
  {
    /* The two values are one, which the cache found comparing them byte for
     * byte. The interior of a non-empty geometry meets itself and no part of
     * the geometry lies in its own exterior, so it intersects, contains and
     * covers itself, and does not touch itself */
    relate_ctx_return(ctx1, ent1);
    if (made1) lwgeom_free(made1);
    return rel != TOUCHES;
  }
  bool result;
  bool answered = ctx1 && ctx2 &&
    meos_spatialrel_ctx(ctx1, ctx2, rel, &result);
  relate_ctx_return(ctx1, ent1);
  relate_ctx_return(ctx2, ent2);
  if (! answered)
  {
    /* The type report needs the geometries themselves, and this is the only
     * path that does, so a reading the cache spared is taken just here */
    LWGEOM *g1 = made1 ? made1 : lwgeom_from_gserialized(gs1);
    LWGEOM *g2 = made2 ? made2 : lwgeom_from_gserialized(gs2);
    if (! g1 || ! g2)
    {
      if (g1 && g1 != made1) lwgeom_free(g1);
      if (g2 && g2 != made2) lwgeom_free(g2);
      if (made1) lwgeom_free(made1);
      if (made2) lwgeom_free(made2);
      return false;
    }
    uint8_t badtype = geo_unsupported_type(g1, g2);
    if (g1 != made1) lwgeom_free(g1);
    if (g2 != made2) lwgeom_free(g2);
    if (made1) lwgeom_free(made1);
    if (made2) lwgeom_free(made2);
    geo_error_unsupported_type("spatial relationship", badtype);
    return false;
  }
  if (made1) lwgeom_free(made1);
  if (made2) lwgeom_free(made2);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries intersects
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS functions: @p ST_Intersects(PG_FUNCTION_ARGS)
 */
bool
geom_intersects2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  return geom_spatialrel(gs1, gs2, INTERSECTS);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries intersect
 * @details The intersection is tested in 3D when both geometries have Z and
 * in 2D otherwise, as #geo_intersects_fn selects it for the temporal
 * intersects at every instant; this is PostGIS @p ST_3DIntersects when both
 * have Z and @p ST_Intersects otherwise
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS functions: @p ST_Intersects(PG_FUNCTION_ARGS),
 * @p ST_3DIntersects(PG_FUNCTION_ARGS)
 */
bool
geom_intersects(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, false); VALIDATE_NOT_NULL(gs2, false);
  return FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags) ?
    geom_intersects3d(gs1, gs2) : geom_intersects2d(gs1, gs2);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries are disjoint
 * @details The relationship is tested in 3D when both geometries have Z and
 * in 2D otherwise, as #geo_disjoint_fn selects it for the temporal disjoint
 * at every instant
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p ST_Disjoint(PG_FUNCTION_ARGS)
 */
bool
geom_disjoint(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, false); VALIDATE_NOT_NULL(gs2, false);
  return FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags) ?
    ! geom_intersects3d(gs1, gs2) : geom_disjoint2d(gs1, gs2);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the first geometry contains the second one
 * @param[in] gs1,gs2 Geometries
 * @errval false
 * @note PostGIS functions: @p contains(PG_FUNCTION_ARGS)
 */
bool
geom_contains(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments: the containment family has no 3D
   * kernel, so a geometry with Z is refused, as its lifts refuse it */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1) ||
      ! ensure_has_not_Z_geo(gs1) || ! ensure_has_not_Z_geo(gs2))
    return false;
  return geom_spatialrel(gs1, gs2, CONTAINS);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the two geometries intersect on a border
 * @param[in] gs1,gs2 Geometries
 * @errval false
 * @note PostGIS function: @p touches(PG_FUNCTION_ARGS)
 */
bool
geom_touches(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments: the containment family has no 3D
   * kernel, so a geometry with Z is refused, as its lifts refuse it */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1) ||
      ! ensure_has_not_Z_geo(gs1) || ! ensure_has_not_Z_geo(gs2))
    return false;
  return geom_spatialrel(gs1, gs2, TOUCHES);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the first geometry covers the second one
 * @param[in] gs1,gs2 Geometries
 * @errval false
 * @note PostGIS function: @p ST_Covers(PG_FUNCTION_ARGS)
 */
bool
geom_covers(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments: the containment family has no 3D
   * kernel, so a geometry with Z is refused, as its lifts refuse it */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1) ||
      ! ensure_has_not_Z_geo(gs1) || ! ensure_has_not_Z_geo(gs2))
    return false;
  return geom_spatialrel(gs1, gs2, COVERS);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries are disjoint in 2D
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS function: @p ST_Disjoint(PG_FUNCTION_ARGS)
 */
bool
geom_disjoint2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  return ! geom_spatialrel(gs1, gs2, INTERSECTS);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return the DE-9IM intersection matrix of two geometries
 * @param[in] gs1,gs2 Geometries
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @details The matrix is the native one, so a circular arc is met on its own
 * circle rather than on the chords a linearization would put in its place.
 * @ref geom_relate_pattern() answers whether a pattern matches it, which is
 * the question a caller holding a pattern asks; this entry answers the matrix
 * itself, which is what a caller without one needs
 * @return A newly allocated string of nine characters
 * @errval NULL
 * @note PostGIS function: @p ST_Relate(geometry, geometry)
 */
char *
geom_relate(const GSERIALIZED *gs1, const GSERIALIZED *gs2, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return NULL;

  /* The matrix reads the edges a geometry has already been read as, exactly
   * as a predicate does: what is kept here is the reading, not a prepared
   * form that only a predicate could use */
  void *ent1, *ent2, *ctx1, *ctx2;
  LWGEOM *made1, *made2;
  bool same;
  relate_ctx_borrow_pair(gs1, gs2, &ctx1, &ctx2, &ent1, &ent2, &made1, &made2,
    &same);
  /* Two values the cache found equal byte for byte are one geometry, whose
   * matrix with itself its own dimensions state */
  char matrix[10];
  bool covered = same && meos_relate_self_ctx(ctx1, matrix);
  if (! covered)
  {
    if (same)
      relate_ctx_twin(gs2, &ctx2, &made2);
    covered = ctx1 && ctx2 && meos_relate_ctx(ctx1, ctx2, matrix);
  }
  relate_ctx_return(ctx1, ent1);
  relate_ctx_return(ctx2, ent2);
  if (made1) lwgeom_free(made1);
  if (made2) lwgeom_free(made2);
  if (! covered)
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The intersection matrix of the geometries is not supported");
    return NULL;
  }
  char *result = palloc(10);
  strcpy(result, matrix);
  return cstring_size(result, size_out);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geometries satisfy a spatial relationship given
 * by a pattern
 * @param[in] gs1,gs2 Geometries
 * @param[in] p Pattern
 * @details The pattern is matched against the native DE-9IM intersection
 * matrix, so a circular arc is met on its own circle rather than on the chords
 * a linearization would put in its place, and an empty operand meets nothing.
 * The pattern is nine symbols among `T`, `F`, `*`, `0`, `1` and `2`, read in
 * any case as PostGIS reads it; any other length or symbol is refused, as
 * GEOS refuses it. The pattern of the caller is left as it is
 * @note PostGIS function: @p relate_pattern(PG_FUNCTION_ARGS)
 */
bool
geom_relate_pattern(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  const char *p)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(p, false);
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return false;
  if (strlen(p) != 9 || strspn(p, "TtFf*012") != 9)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Invalid DE-9IM pattern \"%s\": nine symbols among T, F, *, 0, 1 and 2 "
      "are expected", p);
    return false;
  }

  /* The pattern alphabet is upper case */
  char patt[10];
  for (int i = 0; i < 10; i++)
    patt[i] = (p[i] == 't') ? 'T' : (p[i] == 'f') ? 'F' : p[i];

  /* A pattern is one of the entries PostGIS prepares its operands for, so it
   * reads the edges a geometry has already been read as rather than building
   * them again */
  void *ent1, *ent2, *ctx1, *ctx2;
  LWGEOM *made1, *made2;
  bool same;
  relate_ctx_borrow_pair(gs1, gs2, &ctx1, &ctx2, &ent1, &ent2, &made1, &made2,
    &same);
  /* Two values the cache found equal byte for byte are one geometry, whose
   * matrix with itself its own dimensions state */
  bool result;
  char matrix[10];
  bool covered = same && meos_relate_self_ctx(ctx1, matrix);
  if (covered)
    result = de9im_match(matrix, patt);
  else
  {
    if (same)
      relate_ctx_twin(gs2, &ctx2, &made2);
    covered = ctx1 && ctx2 &&
      meos_relate_pattern_ctx(ctx1, ctx2, patt, &result);
  }
  relate_ctx_return(ctx1, ent1);
  relate_ctx_return(ctx2, ent2);
  if (! covered)
  {
    LWGEOM *g1 = made1 ? made1 : lwgeom_from_gserialized(gs1);
    LWGEOM *g2 = made2 ? made2 : lwgeom_from_gserialized(gs2);
    if (! g1 || ! g2)
    {
      if (g1 && g1 != made1) lwgeom_free(g1);
      if (g2 && g2 != made2) lwgeom_free(g2);
      if (made1) lwgeom_free(made1);
      if (made2) lwgeom_free(made2);
      return false;
    }
    uint8_t badtype = geo_unsupported_type(g1, g2);
    if (g1 != made1) lwgeom_free(g1);
    if (g2 != made2) lwgeom_free(g2);
    if (made1) lwgeom_free(made1);
    if (made2) lwgeom_free(made2);
    geo_error_unsupported_type("relationship", badtype);
    return false;
  }
  if (made1) lwgeom_free(made1);
  if (made2) lwgeom_free(made2);
  return result;
}

/**
 * @brief Return @c true iff @p gs is a 2D POLYGON or MULTIPOLYGON
 * @internal Used by #geom_intersection2d to decide whether the region two
 * operands share is answered with the stretches they touch along outside it.
 * A geography and a geometry carrying Z are not, and answer false
 */
static bool
geo_is_planar_polygonal(const GSERIALIZED *gs)
{
  assert(gs);
  if (FLAGS_GET_Z(gs->gflags) || FLAGS_GET_GEODETIC(gs->gflags))
    return false;
  uint32_t t = gserialized_get_type(gs);
  return (t == POLYGONTYPE || t == MULTIPOLYGONTYPE);
}

extern int ptarray_isccw(const POINTARRAY *pa);

/**
 * @brief A boundary segment carrying the direction its own surface's interior
 * fixes, rather than the direction its ring happens to be written in
 */
typedef struct
{
  double x1, y1, x2, y2;
} WoundSeg;

/**
 * @brief Append a ring's segments, each already running the way the canonical
 * winding asks
 * @details The winding only has to be KNOWN, not imposed. Walking a ring
 * backwards when it runs the other way emits the segments a normalising
 * rewrite would, at one sign per ring rather than a rewrite of every vertex,
 * and without touching the caller's geometry. Canonical is an exterior ring
 * clockwise and a hole counter-clockwise, so a ring is walked backwards
 * exactly when #ptarray_isccw disagrees with its role
 * @param[in] pa Ring
 * @param[in] hole True when the ring bounds a hole
 * @param[in,out] segs,nsegs,maxsegs Accumulator
 */
static void
geo_ring_wound_segments(const POINTARRAY *pa, bool hole, WoundSeg **segs,
  int *nsegs, int *maxsegs)
{
  if (! pa || pa->npoints < 2)
    return;
  bool reverse = ((ptarray_isccw(pa) != 0) != hole);
  for (uint32_t i = 0; i + 1 < pa->npoints; i++)
  {
    const POINT2D *p = (const POINT2D *) getPoint_internal(pa, i);
    const POINT2D *q = (const POINT2D *) getPoint_internal(pa, i + 1);
    if (p->x == q->x && p->y == q->y)
      continue;
    if (*nsegs == *maxsegs)
    {
      *maxsegs *= 2;
      *segs = repalloc(*segs, sizeof(WoundSeg) * (size_t) *maxsegs);
    }
    WoundSeg *w = &(*segs)[(*nsegs)++];
    if (reverse)
    {
      w->x1 = q->x; w->y1 = q->y; w->x2 = p->x; w->y2 = p->y;
    }
    else
    {
      w->x1 = p->x; w->y1 = p->y; w->x2 = q->x; w->y2 = q->y;
    }
  }
}

/**
 * @brief Append every ring of an areal geometry, wound canonically
 */
static void
geo_wound_segments(const LWGEOM *lw, WoundSeg **segs, int *nsegs,
  int *maxsegs)
{
  if (! lw)
    return;
  if (lw->type == POLYGONTYPE)
  {
    const LWPOLY *poly = (const LWPOLY *) lw;
    for (uint32_t i = 0; i < poly->nrings; i++)
      geo_ring_wound_segments(poly->rings[i], i > 0, segs, nsegs, maxsegs);
    return;
  }
  if (lw->type == MULTIPOLYGONTYPE || lw->type == COLLECTIONTYPE)
  {
    const LWCOLLECTION *coll = (const LWCOLLECTION *) lw;
    for (uint32_t i = 0; i < coll->ngeoms; i++)
      geo_wound_segments(coll->geoms[i], segs, nsegs, maxsegs);
  }
}

/**
 * @brief Return the stretches two areal boundaries run along where the two
 * surfaces TOUCH, leaving out those along which they overlap
 * @details Where two boundaries coincide the interiors lie either on the same
 * side, and the surfaces overlap there so the stretch bounds the region they
 * share and the region already states it, or on opposite sides, and the
 * surfaces touch so the stretch is what they meet along. Which side an
 * interior lies on is the segment's direction once its ring carries the
 * canonical winding, so the two cases are told apart by the SIGN OF A DOT
 * PRODUCT: no point is constructed, the shared region is never consulted, and
 * neither operand's quantisation enters
 * @param[in] gs1,gs2 Geometries
 */
static GSERIALIZED *
geom_areal_touching_stretches(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  assert(gs1); assert(gs2);
  LWGEOM *lw1, *lw2;
  if (! geom_lwgeom_pair(gs1, gs2, &lw1, &lw2))
    return NULL;
  if (lwgeom_has_arc(lw1) || lwgeom_has_arc(lw2))
  {
    lwgeom_free(lw1); lwgeom_free(lw2);
    return NULL;
  }

  int n1 = 0, max1 = 256, n2 = 0, max2 = 256;
  WoundSeg *s1 = palloc(sizeof(WoundSeg) * (size_t) max1);
  WoundSeg *s2 = palloc(sizeof(WoundSeg) * (size_t) max2);
  geo_wound_segments(lw1, &s1, &n1, &max1);
  geo_wound_segments(lw2, &s2, &n2, &max2);
  int32_t srid = gserialized_get_srid(gs1);
  lwgeom_free(lw1); lwgeom_free(lw2);

  /* Index the second array only where the PRODUCT of the two asks for it,
   * since the product is what an index removes -- the rule and the constant
   * the relate engine already applies at #relate_area_area and its siblings.
   * Below it the tree costs more to build than the walk it saves */
  RTree *index = NULL;
  double tol2 = MEOS_GEOM_TOLERANCE;
  if ((int64) n1 * (int64) n2 >= RELATE_INDEX_MIN_PAIRS)
  {
    index = rtree_create_stbox();
    for (int j = 0; j < n2; j++)
    {
      const WoundSeg *b = &s2[j];
      double t = fmax(coordinate_tolerance(b->x1, b->x2),
        coordinate_tolerance(b->y1, b->y2));
      if (t > tol2)
        tol2 = t;
      STBox box;
      stbox_set(true, false, false, 0, fmin(b->x1, b->x2), fmax(b->x1, b->x2),
        fmin(b->y1, b->y2), fmax(b->y1, b->y2), 0, 0, NULL, &box);
      rtree_insert(index, &box, j);
    }
  }

  LWGEOM **lines = palloc(sizeof(LWGEOM *) * 64);
  int nlines = 0, maxlines = 64;
  MeosArray *candidates = index ? index_result_create() : NULL;
  for (int i = 0; i < n1; i++)
  {
    const WoundSeg *a = &s1[i];
    double arx = a->x2 - a->x1, ary = a->y2 - a->y1;
    double axmin = fmin(a->x1, a->x2), axmax = fmax(a->x1, a->x2);
    double aymin = fmin(a->y1, a->y2), aymax = fmax(a->y1, a->y2);

    /* An index query has to admit every segment the scan it replaces would,
     * and the on-segment test reads a tolerance that grows with the size of
     * the coordinates, so the query is padded by the widest one either side
     * asks for */
    int ncand = n2;
    if (index)
    {
      double pad = fmax(tol2, fmax(coordinate_tolerance(a->x1, a->x2),
        coordinate_tolerance(a->y1, a->y2)));
      STBox query;
      stbox_set(true, false, false, 0, axmin - pad, axmax + pad,
        aymin - pad, aymax + pad, 0, 0, NULL, &query);
      meos_array_reset(candidates);
      ncand = rtree_search_intl(index, INDEX_OVERLAPS, &query, candidates);
    }

    for (int c = 0; c < ncand; c++)
    {
      int j = index ? (int) INDEX_RESULT_ID_N(candidates, c) : c;
      const WoundSeg *b = &s2[j];
      /* The boxes decide all but a handful of pairs, and the kernel is what
       * the walk would otherwise spend its time in */
      if (fmax(b->x1, b->x2) < axmin || fmin(b->x1, b->x2) > axmax ||
          fmax(b->y1, b->y2) < aymin || fmin(b->y1, b->y2) > aymax)
        continue;
      IntersectResult r = linesegm_intersect(a->x1, a->y1, a->x2, a->y2,
        b->x1, b->y1, b->x2, b->y2);
      if (r.type != INTERSECT_OVERLAP)
        continue;
      /* The same direction puts the two interiors on the same side, so the
       * surfaces overlap along this stretch and the region already states it */
      double brx = b->x2 - b->x1, bry = b->y2 - b->y1;
      if (arx * brx + ary * bry > 0)
        continue;

      POINTARRAY *pa = ptarray_construct_empty(LW_FALSE, LW_FALSE, 2);
      POINT4D p0 = { a->x1 + arx * r.t0, a->y1 + ary * r.t0, 0.0, 0.0 };
      POINT4D p1 = { a->x1 + arx * r.t1, a->y1 + ary * r.t1, 0.0, 0.0 };
      ptarray_append_point(pa, &p0, LW_TRUE);
      ptarray_append_point(pa, &p1, LW_TRUE);
      if (nlines == maxlines)
      {
        maxlines *= 2;
        lines = repalloc(lines, sizeof(LWGEOM *) * (size_t) maxlines);
      }
      lines[nlines++] = lwline_as_lwgeom(lwline_construct(srid, NULL, pa));
    }
  }
  if (candidates)
    meos_array_destroy(candidates);
  if (index)
    rtree_free(index);
  pfree(s1); pfree(s2);

  GSERIALIZED *result = NULL;
  if (nlines > 0)
  {
    LWGEOM *out = lwcollection_as_lwgeom(lwcollection_construct(MULTILINETYPE,
      srid, NULL, (uint32_t) nlines, lines));
    result = geo_serialize(out);
    lwgeom_free(out);
  }
  else
    pfree(lines);
  return result;
}

/**
 * @brief Return true if a geometry is one built of parts, which the overlay
 * can answer a part at a time
 * @details Every one of these is an @p LWCOLLECTION under the type tag, so the
 * parts are read the same way whichever it is. A MULTIPOLYGON and the
 * GEOMETRYCOLLECTION holding the same members are two spellings of one point
 * set, and answering only one of them a part at a time is what would make the
 * two disagree
 */
static bool
geo_is_multi(const GSERIALIZED *gs)
{
  assert(gs);
  uint32_t type = gserialized_get_type(gs);
  return type == MULTIPOINTTYPE || type == MULTILINETYPE ||
    type == MULTIPOLYGONTYPE || type == MULTICURVETYPE ||
    type == MULTISURFACETYPE || type == COLLECTIONTYPE;
}

/**
 * @brief Return the parts of a multi-part geometry, or NULL where the geometry
 * is not one or holds nothing
 * @param[in] gs Geometry
 * @param[out] count Number of parts, -1 with the error set where the geometry
 * cannot be read
 */
static GSERIALIZED **
geo_collection_components(const GSERIALIZED *gs, int *count)
{
  assert(gs); assert(count);
  *count = 0;
  if (! geo_is_multi(gs))
    return NULL;
  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
  {
    *count = -1;
    return NULL;
  }
  const LWCOLLECTION *col = (const LWCOLLECTION *) lwgeom;
  if (col->ngeoms == 0)
  {
    lwgeom_free(lwgeom);
    return NULL;
  }
  GSERIALIZED **result = palloc(sizeof(GSERIALIZED *) * col->ngeoms);
  for (uint32_t i = 0; i < col->ngeoms; i++)
    result[i] = geo_serialize(col->geoms[i]);
  *count = (int) col->ngeoms;
  lwgeom_free(lwgeom);
  return result;
}

/**
 * @brief Free an array of geometries and the array itself
 */
static void
geo_free_array(GSERIALIZED **gsarr, int count)
{
  for (int i = 0; i < count; i++)
    if (gsarr[i])
      pfree(gsarr[i]);
  pfree(gsarr);
  return;
}

/**
 * @brief Return the union of the pieces an overlay leaves
 * @details An empty piece contributes nothing, exactly as the empty set
 * contributes nothing to a union, and no piece at all leaves the empty
 * geometry rather than an absent answer.
 * The union is the GENERAL one rather than #geom_array_mixed_union, which
 * answers only an array SPANNING the areal boundary and returns NULL for one
 * that stays on a single side -- an array of surfaces being exactly that
 * @param[in] parts,nparts The pieces, of which this takes ownership
 * @param[in] srid SRID the empty answer carries
 */
static GSERIALIZED *
geo_union_parts(GSERIALIZED **parts, int nparts, int32_t srid)
{
  GSERIALIZED *result;
  if (nparts == 0)
  {
    /* Serializing copies, so the geometry built to be serialized is this
     * function's to release, as in clip_empty_areal */
    LWGEOM *empty = lwcollection_as_lwgeom(lwcollection_construct_empty(
      COLLECTIONTYPE, srid, 0, 0));
    result = geo_serialize(empty);
    lwgeom_free(empty);
  }
  else if (nparts == 1)
    result = geo_copy(parts[0]);
  else
    result = geom_array_union(parts, nparts);
  geo_free_array(parts, nparts);
  return result;
}

/**
 * @brief Return an overlay of two geometries where one is a collection, or
 * NULL where that route does not apply
 * @details The overlay is answered from the overlays of the components of the
 * collection. A collection's topology is that of the UNION of its components
 * -- which is how #relate_extract_edges already reads one for the matrix --
 * and both overlay operations follow from that union rather than needing a
 * kernel of their own:
 * @code
 *   A n (c1 u ... u cn) = (A n c1) u ... u (A n cn)
 *   (c1 u ... u cn) \ B = (c1 \ B) u ... u (cn \ B)
 *   A \ (c1 u ... u cn) = ((A \ c1) \ c2) ... \ cn
 * @endcode
 * Every per-component call re-enters the routes above, so a component the
 * engine answers natively stays native and a nested collection is stripped one
 * level per call. Nothing here reads a coordinate: the composition is the set
 * identity, and the geometry is left to the kernels that already answer it.
 * A COMPONENT THE ENGINE CANNOT ANSWER RETURNS NULL, and a composition that
 * simply dropped it would answer a SMALLER set than the operands hold -- the
 * silent wrong answer this route must not produce. The composition is
 * abandoned in that case, leaving the caller to answer as it did before
 * @param[in] gs1,gs2 Geometries
 * @param[in] inter True for the intersection, false for the difference
 */
static GSERIALIZED *
geo_collection_overlay(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  bool inter)
{
  assert(gs1); assert(gs2);
  int ncomp;
  int32_t srid = gserialized_get_srid(gs1);

  if (! inter)
  {
    /* The difference takes its SUBJECT apart, so a collection there splits
     * first: what each component keeps is independent of the others */
    GSERIALIZED **comps = geo_collection_components(gs1, &ncomp);
    if (ncomp < 0)
      return NULL;
    if (comps)
    {
      GSERIALIZED **parts = palloc(sizeof(GSERIALIZED *) * ncomp);
      int nparts = 0;
      bool declined = false;
      for (int i = 0; i < ncomp && ! declined; i++)
      {
        GSERIALIZED *part = geom_difference2d(comps[i], gs2);
        if (! part)
          declined = true;
        else if (geo_is_empty(part))
          pfree(part);
        else
          parts[nparts++] = part;
      }
      geo_free_array(comps, ncomp);
      if (declined)
      {
        geo_free_array(parts, nparts);
        return NULL;
      }
      return geo_union_parts(parts, nparts, srid);
    }
    /* A collection CLIP is removed one component at a time */
    comps = geo_collection_components(gs2, &ncomp);
    if (! comps)
      return NULL;
    GSERIALIZED *result = geo_copy(gs1);
    for (int i = 0; i < ncomp && result; i++)
    {
      GSERIALIZED *next = geom_difference2d(result, comps[i]);
      pfree(result);
      result = next;
    }
    geo_free_array(comps, ncomp);
    return result;
  }

  /* The intersection is symmetric, so whichever operand is a collection
   * splits and the other is read whole against each component */
  const GSERIALIZED *other = gs1;
  GSERIALIZED **comps = geo_collection_components(gs2, &ncomp);
  if (! comps && ncomp == 0)
  {
    comps = geo_collection_components(gs1, &ncomp);
    other = gs2;
  }
  if (! comps)
    return NULL;
  GSERIALIZED **parts = palloc(sizeof(GSERIALIZED *) * ncomp);
  int nparts = 0;
  bool declined = false;
  for (int i = 0; i < ncomp && ! declined; i++)
  {
    GSERIALIZED *part = geom_intersection2d(other, comps[i]);
    if (! part)
      declined = true;
    else if (geo_is_empty(part))
      pfree(part);
    else
      parts[nparts++] = part;
  }
  geo_free_array(comps, ncomp);
  if (declined)
  {
    geo_free_array(parts, nparts);
    return NULL;
  }
  return geo_union_parts(parts, nparts, srid);
}

/**
 * @brief Return true if a geometry carries a Z or an M ordinate
 */
static bool
geo_has_ordinates(const GSERIALIZED *gs)
{
  return gserialized_has_z(gs) || gserialized_has_m(gs);
}

/**
 * @brief Return an overlay of two geometries of which one at least carries a Z
 * or an M ordinate
 * @details The overlay is computed on the PLANE, from the projections of the
 * two geometries, and the ordinates are then read back onto its answer by
 * #meos_lift_ordinates() from the geometries that carry them: an ordinate
 * survives exactly where those determine one uniquely. A geometry carrying
 * none determines none, so the answer keeps an ordinate only where every one
 * of its vertices lies on a geometry carrying it -- the part of a line of
 * elevations inside a flat surface keeps them, a region cut by a flat
 * surface's boundary does not. Two geometries carrying different ordinates
 * share none, and the answer is the planar figure
 * @param[in] gs1,gs2 Geometries
 * @param[in] overlay The planar overlay
 */
static LWGEOM *geo_arealess_parts_as_lines(const LWGEOM *geom);

static GSERIALIZED *geom_intersection2d_route(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2);
static GSERIALIZED *geom_difference2d_route(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2);

static GSERIALIZED *
geo_overlay_lifted(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  GSERIALIZED *(*overlay)(const GSERIALIZED *, const GSERIALIZED *))
{
  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return NULL;
  LWGEOM *plane1 = lwgeom_force_2d(geom1);
  LWGEOM *plane2 = lwgeom_force_2d(geom2);
  GSERIALIZED *gsplane1 = geo_serialize(plane1);
  GSERIALIZED *gsplane2 = geo_serialize(plane2);
  lwgeom_free(plane1); lwgeom_free(plane2);
  GSERIALIZED *flat = overlay(gsplane1, gsplane2);
  pfree(gsplane1); pfree(gsplane2);
  if (! flat)
  {
    lwgeom_free(geom1); lwgeom_free(geom2);
    return NULL;
  }

  /* The geometries the ordinates are read from are those carrying them, and
   * two of them are read together only where they carry the same ones */
  const LWGEOM *inputs[2];
  int ninputs = 0;
  if (geo_has_ordinates(gs1))
    inputs[ninputs++] = geom1;
  if (geo_has_ordinates(gs2) && (ninputs == 0 ||
      FLAGS_GET_ZM(geom2->flags) == FLAGS_GET_ZM(geom1->flags)))
    inputs[ninputs++] = geom2;
  else if (geo_has_ordinates(gs2))
    ninputs = 0;
  if (ninputs == 0)
  {
    lwgeom_free(geom1); lwgeom_free(geom2);
    return flat;
  }
  LWGEOM *lwflat = lwgeom_from_gserialized(flat);
  LWGEOM *lifted = meos_lift_ordinates(lwflat, inputs, ninputs);
  GSERIALIZED *result = geo_serialize(lifted);
  lwgeom_free(lwflat); lwgeom_free(lifted); pfree(flat);
  lwgeom_free(geom1); lwgeom_free(geom2);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the intersection of two geometries
 * @param[in] gs1,gs2 Geometries
 * @csqlfn #Geom_intersection()
 * @note PostGIS function: @p ST_Intersection(PG_FUNCTION_ARGS). With respect
 * to the original function we do not use the @p prec argument.
 *
 * Surfaces are answered by the native areal overlay, which computes the
 * vertices it builds from the doubles the operands hold, without rounding them
 * onto a grid; two polygons sharing a region and touching along a stretch
 * outside it are answered with both. A type combination the native routes do
 * not answer is refused.
 */
GSERIALIZED *
geom_intersection2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return NULL;

  /* The overlay is computed on the plane, and the ordinates the geometries
   * carry are read back onto its answer */
  if (geo_has_ordinates(gs1) || geo_has_ordinates(gs2))
    return geo_overlay_lifted(gs1, gs2, geom_intersection2d_route);

  return geom_intersection2d_route(gs1, gs2);
}

/**
 * @brief Return the intersection of two planar geometries
 * @param[in] gs1,gs2 Geometries
 */
static GSERIALIZED *
geom_intersection2d_route(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* The points of a point set that the other geometry covers ARE the
   * intersection, whatever the other geometry draws */
  if (geo_is_point_set(gs1))
    return geo_points_covered(gs1, gs2, true);
  if (geo_is_point_set(gs2))
    return geo_points_covered(gs2, gs1, true);

  /* The part of a line inside the other geometry, read from the segment
   * kernels, which answer an arc of that geometry exactly */
  if (geo_clip_subject(gs1) && geo_meos_coverage(gs2) == 1)
    return geo_clip_linear_geom(gs1, gs2, true);
  if (geo_clip_subject(gs2) && geo_meos_coverage(gs1) == 1)
    return geo_clip_linear_geom(gs2, gs1, true);

  /* A part enclosing NO area is not a region but its own boundary, so an
   * operand holding one is read with that part written as the linework its
   * rings trace, and the routes above answer it: what the two share of such a
   * part is a stretch of that linework, never a region */
  for (int i = 0; i < 2; i++)
  {
    const GSERIALIZED *subj = i ? gs2 : gs1;
    if (! geo_is_planar_areal(subj) || geo_is_empty(subj) ||
        geo_every_part_bounds_area(subj))
      continue;
    LWGEOM *operand = lwgeom_from_gserialized(subj);
    if (! operand)
      return NULL;
    LWGEOM *lines = geo_arealess_parts_as_lines(operand);
    lwgeom_free(operand);
    if (! lines)
      continue;
    GSERIALIZED *written = geo_serialize(lines);
    lwgeom_free(lines);
    GSERIALIZED *result = i ?
      geom_intersection2d_route(gs1, written) :
      geom_intersection2d_route(written, gs2);
    pfree(written);
    return result;
  }

  /* An areal pair the native overlay reads is answered on the circles its
   * operands carry, where the route below reads an arc as the chain of chords
   * a linearization puts in its place. It declines a pair whose boundaries run
   * along one another rather than crossing, and the route below answers that
   * one */
  if (geo_is_planar_areal(gs1) && geo_is_planar_areal(gs2))
  {
    LWGEOM *geom1, *geom2;
    if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
      return NULL;
    LWGEOM *lwresult = meos_areal_intersection(geom1, geom2);
    GSERIALIZED *result = lwresult ? geo_serialize(lwresult) : NULL;
    if (lwresult)
      lwgeom_free(lwresult);
    lwgeom_free(geom1); lwgeom_free(geom2);
    /* Two polygons can share a region AND touch along a stretch outside it,
     * and the region states only the first half */
    if (result && ! geo_is_empty(result) && geo_is_planar_areal(result) &&
        geo_is_planar_polygonal(gs1) && geo_is_planar_polygonal(gs2))
    {
      GSERIALIZED *beside = geom_areal_touching_stretches(gs1, gs2);
      if (beside)
      {
        GSERIALIZED *parts[2] = { result, beside };
        GSERIALIZED *both = geo_collect_garray(parts, 2);
        pfree(beside);
        if (both)
        {
          pfree(result);
          return both;
        }
      }
    }
    if (result)
      return result;
  }

  /* A MULTI-PART geometry is the union of its parts, so what the overlay shares
   * of it follows from what it shares of them. This sits BELOW the routes above on
   * purpose: a collection those already answer keeps the answer it had, and
   * only one that would otherwise reach the library is taken apart */
  if (geo_is_multi(gs1) || geo_is_multi(gs2))
  {
    GSERIALIZED *collresult = geo_collection_overlay(gs1, gs2, true);
    if (collresult)
      return collresult;
  }

  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "The intersection of two geometries none of the native routes reads is "
    "not supported");
  return NULL;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the difference of two geometries
 * @param[in] gs1,gs2 Geometries
 * @csqlfn #Geom_difference()
 * @note PostGIS function: @p ST_Difference(PG_FUNCTION_ARGS). With respect
 * to the original function we do not use the @p prec argument.
 */
GSERIALIZED *
geom_difference2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return NULL;

  /* The overlay is computed on the plane, and the ordinates the geometries
   * carry are read back onto its answer */
  if (geo_has_ordinates(gs1) || geo_has_ordinates(gs2))
    return geo_overlay_lifted(gs1, gs2, geom_difference2d_route);

  return geom_difference2d_route(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the union of two geometries
 * @param[in] gs1,gs2 Geometries
 * @csqlfn #Geom_union()
 * @note PostGIS function: @p ST_Union(geometry, geometry). It is the union
 * of the array of the two geometries, #geom_array_union, whose dissolve
 * answers surfaces from the doubles the operands hold
 */
GSERIALIZED *
geom_union2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return NULL;

  GSERIALIZED *pair[2] = {(GSERIALIZED *) gs1, (GSERIALIZED *) gs2};
  return geom_array_union(pair, 2);
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the symmetric difference of two geometries
 * @param[in] gs1,gs2 Geometries
 * @csqlfn #Geom_sym_difference()
 * @note PostGIS function: @p ST_SymDifference(geometry, geometry). The region
 * exactly one of them covers is the union of the two differences,
 * #geom_difference2d in either order, as #geom_union2d reads them
 */
GSERIALIZED *
geom_symdifference2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return NULL;

  GSERIALIZED *diffs[2] = {geom_difference2d(gs1, gs2),
    geom_difference2d(gs2, gs1)};
  GSERIALIZED *result = (diffs[0] && diffs[1]) ?
    geom_array_union(diffs, 2) : NULL;
  if (diffs[0])
    pfree(diffs[0]);
  if (diffs[1])
    pfree(diffs[1]);
  return result;
}

/**
 * @brief Return the difference of two planar geometries
 * @param[in] gs1,gs2 Geometries
 */
static GSERIALIZED *
geom_difference2d_route(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Difference takes the FIRST operand apart, so only its own kind decides */
  if (geo_is_point_set(gs1))
    return geo_points_covered(gs1, gs2, false);
  if (geo_clip_subject(gs1) && geo_meos_coverage(gs2) == 1)
    return geo_clip_linear_geom(gs1, gs2, false);

  /* A part enclosing NO area is not a region but its own boundary, so a
   * subject holding one is read with that part written as the linework its
   * rings trace, and the routes above answer it: the clip takes the stretch
   * of it that it covers, where a region would lose nothing */
  if (geo_is_planar_areal(gs1) && ! geo_is_empty(gs1) &&
      ! geo_every_part_bounds_area(gs1))
  {
    LWGEOM *subject = lwgeom_from_gserialized(gs1);
    if (! subject)
      return NULL;
    LWGEOM *lines = geo_arealess_parts_as_lines(subject);
    lwgeom_free(subject);
    if (lines)
    {
      GSERIALIZED *written = geo_serialize(lines);
      lwgeom_free(lines);
      GSERIALIZED *result = geom_difference2d_route(written, gs2);
      pfree(written);
      return result;
    }
  }

  /* A region loses no area to a clip that covers none. A point set and a curve
   * are of lower dimension than the plane, so what they take from a region is
   * of lower dimension too, and the region a difference answers is the subject
   * unchanged -- which also keeps the arcs of a curved subject, where reaching
   * the overlay would return them as the chain of chords it reads them by */
  if (geo_is_planar_areal(gs1) &&
      (geo_is_point_set(gs2) || geo_clip_subject(gs2)))
  {
    /* A part enclosing NO area is not a region but its own boundary, and a
     * clip of no area takes part of THAT: the line a flat ring lies along
     * removes the ring entirely. The rule holds of a region, so the guard asks
     * whether EVERY part of the subject is one -- a total would let a subject
     * mixing a region with a part of no area keep the part a clip covers, and
     * answer one point set two ways depending on how it is spelled.
     * A subject drawing NOTHING is the other way the guard reads false, and it
     * keeps its answer for a reason of its own rather than that rule's: a
     * difference takes points away from the subject, and one holding none has
     * none to lose. It is the same empty answer whichever route reaches it */
    if (geo_is_empty(gs1) || geo_every_part_bounds_area(gs1))
      return geo_copy(gs1);
  }

  /* An areal pair the native overlay reads is answered on the circles its
   * operands carry, where the route below reads an arc as the chain of chords
   * a linearization puts in its place. It declines a pair whose boundaries run
   * along one another rather than crossing, and the route below answers that
   * one */
  if (geo_is_planar_areal(gs1) && geo_is_planar_areal(gs2))
  {
    LWGEOM *geom1, *geom2;
    if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
      return NULL;
    LWGEOM *lwresult = meos_areal_difference(geom1, geom2);
    GSERIALIZED *result = lwresult ? geo_serialize(lwresult) : NULL;
    if (lwresult)
      lwgeom_free(lwresult);
    lwgeom_free(geom1); lwgeom_free(geom2);
    if (result)
      return result;
  }

  /* A MULTI-PART geometry is the union of its parts, so what the overlay leaves
   * of it follows from what it leaves of them. This sits BELOW the routes above on
   * purpose: a collection those already answer keeps the answer it had, and
   * only one that would otherwise reach the library is taken apart */
  if (geo_is_multi(gs1) || geo_is_multi(gs2))
  {
    GSERIALIZED *collresult = geo_collection_overlay(gs1, gs2, false);
    if (collresult)
      return collresult;
  }

  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "The difference of two geometries none of the native routes reads is not "
    "supported");
  return NULL;
}

/**
 * @brief Return the collection a set of geometries stands for
 * @details #lwcollection_construct() reads the Z and M dimensions of the
 * collection from its first member and refuses a set whose members do not
 * share them, answering @p NULL. That is not a collection an arm can be given:
 * the arms read their members through it, so a null one is dereferenced rather
 * than reported. The members and the array are released with the refusal, so a
 * caller answered @p NULL has nothing left to free
 * @param[in] geoms Array of geometries, owned by this function
 * @param[in] ngeoms Number of elements in the array, at least one
 * @param[in] srid Spatial reference identifier
 * @return The collection, which owns the array and its members, or @p NULL
 * where the members do not share their dimensions
 */
static LWCOLLECTION *
union_collection_make(LWGEOM **geoms, uint32_t ngeoms, int32_t srid)
{
  assert(geoms); assert(ngeoms > 0);
  LWCOLLECTION *result = lwcollection_construct(COLLECTIONTYPE, srid, NULL,
    ngeoms, geoms);
  if (! result)
  {
    for (uint32_t i = 0; i < ngeoms; i++)
      lwgeom_free(geoms[i]);
    pfree(geoms);
  }
  return result;
}

/**
 * @brief Return whether the union reads a member as the surfaces it lists
 * @details A multi-surface stands for its faces, and the union of an array is
 * the union of what its members stand for, so such a member is given to the
 * arms face by face: #meos_areal_union() reads a collection whose components
 * are single surfaces, and a member that is itself a collection of surfaces is
 * not one. A TIN and a polyhedral surface are collections of faces too, with Z
 * or without: each face is read on the plane, where the faces of a surface in
 * space need not bound one region between them but each bounds its own, as
 * #geom_unary_union() reads them
 */
static bool
union_member_is_faces(const LWGEOM *geom)
{
  uint8_t type = geom->type;
  return type == MULTIPOLYGONTYPE || type == MULTISURFACETYPE ||
    type == TINTYPE || type == POLYHEDRALSURFACETYPE;
}

static bool geo_part_bounds_area(const LWGEOM *part);

/**
 * @brief Return a piece of a union array as the union reads it: on the plane,
 * and as the line its ring traces where it is a face enclosing no area
 * @details The arms dissolve the projection of the members and the array union
 * reads the ordinates back onto the answer, see #union_lifted(), so a piece is
 * given to them without Z or M, as #geom_unary_union() gives its geometry. The
 * projection of a face standing upright encloses no area, and a face of no area
 * is not a region but its own boundary, which #geo_arealess_parts_as_lines()
 * writes as lines for the unary union
 * @param[in] piece Piece, owned by this function
 * @param[in] face True where the piece is a face of a multi-surface
 */
static LWGEOM *
union_piece_on_plane(LWGEOM *piece, bool face)
{
  if (FLAGS_GET_Z(piece->flags) || FLAGS_GET_M(piece->flags))
  {
    LWGEOM *plane = lwgeom_force_2d(piece);
    lwgeom_free(piece);
    piece = plane;
  }
  if (! face || (piece->type != POLYGONTYPE && piece->type != TRIANGLETYPE) ||
      geo_part_bounds_area(piece))
    return piece;
  const POINTARRAY *ring = (piece->type == TRIANGLETYPE) ?
    ((const LWTRIANGLE *) piece)->points : ((const LWPOLY *) piece)->rings[0];
  LWGEOM *line = lwline_as_lwgeom(lwline_construct(lwgeom_get_srid(piece), NULL,
    ptarray_clone_deep(ring)));
  lwgeom_free(piece);
  return line;
}

/**
 * @brief Return the members of an array as the pieces the union reads,
 * a multi-surface member listed face by face
 * @details An empty member carries no points and is left out, and so is an
 * empty face. Every piece is read on the plane, see #union_piece_on_plane()
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @param[out] npieces Number of pieces
 * @return Array of pieces, which the caller owns together with each piece, or
 * @p NULL where every member is empty
 */
static LWGEOM **
union_member_pieces(GSERIALIZED **gsarr, int count, uint32_t *npieces)
{
  assert(gsarr); assert(npieces);
  LWGEOM **members = palloc(sizeof(LWGEOM *) * count);
  uint32_t nmembers = 0, total = 0;
  for (int i = 0; i < count; i++)
  {
    if (gserialized_is_empty(gsarr[i]))
      continue;
    LWGEOM *geom = lwgeom_from_gserialized(gsarr[i]);
    if (! geom)
    {
      for (uint32_t j = 0; j < nmembers; j++)
        lwgeom_free(members[j]);
      pfree(members);
      *npieces = 0;
      return NULL;
    }
    members[nmembers++] = geom;
    total += union_member_is_faces(geom) ?
      ((const LWCOLLECTION *) geom)->ngeoms : 1;
  }
  *npieces = 0;
  if (total == 0)
  {
    for (uint32_t i = 0; i < nmembers; i++)
      lwgeom_free(members[i]);
    pfree(members);
    return NULL;
  }
  LWGEOM **result = palloc(sizeof(LWGEOM *) * total);
  for (uint32_t i = 0; i < nmembers; i++)
  {
    if (! union_member_is_faces(members[i]))
    {
      result[(*npieces)++] = union_piece_on_plane(members[i], false);
      continue;
    }
    const LWCOLLECTION *coll = (const LWCOLLECTION *) members[i];
    for (uint32_t j = 0; j < coll->ngeoms; j++)
      if (! lwgeom_is_empty(coll->geoms[j]))
        result[(*npieces)++] = union_piece_on_plane(
          lwgeom_clone_deep(coll->geoms[j]), true);
    lwgeom_free(members[i]);
  }
  pfree(members);
  if (*npieces == 0)
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @brief Return the union of an array of geometries whose members are all
 * surfaces, read from their boundaries
 * @details The array is presented to #meos_areal_union() as the collection it
 * stands for, so the answer is the one the unary union of that collection
 * gives: a pair whose interiors meet becomes one surface and a pair that only
 * touches stays apart. A multi-surface member is read face by face, see
 * #union_member_pieces(), and an empty member carries no area and is left out
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @return The union, or @p NULL where a member is not a surface or the
 * arrangement of the boundaries leaves the union unanswered, which leaves the
 * caller to answer it another way
 */
static GSERIALIZED *
geom_array_areal_union(GSERIALIZED **gsarr, int count)
{
  assert(gsarr); assert(count > 1);
  uint32_t ngeoms;
  LWGEOM **geoms = union_member_pieces(gsarr, count, &ngeoms);
  if (! geoms)
    return NULL;
  /* #union_collection_make() takes ownership of the array it is given, so
   * geoms must not be freed after this call */
  LWCOLLECTION *coll = union_collection_make(geoms, ngeoms,
    gserialized_get_srid(gsarr[0]));
  if (! coll)
    return NULL;
  LWGEOM *lwresult = meos_areal_union(lwcollection_as_lwgeom(coll));
  GSERIALIZED *result = lwresult ? geo_serialize(lwresult) : NULL;
  if (lwresult)
    lwgeom_free(lwresult);
  lwcollection_free(coll);
  return result;
}

/**
 * @brief Return true if every member of an array is a point
 * @details Which points of a set are equal is read from their coordinates
 * alone, so the union of an array of points -- the set with its duplicates
 * removed -- is the same answer whether the coordinates are measured on the
 * plane or on the sphere. That is what lets a GEODETIC array of points be
 * answered by a planar engine, where an array carrying a curve or a surface
 * cannot be
 */
static bool
geom_array_point_only(GSERIALIZED **gsarr, int count)
{
  assert(gsarr);
  for (int i = 0; i < count; i++)
  {
    uint32_t gtype = gserialized_get_type(gsarr[i]);
    if (gtype != POINTTYPE && gtype != MULTIPOINTTYPE)
      return false;
  }
  return true;
}

/**
 * @brief Return the union of an array of geometries whose members carry
 * linework and points
 * @details The array is presented to #meos_linear_union() as the collection it
 * stands for, so the answer is the one the unary union of that collection
 * gives: a component another one covers is left out and what remains is
 * collected.  An empty member carries nothing and is left out
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @param[in] geodetic True when the array is measured on the sphere, which
 * the answer carries: a collection built here does not inherit the flag its
 * members hold
 * @return The union, or @p NULL where a member is not linear or a point, or
 * where a pair shares a curve, which leaves the caller to answer it another way
 */
static GSERIALIZED *
geom_array_linear_union(GSERIALIZED **gsarr, int count, bool geodetic)
{
  assert(gsarr); assert(count > 1);
  LWGEOM **geoms = palloc(sizeof(LWGEOM *) * count);
  int ngeoms = 0;
  for (int i = 0; i < count; i++)
  {
    if (gserialized_is_empty(gsarr[i]))
      continue;
    geoms[ngeoms] = lwgeom_from_gserialized(gsarr[i]);
    if (! geoms[ngeoms])
    {
      for (int j = 0; j < ngeoms; j++)
        lwgeom_free(geoms[j]);
      pfree(geoms);
      return NULL;
    }
    ngeoms++;
  }
  if (ngeoms == 0)
  {
    pfree(geoms);
    return NULL;
  }
  /* #union_collection_make() takes ownership of the array it is given, so
   * geoms must not be freed after this call */
  LWCOLLECTION *coll = union_collection_make(geoms, (uint32_t) ngeoms,
    gserialized_get_srid(gsarr[0]));
  if (! coll)
    return NULL;
  LWGEOM *lwresult = meos_linear_union(lwcollection_as_lwgeom(coll));
  GSERIALIZED *result = NULL;
  if (lwresult)
  {
    /* The members carry the flag already; a collection built here does not,
     * and a geography whose collection reads as a geometry is a different
     * value. Only the flag is set: #lwgeom_set_geodetic() walks the tree and
     * refuses a type this answer may legitimately be */
    FLAGS_SET_GEODETIC(lwresult->flags, geodetic);
    result = geo_serialize(lwresult);
    lwgeom_free(lwresult);
  }
  lwcollection_free(coll);
  return result;
}

/**
 * @brief Return the components a union answer is read as, one entry per piece
 * that stands on its own
 * @details A multi-geometry stands for its members and a general collection
 * for its components, so the answer is assembled from those rather than from
 * the wrapper.
 * ⛔ The test is the TYPE, not #lwgeom_is_collection(), which answers true for
 * a curve polygon and a compound curve as well -- their rings and pieces are
 * sub-geometries, so reading THEM as components takes a surface apart into its
 * own boundary
 * @param[in] geom Geometry
 * @param[out] comps Newly allocated array of components, which the geometry
 * keeps ownership of and which the caller releases with @p pfree()
 * @return The number of components
 */
static int
union_components(const LWGEOM *geom, const LWGEOM ***comps)
{
  uint8_t type = geom->type;
  if (type == MULTIPOINTTYPE || type == MULTILINETYPE ||
      type == MULTICURVETYPE || type == MULTIPOLYGONTYPE ||
      type == MULTISURFACETYPE || type == COLLECTIONTYPE)
  {
    const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
    const LWGEOM **result = palloc(sizeof(LWGEOM *) * coll->ngeoms);
    for (uint32_t i = 0; i < coll->ngeoms; i++)
      result[i] = coll->geoms[i];
    *comps = result;
    return (int) coll->ngeoms;
  }
  const LWGEOM **one = palloc(sizeof(LWGEOM *));
  one[0] = geom;
  *comps = one;
  return 1;
}

/**
 * @brief Return the union of an array of geometries whose members fall on both
 * sides of the areal boundary
 * @details The array is split on #relate_is_areal() and each half is answered
 * by the arm that already answers it -- #meos_areal_union() for the surfaces,
 * #meos_linear_union() for the linework and the points. What the two answers
 * share is then read: a non-areal piece the surfaces COVER contributes nothing
 * of its own and is left out, and what remains is collected beside them.
 *
 * A piece the surfaces cover only in PART stays whole, which is the rule the
 * union already keeps for its linework: both spellings cover the same points,
 * and keeping the piece whole keeps a circular arc on its own circle. That is
 * where this answer differs from the one GEOS gives, which cuts the piece at
 * the boundary
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @return The union, or @p NULL where the array does not span the boundary, or
 * where either half is one its arm does not answer, which leaves the caller to
 * answer it another way
 */
static GSERIALIZED *
geom_array_mixed_union(GSERIALIZED **gsarr, int count)
{
  assert(gsarr); assert(count > 1);
  int32_t srid = gserialized_get_srid(gsarr[0]);
  /* An empty member carries no points and is left out, as it is in both arms,
   * and a multi-surface member is read face by face, as the areal arm reads it */
  uint32_t npieces;
  LWGEOM **pieces = union_member_pieces(gsarr, count, &npieces);
  if (! pieces)
    return NULL;
  LWGEOM **areal = palloc(sizeof(LWGEOM *) * npieces);
  LWGEOM **other = palloc(sizeof(LWGEOM *) * npieces);
  uint32_t nareal = 0, nother = 0;
  for (uint32_t i = 0; i < npieces; i++)
  {
    if (relate_is_areal(pieces[i]))
      areal[nareal++] = pieces[i];
    else
      other[nother++] = pieces[i];
  }
  pfree(pieces);
  /* An array that stays on one side of the boundary is what the two arms
   * already answered, and this one has nothing to add to it */
  if (nareal == 0 || nother == 0)
  {
    for (uint32_t i = 0; i < nareal; i++)
      lwgeom_free(areal[i]);
    for (uint32_t i = 0; i < nother; i++)
      lwgeom_free(other[i]);
    pfree(areal); pfree(other);
    return NULL;
  }

  /* #union_collection_make() takes ownership of the array it is given and of
   * its members, so neither is freed other than through the collection. A half
   * holding a single member is the collection of one, which each arm answers
   * by returning that member -- there is no count the arms must be spared.
   * A half whose members do not share their dimensions is no collection, and
   * the other half is then released here rather than through one */
  LWCOLLECTION *acoll = union_collection_make(areal, nareal, srid);
  LWCOLLECTION *ocoll = acoll ?
    union_collection_make(other, nother, srid) : NULL;
  if (! acoll || ! ocoll)
  {
    if (! acoll)
    {
      for (uint32_t i = 0; i < nother; i++)
        lwgeom_free(other[i]);
      pfree(other);
    }
    if (acoll)
      lwcollection_free(acoll);
    return NULL;
  }
  LWGEOM *lwareal = meos_areal_union(lwcollection_as_lwgeom(acoll));
  LWGEOM *lwother = lwareal ?
    meos_linear_union(lwcollection_as_lwgeom(ocoll)) : NULL;
  lwcollection_free(acoll); lwcollection_free(ocoll);
  if (! lwother)
  {
    if (lwareal)
      lwgeom_free(lwareal);
    return NULL;
  }

  /* The surfaces are asked about every piece, so their edges are extracted
   * once and read again for each question rather than once per question */
  void *actx = relate_ctx_make(lwareal);
  const LWGEOM **ocomps;
  int nocomps = union_components(lwother, &ocomps);
  bool *dropped = palloc0(sizeof(bool) * nocomps);
  int nkept = 0;
  for (int i = 0; i < nocomps && actx; i++)
  {
    void *octx = relate_ctx_make(ocomps[i]);
    bool covered = false;
    if (! octx || ! meos_spatialrel_ctx(actx, octx, COVERS, &covered))
    {
      /* A pair the engine does not cover leaves the whole answer to the
       * caller: a piece kept without knowing it is covered would be a
       * component the union does not have */
      relate_ctx_free(octx);
      relate_ctx_free(actx);
      actx = NULL;
      break;
    }
    relate_ctx_free(octx);
    dropped[i] = covered;
    if (! covered)
      nkept++;
  }
  if (! actx)
  {
    pfree(dropped); pfree(ocomps);
    lwgeom_free(lwareal); lwgeom_free(lwother);
    return NULL;
  }
  relate_ctx_free(actx);

  /* Every piece is covered, so the surfaces are the whole answer and they
   * carry their own type rather than being wrapped in a collection */
  GSERIALIZED *result;
  if (nkept == 0)
  {
    result = geo_serialize(lwareal);
    pfree(dropped); pfree(ocomps);
    lwgeom_free(lwareal); lwgeom_free(lwother);
    return result;
  }

  /* The answer lists what remains before the surfaces, the order a collection
   * is read in, and lists each piece on its own: a collection of surfaces
   * stands for its members here, not for itself */
  const LWGEOM **acomps;
  int nacomps = union_components(lwareal, &acomps);
  LWGEOM **members = palloc(sizeof(LWGEOM *) * (nkept + nacomps));
  int nmembers = 0;
  for (int i = 0; i < nocomps; i++)
    if (! dropped[i])
      members[nmembers++] = lwgeom_clone_deep(ocomps[i]);
  for (int i = 0; i < nacomps; i++)
    members[nmembers++] = lwgeom_clone_deep(acomps[i]);
  pfree(dropped); pfree(ocomps); pfree(acomps);
  /* The answer is ONE figure, of one dimension throughout. A half the arm
   * REBUILDS is read from edges, which carry no ordinate, while a half kept as
   * it stands carries the ordinates it came with, so where the two meet the
   * answer is the planar one and #meos_lift_ordinates() reads the ordinates
   * its inputs determine back onto it, as it does for either half alone */
  bool onplane = false, withordinates = false;
  for (int i = 0; i < nmembers; i++)
  {
    if (FLAGS_GET_Z(members[i]->flags) || FLAGS_GET_M(members[i]->flags))
      withordinates = true;
    else
      onplane = true;
  }
  if (onplane && withordinates)
    for (int i = 0; i < nmembers; i++)
    {
      LWGEOM *flat = lwgeom_force_2d(members[i]);
      lwgeom_free(members[i]);
      members[i] = flat;
    }
  /* #union_collection_make() takes ownership of the array it is given */
  LWCOLLECTION *coll = union_collection_make(members, (uint32_t) nmembers,
    srid);
  if (! coll)
  {
    lwgeom_free(lwareal); lwgeom_free(lwother);
    return NULL;
  }
  result = geo_serialize(lwcollection_as_lwgeom(coll));
  lwcollection_free(coll);
  lwgeom_free(lwareal); lwgeom_free(lwother);
  return result;
}

/**
 * @brief Return the members of an array read on the dimensions they share
 * @details A planar union answers the point set its members cover, and the Z
 * and M ordinates of that answer are READ from the members rather than
 * computed: a member carrying no elevation determines none for the points it
 * contributes, and an answer declaring one would publish a value the array
 * does not hold. The answer therefore carries an ordinate only where EVERY
 * member contributing points carries it. An empty member contributes none, so
 * it does not take an ordinate away from the members that do
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @param[out] ok False where a member cannot be read, the error being raised
 * @return A new array holding the members read on their shared dimensions, or
 * @p NULL where they already share them and the array itself is what the arms
 * read, or where a member cannot be read. The caller releases the array and
 * its members
 */
static GSERIALIZED **
geom_array_shared_dims(GSERIALIZED **gsarr, int count, bool *ok)
{
  assert(gsarr); assert(count > 0); assert(ok);
  *ok = true;
  bool hasz = true, hasm = true, mixed = false;
  int nonempty = 0;
  for (int i = 0; i < count; i++)
  {
    if (gserialized_is_empty(gsarr[i]))
      continue;
    nonempty++;
    if (! gserialized_has_z(gsarr[i]))
      hasz = false;
    if (! gserialized_has_m(gsarr[i]))
      hasm = false;
  }
  /* An array of empties carries no points to read an ordinate for */
  if (nonempty == 0)
    return NULL;
  for (int i = 0; i < count && ! mixed; i++)
  {
    if (gserialized_is_empty(gsarr[i]))
      continue;
    mixed = ((bool) gserialized_has_z(gsarr[i]) != hasz ||
      (bool) gserialized_has_m(gsarr[i]) != hasm);
  }
  /* Every member already carries what they share, and the array reads as it is */
  if (! mixed)
    return NULL;

  GSERIALIZED **result = palloc(sizeof(GSERIALIZED *) * count);
  for (int i = 0; i < count; i++)
  {
    LWGEOM *geom = lwgeom_from_gserialized(gsarr[i]);
    if (! geom)
    {
      for (int j = 0; j < i; j++)
        pfree(result[j]);
      pfree(result);
      *ok = false;
      return NULL;
    }
    /* The two ordinates are never both dropped: they are shared unless a
     * member lacks one, and a member lacking both leaves nothing to force */
    LWGEOM *shared = hasz ? lwgeom_force_3dz(geom, 0) :
      (hasm ? lwgeom_force_3dm(geom, 0) : lwgeom_force_2d(geom));
    result[i] = geo_serialize(shared);
    lwgeom_free(geom); lwgeom_free(shared);
  }
  return result;
}

/**
 * @brief Return an array whose geometry collection members are listed
 * component by component, or NULL where it holds no such member
 * @details The union of an array is the union of what its members hold, and a
 * geometry collection holds its components, so the array a collection is a
 * member of has the union of the array listing those components in its place.
 * The arms read a member as one geometry of one kind, and a collection holding
 * a surface beside the line two surfaces meet along -- what an intersection of
 * a collection gives for each of its components -- is neither. The components
 * are split by #geo_collection_components(), which the overlay of a collection
 * splits its operand with; a collection nested in one is split by the union of
 * the array this returns. An empty collection holds no component and stays a
 * member
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @param[out] nflat Number of elements of the array returned, -1 where a
 * member cannot be read, the error being raised
 */
static GSERIALIZED **
union_collection_members(GSERIALIZED **gsarr, int count, int *nflat)
{
  assert(gsarr); assert(nflat);
  *nflat = 0;
  int total = 0;
  bool any = false;
  for (int i = 0; i < count; i++)
  {
    int ncomp = 1;
    if (gserialized_get_type(gsarr[i]) == COLLECTIONTYPE &&
        ! gserialized_is_empty(gsarr[i]))
    {
      LWGEOM *geom = lwgeom_from_gserialized(gsarr[i]);
      if (! geom)
      {
        *nflat = -1;
        return NULL;
      }
      ncomp = (int) ((const LWCOLLECTION *) geom)->ngeoms;
      lwgeom_free(geom);
      any = true;
    }
    total += ncomp;
  }
  if (! any)
    return NULL;
  GSERIALIZED **result = palloc(sizeof(GSERIALIZED *) * total);
  for (int i = 0; i < count; i++)
  {
    int ncomp = 0;
    GSERIALIZED **comps = (gserialized_get_type(gsarr[i]) == COLLECTIONTYPE) ?
      geo_collection_components(gsarr[i], &ncomp) : NULL;
    if (! comps)
    {
      result[(*nflat)++] = geo_copy(gsarr[i]);
      continue;
    }
    for (int j = 0; j < ncomp; j++)
      result[(*nflat)++] = comps[j];
    pfree(comps);
  }
  return result;
}

/**
 * @brief Return the union of an array of geometries whose members share their
 * dimensions
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @note PostGIS function: @p pgis_union_geometry_array(PG_FUNCTION_ARGS)
 */
static GSERIALIZED *
geom_array_union_shared(GSERIALIZED **gsarr, int count)
{
  assert(gsarr); assert(count > 1);

  /* A collection member is read as the components it holds, as
   * #geom_unary_union() reads a collection through the union of its parts */
  int nflat;
  GSERIALIZED **flat = union_collection_members(gsarr, count, &nflat);
  if (nflat < 0)
    return NULL;
  if (flat)
  {
    GSERIALIZED *result = (nflat > 1) ? geom_array_union_shared(flat, nflat) :
      geo_copy(flat[0]);
    geo_free_array(flat, nflat);
    return result;
  }

  /* An array holding nothing but empties has an empty union, which is read
   * from the array alone */
  int nonempty = 0;
  uint32_t largest_empty = 0;
  for (int i = 0; i < count; i++)
  {
    if (! gserialized_is_empty(gsarr[i]))
      nonempty++;
    else
    {
      /* The type of an empty geometry is read from the geometry the reader
       * deserializes, which refuses a type word naming no type, the
       * geometry's own or a member's */
      LWGEOM *empty = lwgeom_from_gserialized(gsarr[i]);
      if (! empty)
        return NULL;
      uint32_t gser_type = empty->type;
      lwgeom_free(empty);
      if (gser_type > largest_empty)
        largest_empty = gser_type;
    }
  }
  if (nonempty == 0)
  {
    if (largest_empty == 0)
      return NULL;
    LWGEOM *empty = lwgeom_construct_empty(largest_empty,
      gserialized_get_srid(gsarr[0]), (bool) gserialized_has_z(gsarr[0]), 0);
    GSERIALIZED *result = geo_serialize(empty);
    lwgeom_free(empty);
    return result;
  }

  /* The dissolve of an array whose members are all surfaces is read from their
   * boundaries, which keeps a circular arc on its own circle where a
   * linearization would put the chain of segments approximating it in its
   * place. A member that is not a surface is not what it answers, and neither
   * is a geodetic value, whose surfaces are bounded by geodesics rather than
   * by the segments a planar overlay reads */
  bool geodetic = FLAGS_GET_GEODETIC(gsarr[0]->gflags);
  if (! geodetic)
  {
    GSERIALIZED *native = geom_array_areal_union(gsarr, count);
    if (native)
      return native;
  }
  /* An array whose members carry linework and points is read the same way, by
   * #meos_linear_union(), which keeps a circular arc on its own circle. A
   * geodetic array reaches it only when every member is a point, the one case
   * whose answer does not depend on the metric */
  if (! geodetic || geom_array_point_only(gsarr, count))
  {
    GSERIALIZED *native = geom_array_linear_union(gsarr, count, geodetic);
    if (native)
      return native;
  }
  /* An array whose members fall on BOTH sides of the areal boundary is
   * answered by the two arms together: each half is dissolved by the arm that
   * answers it, and a non-areal piece the surfaces cover is left out */
  if (! geodetic)
  {
    GSERIALIZED *native = geom_array_mixed_union(gsarr, count);
    if (native)
      return native;
  }

  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "The union of an array of geometries none of the native routes reads is "
    "not supported");
  return NULL;
}

/**
 * @brief Return the answer of an overlay carrying the ordinates its members
 * determine
 * @details The answer of an overlay is computed on the PLANE while its Z and M
 * are a lift of that plane, so the ordinates are read back from the members
 * once the planar figure is known -- see #meos_lift_ordinates(). An answer of
 * members carrying neither ordinate is already the whole answer, and is left
 * untouched rather than walked
 * @param[in] result Answer of the overlay, owned by this function
 * @param[in] gsarr Array of geometries the answer is read from
 * @param[in] count Number of elements in the array
 * @return The answer carrying the ordinates its members determine, or @p NULL
 * where the overlay gave none
 */
static GSERIALIZED *
union_lifted(GSERIALIZED *result, GSERIALIZED **gsarr, int count)
{
  assert(gsarr); assert(count > 0);
  if (! result)
    return NULL;
  if (! gserialized_has_z(gsarr[0]) && ! gserialized_has_m(gsarr[0]))
    return result;

  const LWGEOM **geoms = palloc(sizeof(LWGEOM *) * count);
  for (int i = 0; i < count; i++)
  {
    geoms[i] = lwgeom_from_gserialized(gsarr[i]);
    if (! geoms[i])
    {
      for (int j = 0; j < i; j++)
        lwgeom_free((LWGEOM *) geoms[j]);
      pfree(geoms); pfree(result);
      return NULL;
    }
  }
  LWGEOM *lwresult = lwgeom_from_gserialized(result);
  LWGEOM *lifted = meos_lift_ordinates(lwresult, geoms, count);
  GSERIALIZED *answer = geo_serialize(lifted);
  for (int i = 0; i < count; i++)
    lwgeom_free((LWGEOM *) geoms[i]);
  pfree(geoms);
  lwgeom_free(lwresult); lwgeom_free(lifted); pfree(result);
  return answer;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the union of an array of geometries
 * @details The answer covers the points the members cover, read on the
 * dimensions they share: an array mixing a member that carries an elevation
 * with one that does not is answered without one, since no member determines
 * an elevation for the points the flat one contributes. That reading is what
 * the array is answered from, so the answer does not depend on which member
 * the array happens to list first
 * @param[in] gsarr Array of geometries
 * @param[in] count Number of elements in the array
 * @errval NULL
 * @csqlfn #Geom_array_union()
 */
GSERIALIZED *
geom_array_union(GSERIALIZED **gsarr, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gsarr, NULL);
  if (! ensure_positive(count))
    return NULL;
  /* This entry answers on the plane; #geog_array_union() answers a geodetic
   * array. The flag is read from one member, so the array is turned away
   * before the SRID test walks all of them */
  if (! ensure_not_geodetic_geo(gsarr[0]))
    return NULL;
  /* The members of the array carry one SRID */
  if (! ensure_same_srid_geoarr((const GSERIALIZED **) gsarr, count))
    return NULL;

  /* A single member is its own union, returned as a value of its own: the
   * array belongs to the caller, and a result aliasing a member of it is
   * released when the caller releases the array. The member carries whatever
   * dimensions it has, since there is no other member to share them with */
  if (count == 1)
    return geo_copy(gsarr[0]);

  bool ok;
  GSERIALIZED **shared = geom_array_shared_dims(gsarr, count, &ok);
  if (! ok)
    return NULL;
  GSERIALIZED **members = shared ? shared : gsarr;
  GSERIALIZED *result = union_lifted(geom_array_union_shared(members, count),
    members, count);
  if (shared)
  {
    for (int i = 0; i < count; i++)
      pfree(shared[i]);
    pfree(shared);
  }
  return result;
}

/**
 * @ingroup meos_geo_base_transf
 * @brief Return the union of an array of geographies
 * @param[in] gsarr Array of geographies
 * @param[in] count Number of elements in the array
 * @errval NULL
 * @details The union of a set of positions is the set with its duplicates
 * removed, and two positions are the same when their coordinates are, so the
 * answer is read without measuring anything and holds on the spheroid as it
 * does on the plane. A geodetic array carrying anything else is a different
 * question: a geodesic is not the segment joining two positions in degree
 * space, and two geodesics meet where those segments need not, so the answer
 * awaits an overlay that works on the spheroid.
 * @csqlfn #Geog_array_union()
 */
GSERIALIZED *
geog_array_union(GSERIALIZED **gsarr, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gsarr, NULL);
  if (! ensure_positive(count))
    return NULL;
  if (! ensure_geodetic_geo(gsarr[0]))
    return NULL;
  /* The members of the array carry one SRID */
  if (! ensure_same_srid_geoarr((const GSERIALIZED **) gsarr, count))
    return NULL;

  /* A single member is its own union, returned as a value of its own, as on
   * the planar side */
  if (count == 1)
    return geo_copy(gsarr[0]);

  if (! geom_array_point_only(gsarr, count))
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The union of a geodetic array is answered for positions only");
    return NULL;
  }

  /* Which positions of a set are equal is read from their coordinates, and an
   * elevation none of them carries is no more available here than on the
   * plane, so the array is read on the dimensions its members share */
  bool ok;
  GSERIALIZED **shared = geom_array_shared_dims(gsarr, count, &ok);
  if (! ok)
    return NULL;
  if (! shared)
    return geom_array_linear_union(gsarr, count, true);
  GSERIALIZED *result = geom_array_linear_union(shared, count, true);
  for (int i = 0; i < count; i++)
    pfree(shared[i]);
  pfree(shared);
  return result;
}

/**
 * @brief Return true if a polygonal part bounds a region
 * @details #geom_extract_edges says which of the two every ring is -- a ring
 * of no area yields LINE edges where one bounding a region yields POLY ones --
 * so this reads the engine's own classification, as
 * #geo_every_part_bounds_area does
 */
static bool
geo_part_bounds_area(const LWGEOM *part)
{
  MeosArray *edges = geom_extract_edges(part);
  bool result = edges && meos_array_count_intl(edges) > 0;
  if (edges)
  {
    for (uint32_t i = 0; result && i < edges->count; i++)
    {
      const Edge *edge = (const Edge *) meos_array_get_intl(edges, i);
      if (edge->etype != EDGE_POLYSEG && edge->etype != EDGE_POLYARC)
        result = false;
    }
    edge_array_destroy(edges);
  }
  return result;
}

/**
 * @brief Return a geometry whose polygons of no area are written as the lines
 * their rings trace, or NULL where it holds none
 * @details A part enclosing NO area is not a region but its own boundary. The
 * projection of a surface standing upright -- a wall of a polyhedral surface
 * or a TIN -- is one such part, and read as a polygon it would stay in a union
 * as a region of no area beside the regions that cover it
 * @param[in] geom Geometry
 */
static LWGEOM *
geo_arealess_parts_as_lines(const LWGEOM *geom)
{
  uint8_t type = geom->type;
  /* A surface standing alone is read the same way: where it encloses no area
   * it is the linework its rings trace, which the collection of one answers */
  if (type == POLYGONTYPE || type == TRIANGLETYPE)
  {
    if (lwgeom_is_empty(geom) || geo_part_bounds_area(geom))
      return NULL;
    LWCOLLECTION *one = lwcollection_construct_empty(COLLECTIONTYPE,
      lwgeom_get_srid(geom), FLAGS_GET_Z(geom->flags),
      FLAGS_GET_M(geom->flags));
    one = lwcollection_add_lwgeom(one, lwgeom_clone_deep(geom));
    LWGEOM *lines = geo_arealess_parts_as_lines(lwcollection_as_lwgeom(one));
    lwcollection_free(one);
    return lines;
  }
  if (type != MULTIPOLYGONTYPE && type != TINTYPE &&
      type != POLYHEDRALSURFACETYPE && type != COLLECTIONTYPE)
    return NULL;
  const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
  bool changed = false;
  for (uint32_t i = 0; i < coll->ngeoms && ! changed; i++)
  {
    uint8_t ptype = coll->geoms[i]->type;
    if ((ptype == POLYGONTYPE || ptype == TRIANGLETYPE) &&
        ! lwgeom_is_empty(coll->geoms[i]) &&
        ! geo_part_bounds_area(coll->geoms[i]))
      changed = true;
  }
  if (! changed)
    return NULL;

  int32_t srid = lwgeom_get_srid(geom);
  LWCOLLECTION *result = lwcollection_construct_empty(COLLECTIONTYPE, srid,
    FLAGS_GET_Z(geom->flags), FLAGS_GET_M(geom->flags));
  for (uint32_t i = 0; i < coll->ngeoms; i++)
  {
    const LWGEOM *part = coll->geoms[i];
    uint8_t ptype = part->type;
    if ((ptype != POLYGONTYPE && ptype != TRIANGLETYPE) ||
        lwgeom_is_empty(part) || geo_part_bounds_area(part))
    {
      result = lwcollection_add_lwgeom(result, lwgeom_clone_deep(part));
      continue;
    }
    if (ptype == TRIANGLETYPE)
    {
      const LWTRIANGLE *tri = (const LWTRIANGLE *) part;
      result = lwcollection_add_lwgeom(result, lwline_as_lwgeom(
        lwline_construct(srid, NULL, ptarray_clone_deep(tri->points))));
      continue;
    }
    const LWPOLY *poly = (const LWPOLY *) part;
    for (uint32_t r = 0; r < poly->nrings; r++)
      result = lwcollection_add_lwgeom(result, lwline_as_lwgeom(
        lwline_construct(srid, NULL, ptarray_clone_deep(poly->rings[r]))));
  }
  return lwcollection_as_lwgeom(result);
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the unary union of a geometry
 * @param[in] gs Geometry
 * @note PostGIS function: @p ST_UnaryUnion(PG_FUNCTION_ARGS). With respect
 * to the original function we do not use the @p prec argument.
 * @csqlfn #Geom_unary_union()
 */
GSERIALIZED *
geom_unary_union(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_geodetic_geo(gs))
    return NULL;
  /* The union of the empty set is the empty set, of the type and the SRID of
   * the argument, as PostGIS function ST_UnaryUnion answers it and as
   * #geo_segmentize answers an empty geometry */
  if (gserialized_is_empty(gs))
    return geo_copy(gs);

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs) ;
  if (! lwgeom)
    return NULL;
  /* The native routes dissolve the PROJECTION of a geometry carrying Z or M,
   * and the ordinates it determines are read back onto the answer below */
  bool owned = FLAGS_GET_Z(lwgeom->flags) || FLAGS_GET_M(lwgeom->flags);
  LWGEOM *plane = owned ? lwgeom_force_2d(lwgeom) : lwgeom;
  /* A part of no area, which is what an upright surface projects to, is the
   * linework its rings trace */
  LWGEOM *lines = geo_arealess_parts_as_lines(plane);
  if (lines)
  {
    if (owned)
      lwgeom_free(plane);
    plane = lines;
    owned = true;
  }
  GSERIALIZED *gsplane = owned ? geo_serialize(plane) : (GSERIALIZED *) gs;
  /* The dissolve of a geometry whose components are surfaces is read from
   * their boundaries, which keeps a circular arc on its own circle where a
   * linearization would put the chain of segments approximating it in its
   * place. A geometry carrying a component that is not a surface is not what
   * it answers */
  LWGEOM *lwresult = meos_areal_union(plane);
  /* A geometry whose components are linework and points is dissolved the same
   * way, each point of the answer walked once */
  if (! lwresult)
    lwresult = meos_linear_union(plane);
  /* A collection whose components fall on both sides of the areal boundary is
   * the union of its components, which the array union answers */
  if (! lwresult)
  {
    int nparts;
    GSERIALIZED **parts = geo_collection_components(gsplane, &nparts);
    if (parts)
    {
      GSERIALIZED *united = (nparts > 1) ?
        geom_array_union_shared(parts, nparts) : NULL;
      if (united)
      {
        LWGEOM *read = lwgeom_from_gserialized(united);
        lwresult = lwgeom_clone_deep(read);
        lwgeom_free(read); pfree(united);
      }
      geo_free_array(parts, nparts);
    }
  }
  if (owned)
  {
    lwgeom_free(plane); pfree(gsplane);
  }
  if (! lwresult)
  {
    lwgeom_free(lwgeom);
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The unary union of a geometry none of the native routes reads is not "
      "supported");
    return NULL;
  }
  /* The dissolve is computed on the plane, and the ordinates the components
   * carry are read back onto it: two of them crossing at one elevation give
   * the answer that elevation, and two crossing at different ones leave the
   * point with none */
  const LWGEOM *inputs[1] = { lwgeom };
  LWGEOM *lifted = meos_lift_ordinates(lwresult, inputs, 1);
  GSERIALIZED *result = geo_serialize(lifted);
  lwgeom_free(lwgeom); lwgeom_free(lwresult); lwgeom_free(lifted);
  return result;
}

/**
 * @brief Return the unary union of a geometry, over the geometry model of the
 * vendored geometry library
 * @details As #geom_unary_union(). The result owns all of its memory, since the
 * geometry of a serialized value points into it.
 * @param[in] geom Geometry
 */
LWGEOM *
meos_unary_union(const LWGEOM *geom)
{
  assert(geom);
  GSERIALIZED *gs = geo_serialize(geom);
  if (! gs)
    return NULL;
  GSERIALIZED *gsresult = geom_unary_union(gs);
  pfree(gs);
  if (! gsresult)
    return NULL;
  LWGEOM *lwresult = lwgeom_from_gserialized(gsresult);
  LWGEOM *result = lwresult ? lwgeom_clone_deep(lwresult) : NULL;
  if (lwresult)
    lwgeom_free(lwresult);
  pfree(gsresult);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return true if a geometry has no anomalous point, which is a point
 * at which it crosses or touches itself
 * @details A point is always simple, a multipoint is simple when it repeats
 * no point, a line is simple when it meets itself only where two of its
 * segments follow one another and, when it closes, at the point where it
 * closes, and an areal geometry is simple when each of its rings is. The
 * lines of a multiline may additionally meet at a point that ends both.
 * @param[in] gs Geometry
 * @note PostGIS function: @p ST_IsSimple(PG_FUNCTION_ARGS). With respect to
 * the original function we do not use the @p flags argument.
 * @csqlfn #Geom_is_simple()
 */
bool
geom_is_simple(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, false);
  if (! ensure_not_geodetic_geo(gs))
    return false;

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return false;
  bool result;
  bool covered = meos_is_simple(geom, &result);
  lwgeom_free(geom);
  if (covered)
    return result;

  /* #meos_is_simple answers every type #geom_meos_coverage answers 1 for,
   * and a
   * geodetic geometry is refused above, so a geometry reaching here carries a
   * type the engine does not read at all */
  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "Unsupported geometry type");
  return false;
}

/*****************************************************************************/


/**
 * @ingroup meos_geo_base_spatial
 * @brief Call function #geom_intersection2d for each element of the collection
 * if the arguments are collections
 * @details The function extracts the elements of the collections, computes
 * the intersection of every pair of elements, and collects the non-empty
 * results
 */
GSERIALIZED *
geom_intersection2d_coll(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return NULL;

  /* Extract the elements of the arguments, if they are collections */
  int count1, count2, count = 0;
  GSERIALIZED **elems1 = geo_extract_elements(gs1, &count1);
  if (! elems1)
    return NULL;
  GSERIALIZED **elems2 = geo_extract_elements(gs2, &count2);
  if (! elems2)
  {
    pfree_array((void *) elems1, count1);
    return NULL;
  }
  GSERIALIZED **res = palloc(sizeof(GSERIALIZED *) * count1 * count2);
  /* Perform the iterations for the elements in the collections if any */
  for (int i = 0; i < count1; i++)
  {
    for (int j = 0; j < count2; j++)
    {
      GSERIALIZED *inter = geom_intersection2d(elems1[i], elems2[j]);
      if (! inter)
      {
        pfree_array((void *) res, count);
        pfree_array((void *) elems1, count1);
        pfree_array((void *) elems2, count2);
        return NULL;
      }
      if (gserialized_is_empty(inter))
        pfree(inter);
      else
        res[count++] = inter;
    }
  }
  /* Construct the result */
  GSERIALIZED *result = NULL;
  if (count)
  {
    if (count == 1)
    {
      result = res[0];
      pfree(res);
    }
    else
    {
      result = geo_collect_garray(res, count);
      pfree_array((void *) res, count);
    }
  }
  else
    /* The two cover nothing in common, so the array holds no element to keep
     * and no element to release -- only itself */
    pfree(res);
  /* Clean up and return */
  pfree_array((void *) elems1, count1);
  pfree_array((void *) elems2, count2);
  return result;
}

/*****************************************************************************
 * Functions adapted from lwgeom_geos_predicates.c
 *****************************************************************************/

/**
 * @brief Running box of the vertices of a walk of a serialized geometry
 */
typedef struct
{
  bool found;
  GBOX box;
} GsVertexBox;

/**
 * @brief Grow the box of a walk of a serialized geometry by the X and Y
 * coordinates of the points it reads (#GsWalkFn)
 */
static int
gs_coords_box(uint32_t type UNUSED, const double *coords, uint32_t npoints,
  uint32_t ndims, void *arg)
{
  GsVertexBox *vb = (GsVertexBox *) arg;
  for (uint32_t i = 0; i < npoints; i++)
  {
    const double *p = coords + (size_t) i * ndims;
    if (! vb->found)
    {
      vb->box.xmin = vb->box.xmax = p[0];
      vb->box.ymin = vb->box.ymax = p[1];
      vb->found = true;
      continue;
    }
    vb->box.xmin = fmin(vb->box.xmin, p[0]);
    vb->box.xmax = fmax(vb->box.xmax, p[0]);
    vb->box.ymin = fmin(vb->box.ymin, p[1]);
    vb->box.ymax = fmax(vb->box.ymax, p[1]);
  }
  return 0;
}

/**
 * @brief Set the box of the vertices of a serialized geometry, the points
 * defining its arcs included, read in place (#gs_walk_coords), and return
 * false for a geometry with no point
 * @details Every vertex of a geometry, the middle point of an arc included,
 * is a point of it, so this box lies within its extent
 */
static bool
gs_vertex_box(const GSERIALIZED *gs, GBOX *box)
{
  GsVertexBox vb;
  memset(&vb, 0, sizeof(GsVertexBox));
  size_t size;
  if (gs_walk_coords(gs_geometry_ptr(gs), (uint32_t) G2FLAGS_NDIMS(gs->gflags),
        &gs_coords_box, &vb, &size) != 0 || ! vb.found)
    return false;
  *box = vb.box;
  return true;
}

/**
 * @ingroup meos_geo_base_comp
 * @brief Return true if the geometries/geographies are equal, false otherwise
 * @param[in] gs1,gs2 Geometries/geographies
 * @details The answer is read from the native DE-9IM intersection matrix, so a
 * circular arc is met on its own circle rather than on the chords a
 * linearization would put in its place
 * @note PostGIS function: @p ST_Equals(PG_FUNCTION_ARGS)
 * @csqlfn #Geom_equals()
 * @errval -1
 */
int
geo_equals(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, -1); VALIDATE_NOT_NULL(gs2, -1);
  if (! ensure_same_srid(gserialized_get_srid(gs1),
        gserialized_get_srid(gs2)))
    return -1;

  /* Empty == Empty */
  if ( gserialized_is_empty(gs1) && gserialized_is_empty(gs2) )
    return 1;

  /*
   * Short-circuit: If gs1 and gs2 do not have the same bounding box
   * we can return FALSE. The box of an arc is not its extent: a host stores
   * it on a rounded circumcentre, or on the chord where the cross product of
   * the arc lies below 1e-8 (#gserialized_hold_gbox), and
   * #lw_arc_calculate_gbox_cartesian_2d pads it past the arc, so one arc
   * spelled by two middle points may be stored with two boxes, and the test
   * is not taken where either value may carry one
   * (#gserialized_may_have_arc)
   */
  GBOX box1, box2;
  memset(&box1, 0, sizeof(GBOX));
  memset(&box2, 0, sizeof(GBOX));
  bool arc1 = gserialized_may_have_arc(gs1),
    arc2 = gserialized_may_have_arc(gs2);
  if (! arc1 && ! arc2 &&
      gserialized_get_gbox_p(gs1, &box1) && gserialized_get_gbox_p(gs2, &box2))
  {
    // ORIGINAL DEFINITION: TODO verify that the generalization to 3D is OK
    // if ( gbox_same_2d_float(&box1, &box2) == LW_FALSE )
    if ( gbox_same(&box1, &box2) == LW_FALSE )
      return 0;
  }

  /*
   * Short-circuit: if gs1 and gs2 are binary-equivalent, we can return
   * TRUE.  This is much faster than computing the intersection matrix.
   */
  if (VARSIZE(gs1) == VARSIZE(gs2) && ! memcmp(gs1, gs2, VARSIZE(gs1)))
      return 1;

  /* Where either value may carry an arc, two geometries are one point set
   * only where the box of the vertices of each (#gs_vertex_box), which lies
   * within its extent, lies within a box holding the other: the stored box of
   * a value that carries no arc, read first, and the box computed from the
   * arcs of one that may (#lw_arc_calculate_gbox_cartesian_2d), read on the
   * geometries the matrix reads */
  GBOX in1, in2;
  bool refute = (arc1 || arc2) && gs_vertex_box(gs1, &in1) &&
    gs_vertex_box(gs2, &in2);
  if (refute &&
      ((! arc2 && gserialized_get_gbox_p(gs2, &box2) &&
        ! gbox_contains_2d(&box2, &in1)) ||
       (! arc1 && gserialized_get_gbox_p(gs1, &box1) &&
        ! gbox_contains_2d(&box1, &in2))))
    return 0;

  /* Two geometries are equal where their interiors meet, neither interior
   * reaches the exterior of the other and neither boundary does, which is the
   * pattern the standard gives ST_Equals */
  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return -1;
  if (refute &&
      ((arc2 && lwgeom_calculate_gbox(geom2, &box2) == LW_SUCCESS &&
        ! gbox_contains_2d(&box2, &in1)) ||
       (arc1 && lwgeom_calculate_gbox(geom1, &box1) == LW_SUCCESS &&
        ! gbox_contains_2d(&box1, &in2))))
  {
    lwgeom_free(geom1); lwgeom_free(geom2);
    return 0;
  }
  char matrix[10];
  bool covered = meos_relate(geom1, geom2, matrix);
  uint8_t badtype = covered ? 0 : geo_unsupported_type(geom1, geom2);
  lwgeom_free(geom1); lwgeom_free(geom2);
  if (! covered)
  {
    geo_error_unsupported_type("equality", badtype);
    return -1;
  }
  return de9im_match(matrix, "T*F**FFF*") ? 1 : 0;
}

/*****************************************************************************
 * Functions borrowed from lwgeom_pg.c
 *****************************************************************************/

/**
 * @brief Utility method to call the serialization and then set the PgSQL
 * varsize header appropriately with the serialized size
 */
GSERIALIZED *
geom_serialize(LWGEOM *lwgeom)
{
  size_t ret_size;
  GSERIALIZED *result = gserialized_from_lwgeom(lwgeom, &ret_size);
  /* The error of a geometry that has no serialized form is already raised */
  if (! result)
    return NULL;
  SET_VARSIZE(result, ret_size);
  geo_zero_canon(result);
  return result;
}

/**
 * @brief Utility method to call the serialization and then set the PgSQL
 * varsize header appropriately with the serialized size
 */
GSERIALIZED *
geog_serialize(LWGEOM *lwgeom)
{
  /** Force to geodetic in case it's not **/
  lwgeom_set_geodetic(lwgeom, true);
  size_t ret_size;
  GSERIALIZED *result = gserialized_from_lwgeom(lwgeom, &ret_size);
  /* The error of a geometry that has no serialized form is already raised */
  if (! result)
    return NULL;
  /** Set geodetic **/
  FLAGS_SET_GEODETIC(result->gflags, 1);
  SET_VARSIZE(result, ret_size);
  geo_zero_canon(result);
  return result;
}


/*****************************************************************************
 * Functions adapted from lwgeom_transform.c
 *****************************************************************************/

/**
 * @ingroup meos_geo_base_srid
 * @brief Return the geometry/geography transformed to an SRID
 * @errval NULL
 * @param[in] gs Geometry/geography
 * @param[in] srid_to Target SRID
 * @note PostGIS function: @p transform(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_transform()
 */
GSERIALIZED *
geo_transform(const GSERIALIZED *gs, int32 srid_to)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (srid_to == SRID_UNKNOWN)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "geo_transform: %d is an invalid target SRID", SRID_UNKNOWN);
    return NULL;
  }

  int32_t srid_from = gserialized_get_srid(gs);

  if (srid_from == SRID_UNKNOWN)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "geo_transform: Input geometry has unknown (%d) SRID", SRID_UNKNOWN);
    return NULL;
  }
  /* A geography is transformed only into a lon/lat coordinate system, as a
   * geometry cast into a geography is */
  if (FLAGS_GET_GEODETIC(gs->gflags) && ! ensure_srid_is_latlong(srid_to))
    return NULL;

  /* Input SRID and output SRID are equal, noop */
  if (srid_from == srid_to)
    return geo_copy(gs);

  LWPROJ *pj;
  if (! lwproj_lookup(srid_from, srid_to, &pj))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "geo_transform: Error when getting projection.");
    return NULL;
  }

  /* now we have a geometry, and input/output PJ structs. */
  GSERIALIZED *gs1 = geo_copy(gs);
  LWGEOM *lwgeom = lwgeom_from_gserialized(gs1);
  if (! lwgeom)
  {
    pfree(gs1);
    return NULL;
  }
  if (lwgeom_transform(lwgeom, pj) == LW_FAILURE)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Coordinate transformation failed");
    lwgeom_free(lwgeom);
    pfree(gs1);
    return NULL;
  }
  lwgeom->srid = srid_to;

  /* Re-compute bbox if input had one (COMPUTE_BBOX TAINTING) */
  if (lwgeom->bbox)
  {
    lwgeom_refresh_bbox(lwgeom);
  }

  GSERIALIZED *result = geo_serialize(lwgeom);
  lwgeom_free(lwgeom);
  pfree(gs1);
  return result; /* new geometry */
}

/**
 * @ingroup meos_geo_base_srid
 * @brief Return a geometry/geography transformed to another SRID using a pipeline
 * @param[in] gs Geometry/geography
 * @param[in] pipelinestr Pipeline string
 * @param[in] srid Target SRID, may be @p SRID_UNKNOWN
 * @param[in] is_forward True when the transformation is forward
 * @note PostGIS function: @p transform_pipeline_geom(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_transform_pipeline()
 */
GSERIALIZED *
geo_transform_pipeline(const GSERIALIZED *gs, const char *pipelinestr,
  int32 srid, bool is_forward)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL); VALIDATE_NOT_NULL(pipelinestr, NULL);
  /* The SRID may be SRID_UNKNOWN: the pipeline string itself states the
   * destination coordinate reference system, as for
   * #tspatial_transform_pipeline. A geography is transformed only into a
   * lon/lat coordinate system */
  if (FLAGS_GET_GEODETIC(gs->gflags) && srid != SRID_UNKNOWN &&
      ! ensure_srid_is_latlong(srid))
    return NULL;

  GSERIALIZED *gs1 = geo_copy(gs);
  LWGEOM *geom = lwgeom_from_gserialized(gs1);
  if (! geom)
  {
    pfree(gs1);
    return NULL;
  }
  int rv = lwgeom_transform_pipeline(geom, pipelinestr, is_forward);
  if (rv == LW_FAILURE)
  {
    lwgeom_free(geom); pfree(gs1);
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Coordinate transformation failed");
    return NULL;
  }

  /* Re-compute bbox if input had one (COMPUTE_BBOX TAINTING) */
  geom->srid = srid;
  if (geom->bbox)
    lwgeom_refresh_bbox(geom);

  GSERIALIZED *result = geo_serialize(geom);
  lwgeom_free(geom); pfree(gs1);
  return (result); /* new geometry */
}

/*****************************************************************************
 * Functions adapted from geography_centroid.c
 *****************************************************************************/

/**
 * @brief Convert lonlat coordinates to Cartesien coordinates
 */
POINT3D *
lonlat_to_cart(const double_t raw_lon, const double_t raw_lat)
{
  POINT3D *point = lwalloc(sizeof(POINT3D));
  // prepare coordinate for trigonometric functions from [-90, 90] -> [0, pi]
  double_t lat = (raw_lat + 90) / 180 * M_PI;
  // prepare coordinate for trigonometric functions from [-180, 180] -> [-pi, pi]
  double_t lon = raw_lon / 180 * M_PI;
  /* calculate value only once */
  double_t sin_lat = sinl(lat);
  /* convert to 3D cartesian coordinates */
  point->x = sin_lat * cosl(lon);
  point->y = sin_lat * sinl(lon);
  point->z = cosl(lat);
  return point;
}

/**
 * @brief Convert Cartesian coordinates to LWPOINT
 */
LWPOINT *
cart_to_lwpoint(const double_t x_sum, const double_t y_sum,
  const double_t z_sum, const double_t weight_sum, const int32_t srid)
{
  double_t x = x_sum / weight_sum;
  double_t y = y_sum / weight_sum;
  double_t z = z_sum / weight_sum;
  /* x-y-z vector length */
  double_t r = sqrtl(powl(x, 2) + powl(y, 2) + powl(z, 2));
  double_t lon = atan2l(y, x) * 180 / M_PI;
  double_t lat = acosl(z / r) * 180 / M_PI - 90;
  return lwpoint_make2d(srid, lon, lat);
}

/**
 * @brief Convert lat-lon-points to x-y-z-coordinates, calculate a weighted
 * average point and return lat-lon-coordinated
 */
LWPOINT *
geography_centroid_from_wpoints(const int32_t srid, const POINT3DM *points,
  const uint32_t size)
{
  double_t x_sum = 0;
  double_t y_sum = 0;
  double_t z_sum = 0;
  double_t weight_sum = 0;
  for (uint32_t i = 0; i < size; i++ )
  {
    POINT3D *point = lonlat_to_cart(points[i].x, points[i].y);
    double_t weight = points[i].m;
    x_sum += point->x * weight;
    y_sum += point->y * weight;
    z_sum += point->z * weight;
    weight_sum += weight;
    lwfree(point);
  }
  return cart_to_lwpoint(x_sum, y_sum, z_sum, weight_sum, srid);
}

/**
 * @brief Split lines into segments and calculate with middle of segment as
 * weighted point
 */
LWPOINT *
geography_centroid_from_mline(const LWMLINE* mline, SPHEROID *s)
{
  double_t tolerance = 0.0;
  uint32_t size = 0;
  uint32_t i, k, j = 0;
  POINT3DM* points;
  LWPOINT* result;

  /* get total number of points */
  for (i = 0; i < mline->ngeoms; i++)
    size += (mline->geoms[i]->points->npoints - 1) * 2;
  points = palloc(size*sizeof(POINT3DM));
  for (i = 0; i < mline->ngeoms; i++)
  {
    LWLINE* line = mline->geoms[i];
    /* add both points of line segment as weighted point */
    for (k = 0; k < line->points->npoints - 1; k++)
    {
      const POINT2D* p1 = getPoint2d_cp(line->points, k);
      const POINT2D* p2 = getPoint2d_cp(line->points, k+1);
      double_t weight;

      /* use line-segment length as weight */
      LWPOINT* lwp1 = lwpoint_make2d(mline->srid, p1->x, p1->y);
      LWPOINT* lwp2 = lwpoint_make2d(mline->srid, p2->x, p2->y);
      LWGEOM* lwgeom1 = lwpoint_as_lwgeom(lwp1);
      LWGEOM* lwgeom2 = lwpoint_as_lwgeom(lwp2);
      lwgeom_set_geodetic(lwgeom1, LW_TRUE);
      lwgeom_set_geodetic(lwgeom2, LW_TRUE);

      /* use point distance as weight */
      weight = lwgeom_distance_spheroid(lwgeom1, lwgeom2, s, tolerance);
      points[j].x = p1->x;
      points[j].y = p1->y;
      points[j].m = weight;
      j++;
      points[j].x = p2->x;
      points[j].y = p2->y;
      points[j].m = weight;
      j++;
      lwgeom_free(lwgeom1);
      lwgeom_free(lwgeom2);
    }
  }

  result = geography_centroid_from_wpoints(mline->srid, points, size);
  pfree(points);
  return result;
}

/**
 * @brief Split polygons into triangles and use centroid of the triangle with
 * the triangle area as weight to calculate the centroid of a (multi)polygon
 */
LWPOINT *
geography_centroid_from_mpoly(const LWMPOLY* mpoly, bool use_spheroid,
  SPHEROID *s)
{
  uint32_t size = 0;
  uint32_t i, ir, ip, j = 0;
  POINT3DM* points;
  POINT4D* reference_point = NULL;
  LWPOINT* result = NULL;

  for (ip = 0; ip < mpoly->ngeoms; ip++)
    for (ir = 0; ir < mpoly->geoms[ip]->nrings; ir++)
      size += mpoly->geoms[ip]->rings[ir]->npoints - 1;

  points = palloc(size*sizeof(POINT3DM));

  /* use first point as reference to create triangles */
  reference_point = (POINT4D*) getPoint2d_cp(mpoly->geoms[0]->rings[0], 0);

  for (ip = 0; ip < mpoly->ngeoms; ip++)
  {
    LWPOLY* poly = mpoly->geoms[ip];
    for (ir = 0; ir < poly->nrings; ir++)
    {
      POINTARRAY* ring = poly->rings[ir];

      /* split into triangles (two points + reference point) */
      for (i = 0; i < ring->npoints - 1; i++)
      {
        const POINT4D* p1 = (const POINT4D*) getPoint2d_cp(ring, i);
        const POINT4D* p2 = (const POINT4D*) getPoint2d_cp(ring, i+1);
        LWPOLY* poly_tri;
        LWGEOM* geom_tri;
        double_t weight;
        POINT3DM triangle[3];
        LWPOINT* tri_centroid;

        POINTARRAY* pa = ptarray_construct_empty(0, 0, 4);
        ptarray_insert_point(pa, p1, 0);
        ptarray_insert_point(pa, p2, 1);
        ptarray_insert_point(pa, reference_point, 2);
        ptarray_insert_point(pa, p1, 3);

        poly_tri = lwpoly_construct_empty(mpoly->srid, 0, 0);
        lwpoly_add_ring(poly_tri, pa);

        geom_tri = lwpoly_as_lwgeom(poly_tri);
        lwgeom_set_geodetic(geom_tri, LW_TRUE);

        /* Calculate the weight of the triangle. If counter clockwise,
         * the weight is negative (e.g. for holes in polygons) */

        if (use_spheroid)
          weight = lwgeom_area_spheroid(geom_tri, s);
        else
          weight = lwgeom_area_sphere(geom_tri, s);


        triangle[0].x = p1->x;
        triangle[0].y = p1->y;
        triangle[0].m = 1;

        triangle[1].x = p2->x;
        triangle[1].y = p2->y;
        triangle[1].m = 1;

        triangle[2].x = reference_point->x;
        triangle[2].y = reference_point->y;
        triangle[2].m = 1;

        /* get center of triangle */
        tri_centroid = geography_centroid_from_wpoints(mpoly->srid, triangle, 3);

        points[j].x = lwpoint_get_x(tri_centroid);
        points[j].y = lwpoint_get_y(tri_centroid);
        points[j].m = weight;
        j++;

        lwpoint_free(tri_centroid);
        lwgeom_free(geom_tri);
       }
    }
  }
  result = geography_centroid_from_wpoints(mpoly->srid, points, size);
  pfree(points);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_accessor
 * @brief Return the centroid of a geometry
 * @note PostGIS function: @p geography_centroid(PG_FUNCTION_ARGS).
 */
GSERIALIZED *
geog_centroid(const GSERIALIZED *gs, bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_geodetic_geo(gs))
    return NULL;

  LWGEOM *lwgeom_out = NULL;
  LWPOINT *lwpoint_out = NULL;
  GSERIALIZED *g_out = NULL;
  SPHEROID s;

  /* Get our geometry object loaded into memory. */
  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;
  int32_t srid = lwgeom_get_srid(lwgeom);

  /* on empty input, return empty output */
  if (gserialized_is_empty(gs))
  {
    LWCOLLECTION *empty = lwcollection_construct_empty(COLLECTIONTYPE, srid,
      0, 0);
    lwgeom_out = lwcollection_as_lwgeom(empty);
    g_out = geo_serialize(lwgeom_out);
    lwgeom_free(lwgeom_out); lwgeom_free(lwgeom);
    return g_out;
  }

  /* Initialize spheroid */
  geog_measure_spheroid(srid, use_spheroid, &s);

  switch (lwgeom_get_type(lwgeom))
  {
    case POINTTYPE:
    {
      /* centroid of a point is itself */
      lwgeom_free(lwgeom);
      return geo_copy(gs);
    }
    case MULTIPOINTTYPE:
    {
      LWMPOINT* mpoints = lwgeom_as_lwmpoint(lwgeom);

      /* average between all points */
      uint32_t size = mpoints->ngeoms;
      POINT3DM* points = palloc(size*sizeof(POINT3DM));
      for (uint32_t i = 0; i < size; i++)
      {
        points[i].x = lwpoint_get_x(mpoints->geoms[i]);
        points[i].y = lwpoint_get_y(mpoints->geoms[i]);
        points[i].m = 1;
      }
      lwpoint_out = geography_centroid_from_wpoints(srid, points, size);
      pfree(points);
      break;
    }
    case LINETYPE:
    {
      LWLINE* line = lwgeom_as_lwline(lwgeom);

      /* reuse mline function */
      LWMLINE* mline = lwmline_construct_empty(srid, 0, 0);
      lwmline_add_lwline(mline, line);

      lwpoint_out = geography_centroid_from_mline(mline, &s);
      /* #lwmline_add_lwline stores the line it is given rather than copying
       * it, so this releases the operand along with the collection holding
       * it and the release below must not reach it a second time */
      lwmline_free(mline);
      lwgeom = NULL;
      break;
    }
    case MULTILINETYPE:
    {
      const LWMLINE *mline = lwgeom_as_lwmline(lwgeom);
      lwpoint_out = geography_centroid_from_mline(mline, &s);
      break;
    }
    case POLYGONTYPE:
    {
      LWPOLY* poly = lwgeom_as_lwpoly(lwgeom);
      /* reuse mpoly function */
      LWMPOLY* mpoly = lwmpoly_construct_empty(srid, 0, 0);
      lwmpoly_add_lwpoly(mpoly, poly);
      lwpoint_out = geography_centroid_from_mpoly(mpoly, use_spheroid, &s);
      /* #lwmpoly_add_lwpoly stores the polygon it is given rather than
       * copying it, so this releases the operand along with the collection
       * holding it and the release below must not reach it a second time */
      lwmpoly_free(mpoly);
      lwgeom = NULL;
      break;
    }
    case MULTIPOLYGONTYPE:
    {
      const LWMPOLY *mpoly = lwgeom_as_lwmpoly(lwgeom);
      lwpoint_out = geography_centroid_from_mpoly(mpoly, use_spheroid, &s);
      break;
    }
    default:
    {
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "ST_Centroid(geography) unhandled geography type");
      lwgeom_free(lwgeom);
      return NULL;
    }
  }
  lwgeom_out = lwpoint_as_lwgeom(lwpoint_out);
  g_out = geo_serialize(lwgeom_out);
  /* MEOS: the centroid point is built without the geodetic flag, which is
   * copied from the input */
  FLAGS_SET_GEODETIC(g_out->gflags, FLAGS_GET_GEODETIC(gs->gflags));
  lwgeom_free(lwgeom_out); lwgeom_free(lwgeom);
  return g_out;
}

/*****************************************************************************
 * Functions adapted from geography_measurement.c
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_base_accessor
 * @brief Return the area of a geography in square meters
 * @param[in] gs Geography
 * @param[in] use_spheroid True when using a spheroid
 * @note An area is never negative, so -1.0 states an error
 * @errval -1.0
 * @note PostGIS function: @p geography_area(PG_FUNCTION_ARGS)
 */
double
geog_area(const GSERIALIZED *gs, bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_geodetic_geo(gs))
    return -1.0;

  LWGEOM *lwgeom = NULL;
  GBOX gbox;
  double area;

  lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return -1.0;

  /* EMPTY things have no area */
  if ( lwgeom_is_empty(lwgeom) )
  {
    lwgeom_free(lwgeom);
    return 0.0;
  }

  if ( lwgeom->bbox )
    gbox = *(lwgeom->bbox);
  else
    lwgeom_calculate_gbox_geodetic(lwgeom, &gbox);

#ifndef PROJ_GEODESIC
  /* Test for cases that are currently not handled by spheroid code */
  if ( use_spheroid )
  {
    /* We can't circle the poles right now */
    if ( FP_GTEQ(gbox.zmax,1.0) || FP_LTEQ(gbox.zmin,-1.0) )
      use_spheroid = LW_FALSE;
    /* We can't cross the equator right now */
    if ( gbox.zmax > 0.0 && gbox.zmin < 0.0 )
      use_spheroid = LW_FALSE;
  }
#endif /* ifndef PROJ_GEODESIC */

  /* Initialize spheroid */
  SPHEROID s;
  geog_measure_spheroid(gserialized_get_srid(gs), use_spheroid, &s);

  /* Calculate the area */
  if ( use_spheroid )
    area = lwgeom_area_spheroid(lwgeom, &s);
  else
    area = lwgeom_area_sphere(lwgeom, &s);

  /* Clean up */
  lwgeom_free(lwgeom);

  /* Something went wrong... */
  if ( area < 0.0 )
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "lwgeom_area_spheroid returned length < 0.0");
    return -1.0;
  }

  return area;
}

/**
 * @ingroup meos_internal_geo_base_accessor
 * @brief Return the perimeter of a geography in meters
 * @param[in] gs Geography
 * @param[in] use_spheroid True when using a spheroid
 * @note A perimeter is never negative, so -1.0 states an error
 * @errval -1.0
 * @note PostGIS function: @p geography_perimeter(PG_FUNCTION_ARGS)
 */
double
geog_perimeter(const GSERIALIZED *gs, bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_geodetic_geo(gs))
    return -1.0;

  LWGEOM *lwgeom = NULL;
  double length;
  int type;

  /* Only return for area features. */
  type = gserialized_get_type(gs);
  if (type != POLYGONTYPE && type != MULTIPOLYGONTYPE &&
      type != COLLECTIONTYPE)
    return 0.0;

  lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return -1.0;

  /* EMPTY things have no perimeter */
  if ( lwgeom_is_empty(lwgeom) )
  {
    lwgeom_free(lwgeom);
    return 0.0;
  }

  /* Initialize spheroid */
  SPHEROID s;
  geog_measure_spheroid(gserialized_get_srid(gs), use_spheroid, &s);

  /* Calculate the length */
  length = lwgeom_length_spheroid(lwgeom, &s);
  lwgeom_free(lwgeom);

  /* Something went wrong... */
  if ( length < 0.0 )
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "lwgeom_perimeter_spheroid returned length < 0.0");
    return -1.0;
  }

  return length;
}

/**
 * @ingroup meos_internal_geo_base_accessor
 * @brief Return double length in meters
 * @param[in] gs Geography
 * @param[in] use_spheroid True when using a spheroid
 * @note A length is never negative, so -1.0 states an error
 * @errval -1.0
 * @note PostGIS function: @p geography_length(PG_FUNCTION_ARGS)
 */
double
geog_length(const GSERIALIZED *gs, bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_geodetic_geo(gs))
    return -1.0;

  /* EMPTY things have no length */
  int32 geo_type = gserialized_get_type(gs);
  if (gserialized_is_empty(gs) || geo_type == POLYGONTYPE ||
      geo_type == MULTIPOLYGONTYPE)
    return 0.0;

  /* Get our geometry object loaded into memory. */
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return -1.0;

  /* Initialize spheroid */
  SPHEROID s;
  geog_measure_spheroid(gserialized_get_srid(gs), use_spheroid, &s);

  /* Calculate the length */
  double length = lwgeom_length_spheroid(geom, &s);
  lwgeom_free(geom);

  /* Something went wrong... */
  if ( length < 0.0 )
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "lwgeom_length_spheroid returned length < 0.0");
    return -1.0;
  }

  return length;
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return the length of a geometry or a geography, the one of a
 * geography in meters
 * @details A geometry is measured as #geom_length measures it and a geography
 * as #geog_length measures it, on the spheroid or on the sphere as the PostGIS
 * function @p ST_Length over a geography chooses, the earth model being an
 * argument as in #stbox_area
 * @param[in] gs Geometry or geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @note A length is never negative, so -1.0 states an error
 * @errval -1.0
 * @csqlfn #Geo_length()
 */
double
geo_length(const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  return FLAGS_GET_GEODETIC(gs->gflags) ? geog_length(gs, spheroid) :
    geom_length(gs);
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return the area of a geometry or a geography, the one of a geography in square meters
 * @details A geometry is measured as #geom_area measures it and a geography
 * as #geog_area measures it, on the spheroid or on the sphere as the PostGIS
 * function @p ST_Area over a geography chooses, the earth model being an
 * argument as in #geo_length
 * @param[in] gs Geometry or geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @note An area is never negative, so -1.0 states an error
 * @errval -1.0
 * @csqlfn #Geo_area()
 */
double
geo_area(const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  return FLAGS_GET_GEODETIC(gs->gflags) ? geog_area(gs, spheroid) :
    geom_area(gs);
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return the perimeter of a geometry or a geography, the one of a geography in meters
 * @details A geometry is measured as #geom_perimeter measures it and a geography
 * as #geog_perimeter measures it, on the spheroid or on the sphere as the PostGIS
 * function @p ST_Perimeter over a geography chooses, the earth model being an
 * argument as in #geo_length
 * @param[in] gs Geometry or geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @note A perimeter is never negative, so -1.0 states an error
 * @errval -1.0
 * @csqlfn #Geo_perimeter()
 */
double
geo_perimeter(const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1.0);
  return FLAGS_GET_GEODETIC(gs->gflags) ? geog_perimeter(gs, spheroid) :
    geom_perimeter(gs);
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return the centroid of a geometry or a geography
 * @details A geometry is measured as #geom_centroid measures it and a geography
 * as #geog_centroid measures it, on the spheroid or on the sphere as the PostGIS
 * function @p ST_Centroid over a geography chooses, the earth model being an
 * argument as in #geo_length
 * @param[in] gs Geometry or geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @errval NULL
 * @csqlfn #Geo_centroid()
 */
GSERIALIZED *
geo_centroid(const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  return FLAGS_GET_GEODETIC(gs->gflags) ? geog_centroid(gs, spheroid) :
    geom_centroid(gs);
}

/**
 * @ingroup meos_geo_base_dist
 * @brief Return the distance of two geometries or two geographies
 * @details Two geometries are measured as #geom_distance measures them and two
 * geographies as #geog_distance measures them, on the spheroid or on the sphere as
 * the PostGIS function @p ST_Distance over geographies chooses, the earth model
 * being an argument as in #geo_length
 * @param[in] gs1,gs2 Geometries or geographies
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 * @csqlfn #Geo_distance()
 */
double
geo_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return -1.0;
  return FLAGS_GET_GEODETIC(gs1->gflags) ? geog_distance(gs1, gs2, spheroid) :
    geom_distance(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_dist
 * @brief Return the shortest line of two geometries or two geographies
 * @details Two geometries are measured as #geom_shortestline measures them and two
 * geographies as #geog_shortestline measures them, on the spheroid or on the sphere as
 * the PostGIS function @p ST_ShortestLine over geographies chooses, the earth model
 * being an argument as in #geo_length
 * @param[in] gs1,gs2 Geometries or geographies
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @errval NULL
 * @csqlfn #Geo_shortestline()
 */
GSERIALIZED *
geo_shortestline(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return NULL;
  return FLAGS_GET_GEODETIC(gs1->gflags) ? geog_shortestline(gs1, gs2, spheroid) :
    geom_shortestline(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_dist
 * @brief Return the maximum distance of two geometries
 * @details Two geometries are measured as #geom_max_distance measures them,
 * in 3D when both have Z and in 2D otherwise. A geography has no maximum
 * distance in PostGIS, so it is refused
 * @param[in] gs1,gs2 Geometries
 * @note PostGIS functions: @p ST_MaxDistance(geometry, geometry),
 * @p ST_3DMaxDistance(geometry, geometry)
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 * @csqlfn #Geo_max_distance()
 */
double
geo_max_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return -1.0;
  return geom_max_distance(gs1, gs2);
}

/*****************************************************************************
 * Spatial relationships of two geometries or two geographies: each public
 * function tests its arguments once and chooses between the geodetic
 * computation of its geog_ twin and the planar one of its geom_ twin, the
 * latter in 3D when both geometries have Z and in 2D otherwise
 *****************************************************************************/

/**
 * @ingroup meos_geo_base_rel
 * @brief Return true if two geometries or two geographies intersect
 * @details Two geometries intersect as #geom_intersects decides it, in 3D
 * when both have Z and in 2D otherwise, and two geographies as
 * #geog_intersects decides it, on the spheroid or on the sphere
 * @param[in] gs1,gs2 Geometries or geographies
 * @param[in] spheroid True when deciding on the spheroid, false on the
 * sphere; read for geographies only
 * @note PostGIS functions: @p ST_Intersects(geometry, geometry),
 * @p ST_3DIntersects(geometry, geometry), @p ST_Intersects(geography,
 * geography); on two geometries with Z the answer is that of
 * @p ST_3DIntersects, where @p ST_Intersects answers in 2D
 * @errval false
 * @csqlfn #Geo_intersects()
 */
bool
geo_intersects(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return false;
  return FLAGS_GET_GEODETIC(gs1->gflags) ?
    geog_intersects(gs1, gs2, spheroid) : geom_intersects(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_rel
 * @brief Return true if two geometries or two geographies are disjoint
 * @details Two geometries are disjoint as #geom_disjoint decides it, in 3D
 * when both have Z and in 2D otherwise, and two geographies as
 * #geog_disjoint decides it, on the spheroid or on the sphere
 * @param[in] gs1,gs2 Geometries or geographies
 * @param[in] spheroid True when deciding on the spheroid, false on the
 * sphere; read for geographies only
 * @note PostGIS function: @p ST_Disjoint(geometry, geometry); on two
 * geometries with Z the answer is the negation of @p ST_3DIntersects
 * @errval false
 * @csqlfn #Geo_disjoint()
 */
bool
geo_disjoint(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return false;
  return FLAGS_GET_GEODETIC(gs1->gflags) ?
    geog_disjoint(gs1, gs2, spheroid) : geom_disjoint(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_rel
 * @brief Return true if two geometries or two geographies are within a
 * distance
 * @details Two geometries are within the distance as #geom_dwithin decides
 * it, in 3D when both have Z and in 2D otherwise, and two geographies as
 * #geog_dwithin decides it, on the spheroid or on the sphere
 * @param[in] gs1,gs2 Geometries or geographies
 * @param[in] dist Distance
 * @param[in] spheroid True when deciding on the spheroid, false on the
 * sphere; read for geographies only
 * @note PostGIS functions: @p ST_DWithin(geometry, geometry, float8),
 * @p ST_3DDWithin(geometry, geometry, float8), @p ST_DWithin(geography,
 * geography, float8, boolean); on two geometries with Z the answer is that of
 * @p ST_3DDWithin
 * @errval false
 * @csqlfn #Geo_dwithin()
 */
bool
geo_dwithin(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_finite(dist))
    return false;
  return FLAGS_GET_GEODETIC(gs1->gflags) ?
    geog_dwithin(gs1, gs2, dist, spheroid) : geom_dwithin(gs1, gs2, dist);
}

/**
 * @ingroup meos_geo_base_rel
 * @brief Return true if the first geometry or geography contains the second
 * one
 * @details Two geometries are decided as #geom_contains decides them, in 2D,
 * a geometry with Z being refused, and two geographies as #geog_contains
 * decides them
 * @param[in] gs1,gs2 Geometries or geographies
 * @note PostGIS function: @p ST_Contains(geometry, geometry)
 * @errval false
 * @csqlfn #Geo_contains()
 */
bool
geo_contains(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return false;
  return FLAGS_GET_GEODETIC(gs1->gflags) ? geog_contains(gs1, gs2) :
    geom_contains(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_rel
 * @brief Return true if the first geometry or geography covers the second
 * one
 * @details Two geometries are decided as #geom_covers decides them, in 2D,
 * a geometry with Z being refused, and two geographies as #geog_covers
 * decides them
 * @param[in] gs1,gs2 Geometries or geographies
 * @note PostGIS functions: @p ST_Covers(geometry, geometry),
 * @p ST_Covers(geography, geography)
 * @errval false
 * @csqlfn #Geo_covers()
 */
bool
geo_covers(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return false;
  return FLAGS_GET_GEODETIC(gs1->gflags) ? geog_covers(gs1, gs2) :
    geom_covers(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_rel
 * @brief Return true if two geometries or two geographies touch
 * @details Two geometries are decided as #geom_touches decides them, in 2D,
 * a geometry with Z being refused, and two geographies as #geog_touches
 * decides them
 * @param[in] gs1,gs2 Geometries or geographies
 * @note PostGIS function: @p ST_Touches(geometry, geometry)
 * @errval false
 * @csqlfn #Geo_touches()
 */
bool
geo_touches(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return false;
  return FLAGS_GET_GEODETIC(gs1->gflags) ? geog_touches(gs1, gs2) :
    geom_touches(gs1, gs2);
}

/**
 * @ingroup meos_geo_base_rel
 * @brief Return the DE-9IM intersection matrix of two geometries
 * @details The matrix is computed as #geom_relate computes it. The matrix of
 * two geographies needs the planar DE-9IM, which PostGIS does not define on
 * the ellipsoid, so a geography is refused
 * @param[in] gs1,gs2 Geometries
 * @param[out] size_out Size of the result
 * @note PostGIS function: @p ST_Relate(geometry, geometry)
 * @errval NULL
 * @csqlfn #Geo_relate()
 */
char *
geo_relate(const GSERIALIZED *gs1, const GSERIALIZED *gs2, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return NULL;
  return geom_relate(gs1, gs2, size_out);
}

/**
 * @ingroup meos_geo_base_rel
 * @brief Return true if the DE-9IM intersection matrix of two geometries
 * matches a pattern
 * @details The pattern is matched as #geom_relate_pattern matches it. A
 * geography is refused, as #geo_relate refuses it
 * @param[in] gs1,gs2 Geometries
 * @param[in] patt Pattern of nine symbols among T, F, *, 0, 1 and 2
 * @note PostGIS function: @p ST_Relate(geometry, geometry, text)
 * @errval false
 * @csqlfn #Geo_relate_pattern()
 */
bool
geo_relate_pattern(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  const char *patt)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_not_geodetic_geo(gs1))
    return false;
  return geom_relate_pattern(gs1, gs2, patt);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geographies are within a distance
 * @param[in] gs1,gs2 Geographies
 * @param[in] tolerance Tolerance
 * @param[in] use_spheroid True when using a spheroid
 * @note PostGIS function: @p geography_dwithin_uncached(PG_FUNCTION_ARGS)
 * where we use the WGS84 spheroid
 */
bool
geog_dwithin(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double tolerance,
  bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(tolerance))
    return false;
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_geodetic_geo(gs1))
    return false;

  /* Return FALSE on empty arguments. */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return false;

  /* Initialize spheroid */
  SPHEROID s;
  geog_measure_spheroid(gserialized_get_srid(gs1), use_spheroid, &s);

  /* The geodetic distance reads an LWGEOM and never an edge, so it borrows the
   * READING a relationship has already taken of these geometries. The spheroid
   * above is per call and per SRID, and is not what a geometry keeps. */
  void *ent1, *ent2;
  LWGEOM *made1, *made2;
  const LWGEOM *lwgeom1 = relate_ctx_borrow_geom(gs1, &ent1, &made1);
  const LWGEOM *lwgeom2 = relate_ctx_borrow_geom(gs2, &ent2, &made2);
  /* A kept geometry is read in the context that keeps it, as a relationship
   * reads it (#relate_ctx_borrow): liblwgeom attaches boxes to the geometry
   * it measures and to its parts, and they must live as long as the entry */
  MeosMemory *previous = meos_memory_switch(relate_ctx_memory());
  bool undecided = false;
  double distance = (lwgeom1 && lwgeom2) ?
    geog_distance_model(lwgeom1, lwgeom2, &s, tolerance, &undecided) : -1.0;
  /* The rounded distance of two points with heights decides past its own
   * error alone, and the squares of the exact values elsewhere */
  int within = -1;
  if (distance >= 0.0 && lwgeom1->type == POINTTYPE &&
      lwgeom2->type == POINTTYPE && FLAGS_GET_Z(lwgeom1->flags) &&
      FLAGS_GET_Z(lwgeom2->flags) &&
      fabs(distance - tolerance) <= 1e-6 + 1e-12 * distance)
  {
    POINT4D p1, p2;
    getPoint4d_p(((const LWPOINT *) lwgeom1)->point, 0, &p1);
    getPoint4d_p(((const LWPOINT *) lwgeom2)->point, 0, &p2);
    within = (tolerance < 0.0) ? 0 : geog_height_dwithin_at_exact(&p1,
      &p1, &p2, &p2, tolerance, 0.0, s.a, s.b, 1, 0, 1, 0);
    undecided = false;
  }
  meos_memory_switch(previous);

  /* Clean up */
  relate_ctx_return_geom(ent1);
  relate_ctx_return_geom(ent2);
  if (made1) lwgeom_free(made1);
  if (made2) lwgeom_free(made2);

  /* Something went wrong... should already be eloged, return FALSE */
  if (distance < 0.0)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "lwgeom_distance_spheroid returned negative!");
    return false;
  }
  if (within == 2)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "The distance of two geography points could not be decided");
    return false;
  }
  if (within >= 0)
    return within == 1;
  if (undecided && distance > tolerance)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Whether two geography lines meet at one height is undecided");
    return false;
  }

  return (distance <= tolerance);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the geographies intersect
 * @param[in] gs1,gs2 Geographies
 * @param[in] use_spheroid True when using a spheroid
 * @note PostGIS function: @p geography_intersects(PG_FUNCTION_ARGS)
 */
bool
geog_intersects(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  bool use_spheroid)
{
  return geog_dwithin(gs1, gs2, 0.0, use_spheroid);
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the geographies are disjoint
 * @details The negation of #geog_intersects, which the temporal disjoint of
 * two geographies applies at every instant
 * @param[in] gs1,gs2 Geographies
 * @param[in] use_spheroid True when using a spheroid
 * @errval false
 */
bool
geog_disjoint(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_geodetic_geo(gs1))
    return false;
  return ! geog_dwithin(gs1, gs2, 0.0, use_spheroid);
}

/*****************************************************************************
 * The cover of a position by a geography polygon, exact on the degrees
 *
 * A polygon covers a position on one of its edges, the shorter great-circle
 * arc between two vertices, and a position inside it: one that the arc to a
 * position outside the polygon crosses an odd number of edges for, the
 * crossing of two arcs decided by the four signs S2 reads, every sign exact
 * on the degrees (#geodetic_side). The position outside is that of PostGIS
 * (#lwpoly_pt_outside), which states which side of its rings is the polygon:
 * outside its geodetic box, or, for a polygon whose box holds the sphere, to
 * the right of its first edge, its outer ring read counterclockwise; where it
 * meets an edge or a vertex the arc would cross, a position next to it is
 * taken.
 *****************************************************************************/

/* The margin by which the geodetic box of a polygon is grown, far above the
 * rounding of the box and of a geodetic position */
#define GEOG_COVER_BOX_MARGIN 0x1p-30
/* The number of positions outside a polygon the crossing parity tries */
#define GEOG_COVER_TRIES 16

/** @brief A geography polygon read once for the positions it is asked to
 * cover */
struct GeogPolyCover
{
  int nrings;
  int *start;        /**< First vertex of each ring, then the vertex count */
  POINT2D *pts;      /**< Vertices, the closing one of each ring omitted */
  double *vec;       /**< Their bounded unit vectors, four doubles each,
                          each read when a position first needs it */
  double *lz;        /**< The sines and the cosines of their latitudes and
                          their bounds, four doubles each, read likewise */
  unsigned char *known;  /**< Which of the two each vertex holds: 1 for its
                          vector, 2 for its latitude (#GeogReading) */
  GBOX box;          /**< Geodetic box, grown by #GEOG_COVER_BOX_MARGIN */
  POINT2D out;       /**< Position outside the polygon */
  double vout[4];    /**< Its bounded unit vector */
  bool out_in_box;   /**< The position outside lies in the box */
  int pole;          /**< The pole the meridian of a position reaches outside
                          the polygon (#geog_cover_pole), 0 for none */
  double *ec;        /**< Middle longitude of each edge, from the vertex of
                          its index to the next (#geog_cover_spans) */
  double *ew;        /**< Its half width, widened by a margin */
  double slo, shi;   /**< Least and greatest longitudes the spans reach */
  bool sok;          /**< Every span is finite and within [-180, 180] */
};

/**
 * @brief Return 1 where a position lies on the edge from A to B, the shorter
 * great-circle arc between them, ends included, 0 where it does not, and 2
 * where an exact sign is undecided at the greatest precision
 * @details A position on the great circle of the edge lies on it where it
 * lies on the side of each end that the other end lies on
 * (#geodetic_order_sign)
 * @param[in] a,b Ends of the edge
 * @param[in] va,vb Their bounded unit vectors (#lonlat_vector_bounded)
 * @param[in] p Position
 * @param[in] vp Its bounded unit vector
 * @param[out] side The side of the great circle of the edge on which the
 * position lies (#geodetic_side), 0 where it lies on it, at an end, or on an
 * edge of one position
 */
static int
geog_edge_holds(const POINT2D *a, const POINT2D *b, const double *va,
  const double *vb, const POINT2D *p, const double *vp, int *side)
{
  *side = 0;
  if (lonlat_same_position(a, p, false) || lonlat_same_position(b, p, false))
    return 1;
  if (lonlat_same_position(a, b, false))
    return 0;
  *side = geodetic_side(a, b, p, va, vb, vp);
  if (*side == 2)
    return 2;
  if (*side != 0 || lonlat_same_position(a, p, true) ||
      lonlat_same_position(b, p, true))
    return 0;
  int o1 = geodetic_order_sign(a, b, p), o2 = geodetic_order_sign(b, a, p);
  if (o1 == 2 || o2 == 2)
    return 2;
  return (o1 > 0 && o2 > 0) ? 1 : 0;
}

/**
 * @brief Return 1 where a position lies on the edge from A to B, the shorter
 * great-circle arc between them, ends included, 0 where it does not, and 2
 * where an exact sign is undecided at the greatest precision
 * (#geog_edge_holds), the unit vectors read from the degrees
 * @param[in] a,b Ends of the edge
 * @param[in] p Position
 */
int
geog_edge_holds_lonlat(const POINT2D *a, const POINT2D *b, const POINT2D *p)
{
  double va[4], vb[4], vp[4];
  lonlat_vector_bounded(a->x, a->y, va);
  lonlat_vector_bounded(b->x, b->y, vb);
  lonlat_vector_bounded(p->x, p->y, vp);
  int side;
  return geog_edge_holds(a, b, va, vb, p, vp, &side);
}

/**
 * @brief Return false where two consecutive vertices of a point array are
 * antipodal: such an edge has no one great circle
 * @errval false
 */
static bool
geog_ptarray_no_antipodal_edge(const POINTARRAY *pa)
{
  if (pa->npoints < 2)
    return true;
  /* The vertices are read in place, each a POINT2D at the head of its point
   * (#geog_ring_meridian) */
  const char *base = (const char *) getPoint2d_cp(pa, 0);
  size_t stride = ptarray_point_size(pa);
  for (uint32_t i = 0; i + 1 < pa->npoints; i++)
  {
    const POINT2D *a = (const POINT2D *) (base + i * stride),
      *b = (const POINT2D *) (base + (i + 1) * stride);
    if (lonlat_same_position(a, b, true))
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "An edge between two antipodal positions has no one great circle");
      return false;
    }
  }
  return true;
}

/* The slots of one reading of a vertex or a position: its bounded unit
 * vector (#lonlat_vector_bounded), the sine and the cosine of its latitude
 * with their bounds (#lat_sincos_bounded), and which of the two it holds, 1
 * for the vector and 2 for the latitude, each read when first asked for */
typedef struct
{
  double *vec;
  double *lat;
  unsigned char *known;
} GeogReading;

/* The bounded unit vector of a reading, read when first asked for, from the
 * sine and the cosine of its latitude where those are read */
static const double *
geog_reading_vec(GeogReading r, const POINT2D *pt)
{
  if (! (*r.known & 1))
  {
    if (*r.known & 2)
      lonlat_vector_bounded_lat(pt->x, r.lat, r.vec);
    else
      lonlat_vector_bounded(pt->x, pt->y, r.vec);
    *r.known |= 1;
  }
  return r.vec;
}

/* The sine and the cosine of the latitude of a reading with their bounds,
 * read when first asked for */
static const double *
geog_reading_lat(GeogReading r, const POINT2D *pt)
{
  if (! (*r.known & 2))
  {
    lat_sincos_bounded(pt->y, r.lat);
    *r.known |= 2;
  }
  return r.lat;
}

/* The reading of the vertex @p i of the readings a cover keeps for a ring,
 * @p st being the reading of its first vertex */
static inline GeogReading
geog_store_reading(const GeogReading *st, int i)
{
  GeogReading r = { &st->vec[4 * i], &st->lat[4 * i], &st->known[i] };
  return r;
}

/* The readings a cover keeps for its vertices, the reading of its first
 * vertex, which #geog_store_reading offsets to any other */
static inline GeogReading
geog_cover_readings(const GeogPolyCover *pc)
{
  GeogReading all = { pc->vec, pc->lz, pc->known };
  return all;
}

/* The vertex after the vertex @p i of the ring @p r of a polygon */
static inline int
geog_cover_next(const GeogPolyCover *pc, int r, int i)
{
  return (i + 1 < pc->start[r + 1]) ? i + 1 : pc->start[r];
}

/* True where a geodetic box holds a bounded unit vector */
static bool
geog_cover_box_holds(const GBOX *box, const double *v)
{
  POINT3D q = { v[0], v[1], v[2] };
  return gbox_contains_point3d(box, &q);
}

/* Set in @p grown a geodetic box grown by #GEOG_COVER_BOX_MARGIN */
static void
geog_cover_grow(const GBOX *box, GBOX *grown)
{
  *grown = *box;
  gbox_expand_xyzm(grown, GEOG_COVER_BOX_MARGIN, GEOG_COVER_BOX_MARGIN,
    GEOG_COVER_BOX_MARGIN, 0.0);
}

/**
 * @brief Set the geodetic box of a polygon, the one it carries or else the
 * one computed from it, grown by #GEOG_COVER_BOX_MARGIN in @p grown
 */
static void
geog_cover_box(const LWPOLY *poly, GBOX *box, GBOX *grown)
{
  box->flags = 0;
  if (poly->bbox)
    *box = *poly->bbox;
  else
    lwgeom_calculate_gbox_geodetic((const LWGEOM *) poly, box);
  geog_cover_grow(box, grown);
}

/**
 * @brief Set the position outside a polygon (#lwpoly_pt_outside), read from
 * its geodetic box @p box computed once, which a shallow copy of the polygon
 * carries, and its bounded unit vector, and return true where the box
 * @p grown by #GEOG_COVER_BOX_MARGIN holds it
 */
static bool
geog_cover_outside(const LWPOLY *poly, const GBOX *box, const GBOX *grown,
  POINT2D *out, double *vout)
{
  LWPOLY boxed = *poly;
  boxed.bbox = (GBOX *) box;
  lwpoly_pt_outside(&boxed, out);
  lonlat_vector_bounded(out->x, out->y, vout);
  return geog_cover_box_holds(grown, vout);
}

/**
 * @brief Return the pole that the arc from a position along its meridian
 * reaches outside the geodetic box of a polygon, 1 for the north pole and -1
 * for the south one, and 0 where neither lies outside it or where the sphere
 * outside it is not one piece
 * @details The sphere outside a box is the union of the caps beyond its six
 * faces, {x > xmax}, {x < xmin} and so on, each one piece, two of them on
 * different axes, beyond the bounds s and t taken from 0 and up, meeting where
 * s^2 + t^2 < 1, read with a margin far above the rounding of the doubles.
 * Where every cap meets the others, the sphere outside the box is one piece,
 * which no edge of the polygon crosses, so that a pole outside the box lies
 * on the side of the rings of the position outside the polygon
 * (#lwpoly_pt_outside) wherever that position lies outside the box. The box
 * is grown by half of #GEOG_COVER_BOX_MARGIN, which leaves outside it any
 * position whose bounded unit vector lies outside the box grown by the whole
 * margin
 * @param[in] box Geodetic box of the polygon, not grown
 */
static int
geog_cover_pole(const GBOX *box)
{
  /* The box grown by half the margin, each bound moved outward as
   * #gbox_expand_xyzm moves it. The cap k holds the positions whose
   * coordinate k / 2, times the sign of the face, exceeds t[k]; it is empty
   * where t[k] >= 1 */
  const double d = GEOG_COVER_BOX_MARGIN / 2;
  const double t[6] = { box->xmax + d, - (box->xmin - d), box->ymax + d,
    - (box->ymin - d), box->zmax + d, - (box->zmin - d) };
  double s2[6];
  unsigned live = 0;
  for (int k = 0; k < 6; k++)
  {
    s2[k] = (t[k] > 0.0) ? t[k] * t[k] : 0.0;
    if (t[k] < 1.0)
      live |= 1u << k;
  }
  /* The caps are one piece, with no search, where the six are live and
   * either the two greatest of the squares of the three axes, each the
   * greater of its two caps, meet, so that every two caps on different axes
   * meet, since a rounded sum grows with each of its terms; or each axis has
   * a cap of square 0, the box on one side of each axis, these three caps
   * meeting one another and every cap whose square is under the bound
   * meeting those of the other axes, its sum with 0 being itself */
  bool meet = false;
  if (live == 0x3fu)
  {
    double m0 = ival_fmax(s2[0], s2[1]),
      m1 = ival_fmax(s2[2], s2[3]),
      m2 = ival_fmax(s2[4], s2[5]);
    double top = (m0 <= m1 && m0 <= m2) ? m1 + m2 :
      ((m1 <= m2) ? m0 + m2 : m0 + m1);
    meet = top < 1.0 - 0x1p-20 ||
      (ival_fmin(s2[0], s2[1]) == 0.0 &&
       ival_fmin(s2[2], s2[3]) == 0.0 &&
       ival_fmin(s2[4], s2[5]) == 0.0 &&
       ival_fmax(m0, ival_fmax(m1, m2)) < 1.0 - 0x1p-20);
  }
  if (! meet)
  {
    unsigned adj[6] = { 0 };
    for (int k = 0; k < 6; k++)
      for (int l = (k | 1) + 1; l < 6; l++)
        if ((live >> k) & (live >> l) & 1u &&
            s2[k] + s2[l] < 1.0 - 0x1p-20)
        {
          adj[k] |= 1u << l;
          adj[l] |= 1u << k;
        }
    if (! live)
      return 0;
    /* The caps reached from the first one, which must be all of them */
    unsigned seen = live & (~live + 1u), grow = seen;
    while (grow)
    {
      unsigned next = 0;
      for (int k = 0; k < 6; k++)
        if ((grow >> k) & 1u)
          next |= adj[k];
      grow = next & ~seen;
      seen |= grow;
    }
    if (seen != live)
      return 0;
  }
  /* The north pole (0, 0, 1) lies beyond a face of x or y whose bound is
   * below 0, or beyond the top face below 1, the south one likewise */
  if (t[0] < 0.0 || t[1] < 0.0 || t[2] < 0.0 || t[3] < 0.0)
    return 1;
  if (t[4] < 1.0)
    return 1;
  return (t[5] < 1.0) ? -1 : 0;
}

/* The sign of a - b - c, exactly (#sum_sign_exact) */
int
lon_diff_cmp(double a, double b, double c)
{
  const double t[3] = { a, - b, - c };
  return sum_sign_exact(t, 3);
}

/**
 * @brief Return the side of the meridian of a position on which a longitude
 * lies where its difference in doubles decides it, 1 east and -1 west, and 0
 * where it does not
 * @details The rounded difference of two longitudes within [-180, 180] lies
 * within 2^-44 of the exact one, so it decides the side where it lies farther
 * than 2^-30 from 0 and from 180 degrees either way, with no multiple of 360
 * to bring it into [-180, 180); #lon_meridian_side decides the others exactly
 * @param[in] lon,plon Longitudes, within [-180, 180]
 */
static inline int
lon_meridian_side_filter(double lon, double plon)
{
  double d = lon - plon, m = 0x1p-30;
  if (fabs(d) > m && fabs(d) < 180.0 - m)
    return (d > 0.0) ? 1 : -1;
  return 0;
}

/**
 * @brief Return the side of the meridian of a position on which a longitude
 * lies: 1 east, the longitude lying within (0, 180) degrees east of that of
 * the position, 0 on it, and -1 west, within [-180, 0), and set in @p shift
 * the multiple of 360 that brings the difference of the two into [-180, 180)
 * @param[in] lon,plon Longitudes, within [-180, 180]
 * @param[out] shift Multiple of 360 degrees
 */
static int
lon_meridian_side(double lon, double plon, double *shift)
{
  /* #lon_meridian_side_filter decides in doubles where the difference lies
   * away from 0 and 180 degrees, and #lon_diff_cmp decides the others
   * exactly */
  int side = lon_meridian_side_filter(lon, plon);
  if (side)
  {
    *shift = 0.0;
    return side;
  }
  if (lon_diff_cmp(lon, plon, 180.0) >= 0)
  {
    *shift = -360.0;
    return (lon_diff_cmp(lon, plon, 360.0) == 0) ? 0 : -1;
  }
  if (lon_diff_cmp(lon, plon, -180.0) < 0)
  {
    *shift = 360.0;
    return (lon_diff_cmp(lon, plon, -360.0) == 0) ? 0 : 1;
  }
  *shift = 0.0;
  return lon_diff_cmp(lon, plon, 0.0);
}

/* A vertex of a ring read by #geog_ring_meridian: its position, the side of
 * the meridian of the position covered on which it lies and the multiple of
 * 360 degrees of #lon_meridian_side, and its bounded unit vector once read */
typedef struct
{
  const POINT2D *pt;
  int side;
  double shift;
  const GeogReading *st;  /**< Readings of the ring, NULL for none
                              (#geog_store_reading) */
  int at;                     /**< Index of the vertex in the store */
  double own[4];    /**< Its vector, read where no store holds it */
  double z[4];      /**< The sine and the cosine of its latitude, likewise
                         (#GeogReading) */
  unsigned char has;  /**< Which of the two it holds, as a store does */
} GeogMeridianVertex;

/* The reading of a vertex: that of its store, else its own slots */
static inline GeogReading
geog_meridian_reading(GeogMeridianVertex *v)
{
  if (v->st)
    return geog_store_reading(v->st, v->at);
  GeogReading r = { v->own, v->z, &v->has };
  return r;
}

/* A position a cover is asked about: its degrees, the sine and the cosine of
 * its latitude and their bounds (#lat_sincos_bounded), and its bounded unit
 * vector, read only where an exact side reads it (#GeogReading) */
typedef struct
{
  POINT2D p;
  double z[4];
  double v[4];
  unsigned char has;
} GeogPosition;

/* Set a position from its degrees, with the sine and the cosine of its
 * latitude */
static void
geog_position_init(GeogPosition *q, double lon, double lat)
{
  q->p.x = lon;
  q->p.y = lat;
  lat_sincos_bounded(lat, q->z);
  /* The sine is read: only the vector is left to read (#GeogReading) */
  q->has = 2;
}

/* The bounded unit vector of a position (#geog_reading_vec) */
static inline const double *
geog_position_vec(GeogPosition *q)
{
  GeogReading r = { q->v, q->z, &q->has };
  return geog_reading_vec(r, &q->p);
}

/* True where a position has a meridian the arc to a pole reads: it lies at
 * no pole, and its longitude lies within [-180, 180], as #lon_meridian_side
 * requires */
static inline bool
geog_meridian_position(const POINT2D *p)
{
  return fabs(p->y) < 90.0 && fabs(p->x) <= 180.0;
}

/* Set a vertex of a ring read by #geog_ring_meridian, false where it lies
 * at a pole or its longitude lies outside [-180, 180] */
static bool
geog_meridian_vertex(const POINT2D *pt, const GeogReading *st, int at,
  double plon, GeogMeridianVertex *v)
{
  if (! geog_meridian_position(pt))
    return false;
  v->pt = pt;
  v->side = lon_meridian_side(pt->x, plon, &v->shift);
  v->st = st;
  v->at = at;
  v->has = 0;
  return true;
}

/**
 * @brief Return -1 where a position lies south of the point at which an edge
 * meets its meridian, 1 where it lies north of it, and 0 where neither is
 * decided without the unit vectors of the ends of the edge
 * @details The z of a point of the edge, the sine of its latitude, lies in
 * the range #geog_arc_z_range states from those of its ends and its angle t:
 * where both ends lie north of the equator it lies north of the lower one,
 * decided on the degrees, and south of the higher one where both lie south.
 * The angle t is at most the length of the path along the parallel of the
 * end farther from the equator and then along a meridian, the difference of
 * the longitudes taken the shorter way (#lon_meridian_side) times the cosine
 * of that latitude, at most 1, and the difference of the latitudes, enlarged
 * by a margin far above the rounding of the doubles
 * @param[in,out] a,b Ends of the edge, one on each side of the meridian of
 * the position or one on it
 * @param[in] q Position, whose sine of its latitude this reads
 */
static int
geog_meridian_far(GeogMeridianVertex *a, GeogMeridianVertex *b,
  const GeogPosition *q)
{
  const POINT2D *p = &q->p;
  double lo = fmin(a->pt->y, b->pt->y), hi = fmax(a->pt->y, b->pt->y);
  if (lo >= 0.0 && p->y < lo)
    return -1;
  if (hi <= 0.0 && p->y > hi)
    return 1;
  /* The path along a parallel is no longer than the difference of the
   * longitudes, a cosine being at most 1 */
  double t = ((hi - lo) + fabs((a->pt->x + a->shift) - (b->pt->x + b->shift))) *
    (M_PI / 180.0) * (1.0 + 0x1p-40) + 0x1p-40;
  const double *za = geog_reading_lat(geog_meridian_reading(a), a->pt),
    *zb = geog_reading_lat(geog_meridian_reading(b), b->pt);
  double zlo, zhi;
  if (! geog_arc_z_range(fmin(za[0] - za[1], zb[0] - zb[1]),
      fmax(za[0] + za[1], zb[0] + zb[1]), t, &zlo, &zhi))
    return 0;
  if (q->z[0] + q->z[1] + 0x1p-45 < zlo)
    return -1;
  if (q->z[0] - q->z[1] - 0x1p-45 > zhi)
    return 1;
  return 0;
}

/**
 * @brief Read an edge against the arc from a position along its meridian to
 * a pole outside the polygon, adding 1 to @p count where it crosses it, and
 * return 1 where the position lies on it, 0 where it does not, 2 where an
 * exact sign is undecided at the greatest precision, and -1 where the
 * meridian does not decide: an edge over a pole (#geog_ring_meridian)
 * @param[in,out] va,vb Ends of the edge (#geog_meridian_vertex)
 * @param[in,out] q Position (#geog_position_init)
 * @param[in] pole 1 for the north pole, -1 for the south one
 * @param[in,out] count Number of edges crossed
 */
static int
geog_edge_meridian(GeogMeridianVertex *va, GeogMeridianVertex *vb,
  GeogPosition *q, int pole, int *count)
{
  const POINT2D *p = &q->p;
  bool touch = (va->side == 0 || vb->side == 0),
    straddle = ((va->side >= 0) != (vb->side >= 0));
  if (straddle)
  {
    /* The east end E, the west one W: the edge spans the meridian of the
     * position where E - W, each taken from it, is below 180 degrees, and
     * the opposite meridian where it is above */
    const GeogMeridianVertex *e = (va->side >= 0) ? va : vb,
      *w = (va->side >= 0) ? vb : va;
    /* The rounded difference, within 2^-43 of the exact one, decides where
     * it lies farther than 2^-30 from 180 degrees, and #lon_diff_cmp decides
     * the others exactly */
    double c = 180.0 - (e->shift - w->shift), d = (e->pt->x - w->pt->x) - c;
    int span = (fabs(d) > 0x1p-30) ? ((d > 0.0) ? 1 : -1) :
      lon_diff_cmp(e->pt->x, w->pt->x, c);
    if (span == 0)
      return -1;
    straddle = (span < 0);
  }
  if (! touch && ! straddle)
    return 0;
  /* An edge every point of which lies north of the position, or south of
   * it, neither holds it nor needs the unit vectors of its ends
   * (#geog_meridian_far) */
  int beyond = geog_meridian_far(va, vb, q);
  if (beyond)
  {
    if (straddle && ((pole > 0) ? (beyond < 0) : (beyond > 0)))
      (*count)++;
    return 0;
  }
  /* Two ends of one position lie on one side of the meridian, so that such
   * an edge, its one position read by #geog_edge_holds, never straddles */
  const double *a = geog_reading_vec(geog_meridian_reading(va), va->pt),
    *b = geog_reading_vec(geog_meridian_reading(vb), vb->pt),
    *vp = geog_position_vec(q);
  int side;
  if (touch)
  {
    int on = geog_edge_holds(va->pt, vb->pt, a, b, p, vp, &side);
    if (on != 0)
      return on;
  }
  else
  {
    side = geodetic_side(va->pt, vb->pt, p, a, b, vp);
    if (side == 2 || side == 0)
      return (side == 2) ? 2 : 1;
  }
  if (straddle)
  {
    /* det[W, E, P], the edge read from its west end */
    int s = (va->side >= 0) ? - side : side;
    if (s == 0)
      return -1;
    if ((pole > 0) ? (s < 0) : (s > 0))
      (*count)++;
  }
  return 0;
}

/**
 * @brief Read the edges of a ring against the arc from a position along its
 * meridian to a pole outside the polygon (#geog_cover_pole), adding to
 * @p count the edges it crosses, and return 1 where the position lies on an
 * edge, 0 where it does not, 2 where an exact sign is undecided at the
 * greatest precision, and -1 where the meridian does not decide: a vertex
 * at a pole or of a longitude outside [-180, 180], or an edge over a pole
 * @details An edge, shorter than a half circle, spans the longitudes from
 * one end to the other the shorter way, less than 180 degrees, so that only
 * an edge with an end on the meridian of the position, or with an end on
 * each side of it the shorter way, may hold the position or cross the arc;
 * these sides are decided exactly on the degrees (#lon_meridian_side), and
 * only those edges read their bounded unit vectors. A vertex on the meridian
 * is read as east of it, so that the arc through a vertex is crossed once
 * where the ring crosses the meridian there, as the crossing parity of a
 * plane reads a ray through a vertex. An edge from a vertex W west of the
 * meridian to a vertex E east of it holds the north pole to its left, and
 * the arc to the north pole crosses it where the position lies to its right,
 * det[W, E, P] < 0, the arc to the south pole where it lies to its left; a
 * position on its great circle lies on the edge, where the circle meets the
 * meridian of the position
 * @param[in] base,stride First vertex of the ring and the bytes between two
 * @param[in] nv Number of vertices
 * @param[in] wrap True where the edge from the last vertex to the first is
 * one of the ring, false where the last vertex repeats the first
 * @param[in] st Readings of the vertices a cover keeps (#geog_store_reading),
 * or NULL where each is read when an edge needs it and kept for this call
 * @param[in] ec,ew The spans of the edges a cover keeps (#geog_cover_spans),
 * whose edges away from the longitude of the position are not read, or NULL
 * where every edge is read
 * @param[in] nowrap True where every span lies within [-180, 180] and the
 * longitude of the position strictly inside it, so that the position lies in
 * a span only between its two ends, with no turn about 180 degrees
 * @param[in,out] q Position (#geog_position_init)
 * @param[in] pole 1 for the north pole, -1 for the south one
 * @param[in] antipodal True where the ring is read for an edge joining two
 * antipodal positions (#geog_ptarray_no_antipodal_edge), -1 answered at the
 * first one, with @p ec NULL so that every edge is read up to the one where
 * the walk stops
 * @param[in,out] count Number of edges crossed
 * @pre Where @p antipodal is false, no edge of the ring joins two antipodal
 * positions
 */
static int
geog_ring_meridian(const char *base, size_t stride, int nv, bool wrap,
  const GeogReading *st, const double *ec, const double *ew, bool nowrap,
  GeogPosition *q, int pole, bool antipodal, int *count)
{
  const POINT2D *p = &q->p;
  int nedges = wrap ? nv : nv - 1;
  GeogMeridianVertex va, vb;
  bool hasva = false;
  /* The side of the start of the edge where the doubles decide it
   * (#lon_meridian_side_filter), 0 where they do not, read once a vertex */
  int fa = 0;
  bool hasfa = false;
  for (int i = 0; i < nedges; i++)
  {
    int j = (i + 1 == nv) ? 0 : i + 1;
    /* An edge whose longitudes stay away from that of the position
     * (#geog_cover_spans) */
    if (ec && fabs(nowrap ? p->x - ec[i] :
        longitude_degrees_normalize(p->x - ec[i])) > ew[i])
    {
      hasva = hasfa = false;
      continue;
    }
    const POINT2D *pa = (const POINT2D *) (base + i * stride);
    const POINT2D *pb = (const POINT2D *) (base + j * stride);
    if (antipodal && lonlat_same_position(pa, pb, true))
      return -1;
    /* Where no spans are kept, an edge whose two ends the doubles place
     * strictly on one side of the meridian, as #lon_meridian_side places
     * them, reads no more; the spans a cover keeps leave only edges about
     * the meridian, which the doubles seldom pass over */
    if (! ec)
    {
      if ((! hasfa && ! geog_meridian_position(pa)) ||
          ! geog_meridian_position(pb))
        return -1;
      if (! hasfa)
        fa = lon_meridian_side_filter(pa->x, p->x);
      int fb = lon_meridian_side_filter(pb->x, p->x);
      hasfa = true;
      if (fa != 0 && fa == fb)
      {
        hasva = false;
        continue;
      }
      fa = fb;
    }
    if ((! hasva && ! geog_meridian_vertex(pa, st, i, p->x, &va)) ||
        ! geog_meridian_vertex(pb, st, j, p->x, &vb))
      return -1;
    /* An edge with both ends strictly on one side of the meridian neither
     * holds the position nor crosses its meridian */
    if (va.side == 0 || vb.side == 0 || (va.side > 0) != (vb.side > 0))
    {
      int on = geog_edge_meridian(&va, &vb, q, pole, count);
      if (on != 0)
        return on;
    }
    va = vb;
    hasva = true;
  }
  return 0;
}

static int geog_cover_result(int result);

/* The answer of the arc to the pole: the boundary on an edge, inside or
 * outside by the parity of the edges it crosses otherwise, and an error where
 * an exact sign is undecided (#geog_cover_result) */
static inline int
geog_meridian_answer(int on, int count)
{
  return geog_cover_result(on == 0 ? count % 2 :
    (on == 1 ? GEOG_LOCATE_BOUNDARY : -1));
}

/**
 * @brief Set the middle longitude of each edge of a cover and half its width,
 * the longitudes of its ends taken the shorter way, widened by a margin far
 * above the rounding of the degrees
 * @details An edge with an end on the meridian of a position, or one end on
 * each side of it the shorter way, which alone may hold the position or cross
 * its meridian (#geog_ring_meridian), spans the longitude of the position, so
 * that the position lies within the half width of its middle, the
 * difference of the two taken into [-180, 180]: an edge farther than that is
 * read by no position. An edge with an end at a pole or of a longitude
 * outside [-180, 180], or of a width within the margin of 180 degrees, whose
 * shorter way is not decided in doubles, is read by every position
 */
static void
geog_cover_spans(GeogPolyCover *pc)
{
  for (int r = 0; r < pc->nrings; r++)
    for (int i = pc->start[r]; i < pc->start[r + 1]; i++)
    {
      const POINT2D *a = &pc->pts[i], *b = &pc->pts[geog_cover_next(pc, r, i)];
      pc->ec[i] = 0.0;
      pc->ew[i] = INFINITY;
      if (! geog_meridian_position(a) || ! geog_meridian_position(b))
        continue;
      /* A longitude within [-180, 180] is its own normal form
       * (#longitude_degrees_normalize) */
      double dl = b->x - a->x, c;
      if (fabs(dl) > 180.0)
        dl = longitude_degrees_normalize(dl);
      if (fabs(dl) > 180.0 - 0x1p-30)
        continue;
      c = a->x + dl / 2.0;
      pc->ec[i] = (fabs(c) > 180.0) ? longitude_degrees_normalize(c) : c;
      pc->ew[i] = fabs(dl) / 2.0 + 0x1p-30;
    }
  /* The longitudes the spans reach, where each is finite and within
   * [-180, 180], so that a position of a longitude strictly inside that
   * range lies in a span only between its two ends, with no turn about 180
   * degrees */
  int n = pc->start[pc->nrings];
  pc->slo = INFINITY;
  pc->shi = -INFINITY;
  pc->sok = n > 0;
  for (int i = 0; i < n && pc->sok; i++)
  {
    pc->slo = fmin(pc->slo, pc->ec[i] - pc->ew[i]);
    pc->shi = fmax(pc->shi, pc->ec[i] + pc->ew[i]);
    pc->sok = ! isinf(pc->ew[i]);
  }
  pc->sok = pc->sok && pc->slo >= -180.0 && pc->shi <= 180.0;
}

/**
 * @brief Read the first @p n vertices of a line of a geography and their
 * bounded unit vectors (#lonlat_vector_bounded), and return false where two
 * consecutive vertices are antipodal (#geog_ptarray_no_antipodal_edge)
 * @errval false
 */
static bool
geog_vertices_read(const POINTARRAY *pa, int n, POINT2D *pts, double *vec)
{
  if (! geog_ptarray_no_antipodal_edge(pa))
    return false;
  for (int i = 0; i < n; i++)
  {
    getPoint2d_p(pa, (uint32_t) i, &pts[i]);
    lonlat_vector_bounded(pts[i].x, pts[i].y, &vec[4 * i]);
  }
  return true;
}

/**
 * @brief Return a polygon read for the positions it is asked to cover, of
 * the geodetic box @p box, @p grown by #GEOG_COVER_BOX_MARGIN
 * (#geog_cover_box)
 * @errval NULL
 */
static GeogPolyCover *
geog_poly_cover_make_box(const LWPOLY *poly, const GBOX *box,
  const GBOX *grown)
{
  int n = 0;
  for (uint32_t r = 0; r < poly->nrings; r++)
    n += poly->rings[r]->npoints;
  /* One block holds the cover and its arrays, the doubles first, then the
   * vertices, the starts of the rings and the flags, each aligned for what
   * follows it */
  size_t m = (size_t) Max(n, 1);
  GeogPolyCover *pc = palloc(sizeof(GeogPolyCover) +
    10 * m * sizeof(double) + m * sizeof(POINT2D) +
    (poly->nrings + 1) * sizeof(int) + m);
  memset(pc, 0, sizeof(GeogPolyCover));
  double *d = (double *) (pc + 1);
  pc->vec = d;
  pc->lz = d + 4 * m;
  pc->ec = d + 8 * m;
  pc->ew = d + 9 * m;
  pc->pts = (POINT2D *) (d + 10 * m);
  pc->start = (int *) (pc->pts + m);
  pc->known = (unsigned char *) (pc->start + poly->nrings + 1);
  memset(pc->known, 0, m);
  int k = 0;
  for (uint32_t r = 0; r < poly->nrings; r++)
  {
    const POINTARRAY *pa = poly->rings[r];
    pc->start[pc->nrings++] = k;
    /* A ring of fewer than four points is not closed and bounds nothing; the
     * closing vertex of a ring repeats its first */
    if (pa->npoints < 4)
      continue;
    if (! geog_ptarray_no_antipodal_edge(pa))
    {
      geog_poly_cover_free(pc);
      return NULL;
    }
    /* The vertices of a ring with neither Z nor M lie as POINT2D */
    if (ptarray_point_size(pa) == sizeof(POINT2D))
    {
      memcpy(&pc->pts[k], getPoint2d_cp(pa, 0),
        (pa->npoints - 1) * sizeof(POINT2D));
      k += (int) pa->npoints - 1;
    }
    else
      for (uint32_t i = 0; i + 1 < pa->npoints; i++)
        getPoint2d_p(pa, i, &pc->pts[k++]);
  }
  pc->start[pc->nrings] = k;
  pc->box = *grown;
  pc->out_in_box = geog_cover_outside(poly, box, grown, &pc->out, pc->vout);
  pc->pole = pc->out_in_box ? 0 : geog_cover_pole(box);
  if (pc->pole)
    geog_cover_spans(pc);
  return pc;
}

/**
 * @brief Return a polygon read for the positions it is asked to cover
 * @details Its geodetic box is computed once (#geog_cover_box); an edge
 * between two antipodal positions has no one great circle, so a polygon
 * with one is refused
 * @param[in] poly Geography polygon, not empty
 * @errval NULL
 */
GeogPolyCover *
geog_poly_cover_make(const LWPOLY *poly)
{
  GBOX box, grown;
  geog_cover_box(poly, &box, &grown);
  return geog_poly_cover_make_box(poly, &box, &grown);
}

/**
 * @brief Free a polygon read for the positions it covers
 */
void
geog_poly_cover_free(GeogPolyCover *pc)
{
  /* The arrays lie in the block of the cover (#geog_poly_cover_make_box) */
  if (pc)
    pfree(pc);
}

static int geog_poly_locate_at(const GeogPolyCover *pc, GeogPosition *q);

/* Return a location, #GEOG_LOCATE_OUTSIDE, #GEOG_LOCATE_INTERIOR or
 * #GEOG_LOCATE_BOUNDARY, and an error where it is undecided (negative): the
 * answer of each path of #geog_poly_locate_at
 * @errval INT_MAX
 */
static int
geog_cover_result(int result)
{
  if (result < 0)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "The cover of a position by a geography polygon is undecided");
    return INT_MAX;
  }
  return result;
}

/* Return 1 where a location (#geog_cover_result) is covered, inside the
 * polygon or on its boundary, 0 where it is outside, and the error it holds */
static inline int
geog_locate_covers(int loc)
{
  return (loc == INT_MAX) ? INT_MAX : (loc != GEOG_LOCATE_OUTSIDE);
}

/* Return true where the sine of the latitude of a position lies within the
 * z of the grown geodetic box of a polygon: it is the third coordinate of
 * the vector of the position (#lat_sincos_bounded), the same double, so a
 * position outside that range lies outside the box before its longitude is
 * read */
static inline bool
geog_cover_box_holds_z(const GBOX *grown, const GeogPosition *q)
{
  return q->z[0] >= grown->zmin && q->z[0] <= grown->zmax;
}

/* Set a position (#geog_position_init) and return true where the grown
 * geodetic box of a polygon holds it, which no position outside it is
 * covered by */
static bool
geog_cover_position(const GBOX *grown, double lon, double lat,
  GeogPosition *q)
{
  geog_position_init(q, lon, lat);
  return geog_cover_box_holds_z(grown, q) &&
    geog_cover_box_holds(grown, geog_position_vec(q));
}

/**
 * @brief Return where a polygon places a position, #GEOG_LOCATE_OUTSIDE,
 * #GEOG_LOCATE_INTERIOR or #GEOG_LOCATE_BOUNDARY
 * @details An exact sign undecided at the greatest precision is an error
 * @param[in] pc Polygon read by #geog_poly_cover_make
 * @param[in] lon,lat Position, in degrees
 * @errval INT_MAX
 */
int
geog_poly_locate_lonlat(const GeogPolyCover *pc, double lon, double lat)
{
  GeogPosition q;
  return geog_cover_position(&pc->box, lon, lat, &q) ?
    geog_poly_locate_at(pc, &q) : GEOG_LOCATE_OUTSIDE;
}

/**
 * @brief Return 1 where a polygon covers a position and 0 where it does not
 * @details An exact sign undecided at the greatest precision is an error
 * @param[in] pc Polygon read by #geog_poly_cover_make
 * @param[in] lon,lat Position, in degrees
 * @errval INT_MAX
 */
int
geog_poly_cover_lonlat(const GeogPolyCover *pc, double lon, double lat)
{
  return geog_locate_covers(geog_poly_locate_lonlat(pc, lon, lat));
}

/**
 * @brief Return where a polygon places a position inside its box,
 * #GEOG_LOCATE_OUTSIDE, #GEOG_LOCATE_INTERIOR or #GEOG_LOCATE_BOUNDARY
 * (#geog_poly_cover_lonlat)
 * @details A position on an edge or at a vertex, those of the holes included,
 * is on the boundary; any other is inside where the arc to a position outside
 * crosses the edges an odd number of times
 * @param[in] pc Polygon read by #geog_poly_cover_make
 * @param[in,out] q Position (#geog_position_init)
 * @errval INT_MAX
 */
static int
geog_poly_locate_at(const GeogPolyCover *pc, GeogPosition *q)
{
  POINT2D p = q->p;
  int n = pc->start[pc->nrings];
  /* Along the meridian of the position to a pole outside the polygon, which
   * reads only the edges whose longitudes come near that of the position
   * (#geog_cover_spans). A position of a longitude outside the spans of
   * every edge has no edge about its meridian, so that the arc to the pole
   * crosses none and it lies on no edge: it is not covered */
  if (pc->pole && pc->sok && fabs(p.x) < 180.0 && geog_meridian_position(&p)
      && (p.x < pc->slo || p.x > pc->shi))
    return 0;
  if (pc->pole && geog_meridian_position(&p))
  {
    int count = 0, on = 0;
    GeogReading all = geog_cover_readings(pc);
    for (int r = 0; r < pc->nrings && on == 0; r++)
    {
      int k = pc->start[r];
      GeogReading st = geog_store_reading(&all, k);
      on = geog_ring_meridian((const char *) &pc->pts[k], sizeof(POINT2D),
        pc->start[r + 1] - k, true, &st, &pc->ec[k], &pc->ew[k],
        pc->sok && fabs(p.x) < 180.0, q, pc->pole, false, &count);
    }
    if (on != -1)
      return geog_meridian_answer(on, count);
  }
  GeogReading all = geog_cover_readings(pc);
  for (int i = 0; i < n; i++)
    (void) geog_reading_vec(geog_store_reading(&all, i), &pc->pts[i]);
  const double *vp = geog_position_vec(q);
  int *side = palloc(Max(n, 1) * sizeof(int));
  int result = -2;
  /* On an edge or at a vertex */
  for (int r = 0; r < pc->nrings && result == -2; r++)
    for (int i = pc->start[r]; i < pc->start[r + 1] && result == -2; i++)
    {
      int j = geog_cover_next(pc, r, i);
      int on = geog_edge_holds(&pc->pts[i], &pc->pts[j],
        geog_store_reading(&all, i).vec, geog_store_reading(&all, j).vec, &p,
        vp, &side[i]);
      if (on == 1)
        result = GEOG_LOCATE_BOUNDARY;
      else if (on == 2)
        result = -1;
    }
  /* Inside: the parity of the edges the arc to a position outside crosses */
  for (int t = 0; t < GEOG_COVER_TRIES && result == -2; t++)
  {
    POINT2D o = pc->out;
    o.x += t * 0x1p-20;
    o.y += (o.y > 0.0 ? -t : t) * 0x1p-21;
    double vo[4];
    if (t == 0)
      memcpy(vo, pc->vout, sizeof(vo));
    else
      lonlat_vector_bounded(o.x, o.y, vo);
    if ((! pc->out_in_box && geog_cover_box_holds(&pc->box, vo)) ||
        lonlat_same_position(&o, &p, true))
      continue;
    int count = 0;
    bool degenerate = false;
    for (int r = 0; r < pc->nrings && ! degenerate && result == -2; r++)
      for (int i = pc->start[r]; i < pc->start[r + 1] && ! degenerate &&
          result == -2; i++)
      {
        int j = geog_cover_next(pc, r, i);
        const POINT2D *a = &pc->pts[i], *b = &pc->pts[j];
        const double *va = geog_store_reading(&all, i).vec,
          *vb = geog_store_reading(&all, j).vec;
        if (lonlat_same_position(a, b, false))
          continue;
        int s1 = geodetic_side(&p, a, &o, vp, va, vo),
          s2 = geodetic_side(&o, b, &p, vo, vb, vp),
          s3 = geodetic_side(a, &o, b, va, vo, vb);
        if (s1 == 2 || s2 == 2 || s3 == 2)
          result = -1;
        else if (s1 == 0 || s2 == 0 || s3 == 0)
          degenerate = true;
        else if (side[i] != 0 && s1 == s2 && s2 == s3 && s3 == side[i])
          count++;
      }
    if (result == -2 && ! degenerate)
      result = count % 2;
  }
  pfree(side);
  return geog_cover_result(result);
}

/**
 * @brief Return where a geography polygon places a position inside its grown
 * box, read once for it (#geog_poly_locate_at)
 * @param[in] poly Geography polygon
 * @param[in] box,grown Its geodetic box and that box grown
 * (#geog_cover_box)
 * @param[in,out] q Position (#geog_position_init)
 * @errval INT_MAX
 */
static int
geog_poly_locate_in(const LWPOLY *poly, const GBOX *box, const GBOX *grown,
  GeogPosition *q)
{
  const POINT2D *p = &q->p;
  /* Along the meridian of the position to a pole outside the polygon, which
   * reads the vertices of the edges about that meridian alone */
  int pole = geog_cover_pole(box);
  if (pole && geog_meridian_position(p))
  {
    POINT2D out;
    double vout[4];
    if (! geog_cover_outside(poly, box, grown, &out, vout))
    {
      /* The walk reads each edge for antipodal ends as it reads it,
       * answering -1 at one, which the cover below refuses; a walk that
       * stops at an edge before the last leaves the others to be read */
      int count = 0, on = 0;
      for (uint32_t r = 0; r < poly->nrings && on == 0; r++)
      {
        const POINTARRAY *pa = poly->rings[r];
        if (pa->npoints >= 4)
          on = geog_ring_meridian((const char *) getPoint2d_cp(pa, 0),
            (size_t) ptarray_point_size(pa), (int) pa->npoints, false, NULL,
            NULL, NULL, false, q, pole, true, &count);
      }
      if (on != 0 && on != -1)
        for (uint32_t r = 0; r < poly->nrings; r++)
          if (poly->rings[r]->npoints >= 4 &&
              ! geog_ptarray_no_antipodal_edge(poly->rings[r]))
            return INT_MAX;
      if (on != -1)
        return geog_meridian_answer(on, count);
    }
  }
  GeogPolyCover *pc = geog_poly_cover_make_box(poly, box, grown);
  if (! pc)
    return INT_MAX;
  int result = geog_poly_locate_at(pc, q);
  geog_poly_cover_free(pc);
  return result;
}

/**
 * @brief Return true where a geography polygon covers a position, exactly on
 * its degrees
 * @param[in] poly Geography polygon
 * @param[in] lon,lat Position, in degrees
 */
bool
geog_poly_covers_lonlat(const LWPOLY *poly, double lon, double lat)
{
  if (! poly || lwgeom_is_empty((const LWGEOM *) poly))
    return false;
  /* A position outside the box of the polygon is not covered, which is
   * answered before the vertices are read */
  GBOX box, grown;
  geog_cover_box(poly, &box, &grown);
  GeogPosition q;
  if (! geog_cover_position(&grown, lon, lat, &q))
    return false;
  return geog_locate_covers(geog_poly_locate_in(poly, &box, &grown, &q)) == 1;
}

/* The size in bytes of the block of a cover (#geog_poly_cover_make_box), but
 * for the closing vertex of each ring, which only the block has room for */
static size_t
geog_poly_cover_size(const GeogPolyCover *pc)
{
  size_t n = (size_t) pc->start[pc->nrings];
  return sizeof(GeogPolyCover) + n * (10 * sizeof(double) + sizeof(POINT2D) +
    1) + ((size_t) pc->nrings + 1) * sizeof(int);
}

/* The release of a cover an entry of the relate cache keeps */
static void
geog_poly_cover_release(void *pc)
{
  geog_poly_cover_free((GeogPolyCover *) pc);
}

/** Number of rings of a polygon read in place on the caller's stack */
#define GEOG_VIEW_RINGS 32

/**
 * @brief Set in @p poly the serialized geography polygon, its rings read in
 * place
 * @details As #geom_distance_gs_arrays reads point arrays: each ring
 * references the serialized coordinates, read only, so the polygon is read
 * without allocating, and thus freeing, the rings it holds. The rings are
 * written in @p stack and their addresses in @p rstack where they fit, and
 * allocated otherwise, which #geog_gs_poly_view_free releases
 * @param[in] gs Serialized geography polygon
 * @param[out] poly Polygon
 * @param[in] stack,rstack Rings and their addresses on the caller's stack,
 * #GEOG_VIEW_RINGS of each
 */
static void
geog_gs_poly_view(const GSERIALIZED *gs, LWPOLY *poly, POINTARRAY *stack,
  POINTARRAY **rstack)
{
  /* The flags of the rings: the dimensions of the serialized form, no
   * bounding box, and read only, since they reference the serialized form */
  lwflags_t flags = 0;
  FLAGS_SET_Z(flags, G2FLAGS_GET_Z(gs->gflags));
  FLAGS_SET_M(flags, G2FLAGS_GET_M(gs->gflags));
  FLAGS_SET_READONLY(flags, 1);
  size_t ptsize = (size_t) FLAGS_NDIMS(flags) * sizeof(double);
  const uint8_t *p = gs_geometry_ptr(gs);
  uint32_t num;
  memcpy(&num, p + 4, 4);
  POINTARRAY *pas = (num > GEOG_VIEW_RINGS) ?
    palloc(sizeof(POINTARRAY) * num) : stack;
  POINTARRAY **rings = (num > GEOG_VIEW_RINGS) ?
    palloc(sizeof(POINTARRAY *) * num) : rstack;
  /* The numbers of points of the rings, padded to a multiple of 8 bytes,
   * precede the coordinates of the rings (#poly_walk_measure) */
  const uint8_t *counts = p + 8;
  const uint8_t *pts = counts + 4 * num + ((num % 2) ? 4 : 0);
  for (uint32_t i = 0; i < num; i++)
  {
    uint32_t npoints;
    memcpy(&npoints, counts + 4 * i, 4);
    pas[i].flags = flags;
    pas[i].npoints = pas[i].maxpoints = npoints;
    pas[i].serialized_pointlist = (uint8_t *) pts;
    rings[i] = &pas[i];
    pts += npoints * ptsize;
  }
  memset(poly, 0, sizeof(LWPOLY));
  poly->type = POLYGONTYPE;
  FLAGS_SET_Z(poly->flags, G2FLAGS_GET_Z(gs->gflags));
  FLAGS_SET_M(poly->flags, G2FLAGS_GET_M(gs->gflags));
  FLAGS_SET_GEODETIC(poly->flags, 1);
  poly->srid = gserialized_get_srid(gs);
  poly->nrings = poly->maxrings = num;
  poly->rings = rings;
}

/**
 * @brief Release the rings #geog_gs_poly_view allocated
 */
static void
geog_gs_poly_view_free(LWPOLY *poly)
{
  if (poly->nrings > GEOG_VIEW_RINGS)
  {
    pfree(poly->rings[0]);
    pfree(poly->rings);
  }
}

/**
 * @brief Return where a serialized geography polygon places a position,
 * exactly on its degrees: #GEOG_LOCATE_OUTSIDE, #GEOG_LOCATE_INTERIOR or
 * #GEOG_LOCATE_BOUNDARY, the boundary being its edges and vertices, those of
 * its holes included
 * @details A position whose latitude lies outside the box the value carries
 * is answered before the value is read, and a kept cover answers a position
 * of a longitude outside the spans of its edges before it reads any. The value is read as a distance reads it
 * (#relate_ctx_borrow_geom): a value asked about again is read once, and the
 * polygon read for the positions it covers (#geog_poly_cover_make) is kept
 * beside that reading (#relate_ctx_keep_cover), in the context that keeps
 * it, as the relate engine keeps the edges of a geometry, so that each
 * position after the first reads only the vertices of the edges about its
 * meridian, their readings kept in turn. A value asked about once is read in
 * place, its rings referencing the serialized coordinates (#geog_gs_poly_view)
 * @param[in] gs Serialized geography polygon, not empty
 * @param[in] lon,lat Position, in degrees
 * @errval INT_MAX
 */
int
geog_gs_locate_lonlat(const GSERIALIZED *gs, double lon, double lat)
{
  GBOX box, grown;
  if (gserialized_get_gbox_p(gs, &box) != LW_SUCCESS)
    return 0;
  box.flags = 0;
  geog_cover_grow(&box, &grown);
  GeogPosition q;
  geog_position_init(&q, lon, lat);
  if (! geog_cover_box_holds_z(&grown, &q))
    return 0;
  /* A cover kept for the value answers with no more of the box, reading the
   * vector of the position only where an exact side needs it */
  void *held = relate_ctx_borrow_held(gs);
  const GeogPolyCover *kept = held ? relate_ctx_cover(held) : NULL;
  if (kept)
  {
    int answer = geog_poly_locate_at(kept, &q);
    relate_ctx_return_geom(held);
    return answer;
  }
  if (held)
    relate_ctx_return_geom(held);
  /* Any other value is read only for a position its whole box holds */
  if (! geog_cover_box_holds(&grown, geog_position_vec(&q)))
    return 0;
  void *ent;
  const LWGEOM *geom = relate_ctx_borrow_kept(gs, &ent);
  if (! ent)
  {
    /* A value no entry keeps is read in place for this call alone */
    if (gserialized_get_type(gs) != POLYGONTYPE)
      return INT_MAX;
    POINTARRAY stack[GEOG_VIEW_RINGS], *rstack[GEOG_VIEW_RINGS];
    LWPOLY view;
    geog_gs_poly_view(gs, &view, stack, rstack);
    int result = geog_poly_locate_in(&view, &box, &grown, &q);
    geog_gs_poly_view_free(&view);
    return result;
  }
  int result = INT_MAX;
  if (geom && geom->type == POLYGONTYPE)
  {
    const LWPOLY *poly = (const LWPOLY *) geom;
    GeogPolyCover *pc = relate_ctx_cover(ent);
    if (! pc)
    {
      MeosMemory *previous = meos_memory_switch(relate_ctx_memory());
      pc = geog_poly_cover_make_box(poly, &box, &grown);
      meos_memory_switch(previous);
      if (pc)
        relate_ctx_keep_cover(ent, pc, geog_poly_cover_size(pc),
          geog_poly_cover_release);
    }
    if (pc)
      result = geog_poly_locate_at(pc, &q);
  }
  relate_ctx_return_geom(ent);
  return result;
}

/**
 * @brief Return 1 where a serialized geography polygon covers a position,
 * on its boundary or inside it, exactly on its degrees, and 0 where it does
 * not (#geog_gs_locate_lonlat)
 * @param[in] gs Serialized geography polygon, not empty
 * @param[in] lon,lat Position, in degrees
 * @errval INT_MAX
 */
int
geog_gs_cover_lonlat(const GSERIALIZED *gs, double lon, double lat)
{
  return geog_locate_covers(geog_gs_locate_lonlat(gs, lon, lat));
}

/**
 * @brief Set in @p covered which of the positions a line or a point of a
 * geography holds, on one of its edges or at one of its vertices, its
 * vertices read once for every position (#geog_vertices_read)
 * @errval false
 */
static bool
geog_ptarray_holds(const POINTARRAY *pa, const POINT2D *pts,
  const double *vec, int n, bool *covered)
{
  int nv = (int) pa->npoints;
  if (nv == 0)
    return true;
  POINT2D *v = palloc(sizeof(POINT2D) * nv);
  double *vv = palloc(sizeof(double) * 4 * nv);
  bool ok = geog_vertices_read(pa, nv, v, vv);
  for (int i = 0; i < n && ok; i++)
  {
    if (covered[i])
      continue;
    if (nv == 1)
      covered[i] = lonlat_same_position(&v[0], &pts[i], false);
    for (int k = 0; k + 1 < nv && ok && ! covered[i]; k++)
    {
      int side, on = geog_edge_holds(&v[k], &v[k + 1], &vv[4 * k],
        &vv[4 * (k + 1)], &pts[i], &vec[4 * i], &side);
      if (on == 2)
      {
        meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
          "Whether a geography line holds a position is undecided");
        ok = false;
      }
      covered[i] = (on == 1);
    }
  }
  pfree(v); pfree(vv);
  return ok;
}

/* What the members of a geography make of a position: inside a polygon or
 * at a point, on the boundary of a polygon, on a line, and the number of the
 * ends of its lines at the position (#geog_lwgeom_place_points) */
typedef struct
{
  bool interior;
  bool boundary;
  bool online;
  int ends;
} GeogPlace;

/**
 * @brief Read in @p place what the members of a geography make of each
 * position, exactly on their degrees
 * @details A point holds its own position in its interior, a line the
 * positions on its edges, its two ends counted apart, and a polygon those
 * inside it and on its boundary (#geog_poly_locate_lonlat), the polygon read
 * once for every position, and a collection what its members make of it
 * @errval false
 */
static bool
geog_lwgeom_place_points(const LWGEOM *geom, const POINT2D *pts,
  const double *vec, int n, GeogPlace *place)
{
  switch (geom->type)
  {
    case POINTTYPE:
    case LINETYPE:
    {
      const POINTARRAY *pa = (geom->type == POINTTYPE) ?
        ((const LWPOINT *) geom)->point : ((const LWLINE *) geom)->points;
      if (pa->npoints == 0)
        return true;
      bool *held = palloc0(sizeof(bool) * n);
      bool ok = geog_ptarray_holds(pa, pts, vec, n, held);
      POINT2D first, last;
      getPoint2d_p(pa, 0, &first);
      getPoint2d_p(pa, pa->npoints - 1, &last);
      for (int i = 0; i < n && ok; i++)
      {
        if (! held[i])
          continue;
        if (geom->type == POINTTYPE)
        {
          place[i].interior = true;
          continue;
        }
        place[i].online = true;
        place[i].ends += (int) lonlat_same_position(&first, &pts[i], false) +
          (int) lonlat_same_position(&last, &pts[i], false);
      }
      pfree(held);
      return ok;
    }
    case POLYGONTYPE:
    {
      if (lwgeom_is_empty(geom))
        return true;
      GeogPolyCover *pc = geog_poly_cover_make((const LWPOLY *) geom);
      if (! pc)
        return false;
      bool ok = true;
      for (int i = 0; i < n && ok; i++)
      {
        int loc = geog_poly_locate_lonlat(pc, pts[i].x, pts[i].y);
        ok = (loc != INT_MAX);
        if (loc == GEOG_LOCATE_INTERIOR)
          place[i].interior = true;
        else if (loc == GEOG_LOCATE_BOUNDARY)
          place[i].boundary = true;
      }
      geog_poly_cover_free(pc);
      return ok;
    }
    default:
    {
      assert(lwgeom_is_collection(geom));
      const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
      for (uint32_t k = 0; k < coll->ngeoms; k++)
        if (! geog_lwgeom_place_points(coll->geoms[k], pts, vec, n, place))
          return false;
      return true;
    }
  }
}

/**
 * @brief Return whether a geography satisfies a spatial relationship with a
 * point set from the numbers of its points it places outside it, inside it
 * and on its boundary, indexed by #GEOG_LOCATE_OUTSIDE,
 * #GEOG_LOCATE_INTERIOR and #GEOG_LOCATE_BOUNDARY
 * @details The geography covers the point set where no point lies outside
 * it, contains it where besides one lies inside it, and touches it where none
 * lies inside it and one on its boundary
 */
static bool
geog_relate_counts(const int count[3], spatialRel rel)
{
  if (rel == TOUCHES)
    return count[GEOG_LOCATE_INTERIOR] == 0 &&
      count[GEOG_LOCATE_BOUNDARY] > 0;
  return count[GEOG_LOCATE_OUTSIDE] == 0 &&
    (rel == COVERS || count[GEOG_LOCATE_INTERIOR] > 0);
}

/**
 * @brief Set in @p result whether the first geography satisfies a spatial
 * relationship with a point or a multipoint, exactly on their degrees
 * @details Each point of the second geography is placed by the members of
 * the first one (#geog_lwgeom_place_points). A position inside a member is
 * inside the geography. Any other is on its boundary where it is on the
 * boundary of one of its polygons, or at the ends of an odd number of its
 * lines, a closed line having no end, as the mod-2 rule of the DE-9IM states
 * the boundary of a multiline; a position on a line at the ends of an even
 * number of its lines is inside it. The relationship is read from the
 * numbers of points so placed (#geog_relate_counts), as the planar
 * relationships of #geom_spatialrel read the DE-9IM. A polygon and a point
 * are read in place (#geog_gs_locate_lonlat), as a temporal geography point
 * reads its polygon
 * @param[in] gs1 Geography, not empty, and not a collection of members of
 * several types for contains and touches
 * @param[in] gs2 Point or multipoint geography, not empty
 * @param[in] rel Relationship: #COVERS, #CONTAINS or #TOUCHES
 * @param[out] result Answer
 * @errval false
 * @errval false
 */
static bool
geog_relate_points(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  spatialRel rel, bool *result)
{
  int count[3] = { 0, 0, 0 };
  if (gserialized_get_type(gs1) == POLYGONTYPE &&
      gserialized_get_type(gs2) == POINTTYPE)
  {
    const POINT2D *p = GSERIALIZED_POINT2D_P(gs2);
    int loc = geog_gs_locate_lonlat(gs1, p->x, p->y);
    if (loc == INT_MAX)
      return false;
    count[loc]++;
    *result = geog_relate_counts(count, rel);
    return true;
  }
  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return false;
  LWPOINTITERATOR *it = lwpointiterator_create(geom2);
  int n = (int) lwgeom_count_vertices(geom2);
  POINT2D *pts = palloc(sizeof(POINT2D) * Max(n, 1));
  double *vec = palloc(sizeof(double) * 4 * Max(n, 1));
  GeogPlace *place = palloc0(sizeof(GeogPlace) * Max(n, 1));
  POINT4D p4;
  int k = 0;
  while (k < n && lwpointiterator_next(it, &p4))
  {
    pts[k].x = p4.x;
    pts[k].y = p4.y;
    lonlat_vector_bounded(p4.x, p4.y, &vec[4 * k]);
    k++;
  }
  lwpointiterator_destroy(it);
  bool ok = geog_lwgeom_place_points(geom1, pts, vec, k, place);
  for (int i = 0; i < k && ok; i++)
  {
    const GeogPlace *p = &place[i];
    if (p->interior)
      count[GEOG_LOCATE_INTERIOR]++;
    else if (p->boundary || p->ends % 2 == 1)
      count[GEOG_LOCATE_BOUNDARY]++;
    else if (p->online)
      count[GEOG_LOCATE_INTERIOR]++;
    else
      count[GEOG_LOCATE_OUTSIDE]++;
  }
  pfree(pts); pfree(vec); pfree(place);
  lwgeom_free(geom1); lwgeom_free(geom2);
  if (! ok)
    return false;
  *result = geog_relate_counts(count, rel);
  return true;
}

/**
 * @brief Return true where a geography and a point set are valid arguments
 * of a spatial relationship over geography, and set in @p empty whether one
 * of them is empty
 * @details The boundary that contains and touches read is not one the DE-9IM
 * states for a collection of members of several dimensions, which covers does
 * not read
 * @param[in] gs1 Geography
 * @param[in] gs2 Point or multipoint geography
 * @param[in] rel Relationship: #COVERS, #CONTAINS or #TOUCHES
 * @param[out] empty True where one of the geographies is empty
 */
pg_nodiscard static bool
ensure_geog_relate_points(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  spatialRel rel, bool *empty)
{
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_geodetic_geo(gs1) ||
      ! ensure_has_not_Z_geo(gs1) || ! ensure_has_not_Z_geo(gs2))
    return false;
  const char *relname = (rel == COVERS) ? "covers" :
    ((rel == CONTAINS) ? "contains" : "touches");
  if (! gserialized_is_point(gs2))
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Whether a geography %s a geography of type %s is not provided: it "
      "needs the meeting of two great-circle arcs decided exactly", relname,
      geo_typename((int) gserialized_get_type(gs2)));
    return false;
  }
  if (rel != COVERS && gserialized_get_type(gs1) == COLLECTIONTYPE)
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Whether a geography collection %s a geography is not provided: the "
      "boundary of a collection of members of several dimensions is not one "
      "the DE-9IM states", relname);
    return false;
  }
  *empty = gserialized_is_empty(gs1) || gserialized_is_empty(gs2);
  return true;
}

/* What a walk of the members of a multipoint answers: a member the polygon
 * does not cover, or an empty member */
#define GEOG_COVER_MEMBER_OUT 1
#define GEOG_COVER_MEMBER_EMPTY 2

/**
 * @brief Return #GEOG_COVER_MEMBER_OUT where the serialized geography polygon
 * the argument names does not cover a member of a multipoint, which stops the
 * walk, #GEOG_COVER_MEMBER_EMPTY for an empty member, and 0 for a covered one
 * (#GsWalkFn)
 */
static int
geog_cover_member_fn(uint32_t type, const double *coords, uint32_t npoints,
  uint32_t ndims UNUSED, void *arg)
{
  if (type != POINTTYPE)
    return 0;
  if (npoints == 0)
    return GEOG_COVER_MEMBER_EMPTY;
  return (geog_gs_cover_lonlat((const GSERIALIZED *) arg, coords[0],
    coords[1]) == 1) ? 0 : GEOG_COVER_MEMBER_OUT;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the first geography covers the second one
 * @details The geography covers every position of a point or a multipoint
 * that lies on one of its points, on one of the edges of its lines, the
 * shorter great-circle arcs between their vertices, or on the boundary of
 * one of its polygons or inside it, decided exactly on the degrees, as the
 * geodetic specification states it (meos-geodetic-ops.md). A polygon covers
 * the whole of its boundary, the boundaries of its holes included. Whether a
 * geography covers a line or a polygon needs the meeting of two great-circle
 * arcs decided exactly, which MEOS does not compute, so it is refused
 * @param[in] gs1,gs2 Geographies
 * @errval false
 * @note PostGIS function: @p ST_Covers(geography, geography)
 */
bool
geog_covers(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  bool empty;
  if (! ensure_geog_relate_points(gs1, gs2, COVERS, &empty))
    return false;
  /* An empty geography covers nothing, and nothing is covered by none */
  if (empty)
    return false;
  /* The points of a multipoint are read in place, as a polygon and a point
   * are (#geog_relate_points), the polygon read once kept for the positions
   * after the first, one after the other until one is not covered */
  if (gserialized_get_type(gs1) == POLYGONTYPE &&
      gserialized_get_type(gs2) == MULTIPOINTTYPE)
  {
    size_t size;
    int walk = gs_walk_coords(gs_geometry_ptr(gs2),
      (uint32_t) G2FLAGS_NDIMS(gs2->gflags), &geog_cover_member_fn,
      (void *) gs1, &size);
    if (walk == 0 || walk == GEOG_COVER_MEMBER_OUT)
      return walk == 0;
    if (walk < 0)
      return false;
    /* A multipoint holding an empty point before any point the polygon does
     * not cover is read on its deserialized form */
  }
  bool result;
  return geog_relate_points(gs1, gs2, COVERS, &result) && result;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if the first geography contains the second one
 * @details The geography contains a point or a multipoint where none of its
 * points lies outside the geography and one lies inside it, decided exactly
 * on the degrees, the edges of the geography being the shorter great-circle
 * arcs between their vertices. The boundary of a polygon is its edges and
 * vertices, those of its holes included; that of a line its two ends, a
 * closed line having none, and that of a multiline the ends of an odd number
 * of its lines; a point has none. Whether a geography contains a line or a
 * polygon needs the meeting of two great-circle arcs decided exactly, which
 * MEOS does not compute, so it is refused, and so is a collection of members
 * of several types
 * @param[in] gs1,gs2 Geographies
 * @errval false
 * @note PostGIS function: @p ST_Contains(geometry, geometry)
 */
bool
geog_contains(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  bool empty;
  if (! ensure_geog_relate_points(gs1, gs2, CONTAINS, &empty))
    return false;
  /* An empty geography contains nothing, and nothing contains it */
  if (empty)
    return false;
  bool result;
  return geog_relate_points(gs1, gs2, CONTAINS, &result) && result;
}

/**
 * @ingroup meos_internal_geo_base_rel
 * @brief Return true if two geographies touch, meeting on a boundary with no
 * interior in common
 * @details A geography touches a point or a multipoint, in either order,
 * where one of its points lies on the boundary of the geography and none
 * inside it, decided exactly on the degrees, the boundary being the one
 * #geog_contains states. Two points or multipoints never touch, a point
 * having no boundary. Whether two geographies neither of which is a point
 * or a multipoint touch needs the meeting of two great-circle arcs decided
 * exactly, which MEOS does not compute, so it is refused, and so is a
 * collection of members of several types
 * @param[in] gs1,gs2 Geographies
 * @errval false
 * @note PostGIS function: @p ST_Touches(geometry, geometry)
 */
bool
geog_touches(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* The relationship is symmetric, so the point set is read second */
  VALIDATE_NOT_NULL(gs1, false); VALIDATE_NOT_NULL(gs2, false);
  if (gserialized_is_point(gs1))
  {
    const GSERIALIZED *swap = gs1;
    gs1 = gs2;
    gs2 = swap;
  }
  bool empty;
  if (! ensure_geog_relate_points(gs1, gs2, TOUCHES, &empty))
    return false;
  /* An empty geography touches nothing */
  if (empty)
    return false;
  bool result;
  return geog_relate_points(gs1, gs2, TOUCHES, &result) && result;
}

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the distance between two geographies
 * @param[in] gs1,gs2 Geographies
 * @param[in] use_spheroid True when using a spheroid
 * @note PostGIS function: @p geography_distance_uncached(PG_FUNCTION_ARGS).
 * We initialize the spheroid to the one of the SRID, as #geog_dwithin does.
 * The closest positions are searched to the end, without the distance at
 * which PostGIS leaves the search
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
geog_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_geodetic_geo(gs1))
    return -1.0;

  /* Return NULL on empty arguments. */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2) )
    return -1.0;

  /* Initialize spheroid */
  SPHEROID s;
  geog_measure_spheroid(gserialized_get_srid(gs1), use_spheroid, &s);

  /* Two points, the values of the instants of temporal geography points, are
   * given to the kernel as views of their serialized coordinates: its arm for
   * two points reads their coordinates alone */
  bool points = gserialized_get_type(gs1) == POINTTYPE &&
    gserialized_get_type(gs2) == POINTTYPE;
  POINTARRAY pa1, pa2;
  LWPOINT p1, p2;
  LWGEOM *lwgeom1, *lwgeom2;
  if (points)
  {
    gs_lwpoint_view(&p1, &pa1, gs1);
    gs_lwpoint_view(&p2, &pa2, gs2);
    lwgeom1 = (LWGEOM *) &p1;
    lwgeom2 = (LWGEOM *) &p2;
  }
  else
  {
    lwgeom1 = lwgeom_from_gserialized(gs1);
    if (! lwgeom1)
      return -1.0;
    lwgeom2 = lwgeom_from_gserialized(gs2);
    if (! lwgeom2)
    {
      lwgeom_free(lwgeom1);
      return -1.0;
    }
    /* Make sure we have boxes attached */
    lwgeom_add_bbox_deep(lwgeom1, NULL);
    lwgeom_add_bbox_deep(lwgeom2, NULL);
  }

  double distance = geog_distance_model(lwgeom1, lwgeom2, &s, 0.0, NULL);

  /* Clean up */
  if (! points)
  {
    lwgeom_free(lwgeom1);
    lwgeom_free(lwgeom2);
  }

  /* Something went wrong, negative or infinite return... */
  if (distance < 0.0 || distance == DBL_MAX)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "geography_distance returned distance < 0.0");
    return -1.0;
  }

  return distance;
}

/*****************************************************************************
 * Functions adapted from lwgeom_inout.c
 *****************************************************************************/

/**
 * @brief Check the consistency of the metadata to enforce in the typmod: SRID,
 * type, and dimensionality
 * @details If things are inconsistent, return NULL
 * @note Function from gserialized_typmod.c
 */
GSERIALIZED *
postgis_valid_typmod(GSERIALIZED *gs, int32_t typmod)
{
  int32 geom_srid = gserialized_get_srid(gs);
  int32 geom_type = gserialized_get_type(gs);
  int32 geom_z = gserialized_has_z(gs);
  int32 geom_m = gserialized_has_m(gs);
  int32 typmod_srid = TYPMOD_GET_SRID(typmod);
  int32 typmod_type = TYPMOD_GET_TYPE(typmod);
  int32 typmod_z = TYPMOD_GET_Z(typmod);
  int32 typmod_m = TYPMOD_GET_M(typmod);

  /* No typmod (-1) => no preferences */
  if (typmod < 0) return gs;

  /* MEOS: a type word above the type numbers names no type */
  if (! gserialized_type_known((uint32_t) geom_type))
    return NULL;

  /*
  * #3031: If a user is handing us a MULTIPOINT EMPTY but trying to fit it into
  * a POINT geometry column, there's a strong chance the reason she has
  * a MULTIPOINT EMPTY because we gave it to her during data dump,
  * converting the internal POINT EMPTY into a EWKB MULTIPOINT EMPTY
  * (because EWKB doesn't have a clean way to represent POINT EMPTY).
  * In such a case, it makes sense to turn the MULTIPOINT EMPTY back into a
  * point EMPTY, rather than throwing an error.
  */
  if ( typmod_type == POINTTYPE && geom_type == MULTIPOINTTYPE &&
       gserialized_is_empty(gs) )
  {
    LWPOINT *empty_point = lwpoint_construct_empty(geom_srid, geom_z, geom_m);
    geom_type = POINTTYPE;
    pfree(gs);
    /* MEOS: use internal geo_serialize that copes with both geom and geog */
    gs = geo_serialize(lwpoint_as_lwgeom(empty_point));
    lwpoint_free(empty_point);
  }

  /* Typmod has a preference for SRID, but geometry does not? Harmonize the geometry SRID. */
  if ( typmod_srid > 0 && geom_srid == 0 )
  {
    gserialized_set_srid(gs, typmod_srid);
    geom_srid = typmod_srid;
  }

  /* Typmod has a preference for SRID? Geometry SRID had better match. */
  if ( typmod_srid > 0 && typmod_srid != geom_srid )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Geometry SRID (%d) does not match column SRID (%d)",
      geom_srid, typmod_srid);
    return NULL;
  }

  /* Typmod has a preference for geometry type. */
  if ( typmod_type > 0 &&
          /* GEOMETRYCOLLECTION column can hold any kind of collection */
          ( (typmod_type == COLLECTIONTYPE && !
              (geom_type == COLLECTIONTYPE || geom_type == MULTIPOLYGONTYPE ||
               geom_type == MULTIPOINTTYPE || geom_type == MULTILINETYPE )) ||
           /* Other types must be strictly equal. */
           (typmod_type != geom_type)) )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Geometry type (%s) does not match column type (%s)",
      lwtype_name(geom_type), lwtype_name(typmod_type));
    return NULL;
  }

  /* Mismatched Z dimensionality. */
  if ( typmod_z && ! geom_z )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Column has Z dimension but geometry does not");
    return NULL;
  }

  /* Mismatched Z dimensionality (other way). */
  if ( geom_z && ! typmod_z )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Geometry has Z dimension but column does not");
    return NULL;
  }

  /* Mismatched M dimensionality. */
  if ( typmod_m && ! geom_m )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Column has M dimension but geometry does not");
    return NULL;
  }

  /* Mismatched M dimensionality (other way). */
  if ( geom_m && ! typmod_m )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Geometry has M dimension but column does not");
    return NULL;
  }

  return gs;
}

/**
 * @brief Return the geometry a reader built, or NULL when one of its
 * coordinates is not finite
 * @details A NaN or an infinite coordinate has no position, so no reader
 * returns a geometry
 * holding one, as #tinstant_make refuses it in a temporal point
 * (#ensure_finite_geo). A geometry refused is freed
 */
static GSERIALIZED *
geo_read_result(GSERIALIZED *gs)
{
  if (! gs || ensure_finite_geo(gs))
    return gs;
  pfree(gs);
  return NULL;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geometry from its Well-Known Text (WKT), Well-Known Binary
 * (WKB) or GeoJSON representation
 * @details The format is @p '[SRID=#;]wkt|wkb'. Examples of input are as
 * follows:
 * @code
 * 'SRID=99;POINT(0 0)'
 * 'POINT(0 0)' --> assumes SRID=SRID_UNKNOWN
 * 'SRID=99;0101000000000000000000F03F000000000000004'
 * '0101000000000000000000F03F000000000000004'
 * '{"type":"Point","coordinates":[1,1]}'
 * @endcode
 * @param[in] str String
 * @param[in] typmod Typmod
 * @note PostGIS function: @p LWGEOM_in(PG_FUNCTION_ARGS)
 */
GSERIALIZED *
geom_in(const char *str, int32 typmod)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);

  LWGEOM_PARSER_RESULT lwg_parser_result;
  LWGEOM *lwgeom;
  GSERIALIZED *result;
  int32_t srid = 0;

  lwgeom_parser_result_init(&lwg_parser_result);

  /* Empty string. */
  if (str[0] == '\0')
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT, "parse error - invalid geometry");
    return NULL;
  }

  /* Starts with "SRID=" */
  const char *str1 = str;
  if (pg_strncasecmp(str1, "SRID=", 5) == 0)
  {
    /* Roll forward to semi-colon */
    int delim = 0;
    while ((str1)[delim] != ';' && (str1)[delim] != '\0')
      delim++;
    if ((str1)[delim] == '\0')
    {
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Could not parse geometry value: %s", str);
      return NULL;
    }

    /* Check next character to see if we have WKB */
    if ((str1)[delim + 1] == '0')
    {
      char *tmp = palloc(sizeof(char) * (delim + 1));
      strncpy(tmp, str1, delim);
      /* Null terminate the SRID= string */
      tmp[delim] = '\0';
      /* Set str1 to the start of the real WKB */
      str1 += delim + 1;
      /* Move str to the start of the numeric part and parse the SRID number */
      srid = atoi(tmp + 5);
      pfree(tmp);
    }
  }

  /* WKB? Let's find out. */
  if (str1[0] == '0')
  {
    size_t hexsize = strlen(str1);
    unsigned char *wkb = bytes_from_hexbytes(str1, hexsize);
    /* A string of an odd length, or one carrying a character that is not a
     * hexadecimal digit, encodes nothing */
    if (! wkb)
    {
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Could not parse geometry value: %s", str);
      return NULL;
    }
    lwgeom = lwgeom_from_wkb(wkb, hexsize/2, LW_PARSER_CHECK_NONE);
    lwfree(wkb);
    /* The reader is asked for no parser checks, so it answers NULL for bytes
     * that do not spell a geometry */
    if (! lwgeom)
    {
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Could not parse geometry value: %s", str);
      return NULL;
    }
    /* If we picked up an SRID at the head of the WKB set it manually */
    if ( srid ) lwgeom_set_srid(lwgeom, srid);
    /* Add a bbox if necessary */
    if ( lwgeom_needs_bbox(lwgeom) ) lwgeom_add_bbox(lwgeom);
    result = geo_serialize(lwgeom);
    lwgeom_free(lwgeom);
  }
  else if (str1[0] == '{')
  {
    char *srs = NULL;
    lwgeom = lwgeom_from_geojson(str1, &srs);
    if (! lwgeom)
    {
      if (srs)
        lwfree(srs);
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Could not parse geometry value: %s", str);
      return NULL;
    }
    if (srs)
    {
      srid = srs_srid(srs);
      lwfree(srs);
      if (srid == SRID_INVALID)
      {
        lwgeom_free(lwgeom);
        return NULL;
      }
      lwgeom_set_srid(lwgeom, srid);
    }
    result = geo_serialize(lwgeom);
    lwgeom_free(lwgeom);
  }
  /* WKT then. */
  else
  {
    if ( lwgeom_parse_wkt(&lwg_parser_result, (char *) str1,
      LW_PARSER_CHECK_ALL) == LW_FAILURE )
    {
      PG_PARSER_ERROR(lwg_parser_result);
      return NULL;
    }
    lwgeom = lwg_parser_result.geom;
    if ( lwgeom_needs_bbox(lwgeom) )
      lwgeom_add_bbox(lwgeom);
    result = geo_serialize(lwgeom);
    lwgeom_free(lwgeom);
  }

  if (result && typmod >= 0)
    result = postgis_valid_typmod(result, typmod);

  /* Don't free the parser result (and hence lwgeom) until we have done */
  /* the typemod check with lwgeom */
  return geo_read_result(result);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a geometry/geography
 * @details The output is `'SRID=#;{wkb in hex form}'`,
 * e.g., @p 'SRID=-99;0101000000000000000000F03F0000000000000040'.
 * The WKB otput is in the machine endian.
 * If SRID=-1, the @p 'SRID=-1;' will probably not be present.
 * @param[in] gs Geometry/geography
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @note PostGIS function: @p LWGEOM_out(PG_FUNCTION_ARGS)
 */
char *
geo_out(const GSERIALIZED *gs, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(gs, NULL);

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  char *result = lwgeom_to_hexwkb_buffer(geom, WKB_EXTENDED);
  lwgeom_free(geom);
  return cstring_size(result, size_out);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geometry/geography from its WKT representation (and
 * optionally a SRID)
 * @details A text carrying an SRID, the EWKT form #geom_in reads, is read
 * with a warning, which leaves the error number as it is, and the SRID given
 * replaces the one read, as PostGIS's @c ST_GeomFromText (@c LWGEOM_from_text)
 * does
 * @param[in] wkt WKT string
 * @param[in] srid SRID
 */
GSERIALIZED *
geo_from_text(const char *wkt, int32 srid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkt, NULL);

  LWGEOM_PARSER_RESULT lwg_parser_result;
  GSERIALIZED *geo_result = NULL;
  LWGEOM *lwgeom;

  if (lwgeom_parse_wkt(&lwg_parser_result, (char *) wkt,
      LW_PARSER_CHECK_ALL) == LW_FAILURE )
  {
    PG_PARSER_ERROR(lwg_parser_result);
    return NULL;
  }

  lwgeom = lwg_parser_result.geom;

  if ( lwgeom->srid != SRID_UNKNOWN )
    meos_error(WARNING, MEOS_ERR_TEXT_INPUT,
      "OGC WKT expected, EWKT provided - use GeomFromEWKT() for this");

  /* read user-requested SRID if any */
  if ( srid > 0 )
    lwgeom_set_srid(lwgeom, srid);

  geo_result = geo_serialize(lwgeom);
  /* Clean up */
  lwgeom_parser_result_free(&lwg_parser_result);
  return geo_read_result(geo_result);
}

/**
 * @brief Return a geometry from its Extended Well-Known Text (EWKT)
 * representation, the WKT representation optionally prefixed with
 * @p 'SRID=#;', and nothing else
 * @param[in] ewkt EWKT string
 */
static LWGEOM *
lwgeom_from_ewkt(const char *ewkt)
{
  LWGEOM_PARSER_RESULT lwg_parser_result;
  lwgeom_parser_result_init(&lwg_parser_result);
  if (lwgeom_parse_wkt(&lwg_parser_result, (char *) ewkt,
      LW_PARSER_CHECK_ALL) == LW_FAILURE)
  {
    PG_PARSER_ERROR(lwg_parser_result);
    return NULL;
  }
  return lwg_parser_result.geom;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geometry from its Well-Known Text (WKT) or Extended
 * Well-Known Text (EWKT) representation
 * @details The text is the WKT representation, optionally prefixed with
 * @p 'SRID=#;', as a temporal point is read from its text; the HexEWKB and
 * GeoJSON representations #geom_in also reads are refused
 * @param[in] ewkt EWKT string
 * @csqlfn #Geom_from_ewkt()
 */
GSERIALIZED *
geom_from_ewkt(const char *ewkt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ewkt, NULL);
  LWGEOM *lwgeom = lwgeom_from_ewkt(ewkt);
  if (! lwgeom)
    return NULL;
  if (lwgeom_needs_bbox(lwgeom))
    lwgeom_add_bbox(lwgeom);
  GSERIALIZED *result = geo_serialize(lwgeom);
  lwgeom_free(lwgeom);
  return geo_read_result(result);
}

/**
 * @ingroup meos_internal_geo_base_inout
 * @brief Return the (Extended) Well-Known Text (EWKT or WKT) representation of
 * a geometry/geography
 * @param[in] gs Geometry/geography
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] extended True for the EWKT representation, false for the WKT one
 * @note This is a a stricter version of #geom_in, where we refuse to
 * accept (HEX)WKB or EWKT.
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
geo_as_wkt(const GSERIALIZED *gs, int maxdd, bool extended,
  size_t *size_out)
{
  assert(gs); assert(maxdd >= 0);

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  char *result = lwgeom_to_wkt(geom, extended ? WKT_EXTENDED : WKT_ISO,
    maxdd, size_out);
  lwgeom_free(geom);
  return result;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the Well-Known Text (WKT) representation of a
 * geometry/geography
 * @param[in] gs Geometry/geography
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @note PostGIS function: @p LWGEOM_asText(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_as_text()
 */
char *
geo_as_text(const GSERIALIZED *gs, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return geo_as_wkt(gs, maxdd, false, size_out);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a
 * geometry/geography
 * @param[in] gs Geometry/geography
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @note This is a a stricter version of #geom_in, where we refuse to
 * accept (HEX)WKB or EWKT.
 * @note PostGIS function: @p LWGEOM_asEWKT(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_as_ewkt()
 */
char *
geo_as_ewkt(const GSERIALIZED *gs, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return geo_as_wkt(gs, maxdd, true, size_out);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geometry from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) or Extended Well-Known Binary (HexEWKB) representation
 * @details The text is read as hexadecimal bytes only, as a temporal value is
 * read from its HexWKB; the WKT, EWKT and GeoJSON representations #geom_in
 * also reads are refused
 * @param[in] hexwkb HexEWKB string
 * @csqlfn #Geom_from_hexewkb()
 */
GSERIALIZED *
geom_from_hexewkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  LWGEOM *lwgeom = lwgeom_from_hexwkb(hexwkb, LW_PARSER_CHECK_ALL);
  if (! lwgeom)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Could not parse geometry value: %s", hexwkb);
    return NULL;
  }
  if (lwgeom_needs_bbox(lwgeom))
    lwgeom_add_bbox(lwgeom);
  GSERIALIZED *result = geo_serialize(lwgeom);
  lwgeom_free(lwgeom);
  return geo_read_result(result);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a geometry/geography
 * @details It writes the variant it is given, as #temporal_as_hexwkb does
 * and carries the Z and M coordinates, by ISO WKB when the variant is not
 * extended
 * @param[in] gs Geometry/geography
 * @param[in] variant Output variant
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @errval NULL
 * @csqlfn #Geo_as_hexwkb()
 */
char *
geo_as_hexwkb(const GSERIALIZED *gs, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(gs, NULL);
  /* The ISO form carries the Z and M coordinates without the SRID */
  if (! (variant & WKB_EXTENDED))
    variant |= (uint8) WKB_ISO;
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  char *result = lwgeom_to_hexwkb_buffer(geom, variant);
  lwgeom_free(geom);
  return cstring_size(result, size_out);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB)
 * representation of a geometry/geography
 * @details It is the HexWKB representation carrying the SRID, whatever the
 * variant states, as #tspatial_as_hexewkb writes it
 * @param[in] gs Geometry/geography
 * @param[in] variant Output variant
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @note PostGIS function: @p AsHEXEWKB(gs, string)
 * @csqlfn #Geo_as_hexewkb()
 */
char *
geo_as_hexewkb(const GSERIALIZED *gs, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(gs, NULL);
  /* Create WKB hex string */
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  char *result = lwgeom_to_hexwkb_buffer(geom, variant | WKB_EXTENDED);
  lwgeom_free(geom);
  return cstring_size(result, size_out);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geometry/geography from its EWKB representation
 * @details This function parses EWKB (extended form) which also contains SRID
 * info.
 * @param[in] wkb WKB bytes
 * @param[in] wkb_size Number of WKB bytes
 * @param[in] srid SRID
 * @note PostGIS function: @p LWGEOMFromEWKB(wkb, [SRID])
 * @note wkb is in *binary* not hex form
 * @csqlfn #Geom_from_wkb()
 */
GSERIALIZED *
geo_from_ewkb(const uint8 *wkb, size_t wkb_size, int32 srid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);

  LWGEOM *geom = lwgeom_from_wkb(wkb, wkb_size, LW_PARSER_CHECK_ALL);
  if (!geom)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT, "Unable to parse WKB string");
    return NULL;
  }

  if (srid > 0)
    lwgeom_set_srid(geom, srid);

  if (lwgeom_needs_bbox(geom))
    lwgeom_add_bbox(geom);

  GSERIALIZED *result = geo_serialize(geom);
  lwgeom_free(geom);
  return geo_read_result(result);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the Extended Well-Known Binary (EWKB) representation of a
 * geometry/geography
 * @details It is the WKB representation carrying the SRID, whatever the
 * variant states, as #tspatial_as_ewkb writes it
 * @param[in] gs Geometry/geography
 * @param[in] variant Output variant
 * @param[out] size Size of result
 * @errval NULL
 * @note PostGIS function: @p WKBFromLWGEOM(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_as_ewkb()
 */
uint8 *
geo_as_ewkb(const GSERIALIZED *gs, uint8 variant, size_t *size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size, NULL); *size = 0;
  VALIDATE_NOT_NULL(gs, NULL);

  /* Create the WKB string */
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  lwvarlena_t *wkb = lwgeom_to_wkb_varlena(geom, variant | WKB_EXTENDED);

  size_t data_size = VARSIZE(wkb) - LWVARHDRSZ;
  uint8_t *result = palloc(data_size);
  memcpy(result, wkb->data, data_size);
  lwgeom_free(geom); pfree(wkb);
  *size = data_size;
  return result;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the Well-Known Binary (WKB) representation of a
 * geometry/geography
 * @details It writes the variant it is given, as #temporal_as_wkb does
 * and carries the Z and M coordinates, by ISO WKB when the variant is not
 * extended
 * @param[in] gs Geometry/geography
 * @param[in] variant Output variant
 * @param[out] size Size of result
 * @errval NULL
 * @csqlfn #Geo_as_wkb()
 */
uint8 *
geo_as_wkb(const GSERIALIZED *gs, uint8 variant, size_t *size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size, NULL); *size = 0;
  VALIDATE_NOT_NULL(gs, NULL);

  /* Create the WKB string */
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  /* The ISO form carries the Z and M coordinates without the SRID */
  if (! (variant & WKB_EXTENDED))
    variant |= (uint8) WKB_ISO;
  lwvarlena_t *wkb = lwgeom_to_wkb_varlena(geom, variant);

  size_t data_size = VARSIZE(wkb) - LWVARHDRSZ;
  uint8_t *result = palloc(data_size);
  memcpy(result, wkb->data, data_size);
  lwgeom_free(geom); pfree(wkb);
  *size = data_size;
  return result;
}

/**
 * @brief Return true if a string is the code of a system followed by a
 * closing character that ends the string, the code returned in the last
 * argument
 * @details The code is written as the standards write it, in decimal digits
 * with no sign, blank or leading zero, and its value is a positive SRID
 * @param[in] str String
 * @param[in] close Character closing the code, `'\0'` for none
 * @param[out] code Code
 */
static bool
srs_code(const char *str, char close, int32_t *code)
{
  const char *pos = str;
  if (*pos < '1' || *pos > '9')
    return false;
  int64_t value = 0;
  for (; *pos >= '0' && *pos <= '9'; pos++)
  {
    value = value * 10 + (*pos - '0');
    if (value > INT32_MAX)
      return false;
  }
  if (close != '\0' && *pos++ != close)
    return false;
  if (*pos != '\0')
    return false;
  *code = (int32_t) value;
  return true;
}

/**
 * @brief Return the length of the authority that starts a string and ends at
 * a separator, 0 where none does
 * @param[in] str String
 * @param[in] sep Separator ending the authority
 */
static size_t
srs_auth_len(const char *str, char sep)
{
  size_t len = strcspn(str, ":/[] \t\n");
  return (len > 0 && str[len] == sep) ? len : 0;
}

/**
 * @brief Return the length of the version that starts a string and ends at a
 * separator, -1 where none does
 * @param[in] str String
 * @param[in] sep Separator ending the version
 * @param[in] empty True if the version may be empty
 */
static int
srs_version_len(const char *str, char sep, bool empty)
{
  size_t len = strspn(str, "0123456789.");
  return (str[len] == sep && (empty || len > 0)) ? (int) len : -1;
}

/**
 * @ingroup meos_geo_base_srid
 * @brief Return the SRID of a coordinate reference system from its name
 * @details The name states an authority and the code of the system in the
 * authority, in one of the forms the GeoJSON and MF-JSON representations and
 * the published OGC standards write, as for the EPSG code 3857:
 * - the short name `EPSG:3857`, and the safe CURIE `[EPSG:3857]`;
 * - the OGC URN `urn:ogc:def:crs:EPSG::3857`, also with a version of the
 *   authority, as in `urn:ogc:def:crs:EPSG:9.9.1:3857`;
 * - the URI `http://www.opengis.net/def/crs/EPSG/0/3857`, also under
 *   `https://` and with another version, as `0` or `9.9.1`.
 *
 * The SRID is that of the authority and the code in `spatial_ref_sys`, from
 * which #srid_srs writes the name of an SRID, the authority spelled as there
 * and the code in decimal digits with no sign, blank or leading zero; the
 * version does not change the system. The WGS 84 longitude and latitude of
 * OGC, as `OGC:CRS84` and `http://www.opengis.net/def/crs/OGC/1.3/CRS84`, is
 * of SRID 4326. Any other name is an error, among them a system of another
 * dimension, as `OGC:CRS84h`
 * @param[in] srs Name of the coordinate reference system
 * @errval SRID_INVALID
 * @csqlfn #Srs_srid()
 */
int32
srs_srid(const char *srs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(srs, SRID_INVALID);

  static const char urn[] = "urn:ogc:def:crs:";
  static const char *uris[] = {"http://www.opengis.net/def/crs/",
    "https://www.opengis.net/def/crs/"};

  /* Split the name into its authority and its code */
  const char *auth = NULL, *code = NULL;
  size_t authlen = 0;
  char close = '\0';
  if (strncmp(srs, urn, sizeof(urn) - 1) == 0)
  {
    auth = srs + sizeof(urn) - 1;
    authlen = srs_auth_len(auth, ':');
    int vlen = authlen ? srs_version_len(auth + authlen + 1, ':', true) : -1;
    if (vlen >= 0)
      code = auth + authlen + 1 + vlen + 1;
  }
  else if (strncmp(srs, uris[0], strlen(uris[0])) == 0 ||
           strncmp(srs, uris[1], strlen(uris[1])) == 0)
  {
    auth = strstr(srs, "/crs/") + sizeof("/crs/") - 1;
    authlen = srs_auth_len(auth, '/');
    int vlen = authlen ? srs_version_len(auth + authlen + 1, '/', false) : -1;
    if (vlen >= 0)
      code = auth + authlen + 1 + vlen + 1;
  }
  else
  {
    auth = srs;
    if (*auth == '[')
    {
      auth++;
      close = ']';
    }
    authlen = srs_auth_len(auth, ':');
    if (authlen)
      code = auth + authlen + 1;
  }

  if (code)
  {
    /* The WGS 84 longitude and latitude, which OGC names */
    static const char crs84[] = "CRS84";
    if (authlen == 3 && strncmp(auth, "OGC", 3) == 0)
    {
      size_t len = sizeof(crs84) - 1;
      if (strncmp(code, crs84, len) == 0 && (close == '\0' ||
          code[len++] == close) && code[len] == '\0')
        return WGS84_SRID;
    }
    else
    {
      char auth_name[256];  /* the width of auth_name in spatial_ref_sys */
      int32_t auth_srid;
      if (authlen < sizeof(auth_name) && srs_code(code, close, &auth_srid))
      {
        memcpy(auth_name, auth, authlen);
        auth_name[authlen] = '\0';
        int32 srid = auth_srid_lookup(auth_name, auth_srid);
        if (srid != SRID_INVALID)
          return srid;
      }
    }
  }
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Unknown coordinate reference system: %s", srs);
  return SRID_INVALID;
}

/**
 * @brief Return a geometry from its GeoJSON representation, of the SRID the
 * coordinate reference system it names, WGS84 where it names none, as
 * #lwgeom_from_ewkt reads the EWKT representation
 * @param[in] geojson GeoJSON string
 */
static LWGEOM *
lwgeom_from_geojson_srid(const char *geojson)
{
  char *srs = NULL;
  int32_t srid = WGS84_SRID;

  LWGEOM *geom = lwgeom_from_geojson(geojson, &srs);
  if (!geom)
  {
    /* Shouldn't get here */
    meos_error(ERROR, MEOS_ERR_GEOJSON_INPUT,
      "lwgeom_from_geojson returned NULL");
    lwfree(srs);
    return NULL;
  }

  /* The SRID the coordinate reference system names, WGS84 where it names
   * none, as the GeoJSON specification states */
  if (srs)
  {
    srid = srs_srid(srs);
    lwfree(srs);
    if (srid == SRID_INVALID)
    {
      lwgeom_free(geom);
      return NULL;
    }
  }
  lwgeom_set_srid(geom, srid);
  return geom;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geometry from its GeoJSON representation
 * @param[in] geojson GeoJSON string
 * @note PostGIS function: @p geom_from_geojson(PG_FUNCTION_ARGS)
 * @csqlfn #Geom_from_geojson()
 */
GSERIALIZED *
geo_from_geojson(const char *geojson)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geojson, NULL);
  LWGEOM *geom = lwgeom_from_geojson_srid(geojson);
  if (! geom)
    return NULL;
  GSERIALIZED *result = geo_serialize(geom);
  lwgeom_free(geom);
  return geo_read_result(result);
}

/**
 * @brief Return the text liblwgeom answers as a string, and free the text
 * @details The data of a length-prefixed `lwvarlena_t` is not null-terminated,
 * so exactly its length is copied, which reads nothing past its end
 * @param[in] txt Text, which the function frees
 * @param[out] size_out Size of the result, the terminating null character
 * included
 */
static char *
lwvarlena_to_cstring(lwvarlena_t *txt, size_t *size_out)
{
  size_t len = LWSIZE_GET(txt->size) - LWVARHDRSZ;
  char *result = pnstrdup(VARDATA(txt), len);
  *size_out = len + 1;
  pfree(txt);
  return result;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the GeoJSON representation of a geometry/geography
 * @details The option is the sum of 1 for the bounding box, 2 for the short
 * name of the coordinate reference system, as in `EPSG:3857`, 4 for its long
 * name, as in `urn:ogc:def:crs:EPSG::3857`, and 8 for the short name of any
 * system but WGS 84. Where @p srs is `NULL`, the name is the one of the SRID
 * of the value in `spatial_ref_sys.csv`, as PostGIS names it from the table
 * `spatial_ref_sys`, and a value of unknown SRID states no system
 * @param[in] gs Geometry/geography
 * @param[in] option Option
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] srs Name of the coordinate reference system, which the output
 * states in place of the one of the SRID @nullable
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @errval NULL
 * @note PostGIS function: @p LWGEOM_asGeoJson(PG_FUNCTION_ARGS)
 * @csqlfn #Geo_as_geojson()
 */
char *
geo_as_geojson(const GSERIALIZED *gs, int option, int maxdd,
  const char *srs, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  /* Retrieve output option
   * 0 = without option
   * 1 = bbox
   * 2 = short crs
   * 4 = long crs
   * 8 = guess if CRS is needed (default)
   */
  int output_bbox = (option & 1) ? LW_TRUE : LW_FALSE;

  /* Name the coordinate reference system the options ask for, as PostGIS
   * function LWGEOM_asGeoJson names it, where the caller names none */
  if (! srs)
  {
    int32_t srid = gserialized_get_srid(gs);
    bool short_crs = (option & 2) ||
      ((option & 8) && srid != WGS84_SRID && srid != SRID_UNKNOWN);
    bool long_crs = (option & 4);
    if (srid != SRID_UNKNOWN && (short_crs || long_crs))
    {
      srs = srid_srs(srid, ! long_crs);
      if (! srs)
        return NULL;
    }
  }

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  lwvarlena_t *txt = lwgeom_to_geojson(geom, srs, maxdd, output_bbox);
  lwgeom_free(geom);
  /* The error of a geometry that GeoJSON cannot state is already raised */
  return txt ? lwvarlena_to_cstring(txt, size_out) : NULL;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return the Scalable Vector Graphics (SVG) path data of a
 * geometry/geography
 * @details The y axis of SVG goes down, so each y coordinate is written with
 * its sign changed. A line or an area is the data of the attribute `d` of a
 * `path` element. A point is the attributes `cx` and `cy` of a `circle`
 * element or, where the coordinates are relative, the attributes `x` and `y`
 * of a `text` or `use` element. The points of a multipoint are separated by
 * commas and the elements of a collection by semicolons. An empty geometry is
 * the empty string
 * @param[in] gs Geometry/geography
 * @param[in] relative True to write each vertex of a path relative to the
 * previous one, false to write its coordinates
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @errval NULL
 * @note PostGIS function: @p LWGEOM_asSVG(PG_FUNCTION_ARGS)
 */
char *
geo_as_svg(const GSERIALIZED *gs, bool relative, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  char *result = lwvarlena_to_cstring(
    lwgeom_to_svg(geom, maxdd, relative ? 1 : 0), size_out);
  lwgeom_free(geom);
  return result;
}

/**
 * @ingroup meos_geo_base_comp
 * @brief Return true if the geometries/geographies are equal vertex by vertex
 * @details PostGIS's `ST_OrderingEquals` answers this: the same type, the
 * same vertices and in the same order. PostGIS's `~=` on two geometries
 * answers another question, the equality of their bounding boxes. Two values
 * in different spatial reference systems are not equal whatever their
 * coordinates, as for the circular buffers and the poses
 * @param[in] gs1,gs2 Geometries/geographies
 * @csqlfn #Geo_same()
 */
bool
geo_same(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs1, false); VALIDATE_NOT_NULL(gs2, false);

  /* The vertex comparison below reads the coordinates alone */
  if (gserialized_get_srid(gs1) != gserialized_get_srid(gs2))
    return false;

  LWGEOM *geom1, *geom2;
  if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
    return false;
  char result = lwgeom_same(geom1, geom2);
  lwgeom_free(geom1); lwgeom_free(geom2);
  return (result == LW_TRUE);
}

/*****************************************************************************
 * Functions adapted from geography_inout.c
 *****************************************************************************/

/**
 * @brief Ensure that the geography type is valid
 * @details The geography type only supports POINT, LINESTRING, POLYGON, MULTI*
 * variants of same, and GEOMETRYCOLLECTION. If the input type is not one of
 * those, raise an error and return false.
 */
static bool
geography_valid_type(uint8_t type)
{
  if (! (type == POINTTYPE || type == LINETYPE || type == POLYGONTYPE ||
          type == MULTIPOINTTYPE || type == MULTILINETYPE ||
          type == MULTIPOLYGONTYPE || type == COLLECTIONTYPE) )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "Geography type does not support %s", lwtype_name(type));
    return false;
  }
  return true;
}

/**
 * @brief Ensure that a geometry and every geometry it collects have a type a
 * geography supports
 * @details A collection is checked through its members, which are the types
 * #geography_valid_type accepts at any depth, as the geodetic flag that
 * lwgeom_set_geodetic sets in each member requires. PostGIS reads only the
 * type of the outer geometry and relies on lwgeom_set_geodetic raising for a
 * member, an error that ends the statement; under an error handler that does
 * not exit the check comes first, so that no geography is built over a curve.
 */
bool
ensure_valid_geography(const LWGEOM *geom)
{
  if (! geography_valid_type(geom->type))
    return false;
  if (geom->type == MULTIPOINTTYPE || geom->type == MULTILINETYPE ||
      geom->type == MULTIPOLYGONTYPE || geom->type == COLLECTIONTYPE)
  {
    const LWCOLLECTION *col = (const LWCOLLECTION *) geom;
    for (uint32_t i = 0; i < col->ngeoms; i++)
      if (! ensure_valid_geography(col->geoms[i]))
        return false;
  }
  return true;
}

/**
 * @brief Return a geography from a LWGEOM
 * @note Function derived from
 *   GSERIALIZED* gserialized_geography_from_lwgeom(LWGEOM *lwgeom,
 *   int32 geog_typmod)
 */
GSERIALIZED *
geog_from_lwgeom(LWGEOM *lwgeom, int32 typmod)
{
  GSERIALIZED *result = NULL;

  /* Check that this is a type we can handle */
  if (! ensure_valid_geography(lwgeom))
    return NULL;

  /* Set geodetic flag */
  lwgeom_set_geodetic(lwgeom, true);

  /* Force the geometry to have valid geodetic coordinate range. */
  lwgeom_nudge_geodetic(lwgeom);
  /* Contrary to PostGIS, we do not issue a warning if the coordinate values
   * were coerced into the range [-180 -90, 180 90] for geography */
  lwgeom_force_geodetic(lwgeom);

  /* Force default SRID to the default */
  lwgeom->srid = srid_geodetic_default(lwgeom->srid, true);

  /*
   * Serialize our lwgeom and set the geodetic flag so subsequent
   * functions do the right thing.
  */
  result = geog_serialize(lwgeom);

  /* Check for typmod agreement */
  if (result && typmod >= 0)
    result = postgis_valid_typmod(result, typmod);

  return result;
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geography from its Well-Known Text or Binary (WKT or Binary)
 * representation
 * @param[in] str String
 * @param[in] typmod Typmod
 * @note PostGIS function: @p geography_in(PG_FUNCTION_ARGS)
 */
GSERIALIZED *
geog_in(const char *str, int32 typmod)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);

  LWGEOM_PARSER_RESULT lwg_parser_result;
  LWGEOM *lwgeom = NULL;

  lwgeom_parser_result_init(&lwg_parser_result);

  /* Empty string. */
  if ( str[0] == '\0' )
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT, "parse error - invalid geography");
    return NULL;
  }

  /* WKB? Let's find out. */
  if ( str[0] == '0' )
  {
    /* TODO: 20101206: No parser checks! This is inline with current 1.5 behavior,
     * but needs discussion */
    lwgeom = lwgeom_from_hexwkb(str, LW_PARSER_CHECK_NONE);
    /* Error out if something went sideways */
    if (!  lwgeom )
    {
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT, "parse error - invalid geometry");
      return NULL;
    }
  }
  /* WKT then. */
  else
  {
    if ( lwgeom_parse_wkt(&lwg_parser_result, (char *) str,
        LW_PARSER_CHECK_ALL) == LW_FAILURE )
    {
      PG_PARSER_ERROR(lwg_parser_result);
      return NULL;
    }
    lwgeom = lwg_parser_result.geom;
  }

  GSERIALIZED *result = NULL;
  /* Error on any SRID != default */
  if (lwgeom->srid == SRID_UNKNOWN || ensure_srid_is_latlong(lwgeom->srid))
    /* Convert to gserialized */
    result = geog_from_lwgeom(lwgeom, typmod);

  /* Clean up and return */
  lwgeom_free(lwgeom);
  return geo_read_result(result);
}

/**
 * @brief Return a geography from a geometry a reader of a representation
 * read, refusing an SRID that is not a longitude and latitude system and
 * taking WGS84 where it states none, as #geog_in does
 * @param[in] lwgeom Geometry read, freed by the function
 */
static GSERIALIZED *
geog_from_read(LWGEOM *lwgeom)
{
  GSERIALIZED *result = NULL;
  if (lwgeom->srid == SRID_UNKNOWN || ensure_srid_is_latlong(lwgeom->srid))
    result = geog_from_lwgeom(lwgeom, -1);
  lwgeom_free(lwgeom);
  return geo_read_result(result);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geography from its Well-Known Text (WKT) or Extended
 * Well-Known Text (EWKT) representation
 * @details The text is the WKT representation, optionally prefixed with
 * @p 'SRID=#;' naming a longitude and latitude system, WGS84 where it names
 * none, as #geom_from_ewkt reads a geometry; the HexEWKB representation
 * #geog_in also reads is refused
 * @param[in] ewkt EWKT string
 * @csqlfn #Geog_from_ewkt()
 */
GSERIALIZED *
geog_from_ewkt(const char *ewkt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ewkt, NULL);
  LWGEOM *lwgeom = lwgeom_from_ewkt(ewkt);
  if (! lwgeom)
    return NULL;
  return geog_from_read(lwgeom);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geography from its Well-Known Binary (WKB) or Extended
 * Well-Known Binary (EWKB) representation
 * @details The SRID is the one the value states, a longitude and latitude
 * system, WGS84 where it states none, as #geo_from_ewkb reads a geometry
 * @param[in] wkb WKB bytes
 * @param[in] wkb_size Number of WKB bytes
 * @csqlfn #Geog_from_wkb()
 */
GSERIALIZED *
geog_from_ewkb(const uint8 *wkb, size_t wkb_size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  LWGEOM *lwgeom = lwgeom_from_wkb(wkb, wkb_size, LW_PARSER_CHECK_ALL);
  if (! lwgeom)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT, "Unable to parse WKB string");
    return NULL;
  }
  return geog_from_read(lwgeom);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geography from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) or Extended Well-Known Binary (HexEWKB) representation
 * @details The text is read as hexadecimal bytes only, as #geom_from_hexewkb
 * reads a geometry; the WKT and EWKT representations #geog_in also reads are
 * refused
 * @param[in] hexwkb HexEWKB string
 * @csqlfn #Geog_from_hexewkb()
 */
GSERIALIZED *
geog_from_hexewkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  LWGEOM *lwgeom = lwgeom_from_hexwkb(hexwkb, LW_PARSER_CHECK_ALL);
  if (! lwgeom)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Could not parse geography value: %s", hexwkb);
    return NULL;
  }
  return geog_from_read(lwgeom);
}

/**
 * @ingroup meos_geo_base_inout
 * @brief Return a geography from its GeoJSON representation
 * @details The SRID is the one of the coordinate reference system the value
 * names, a longitude and latitude system, WGS84 where it names none, as
 * #geo_from_geojson reads a geometry
 * @param[in] geojson GeoJSON string
 * @csqlfn #Geog_from_geojson()
 */
GSERIALIZED *
geog_from_geojson(const char *geojson)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geojson, NULL);
  LWGEOM *lwgeom = lwgeom_from_geojson_srid(geojson);
  if (! lwgeom)
    return NULL;
  return geog_from_read(lwgeom);
}

/**
 * @ingroup meos_geo_base_conversion
 * @brief Return a geography from a geometry
 * @param[in] gs Geometry
 * @note PostGIS function: @p geography_from_geometry(PG_FUNCTION_ARGS)
 * @sqlfn geography()
 */
GSERIALIZED *
geom_to_geog(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;
  if (! ensure_valid_geography(lwgeom))
  {
    lwgeom_free(lwgeom);
    return NULL;
  }
  /* Force default SRID */
  lwgeom->srid = srid_geodetic_default(lwgeom->srid, true);

  GSERIALIZED *result = NULL;
  /* Error on any SRID != default */
  if (ensure_srid_is_latlong(lwgeom->srid))
  {
    /* Force the geometry to have valid geodetic coordinate range. */
    lwgeom_nudge_geodetic(lwgeom);
    /* Contrary to PostGIS, we do not issue a warning if the coordinate values
     * were coerced into the range [-180 -90, 180 90] for geography */
    lwgeom_force_geodetic(lwgeom);

    /* force recalculate of box by dropping */
    lwgeom_drop_bbox(lwgeom);

    lwgeom_set_geodetic(lwgeom, true);
    /* We are trusting geography_serialize will add a box if needed */
    result = geo_serialize(lwgeom);
  }
  lwgeom_free(lwgeom);
  return result;
}

/**
 * @ingroup meos_geo_base_conversion
 * @brief Return a geometry from a geography
 * @param[in] gs Geography
 * @note PostGIS function: @p geometry_from_geography(PG_FUNCTION_ARGS)
 * @sqlfn geometry()
 */
GSERIALIZED *
geog_to_geom(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;
  /* Recalculate the boxes after re-setting the geodetic bit */
  lwgeom_set_geodetic(lwgeom, false);
  lwgeom_refresh_bbox(lwgeom);
  /* We want "geometry" to think all our "geography" has an SRID, and the
     implied SRID is the default, so we fill that in if our SRID is actually
     unknown. */
  lwgeom->srid = srid_geodetic_default(lwgeom->srid, true);

  GSERIALIZED *result = geom_serialize(lwgeom);
  lwgeom_free(lwgeom);
  return result;
}

/*****************************************************************************
 * Functions adapted from lwgeom_functions_analytic.c
 *****************************************************************************/

/**
 * @brief Interpolate a point from a line
 * @pre The argument @p fraction is in [0,1] and the type of the geometry is
 * @p LINETYPE
 * @note PostGIS function: @p LWGEOM_line_interpolate_point(PG_FUNCTION_ARGS)
 */
LWGEOM *
lwgeom_line_interpolate_point(LWGEOM *lwgeom, double fraction, int32_t srid,
  char repeat, bool spheroid)
{
  assert(fraction >= 0 && fraction <= 1);
  assert(lwgeom->type == LINETYPE);
  LWLINE *lwline = lwgeom_as_lwline(lwgeom);
  bool geodetic = (bool) FLAGS_GET_GEODETIC(lwgeom->flags);
  POINTARRAY *opa;
  if (geodetic)
  {
    SPHEROID s;
    geog_measure_spheroid(srid, spheroid, &s);
    opa = geog_ptarray_interpolate_points(lwline->points, fraction, &s,
      (bool) repeat);
  }
  else
  {
    opa = lwline_interpolate_points(lwline, fraction, repeat);
    /* On a line of length zero #lwline_interpolate_points sets the first point
     * alone, to the end of the line, where every other point is as well */
    if (opa->npoints > 1 && ptarray_length_2d(lwline->points) == 0.0)
    {
      POINT4D p;
      getPoint4d_p(opa, 0, &p);
      for (uint32_t i = 1; i < opa->npoints; i++)
        ptarray_set_point4d(opa, i, &p);
    }
  }
  LWGEOM *result;
  if (opa->npoints <= 1)
    result = lwpoint_as_lwgeom(lwpoint_construct(srid, NULL, opa));
  else
  {
    result = lwmpoint_as_lwgeom(lwmpoint_construct(srid, opa));
    ptarray_free(opa);
  }
  if (geodetic)
    lwgeom_set_geodetic(result, true);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Interpolate one or several points from a line
 * @details The point of a geography line is on the great circle of its edge
 * and the length is measured on the earth model, with the height if any
 * @param[in] gs Geometry/geography
 * @param[in] fraction Value in [0,1] representing the distance where the point
 * is located
 * @param[in] repeat True when obtaining several points
 * @param[in] spheroid True to measure a geography on the spheroid, false on
 * the sphere
 * @note PostGIS function: @p LWGEOM_line_interpolate_point(PG_FUNCTION_ARGS)
 * @csqlfn #Line_interpolate_point()
 */
GSERIALIZED *
line_interpolate_point(const GSERIALIZED *gs, double fraction, bool repeat,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_finite(fraction))
    return NULL;
  if (fraction < 0 || fraction > 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Second argument is not within [0,1]");
    return NULL;
  }
  if (gserialized_get_type(gs) != LINETYPE)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "First argument is not a line");
    return NULL;
  }

  int32_t srid = gserialized_get_srid(gs);
  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return NULL;
  LWGEOM *lwresult = lwgeom_line_interpolate_point(lwgeom, fraction, srid,
    repeat, spheroid);

  GSERIALIZED *result = geo_serialize(lwresult);
  lwgeom_free(lwgeom); lwgeom_free(lwresult);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return a subline from a line
 * @param[in] gs Geometry/geography
 * @param[in] origin,to Values in [0,1] representing the fractional locations
 * where the subline starts and ends
 * @param[in] spheroid True to measure a geography on the spheroid, false on
 * the sphere
 * @note PostGIS function: @p LWGEOM_line_substring(PG_FUNCTION_ARGS)
 * @csqlfn #Line_substring()
 */
GSERIALIZED *
line_substring(const GSERIALIZED *gs, double origin, double to, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_finite(origin) || ! ensure_finite(to))
    return NULL;
  if (origin < 0 || origin > 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Second argument is not within [0,1]");
    return NULL;
  }
  if (to < 0 || to > 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Third argument is not within [0,1]");
    return NULL;
  }
  if (origin > to)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Second argument must be smaller then the third one");
    return NULL;
  }

  LWGEOM *olwgeom;
  POINTARRAY *opa;
  uint32_t type = gserialized_get_type(gs);
  bool geodetic = (bool) FLAGS_GET_GEODETIC(gs->gflags);
  SPHEROID s;
  if (geodetic)
    geog_measure_spheroid(gserialized_get_srid(gs), spheroid, &s);
  if (type == LINETYPE)
  {
    LWLINE *iline = lwgeom_as_lwline(lwgeom_from_gserialized(gs));
    if (! iline)
      return NULL;
    if (lwgeom_is_empty((LWGEOM *) iline))
    {
      /* TODO return empty line */
      // lwline_release(iline); /* MEOS remove memory leaks */
      lwline_free(iline);
      return NULL;
    }

    POINTARRAY *ipa = iline->points;
    opa = geodetic ? geog_ptarray_substring(ipa, origin, to, &s) :
      ptarray_substring(ipa, origin, to, 0);
    if (opa->npoints == 1) /* Point returned */
      olwgeom = (LWGEOM *)lwpoint_construct(iline->srid, NULL, opa);
    else
      olwgeom = (LWGEOM *)lwline_construct(iline->srid, NULL, opa);
    lwline_free(iline); /* MEOS remove memory leaks */
  }
  else if (type == MULTILINETYPE)
  {
    uint32_t i = 0, g = 0;
    int homogeneous = LW_TRUE;
    double length = 0.0, sublength = 0.0, maxprop = 0.0;
    LWMLINE *iline = lwgeom_as_lwmline(lwgeom_from_gserialized(gs));
    if (! iline)
      return NULL;
    if ( lwgeom_is_empty((LWGEOM*)iline) )
    {
      /* TODO return empty collection */
      // lwline_release(iline); /* MEOS remove memory leaks */
      lwmline_free(iline);
      return NULL;
    }

    /* Calculate the total length of the mline */
    for (i = 0; i < iline->ngeoms; i++)
    {
      LWLINE *subline = (LWLINE*)iline->geoms[i];
      if ( subline->points && subline->points->npoints > 1 )
        length += geodetic ? ptarray_length_spheroid(subline->points, &s) :
          ptarray_length_2d(subline->points);
    }

    LWGEOM **geoms = lwalloc(sizeof(LWGEOM*) * iline->ngeoms);

    /* Slice each sub-geometry of the multiline */
    for ( i = 0; i < iline->ngeoms; i++ )
    {
      LWLINE *subline = (LWLINE*)iline->geoms[i];
      double subfrom = 0.0, subto = 0.0;

      if ( subline->points && subline->points->npoints > 1 )
        sublength += geodetic ? ptarray_length_spheroid(subline->points, &s) :
          ptarray_length_2d(subline->points);

      /* Calculate proportions for this subline */
      double minprop = 0.0;
      minprop = maxprop;
      maxprop = sublength / length;

      /* This subline doesn't reach the lowest proportion requested
         or is beyond the highest proporton */
      if ( origin > maxprop || to < minprop )
        continue;

      if (origin <= minprop)
        subfrom = 0.0;
      if (to >= maxprop)
        subto = 1.0;

      if (origin > minprop && origin <= maxprop)
        subfrom = (origin - minprop) / (maxprop - minprop);

      if (to < maxprop && to >= minprop)
        subto = (to - minprop) / (maxprop - minprop);

      opa = geodetic ?
        geog_ptarray_substring(subline->points, subfrom, subto, &s) :
        /* #ptarray_substring reads the first point of the line */
        lwline_is_empty(subline) ? ptarray_clone_deep(subline->points) :
        ptarray_substring(subline->points, subfrom, subto, 0);
      if (opa && opa->npoints > 0)
      {
        if (opa->npoints == 1) /* Point returned */
        {
          geoms[g] = (LWGEOM *)lwpoint_construct(SRID_UNKNOWN, NULL, opa);
          homogeneous = LW_FALSE;
        }
        else
        {
          geoms[g] = (LWGEOM *)lwline_construct(SRID_UNKNOWN, NULL, opa);
        }
        g++;
      }
      else if (opa)
        /* An empty line has no part */
        ptarray_free(opa);

    }
    /* If we got any points, we need to return a GEOMETRYCOLLECTION */
    if (!  homogeneous )
      type = COLLECTIONTYPE;

    olwgeom = (LWGEOM *) lwcollection_construct(type, iline->srid, NULL, g, geoms);
    lwmline_free(iline); /* MEOS remove memory leaks */
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "First argument is not a line");
    return NULL;
  }

  if (geodetic)
    lwgeom_set_geodetic(olwgeom, true);
  GSERIALIZED *result = geo_serialize(olwgeom);
  lwgeom_free(olwgeom);
  return result;
}

/*****************************************************************************
 * Minimum Enclosing Circle implementation improving the performance of the
 * PostGIS function ST_MinimumBoundingCircle
 *****************************************************************************/

/**
 * @brief Definition of the 2D circle structure
 * @note Equivalent of PostGIS structure LWBOUNDINGCIRCLE
 */
typedef struct
{
  POINT2D center;
  double radius;
} Circle;

/**
 * @brief Points defining a circle: one point, the two ends of a diameter, or
 * three points that turn, with the sign of their turn
 */
typedef struct
{
  POINT2D p[3];
  int n;
  int turn;     /**< Sign of the turn of three points, read by #mec_encloses */
} MecSupport;

/**
 * @brief Return true if a point lies inside or on the circle of a support,
 * decided exactly
 * @details A single point encloses only itself. A point lies inside the
 * circle of a diameter where the vectors to its two ends have a dot product
 * that is not positive (Thales), which is the sign of a cross product
 * (#cross_product_sign). It lies inside the circle of three points where
 * #incircle_sign, positive inside for three points turning counterclockwise,
 * read against the turn they make, which the support keeps, is not negative.
 * The operands are input points, so the answer is the same at every scale,
 * which the distance to a constructed centre compared with a constructed
 * radius cannot give. Mirrors #arc_circle_side
 */
static bool
mec_encloses(POINT2D q, const MecSupport *s)
{
  const POINT2D *a = &s->p[0], *b = &s->p[1], *c = &s->p[2];
  if (s->n == 1)
    return q.x == a->x && q.y == a->y;
  if (s->n == 2)
    /* (q - a) . (q - b), written as the cross product of q - a with the
     * vector (b.y - q.y, q.x - b.x) */
    return cross_product_sign(a->x, a->y, q.x, q.y, q.y, b->x, b->y, q.x) <=
      0;
  assert(s->turn == 1 || s->turn == -1);
  return s->turn * incircle_sign(a->x, a->y, b->x, b->y, c->x, c->y, q.x,
    q.y) >= 0;
}

/**
 * @brief Return the support of the smallest circle with three points on or
 * inside it, two of them on it
 * @details Three points that turn define their circle. Three collinear points
 * lie on no circle, and the smallest circle enclosing them has its diameter
 * between the two outer ones, those whose diameter circle holds the third
 * (#mec_encloses)
 */
static MecSupport
mec_support3(POINT2D a, POINT2D b, POINT2D c)
{
  MecSupport s = {{a, b, c}, 3,
    cross_product_sign(a.x, a.y, b.x, b.y, a.x, a.y, c.x, c.y)};
  if (s.turn != 0)
    return s;
  s.n = 2;
  if (mec_encloses(c, &s))
    return s;
  s.p[1] = c;
  if (mec_encloses(b, &s))
    return s;
  s.p[0] = b;
  return s;
}

/**
 * @brief The circle of a support in the arithmetic of a tier: its centre
 * A + (cx, cy) / w, A its first point and w positive, and r2 the square of
 * its radius times w^2 (#tower_support_circle)
 */
typedef struct
{
  DyadicX cx, cy, w, r2;
} MecTower;

/**
 * @brief The circle of a support of two or three points, whose questions are
 * read through the tiers of #dyadic_prepared_run, its circle read once in
 * each tier one of them reaches
 */
typedef struct
{
  MecSupport s;                    /**< The support */
  DyadicPrepared prep;             /**< The question */
  MecTower t[DYADIC_TIERS];        /**< The circle in each tier read */
} MecExact;

/* One question of #MecExact: f v against the midpoint mid[0] + mid[1],
 * where v is a coordinate of the centre (`which` 0 or 1) or the radius
 * (`which` 2), f = s 2^k with s the sign read, and f2 = 4^k */
typedef struct
{
  const MecSupport *s;
  int which;
  double f, f2;
  double mid[2];
} MecAsk;

/* The circle of the support of a #MecAsk, from its first point
 * (#tower_support_circle) */
static int
mec_tower_prep(DyadicCtx *ctx, const void *arg, void *state)
{
  const MecSupport *s = ((const MecAsk *) arg)->s;
  MecTower *t = (MecTower *) state;
  tower_support_circle(ctx, s->p, s->n, &t->cx, &t->cy, &t->w, &t->r2);
  return 0;
}

/* The sign of f v less the midpoint of a #MecAsk: for a coordinate of the
 * centre A + c / w, w positive, that of f c + w (f A - mid), and for the
 * radius, the root of r2 over w, f being 2^k, that of f2 r2 - (w mid)^2 */
static int
mec_tower_ask(DyadicCtx *ctx, const void *arg, const void *state)
{
  const MecAsk *q = (const MecAsk *) arg;
  const MecTower *t = (const MecTower *) state;
  DyadicX mid = dx_add(ctx, dx_val(ctx, q->mid[0]), dx_val(ctx, q->mid[1]));
  if (q->which < 2)
  {
    double a = (q->which == 0) ? q->s->p[0].x : q->s->p[0].y;
    DyadicX d = dx_sub(ctx, dx_scale(ctx, dx_val(ctx, a), q->f), mid);
    return dx_sign(ctx, dx_add(ctx, dx_scale(ctx, (q->which == 0) ? t->cx :
      t->cy, q->f), dx_mul(ctx, t->w, d)));
  }
  DyadicX wm = dx_mul(ctx, t->w, mid);
  return dx_sign(ctx, dx_sub(ctx, dx_scale(ctx, t->r2, q->f2),
    dx_mul(ctx, wm, wm)));
}

/**
 * @brief Set the questions of the circle of a support of two or three
 * points, its circle read in each tier one of them reaches
 */
static void
mec_exact_set(MecExact *e, const MecSupport *s)
{
  assert(s->n == 2 || (s->n == 3 && (s->turn == 1 || s->turn == -1)));
  e->s = *s;
  dyadic_prepared_init(&e->prep, &mec_tower_prep, &mec_tower_ask, e->t,
    sizeof(MecTower));
  return;
}

/**
 * @brief Return the sign of f v less the midpoint `mid[0] + mid[1]`, exactly,
 * where v is a coordinate of the centre (`which` 0 or 1) or the radius
 * (`which` 2) of the circle of #MecExact (#mec_tower_ask)
 */
static int
mec_exact_sign(MecExact *e, int which, double f, const double *mid)
{
  MecAsk q = {&e->s, which, f, f * f, {mid[0], mid[1]}};
  return dyadic_prepared_run(&e->prep, &q);
}

/* The magnitude of a coordinate or of the radius of #MecExact and the sign of
 * the coordinate, read by #mec_nearest_side */
typedef struct
{
  MecExact *e;
  int which;
  double s;
} MecSide;

/**
 * @brief The side of the magnitude of a coordinate or of the radius of
 * #MecExact against the upper midpoint of the double of bit pattern @p bits
 * (#NearestBitsSide)
 * @note @p arg is not const, as #NearestBitsSide declares it for the sides
 * that write what they read through it
 */
static int
/* cppcheck-suppress constParameterCallback */
mec_nearest_side(uint64 bits, void *arg)
{
  const MecSide *ms = (const MecSide *) arg;
  double g, mid[2];
  double c = double_bits_upper_gap(bits, &g);
  int k = double_upper_midpoint(c, g, mid);
  return mec_exact_sign(ms->e, ms->which, ldexp(ms->s, k), mid);
}

/**
 * @brief Return the double nearest a coordinate of the centre (`which` 0 or
 * 1) or the radius (`which` 2) of the circle of #MecExact, a tie going to the
 * even one, infinity from `DBL_MAX + 2^970` on
 * @details The sign of a coordinate is read exactly, the radius being
 * positive, and the magnitude found by the one search for the nearest double
 * of a signed value (#nearest_double_signed_exact). A zero is the positive
 * one
 */
static double
mec_nearest(MecExact *e, int which, double cand)
{
  int sign = 1;
  if (which < 2)
  {
    const double zero[2] = {0.0, 0.0};
    sign = mec_exact_sign(e, which, 1.0, zero);
  }
  MecSide ms = {e, which, (sign < 0) ? -1.0 : 1.0};
  return nearest_double_signed_exact(sign, cand, &mec_nearest_side, &ms);
}

/* True where half of a double is known exact: zero, or finite and at least
 * 2^-1021 in magnitude, so that the half is a normal double */
static inline bool
mec_half_exact(double x)
{
  return x == 0.0 || (isfinite(x) && fabs(x) >= 0x1p-1021);
}

/**
 * @brief Return the centre and radius of the circle of a support, each the
 * double nearest the exact value
 * @details The circle of a support is a rational function of the input
 * coordinates. The midpoint of a diameter is the half of the rounded sum of
 * its ends, and its radius the half of their distance rounded once
 * (#point_distance_exact), where each halving is exact (#mec_half_exact).
 * Every other value, and the centre and the radius of the circle of three
 * points, is searched from the rounded formulas by #mec_nearest
 */
static Circle
mec_circle(const MecSupport *s)
{
  POINT2D a = s->p[0], b = s->p[1], c = s->p[2];
  Circle circ;
  if (s->n == 1)
  {
    circ.center = a;
    circ.radius = 0.0;
    return circ;
  }
  if (s->n == 2)
  {
    const double pa[2] = {a.x, a.y}, pb[2] = {b.x, b.y};
    double sx = a.x + b.x, sy = a.y + b.y, d = point_distance_exact(pa, pb, 2);
    circ.center.x = sx * 0.5;
    circ.center.y = sy * 0.5;
    circ.radius = d * 0.5;
    if (mec_half_exact(sx) && mec_half_exact(sy) && mec_half_exact(d))
      return circ;
    MecExact e;
    mec_exact_set(&e, s);
    if (! mec_half_exact(sx))
      circ.center.x = mec_nearest(&e, 0, circ.center.x);
    if (! mec_half_exact(sy))
      circ.center.y = mec_nearest(&e, 1, circ.center.y);
    if (! mec_half_exact(d))
      circ.radius = mec_nearest(&e, 2, circ.radius);
    dyadic_prepared_free(&e.prep);
    return circ;
  }
  MecExact e;
  mec_exact_set(&e, s);
  /* The candidates, from the rounded formulas */
  double ux = b.x - a.x, uy = b.y - a.y, vx = c.x - a.x, vy = c.y - a.y;
  double wx = b.x - c.x, wy = b.y - c.y;
  double uu = ux * ux + uy * uy, vv = vx * vx + vy * vy;
  double G = 2.0 * (ux * vy - uy * vx);
  circ.center.x = mec_nearest(&e, 0, a.x + (vy * uu - uy * vv) / G);
  circ.center.y = mec_nearest(&e, 1, a.y + (ux * vv - vx * uu) / G);
  circ.radius = mec_nearest(&e, 2,
    sqrt(uu) * sqrt(vv) * sqrt(wx * wx + wy * wy) / fabs(G));
  dyadic_prepared_free(&e.prep);
  return circ;
}

/**
 * @brief Iterative Welzl algorithm for the minimum enclosing circle, returning
 * the points defining it
 * @details Equivalent to the recursive Welzl algorithm but uses constant
 * stack space. The three nested loops correspond to the three levels of
 * recursion (boundary set size 0, 1, 2). Despite appearing O(n^3), the
 * expected runtime is O(n) with random shuffling. The circle is held as the
 * points defining it, every point put inside or outside it exactly
 * (#mec_encloses)
 * @param[in] P Array of points (must be shuffled beforehand)
 * @param[in] n Number of points
 * @pre n >= 1
 */
static MecSupport
mec_welzl_support(const POINT2D *P, int n)
{
  MecSupport S = {{P[0]}, 1, 0};
  for (int i = 1; i < n; i++)
  {
    if (! mec_encloses(P[i], &S))
    {
      S = (MecSupport){{P[i]}, 1, 0};
      for (int j = 0; j < i; j++)
      {
        if (! mec_encloses(P[j], &S))
        {
          S = (MecSupport){{P[i], P[j]}, 2, 0};
          for (int k = 0; k < j; k++)
          {
            if (! mec_encloses(P[k], &S))
              S = mec_support3(P[i], P[j], P[k]);
          }
        }
      }
    }
  }
  return S;
}

/**
 * @brief Iterative Welzl algorithm for the minimum enclosing circle
 * @details The circle of the support #mec_welzl_support finds, its centre
 * and radius computed once (#mec_circle)
 * @param[in] P Array of points (must be shuffled beforehand)
 * @param[in] n Number of points
 * @pre n >= 1
 */
static Circle
mec_welzl(const POINT2D *P, int n)
{
  MecSupport S = mec_welzl_support(P, n);
  return mec_circle(&S);
}

/**
 * @brief Extract coordinates from LWGEOM
 * @pre The geometry type is one of the supported types as given by function
 * #lwgeom_mec_supported_type
 */
static void
lwgeom_collect_points(const LWGEOM *geom, MeosArray *array)
{
  POINT2D point;
  if (geom->type == POINTTYPE)
  {
    const LWPOINT *p = (LWPOINT *) geom;
    const POINT2D *pt = getPoint2d_cp(p->point, 0);
    point = (POINT2D){pt->x, pt->y};
    meos_array_add_intl(array, &point);
  }
  else if (geom->type == LINETYPE)
  {
    const LWLINE *l = (LWLINE *) geom;
    for (int i = 0; i < (int) l->points->npoints; i++)
    {
      const POINT2D *pt = getPoint2d_cp(l->points, i);
      point = (POINT2D){pt->x, pt->y};
      meos_array_add_intl(array, &point);
    }
  }
  else if (geom->type == TRIANGLETYPE)
  {
    const LWTRIANGLE *tr = (LWTRIANGLE *) geom;
    for (int i = 0; i < (int) tr->points->npoints; i++)
    {
      const POINT2D *pt = getPoint2d_cp(tr->points, i);
      point = (POINT2D){pt->x, pt->y};
      meos_array_add_intl(array, &point);
    }
  }
  else if (geom->type == POLYGONTYPE)
  {
    const LWPOLY *poly = (LWPOLY *) geom;
    for (int r = 0; r < (int) poly->nrings; r++)
    {
      POINTARRAY *pa = poly->rings[r];
      for (int i = 0; i < (int) pa->npoints; i++)
      {
        const POINT2D *pt = getPoint2d_cp(pa, i);
        point = (POINT2D){pt->x, pt->y};
        meos_array_add_intl(array, &point);
      }
    }
  }
  else if (lwgeom_is_collection(geom))
  {
    const LWCOLLECTION *col = (LWCOLLECTION *) geom;
    for (int i = 0; i < (int) col->ngeoms; i++)
      lwgeom_collect_points(col->geoms[i], array);
  }
  return;
}

/**
 * @brief Shuffle an array of points, as Welzl's algorithm reads them
 * (Fisher-Yates)
 */
static void
mec_shuffle(POINT2D *pts, int count)
{
  /* The order is drawn from a generator of this call: no state is shared
   * with any other caller or thread, and the same geometry is visited in the
   * same order at every call */
  pg_prng_state rng;
  pg_prng_seed(&rng, 0);
  for (int i = count - 1; i > 0; i--)
  {
    int j = (int) pg_prng_uint64_range(&rng, 0, (uint64) i);
    POINT2D tmp = pts[i];
    pts[i] = pts[j];
    pts[j] = tmp;
  }
  return;
}

/**
 * @brief Return the Minimum Enclosing Circle of an array of points, which it
 * shuffles
 * @pre The array holds at least one point
 */
static Circle
mec_points(POINT2D *pts, int count)
{
  mec_shuffle(pts, count);
  return mec_welzl(pts, count);
}

/**
 * @brief Return how the radius of the smallest circle enclosing an array of
 * points, which it shuffles, compares with a distance, decided exactly: -1
 * where it is smaller, 0 where they are equal, 1 where it is larger, and
 * the points defining that circle
 * @details The circle is held as the points defining it (#mec_welzl_support)
 * and never rounded: a single point has radius zero, and the radius of a
 * diameter or of the circle of three points is compared through the sign
 * #mec_exact_sign reads from the circle of the support
 * (#tower_support_circle)
 * @param[in,out] pts Points, shuffled
 * @param[in] count Number of points, at least one
 * @param[in] radius Distance, not negative
 * @param[out] support The points defining the circle: one point, the two
 * ends of a diameter, or three points that turn
 * @param[out] nsupport Number of those points
 */
int
mec_radius_cmp_support(POINT2D *pts, int count, double radius,
  POINT2D *support, int *nsupport)
{
  assert(pts); assert(count > 0); assert(radius >= 0.0); assert(support);
  assert(nsupport);
  mec_shuffle(pts, count);
  MecSupport S = mec_welzl_support(pts, count);
  memcpy(support, S.p, sizeof(POINT2D) * S.n);
  *nsupport = S.n;
  if (S.n == 1)
    return (radius > 0.0) ? -1 : 0;
  MecExact e;
  mec_exact_set(&e, &S);
  const double mid[2] = {radius, 0.0};
  int result = mec_exact_sign(&e, 2, 1.0, mid);
  dyadic_prepared_free(&e.prep);
  return result;
}

/**
 * @brief Set the centre and the radius of the circle on the diameter from
 * @p a to @p b, each the double nearest its exact value (#mec_circle)
 */
void
mec_diameter(const POINT2D *a, const POINT2D *b, POINT2D *center,
  double *radius)
{
  MecSupport s = {{*a, *b}, 2, 0};
  Circle c = mec_circle(&s);
  *center = c.center;
  *radius = c.radius;
  return;
}

/**
 * @brief Return how the radius of the smallest circle enclosing an array of
 * points, which it shuffles, compares with a distance, decided exactly
 * (#mec_radius_cmp_support)
 */
int
mec_radius_cmp(POINT2D *pts, int count, double radius)
{
  POINT2D support[3];
  int nsupport;
  return mec_radius_cmp_support(pts, count, radius, support, &nsupport);
}

/**
 * @brief Computation of the Minimum Enclosing Circle
 * @pre The geometry is not empty and is one of the supported gemetry types
 */
static Circle
lwgeom_mec(const LWGEOM *geom)
{
  MeosArray *array = meos_array_create(sizeof(POINT2D));
  lwgeom_collect_points(geom, array);
  /* Ensure that there is at least one point given the precondition */
  assert(array->count > 0);
  /* Reuse the array->elems array that contains the points */
  Circle result = mec_points((POINT2D *) array->elems, array->count);
  meos_array_destroy(array);
  return result;
}

/**
 * @brief Points collected by a walk of a serialized geometry
 */
typedef struct
{
  POINT2D *pts;  /**< Points, with room for every point of the geometry */
  int *count;    /**< Number of points held in @p pts */
} WalkPoints;

/**
 * @brief Append the 2D coordinates of the points a walk of a serialized
 * geometry reads, stopping with #WALK_CURVE at a curve (#GsWalkFn)
 */
static int
walk_points_fn(uint32_t type, const double *coords, uint32_t npoints,
  uint32_t ndims, void *arg)
{
  switch (type)
  {
    case CIRCSTRINGTYPE:
    case COMPOUNDTYPE:
    case CURVEPOLYTYPE:
    case MULTICURVETYPE:
    case MULTISURFACETYPE:
      return WALK_CURVE;
    default:
    {
      WalkPoints *wp = arg;
      const double *c = coords;
      for (uint32_t i = 0; i < npoints; i++, c += ndims)
        wp->pts[(*wp->count)++] = (POINT2D) {c[0], c[1]};
      return WALK_DONE;
    }
  }
}

/**
 * @brief Collect the 2D coordinates of the geometry serialized at a position,
 * without deserializing it
 * @details The coordinates are read in place by #gs_walk_coords and appended
 * to the points in their order
 * @param[in] p Position of the geometry in the serialized form
 * @param[in] ndims Number of coordinates of a point
 * @param[out] pts Points, with room for every point of the geometry
 * @param[in,out] count Number of points held in @p pts
 * @param[out] size Number of bytes the geometry takes
 * @return #WALK_CURVE for a geometry holding a curve, which is read on its
 * deserialized form, and #WALK_ERROR with an error for a type word naming no
 * geometry type
 */
static WalkStatus
geo_walk_points(const uint8_t *p, uint32_t ndims, POINT2D *pts, int *count,
  size_t *size)
{
  WalkPoints wp = {pts, count};
  int result = gs_walk_coords(p, ndims, &walk_points_fn, &wp, size);
  return (result < 0) ? WALK_ERROR : (WalkStatus) result;
}

/**
 * @brief Return true if the geometry type is one of the supported types
 * for the MEOS fast Minimum Bounding Circle
 */
static bool
lwgeom_mec_supported_type(const LWGEOM *geom)
{
  if (geom->type == POINTTYPE || geom->type == LINETYPE ||
      geom->type == TRIANGLETYPE || geom->type == POLYGONTYPE)
    return true;
  else if (lwgeom_is_collection(geom))
  {
    const LWCOLLECTION *col = (LWCOLLECTION *) geom;
    for (int i = 0; i < (int) col->ngeoms; i++)
    {
      if (! lwgeom_mec_supported_type(col->geoms[i]))
        return false;
    }
    return true;
  }
  else
    return false;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the center point and radius of the smallest circle that
 * contains a geometry
 * @param[in] geom Geometry
 * @param[out] radius Radius
 * @note The corresponding PostGIS function ST_MinimumBoundingCircle is much
 * slower despite it uses the same algorithm
 *   Welzl, Emo (1991), "Smallest enclosing disks (balls and elipsoids)."
 *   New Results and Trends in Computer Science (H. Maurer, Ed.), Lecture Notes
 *   in Computer Science, 555 (1991) 359-370.
 */
GSERIALIZED *
geom_minimum_bounding_radius(const GSERIALIZED *geom, double *radius)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geom, NULL); VALIDATE_NOT_NULL(radius, NULL);

  /* The points are read on the serialized form (#geo_walk_points); a
   * geometry holding a curve, or holding no point, is read deserialized. A
   * point takes at least the bytes of its coordinates */
  uint32_t ndims = (uint32_t) G2FLAGS_NDIMS(geom->gflags);
  POINT2D *pts = palloc(sizeof(POINT2D) *
    (VARSIZE(geom) / (ndims * sizeof(double)) + 1));
  int count = 0;
  size_t size;
  WalkStatus status = geo_walk_points(gs_geometry_ptr(geom), ndims, pts,
    &count, &size);
  if (status == WALK_ERROR)
  {
    pfree(pts);
    return NULL;
  }
  if (status == WALK_DONE && count > 0)
  {
    Circle c = mec_points(pts, count);
    pfree(pts);
    LWGEOM *center = (LWGEOM *) lwpoint_make2d(gserialized_get_srid(geom),
      c.center.x, c.center.y);
    *radius = c.radius;
    GSERIALIZED *result = geo_serialize(center);
    lwgeom_free(center);
    return result;
  }
  pfree(pts);

  LWGEOM *input = lwgeom_from_gserialized(geom);
  if (! input)
    return NULL;
  LWGEOM *center;

  if (lwgeom_is_empty(input))
  {
    center = (LWGEOM *) lwpoint_construct_empty(input->srid, LW_FALSE, LW_FALSE);
    *radius = 0;
  }
  else if (lwgeom_mec_supported_type(input))
  {
    Circle c = lwgeom_mec(input);
    center = (LWGEOM *) lwpoint_make2d(input->srid, c.center.x, c.center.y);
    *radius = c.radius;
  }
  else
  {
    LWBOUNDINGCIRCLE *mbc = lwgeom_calculate_mbc(input);
    if (! (mbc && mbc->center))
    {
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "Error calculating minimum bounding circle");
      lwgeom_free(input);
      return NULL;
    }
    center = (LWGEOM *) lwpoint_make2d(input->srid, mbc->center->x,
      mbc->center->y);
    *radius = mbc->radius;
    lwboundingcircle_destroy(mbc);
  }

  GSERIALIZED *result = geo_serialize(center);
  lwgeom_free(center);
  lwgeom_free(input);
  return result;
}

/*****************************************************************************
 * Functions adapted from lwgeom_lrs.c
 *****************************************************************************/

/**
 * @ingroup meos_geo_base_spatial
 * @brief Locate a point into a line
 * @param[in] gs1 Line
 * @param[in] gs2 Point
 * @param[in] spheroid True to measure a geography on the spheroid, false on
 * the sphere
 * @return The fraction of the length of the line at which it comes closest to
 * the point, or -1.0 with no error for an empty line or point, which have no
 * position to locate
 * @errval -1.0
 * @csqlfn #Line_locate_point()
 */
double
line_locate_point(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2))
    return -1.0;

  LWLINE *lwline;
  LWPOINT *lwpoint;
  POINTARRAY *pa;
  POINT4D p, p_proj;
  double ret;

  if ( gserialized_get_type(gs1) != LINETYPE )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "First argument is not a line");
    return -1.0;
  }
  if ( gserialized_get_type(gs2) != POINTTYPE )
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Second argument is not a point");
    return -1.0;
  }
  /* An empty line or point holds no position to locate, so there is no
   * fraction to answer, and no error either */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return -1.0;

  lwline = lwgeom_as_lwline(lwgeom_from_gserialized(gs1));
  if (! lwline)
    return -1.0;
  lwpoint = lwgeom_as_lwpoint(lwgeom_from_gserialized(gs2));
  if (! lwpoint)
  {
    lwline_free(lwline);
    return -1.0;
  }

  pa = lwline->points;
  lwpoint_getPoint4d_p(lwpoint, &p);

  if (FLAGS_GET_GEODETIC(gs1->gflags))
  {
    SPHEROID s;
    geog_measure_spheroid(gserialized_get_srid(gs1), spheroid, &s);
    ret = geog_ptarray_locate_point(pa, &p, &s);
  }
  else
    ret = ptarray_locate_point(pa, &p, NULL, &p_proj);
  lwline_free(lwline); lwpoint_free(lwpoint);
  return ret;
}

/*****************************************************************************
 * Functions adapted from lwgeom_ogc.c
 *****************************************************************************/

/**
 * @brief Global constant array containing the geometry type strings
 */
static const char * _GEO_TYPENAME[] =
{
  "Unknown",
  "Point",
  "LineString",
  "Polygon",
  "MultiPoint",
  "MultiLineString",
  "MultiPolygon",
  "GeometryCollection",
  "CircularString",
  "CompoundCurve",
  "CurvePolygon",
  "MultiCurve",
  "MultiSurface",
  "PolyhedralSurface",
  "Triangle",
  "Tin",
};

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return a string representation of a geometry's type
 */
const char *
geo_typename(int geotype)
{
  /* NUMTYPES is defined in liblwgeom.h */
  if (geotype < 0 || geotype >= NUMTYPES)
    return "";
  return _GEO_TYPENAME[geotype];
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return the n-th point of a line
 * @param[in] gs Geometry/geography
 * @param[in] n Number (1-based)
 * @return  Return @p NULL if there is no LINESTRING(..) in GEOMETRY or @p n
 * is out of bounds.
 * @csqlfn #Line_point_n()
 */
GSERIALIZED *
line_point_n(const GSERIALIZED *gs, int n)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return NULL;
  LWPOINT *point = NULL;
  int type = geom->type;

  /* If index is negative, count backward */
  if (n < 1)
  {
    int count = -1;
    if ( type == LINETYPE || type == CIRCSTRINGTYPE || type == COMPOUNDTYPE )
      count = lwgeom_count_vertices(geom);
    if (count > 0)
    {
      /* only work if we found the total point number */
      /* converting nf to positive backward indexing, +1 because 1 indexing */
      n = n + count + 1;
    }
    if (n < 1)
    {
      lwgeom_free(geom);
      return NULL;
    }
  }

  if (type == LINETYPE || type == CIRCSTRINGTYPE)
  {
    /* OGC index starts at one, so we substract first. */
    point = lwline_get_lwpoint((LWLINE*) geom, n - 1);
  }
  else if (type == COMPOUNDTYPE)
  {
    point = lwcompound_get_lwpoint((LWCOMPOUND*) geom, n - 1);
  }

  /* The point is flagged again as in #geo_points */
  if (point && FLAGS_GET_GEODETIC(geom->flags))
    lwgeom_set_geodetic(lwpoint_as_lwgeom(point), true);
  lwgeom_free(geom);
  if (! point)
    return NULL;
  GSERIALIZED *result = geo_serialize(lwpoint_as_lwgeom(point));
  lwpoint_free(point);
  return result;
}

/**
 * @ingroup meos_geo_base_accessor
 * @brief Return the number of points of a line
 * @param[in] gs Geometry
 * @errval -1
 */
int
line_num_points(const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, -1);

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return -1;
  int count = -1;
  int type = geom->type;
  if (type == LINETYPE || type == CIRCSTRINGTYPE || type == COMPOUNDTYPE)
    count = lwgeom_count_vertices(geom);
  lwgeom_free(geom);
  /* OGC says this functions is only valid on LINESTRING */
  if (count < 0)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Error in computing number of points of a linestring");
    return -1;
  }
  return count;
}

/*****************************************************************************/
