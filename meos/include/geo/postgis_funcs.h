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
 * @brief Functions for geometry types corresponding to external PostGIS
 * functions in order to bypass the function manager @p fmgr.c
 */

#ifndef __POSTGIS_FUNCS_H__
#define __POSTGIS_FUNCS_H__

/* MEOS: Prefix these vendored PostGIS symbols so they cannot be interposed by a
 * PostGIS loaded through shared_preload_libraries */
#define cart_to_lwpoint meos_cart_to_lwpoint
#define lonlat_to_cart meos_lonlat_to_cart
#define geography_centroid_from_mline meos_geography_centroid_from_mline
#define geography_centroid_from_mpoly meos_geography_centroid_from_mpoly
#define geography_centroid_from_wpoints meos_geography_centroid_from_wpoints
#define postgis_valid_typmod meos_postgis_valid_typmod
#define itree_pip_contains meos_itree_pip_contains
#define itree_pip_covers meos_itree_pip_covers
#define itree_pip_intersects meos_itree_pip_intersects
#define itree_pip_touches meos_itree_pip_touches

/*****************************************************************************/

/* GEOS */
#include <geos_c.h>
/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

/* Functions borrowed from lwgeom_pg.c */

extern GSERIALIZED* geom_serialize(LWGEOM *lwgeom);
extern GSERIALIZED* geog_serialize(LWGEOM *lwgeom);
pg_nodiscard extern bool ensure_valid_geography(const LWGEOM *geom);
extern bool geom_lwgeom_pair(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  LWGEOM **geom1, LWGEOM **geom2);

/* The cover of a position by a geography polygon, exact on the degrees */
typedef struct GeogPolyCover GeogPolyCover;
/* Where a geography places a position: outside it, inside it or on its
 * boundary (#geog_gs_locate_lonlat) */
#define GEOG_LOCATE_OUTSIDE 0
#define GEOG_LOCATE_INTERIOR 1
#define GEOG_LOCATE_BOUNDARY 2
extern GeogPolyCover *geog_poly_cover_make(const LWPOLY *poly);
extern void geog_poly_cover_free(GeogPolyCover *pc);
extern int lon_diff_cmp(double a, double b, double c);
extern int geog_poly_cover_lonlat(const GeogPolyCover *pc, double lon,
  double lat);
extern int geog_poly_locate_lonlat(const GeogPolyCover *pc, double lon,
  double lat);
extern int geog_edge_holds_lonlat(const POINT2D *a, const POINT2D *b,
  const POINT2D *p);
extern bool geog_poly_covers_lonlat(const LWPOLY *poly, double lon,
  double lat);
extern int geog_gs_cover_lonlat(const GSERIALIZED *gs, double lon,
  double lat);
extern int geog_gs_locate_lonlat(const GSERIALIZED *gs, double lon,
  double lat);

/* Functions adapted from gserialized_typmod.c */

extern GSERIALIZED *postgis_valid_typmod(GSERIALIZED *gs, int32_t typmod);

extern char *geo_as_wkt(const GSERIALIZED *gs, int maxdd, bool extended,
  size_t *size_out);

/* Functions adapted from lwgeom_box.c */

extern LWGEOM *box2d_to_lwgeom(GBOX *box, int32_t srid);

/* Functions adapted from lwgeom_box3d.c */

extern LWGEOM *box3d_to_lwgeom(BOX3D *box);

extern bool gserialized_may_have_arc(const GSERIALIZED *gs);
extern bool gserialized_hold_gbox(const GSERIALIZED *gs, GBOX *box);
extern bool geom_spatialrel(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  spatialRel rel);
extern bool geom_intersects3d_intl(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2);
extern bool geom_dwithin2d_intl(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist);
extern bool geom_dwithin3d_intl(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  double dist);
extern void *geom_motion3d_make(const GSERIALIZED *gs);
extern void geom_motion3d_free(void *ctx);
extern int64 *geom_motion3d_dwithin_periods(const void *ctx, const double *c0,
  const double *c1, double dist, int64 D, TimestampTz lower, int *count);
extern bool geom_motion3d_ea_within(const void *ctx, const double *c0,
  const double *c1, double dist, bool ever, bool lower_inc, bool upper_inc);
extern bool geom_distance_straight_type(uint32_t type);
extern double geom_distance2d_disc_witness(const double *c, double r,
  const GSERIALIZED *gs, double *seg, bool *inside);
extern GSERIALIZED *geom_solid_from_closed(const GSERIALIZED *gs);
extern bool meos_point_in_polygon(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2, spatialRel rel);

/* Earth model of a geography */

extern void geog_measure_spheroid(int32_t srid, bool use_spheroid,
  SPHEROID *s);

/* Functions adapted from lwgeom_lrs.c */

extern LWGEOM *lwgeom_line_interpolate_point(LWGEOM *geom, double fraction,
  int32_t srid, char repeat, bool spheroid);

/*****************************************************************************/

/**
 * @brief Return the double nearest the distance of a geometry of straight
 * edges or of faces to the disc of centre @p c and radius @p r, 2D, or -1 for
 * a geometry of another type, as #geom_distance2d_disc_witness answers it
 */
static inline double
geom_distance2d_disc(const double *c, double r, const GSERIALIZED *gs)
{
  return geom_distance2d_disc_witness(c, r, gs, NULL, NULL);
}

#endif /* __POSTGIS_FUNCS_H__ */
