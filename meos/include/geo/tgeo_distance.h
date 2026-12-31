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
 * @brief Distance functions for temporal points
 */

#ifndef __TGEO_DISTANCE_H__
#define __TGEO_DISTANCE_H__

/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal_geo.h>
#include "temporal/temporal.h"
#include "geo/geo_funcs.h"
#include "temporal/lifting.h"
#include <meos_tls.h>

/*****************************************************************************/

/**
 * @brief Set the coordinates of a point, as #datum_pt_distance2d and
 * #datum_pt_distance3d read them
 * @param[in] point Point
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[out] c Coordinates
 */
static inline void
point_coords_get(Datum point, int ndims, double *c)
{
  if (ndims == 3)
  {
    const POINT3DZ *p = DATUM_POINT3DZ_P(point);
    c[0] = p->x; c[1] = p->y; c[2] = p->z;
    return;
  }
  const POINT2D *p = DATUM_POINT2D_P(point);
  c[0] = p->x; c[1] = p->y;
  return;
}

extern bool point3d_min_dist(const POINT3DZ *p1, const POINT3DZ *p2,
  const POINT3DZ *p3, const POINT3DZ *p4, double *fraction);

extern int tgeompointsegm_distance_turnpt(Datum start1, Datum end1,
  Datum start2, Datum end2, Datum param UNUSED, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values, int cap);
extern int tgeogpointsegm_distance_turnpt(Datum start1, Datum end1,
  Datum start2, Datum end2, Datum param UNUSED, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values, int cap);
  
extern double tinstant_distance(const TInstant *inst1, const TInstant *inst2,
  LiftedFunctionInfo *lfinfo);

/**
 * @brief Lower bound on the distance over two synchronized linear segments,
 * cheap enough to gate the per-segment turning-point computation
 */
typedef double (*seglb_func)(Datum start1, Datum end1, Datum start2,
  Datum end2);

extern bool nad_tcont_tcont_sync_applies(const Temporal *temp1,
  const Temporal *temp2);
extern double nad_tcont_tcont_sync(const Temporal *temp1,
  const Temporal *temp2, LiftedFunctionInfo *lfinfo, tpfunc_temp turnpt,
  seglb_func seglb, TimestampTz *tmin);
extern double tpointseg_distance_lb(Datum start1, Datum end1, Datum start2,
  Datum end2);
/**
 * @brief Function applied to each interval of #tcont_tcont_merge_walk: the
 * two sequences, the instant starting the segment of each, and the bounds of
 * the interval; it returns true to stop the walk
 */
typedef bool (*mergewalk_func)(const TSequence *seq1, int k1,
  const TSequence *seq2, int k2, TimestampTz lower, TimestampTz upper,
  void *state);

extern bool tcont_tcont_merge_walk(const Temporal *temp1,
  const Temporal *temp2, mergewalk_func func, void *state, bool *shared);
extern void tcont_interval_ends_out(const TSequence *seq1,
  const TSequence *seq2, TimestampTz lower, TimestampTz upper,
  bool *start_out, bool *end_out);
extern bool tpoint_motion_exact_applies(const Temporal *temp1,
  const Temporal *temp2);
extern double nad_tpoint_tpoint_exact(const Temporal *temp1,
  const Temporal *temp2);
extern int ea_dwithin_tpoint_tpoint_exact(const Temporal *temp1,
  const Temporal *temp2, double dist, bool ever);

/*****************************************************************************/

/* Analytic distance engine shared with the temporal circular
 * buffer family: a moving disc (radius may be 0, i.e. a moving point)
 * against a decomposed geometry, indexed by a Morton bucket hierarchy for
 * the nearest-approach (knn) kernels and the generic R-tree elsewhere.
 */

/**
 * @brief A unit of a swept capsule: the centre moves from (cx1,cy1) to
 * (cx2,cy2) and the radius from r1 to r2 over the time span t1 to t2; a
 * stationary disc has c1 == c2 and t1 == t2
 */
typedef struct
{
  double cx1, cy1, r1, cx2, cy2, r2;
  TimestampTz t1, t2;
} DistUnit;

/**
 * @brief Witness of the nearest approach: the point @p (px,py) on the
 * swept-capsule boundary and @p (qx,qy) on the geometry
 */
typedef struct
{
  double d;
  double px, py, qx, qy;
  bool set;
  bool rest;       /**< The witness is a unit at rest against an edge whose
                        ends are its own doubles, whose line
                        #dist_shortline_exact constructs exactly */
  double cx, cy, r;              /**< Centre and radius of that unit */
  double ax, ay, bx, by;         /**< Ends of that edge */
} DistShortLine;

/**
 * @brief A unit and an edge whose distance a running minimum (#DistCands)
 * holds by its bounds, #dist_nad_init setting it up
 */
typedef struct
{
  double cx1, cy1, r1, cx2, cy2, r2;  /**< The unit */
  const Edge *e;                      /**< The edge */
} DistNadCand;

/**
 * @brief A spatially-local group of consecutive segments with its bounding box
 */
typedef struct
{
  int start, n;                  /**< Range [start, start+n) in the segments */
  double xmin, ymin, xmax, ymax; /**< Bounding box of the bucket */
} DistBucket;

/**
 * @brief Geometry context over the boundary segments and its overall bounding
 * box, with whether any polygon ring is present. Exactly one spatial index is
 * built: the unbounded nearest-approach kernels (nad/shortestLine/nai) use the
 * Morton bucket hierarchy @p bks; the fixed-reach relationship kernels
 * (within/touches/contains/covers) use the generic R-tree @p rtree.
 */
typedef struct
{
  const Edge *segs;
  int n;
  bool has_poly;
  double xmin, ymin, xmax, ymax; /**< Overall geometry bounding box */
  const DistBucket *bks; /**< Morton bucket BVH (nad path) @nullable */
  int nbk;
  RTree *rtree; /**< Generic R-tree (relationship path) @nullable */
  MeosArray *edges; /**< Array of the extracted edges, which @p segs reads
                         until the buckets copy them in their own order, then
                         NULL @nullable */
  int *face;        /**< Face each edge bounds, in the order of @p segs, or -1
                         for an edge bounding no region; NULL when the region
                         edges bound one face @nullable */
  int nfaces;       /**< Number of faces */
  uint8 *state;     /**< Scratch parity and seen flag of each face, read by
                         #dist_geom_point_inside */
  int *touched;     /**< Scratch list of the faces a point crosses */
  Edge one;         /**< The edge of a point, which @p segs reads */
  DistBucket onebk; /**< The bucket of a point, which @p bks reads */
} DistGeom;

/**
 * @brief Running witness for the nearest approach instant: the minimum
 * swept-capsule distance and the timestamp attaining it
 */
typedef struct
{
  double d;        /**< signed minimum disc-to-geometry distance (< 0: overlap) */
  TimestampTz t;   /**< timestamp attaining the minimum */
  bool set;        /**< whether a candidate has been recorded */
} DistNai;

/**
 * @brief Side of a timestamp on which a temporal value is read, where the
 * sides differ when two sequences of a sequence set meet at the timestamp
 */
typedef enum
{
  SIDE_AT,      /**< At the timestamp */
  SIDE_BEFORE,  /**< Limit of the values before the timestamp */
  SIDE_AFTER,   /**< Limit of the values after the timestamp */
} TimeSide;

extern bool temporal_value_at_side(const Temporal *temp, TimestampTz t,
  TimeSide side, Datum *result);
extern TimeSide temporal_inst_side(const Temporal *temp, const TInstant *inst);
extern bool nai_values(const Temporal *temp1, const Temporal *temp2,
  TimestampTz t, LiftedFunctionInfo *lfinfo, Datum *value1, Datum *value2);
extern TInstant *nai_inst_make(const Temporal *temp, Datum value,
  TimestampTz t);
extern TInstant *nai_value_geo(const Temporal *temp, const GSERIALIZED *gs,
  TimestampTz t, datum_func2 func);
extern TInstant *nai_value_at(const Temporal *temp, const Temporal *other,
  const TInstant *inst);
extern TInstant *nai_value_of(const Temporal *temp, const Temporal *other,
  TInstant *inst);
extern bool dist_geom_build(const GSERIALIZED *gs, DistGeom *g);
extern void dist_geom_free(DistGeom *g);
extern bool dist_geom_decompose(const GSERIALIZED *gs, DistGeom *g);
extern void dist_geom_one_face(DistGeom *g);
extern void dist_geom_collect(const LWGEOM *lw, MeosArray *edges,
  MeosArray *faces, int *nfaces);
extern void dist_arc_power_coefs(double cx1, double cy1, double dcx,
  double dcy, const Edge *e, double *b, double *c);
extern int dist_arc_crossings(double cx1, double cy1, double dcx, double dcy,
  const Edge *e, double roots[2]);
extern bool dist_rest_bounds(double cx, double cy, double r1, double r2,
  const Edge *e, double *lo, double *hi);
/**
 * @brief A piece of the unit time [0,1] of a moving centre over which its
 * squared distance to an edge is the quadratic A t^2 + B t + C, the distance
 * to one end of the edge or to its supporting line (#dist_segm_edge_pieces)
 */
typedef struct
{
  double lo, hi;
  double A, B, C;
} DistEdgePiece;

/**
 * @brief Set the coefficients @p b and @p c of the squared distance
 * A t^2 + b t + c of a centre moving from (cx1,cy1) by (dcx,dcy) to the point
 * (px,py), whose A is dcx^2 + dcy^2, as #dist_arc_power_coefs sets those of
 * its power to the circle of an arc
 */
static inline void
dist_point_quad_coefs(double cx1, double cy1, double dcx, double dcy,
  double px, double py, double *b, double *c)
{
  *b = 2.0 * ((cx1 - px) * dcx + (cy1 - py) * dcy);
  *c = (cx1 - px) * (cx1 - px) + (cy1 - py) * (cy1 - py);
}

/**
 * @brief Return the squared distance between two axis-aligned boxes, zero when
 * they overlap
 * @details A box contains what it bounds, so this is a lower bound on the
 * distance between the two bounded objects; the square is compared with a
 * squared distance, the square root being monotonic and both values
 * non-negative
 */
static inline double
box2d_distance_sqr(double axmin, double aymin, double axmax, double aymax,
  double bxmin, double bymin, double bxmax, double bymax)
{
  double dx = fmax(fmax(axmin - bxmax, bxmin - axmax), 0.0);
  double dy = fmax(fmax(aymin - bymax, bymin - aymax), 0.0);
  return dx * dx + dy * dy;
}

extern int dist_stationary_roots(double A, double B, double C, double DR,
  bool vertex, double roots[3]);
extern int dist_segm_edge_pieces(double cx1, double cy1, double cx2,
  double cy2, const Edge *e, DistEdgePiece *pc, bool *point);
extern double dist_segm_edge_mindist(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e);
extern double dist_segm_arc_mindist(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e);
extern MEOS_TLS MeosArray *dist_pip_results;
/**
 * @brief Read the centre and the radius of an instant of a temporal value
 * read as a disc, a temporal point being a disc of radius 0
 * (#tgeoinst_point2d)
 */
typedef void (*DistInstDisc)(const TInstant *inst, double *x, double *y,
  double *r);
/**
 * @brief Scale a temporal value by an exact power of two
 * (#tgeo_scale_pow2, #tcbuffer_scale_pow2)
 */
typedef Temporal *(*DistTempScale)(const Temporal *temp, double scale);

extern int dist_temporal_far_scaled(const Temporal *temp,
  const GSERIALIZED *gs, DistTempScale scale, Temporal **t2,
  GSERIALIZED **g2);
extern bool dist_temporal_nad(const Temporal *temp, const GSERIALIZED *gs,
  DistInstDisc disc, DistTempScale scale,
  double (*undecomposed)(const Temporal *, const GSERIALIZED *),
  double *result);
extern bool dist_temporal_nai(const Temporal *temp, const GSERIALIZED *gs,
  DistInstDisc disc, DistTempScale scale, TimestampTz *result);
extern GSERIALIZED *dist_temporal_shortestline(const Temporal *temp,
  const GSERIALIZED *gs, DistInstDisc disc, DistTempScale scale);
extern bool dist_geom_point_inside(double x, double y, const DistGeom *g);
extern void dist_nad_init(DistCands *n);
extern double dist_disc_nad(double cx, double cy, double r,
  const DistGeom *g);
extern double dist_nad_exact(DistCands *n);
extern void dist_segm_shortestline(const DistUnit *u, const DistGeom *g,
  DistShortLine *w);
extern void dist_shortline_exact(DistShortLine *w);
extern GSERIALIZED *dist_shortline_serialize(int32_t srid, double px,
  double py, double qx, double qy);
extern GSERIALIZED *dist_shortline_rest(const double *c, double r,
  const GSERIALIZED *gs);
extern void dist_segm_nai(const DistUnit *u, const DistGeom *g, DistNai *w);
extern RTree * dist_geom_build_rtree(const Edge *segs, int n);

/*****************************************************************************/

/**
 * @brief A pair drawn from two arrays of spatial temporal values, with the
 * distance between the boxes of its values
 */
typedef struct
{
  int i;          /**< Position of the value in the first array */
  int j;          /**< Position of the value in the second array */
  double bd;      /**< Distance between the boxes of the two values */
} TspatialarrPair;

extern TspatialarrPair *tspatialarr_pairs(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2);

extern double geog_distance_model(const LWGEOM *geo1, const LWGEOM *geo2,
  const SPHEROID *s, double tolerance, bool *undecided);

#endif /* __TGEO_DISTANCE_H__ */
