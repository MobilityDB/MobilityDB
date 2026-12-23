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
 * @brief Bounding box operators for temporal rigid geometries
 */

#include "rgeo/trgeo_boxops.h"

/* C */
#include <assert.h>
#include <float.h>
#include <math.h>
/* PostgreSQL */
#include <utils/timestamp.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos_geo.h>
#include <meos_rgeo.h>
#include <meos_internal.h>
#include "geo/postgis_funcs.h"
#include "geo/stbox.h"
#include "geo/tgeo_spatialfuncs.h"
#include "pose/pose.h"
#include "rgeo/trgeo.h"
#include "rgeo/trgeo_inst.h"
#include "rgeo/trgeo_utils.h"

/*****************************************************************************/

/**
 * @brief Return true if two point arrays hold as many points of the same
 * dimensions and, where @p coords holds, the same points in the same order,
 * coordinate by coordinate
 * @details Two coordinates are the same where they are equal as doubles, so 0
 * and -0 are the same, as in #ptarray_same of liblwgeom, which compares their
 * bytes instead
 */
static bool
same_ptarray(const POINTARRAY *pa1, const POINTARRAY *pa2, bool coords)
{
  if (pa1->npoints != pa2->npoints ||
      FLAGS_GET_ZM(pa1->flags) != FLAGS_GET_ZM(pa2->flags))
    return false;
  if (! coords)
    return true;
  int ndims = FLAGS_NDIMS(pa1->flags);
  for (uint32_t i = 0; i < pa1->npoints; i++)
  {
    const double *p1 = (const double *) getPoint2d_cp(pa1, i);
    const double *p2 = (const double *) getPoint2d_cp(pa2, i);
    for (int k = 0; k < ndims; k++)
      if (p1[k] != p2[k])
        return false;
  }
  return true;
}

/**
 * @brief Return true if two polygons have the same rings, as #same_ptarray
 * reads them
 */
static bool
same_lwpoly(const LWPOLY *poly1, const LWPOLY *poly2, bool coords)
{
  if (poly1->nrings != poly2->nrings)
    return false;
  for (uint32_t i = 0; i < poly1->nrings; i++)
    if (! same_ptarray(poly1->rings[i], poly2->rings[i], coords))
      return false;
  return true;
}

/**
 * @brief Return true if two bodies, polygons or polyhedral surfaces, are of
 * one type with as many faces, rings and points in each and, where
 * @p coords holds, the same points in the same order (#same_lwpoly)
 */
static bool
same_lwgeom_body(const LWGEOM *geom1, const LWGEOM *geom2, bool coords)
{
  if (geom1->type != geom2->type)
    return false;
  if (geom1->type == POLYGONTYPE)
    return same_lwpoly((LWPOLY *) geom1, (LWPOLY *) geom2, coords);
  const LWPSURFACE *ps1 = (LWPSURFACE *) geom1, *ps2 = (LWPSURFACE *) geom2;
  if (ps1->ngeoms != ps2->ngeoms)
    return false;
  for (uint32_t i = 0; i < ps1->ngeoms; i++)
    if (! same_lwpoly(ps1->geoms[i], ps2->geoms[i], coords))
      return false;
  return true;
}

/**
 * @brief Ensure that two reference geometries of temporal rigid geometries are
 * the same body: of one type, with the same rings and faces, and the same
 * points in the same order, coordinate by coordinate (#same_ptarray)
 */
bool
ensure_same_geom(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  if (gs1 == gs2)
    return true;
  bool same = gserialized_get_type(gs1) == gserialized_get_type(gs2);
  if (same)
  {
    LWGEOM *geom1, *geom2;
    if (! geom_lwgeom_pair(gs1, gs2, &geom1, &geom2))
      return false;
    same = same_lwgeom_body(geom1, geom2, true);
    lwgeom_free(geom1);
    lwgeom_free(geom2);
  }
  if (! same)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Operation on different reference geometries");
    return false;
  }
  return true;
}

/*****************************************************************************
 * The rigid motion between two bodies
 *****************************************************************************/

/* The coordinates of the vertices of a body in order, @p nd of each, their
 * number set in @p count */
static double *
lwgeom_body_coords(const LWGEOM *geom, int nd, int *count)
{
  double *result = palloc(sizeof(double) * nd *
    (size_t) lwgeom_count_vertices(geom));
  LWPOINTITERATOR *it = lwpointiterator_create(geom);
  POINT4D p;
  int n = 0;
  while (lwpointiterator_next(it, &p))
  {
    result[nd * n] = p.x;
    result[nd * n + 1] = p.y;
    if (nd == 3)
      result[nd * n + 2] = p.z;
    n++;
  }
  lwpointiterator_destroy(it);
  *count = n;
  return result;
}

/* The index of the first vertex after the first that differs from it, and of
 * the first one off the line of the two where @p nd is 3, -1 where there is
 * none; the vertices of a body fix a rigid motion only with them */
static void
body_frame(DyadicWideArena *ar, const double *a, int n, int nd, int *k,
  int *l)
{
  *k = *l = -1;
  for (int i = 1; i < n && *k < 0; i++)
    for (int j = 0; j < nd && *k < 0; j++)
      if (a[nd * i + j] != a[j])
        *k = i;
  if (*k < 0 || nd == 2)
    return;
  DyadicWide *u[3], *w[3], *x[3];
  wide_diff(ar, &a[nd * *k], a, u, 3);
  for (int i = *k + 1; i < n && *l < 0; i++)
  {
    wide_diff(ar, &a[nd * i], a, w, 3);
    wide_cross3(ar, u, w, x);
    if (! wide_vec_is_zero(x, 3))
      *l = i;
  }
  return;
}

/* A quaternion (W, X, Y, Z) of the rotation of the matrix `M / den`, exact up
 * to its scale: four times a component of the unit quaternion that is not 0,
 * times @p den, times that quaternion (Euler-Rodrigues), each a sum of the
 * entries of M, the rotation of #quaternion_rotate_vector */
static void
rotation_matrix_quaternion(DyadicWideArena *ar, DyadicWide *const *M,
  const DyadicWide *den, DyadicWide **k)
{
#define MM(i, j) M[3 * (i) + (j)]
#define WADD(a, b) dyadic_wide_add(ar, a, b)
#define WSUB(a, b) dyadic_wide_sub(ar, a, b)
  /* 4 den times the squares of w, x, y and z */
  const DyadicWide *d[4] = {
    WADD(den, WADD(MM(0, 0), WADD(MM(1, 1), MM(2, 2)))),
    WADD(den, WSUB(MM(0, 0), WADD(MM(1, 1), MM(2, 2)))),
    WADD(den, WSUB(MM(1, 1), WADD(MM(0, 0), MM(2, 2)))),
    WADD(den, WSUB(MM(2, 2), WADD(MM(0, 0), MM(1, 1))))};
  int i = 0;
  while (i < 3 && wide_sign(d[i]) == 0)
    i++;
  const DyadicWide *wx = WSUB(MM(2, 1), MM(1, 2)),
    *wy = WSUB(MM(0, 2), MM(2, 0)), *wz = WSUB(MM(1, 0), MM(0, 1)),
    *xy = WADD(MM(0, 1), MM(1, 0)), *xz = WADD(MM(0, 2), MM(2, 0)),
    *yz = WADD(MM(1, 2), MM(2, 1));
  const DyadicWide *r[4][4] = {
    {d[0], wx, wy, wz}, {wx, d[1], xy, xz}, {wy, xy, d[2], yz},
    {wz, xz, yz, d[3]}};
  for (int j = 0; j < 4; j++)
    k[j] = (DyadicWide *) r[i][j];
#undef MM
#undef WADD
#undef WSUB
  return;
}

/**
 * @brief Return how the bodies of two temporal rigid geometries are related,
 * decided exactly, setting in @p m the rigid motion mapping the first onto
 * the second where they are congruent
 * @details The placed body of a temporal rigid geometry is its value at an
 * instant, and two placed bodies are one where they hold the same vertices in
 * the same order (#geo_eq). A rigid motion `b_i = R a_i + c` mapping the
 * vertices of one body onto those of the other in order is unique where the
 * vertices fix a frame: two distinct ones in 2D, three not on a line in 3D,
 * and the body is degenerate otherwise. With the edges `u = a_k - a_0`,
 * `v = b_k - b_0` (and `u2 = a_l - a_0`, `v2 = b_l - b_0` in 3D), a proper
 * rotation maps the first frame onto the second where their dot products are
 * one, and maps every vertex where `w = a_i - a_0` and `w' = b_i - b_0` have
 * the same dot products with the two frames, the cross products of the edges
 * included, each a sum of products of the stored doubles held exactly. In 2D
 * `R` is `(u . v, u x v) / |u|^2`, in 3D the matrix mapping `u`, `u2` and
 * `u3 = u x u2` onto `v`, `v2` and `v3 = v x v2`, and `c = b_0 - R a_0`, all
 * rational
 * @param[in] gs1,gs2 The bodies
 * @param[in] ar The arena of the exact terms of @p m
 * @param[out] m The rigid motion, where the bodies are congruent
 */
TrgeoBodies
trgeo_bodies_motion(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  DyadicWideArena *ar, TrgeoMotion *m)
{
  LWGEOM *geom1 = lwgeom_from_gserialized(gs1);
  LWGEOM *geom2 = lwgeom_from_gserialized(gs2);
  int nd = FLAGS_GET_Z(geom1->flags) ? 3 : 2, n1, n2, k, l;
  double *a = lwgeom_body_coords(geom1, nd, &n1);
  double *b = lwgeom_body_coords(geom2, nd, &n2);
  bool shape = same_lwgeom_body(geom1, geom2, false),
    same = shape && same_lwgeom_body(geom1, geom2, true);
  lwgeom_free(geom1);
  lwgeom_free(geom2);
  TrgeoBodies result = TRGEO_BODIES_APART;
  body_frame(ar, a, n1, nd, &k, &l);
  if (k < 0 || (nd == 3 && l < 0))
    result = TRGEO_BODIES_DEGENERATE;
  else if (shape)
  {
    if (same)
      result = TRGEO_BODIES_SAME;
    else
    {
      DyadicWide *u[3], *v[3], *u2[3], *v2[3], *u3[3], *v3[3], *w[3], *w2[3];
      wide_diff(ar, &a[nd * k], a, u, nd);
      wide_diff(ar, &b[nd * k], b, v, nd);
      const DyadicWide *den = wide_dot(ar, u, u, nd);
      bool cong = dyadic_wide_cmp(den, wide_dot(ar, v, v, nd)) == 0;
      const DyadicWide *cs = NULL, *sn = NULL;
      if (nd == 2)
      {
        cs = wide_dot(ar, u, v, 2);
        sn = dyadic_wide_sub(ar, dyadic_wide_mul(ar, u[0], v[1]),
          dyadic_wide_mul(ar, u[1], v[0]));
      }
      else if (cong)
      {
        wide_diff(ar, &a[3 * l], a, u2, 3);
        wide_diff(ar, &b[3 * l], b, v2, 3);
        wide_cross3(ar, u, u2, u3);
        wide_cross3(ar, v, v2, v3);
        cong = dyadic_wide_cmp(wide_dot(ar, u2, u2, 3),
            wide_dot(ar, v2, v2, 3)) == 0 &&
          dyadic_wide_cmp(wide_dot(ar, u, u2, 3), wide_dot(ar, v, v2, 3)) == 0;
      }
      for (int i = 1; i < n1 && cong; i++)
      {
        wide_diff(ar, &a[nd * i], a, w, nd);
        wide_diff(ar, &b[nd * i], b, w2, nd);
        if (nd == 2)
          /* |u|^2 w' = (cs w_x - sn w_y, sn w_x + cs w_y) */
          cong = dyadic_wide_cmp(dyadic_wide_mul(ar, den, w2[0]),
              dyadic_wide_sub(ar, dyadic_wide_mul(ar, cs, w[0]),
                dyadic_wide_mul(ar, sn, w[1]))) == 0 &&
            dyadic_wide_cmp(dyadic_wide_mul(ar, den, w2[1]),
              dyadic_wide_add(ar, dyadic_wide_mul(ar, sn, w[0]),
                dyadic_wide_mul(ar, cs, w[1]))) == 0;
        else
          cong = dyadic_wide_cmp(wide_dot(ar, w, u, 3),
              wide_dot(ar, w2, v, 3)) == 0 &&
            dyadic_wide_cmp(wide_dot(ar, w, u2, 3),
              wide_dot(ar, w2, v2, 3)) == 0 &&
            dyadic_wide_cmp(wide_dot(ar, w, u3, 3),
              wide_dot(ar, w2, v3, 3)) == 0;
      }
      if (cong)
      {
        result = TRGEO_BODIES_CONGRUENT;
        if (nd == 2)
        {
          /* den c = den b_0 - (cs a_0x - sn a_0y, sn a_0x + cs a_0y) */
          DyadicWide *a0[2], *b0[2];
          wide_vec_of_double(ar, a, a0, 2);
          wide_vec_of_double(ar, b, b0, 2);
          m->den = den;
          m->cos = cs;
          m->sin = sn;
          m->c[0] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, den, b0[0]),
            dyadic_wide_sub(ar, dyadic_wide_mul(ar, cs, a0[0]),
              dyadic_wide_mul(ar, sn, a0[1])));
          m->c[1] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, den, b0[1]),
            dyadic_wide_add(ar, dyadic_wide_mul(ar, sn, a0[0]),
              dyadic_wide_mul(ar, cs, a0[1])));
        }
        else
        {
          /* den R = v (u2 x u3)^T + v2 (u3 x u)^T + v3 u3^T, den = |u3|^2,
           * mapping u, u2 and u3 onto v, v2 and v3 */
          DyadicWide *x1[3], *x2[3], *M[9], *a0[3], *b0[3];
          const DyadicWide *den3 = wide_dot(ar, u3, u3, 3);
          wide_cross3(ar, u2, u3, x1);
          wide_cross3(ar, u3, u, x2);
          for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
              M[3 * i + j] = dyadic_wide_add(ar, dyadic_wide_add(ar,
                dyadic_wide_mul(ar, v[i], x1[j]),
                dyadic_wide_mul(ar, v2[i], x2[j])),
                dyadic_wide_mul(ar, v3[i], u3[j]));
          wide_vec_of_double(ar, a, a0, 3);
          wide_vec_of_double(ar, b, b0, 3);
          m->den = den3;
          for (int i = 0; i < 3; i++)
            m->c[i] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, den3, b0[i]),
              wide_dot(ar, &M[3 * i], a0, 3));
          rotation_matrix_quaternion(ar, M, den3, m->k);
        }
      }
    }
  }
  pfree(a);
  pfree(b);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return the radius of a geometry, that is the greatest distance from the
 * origin to one of its points
 * @note A radius is never negative, so -1.0 states an error
 * @errval -1.0
 */
double
geom_radius(const GSERIALIZED *gs)
{
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return -1.0;
  LWPOINTITERATOR *it = lwpointiterator_create(geom);
  double r = 0;
  POINT4D p;
  while (lwpointiterator_next(it, &p))
  {
    r = FLAGS_GET_Z(geom->flags) ?
      fmax(r, sqrt(p.x * p.x + p.y * p.y + p.z * p.z)) :
      fmax(r, sqrt(p.x * p.x + p.y * p.y));
  }
  lwpointiterator_destroy(it);
  lwgeom_free(geom);
  return r;
}

/*****************************************************************************/
