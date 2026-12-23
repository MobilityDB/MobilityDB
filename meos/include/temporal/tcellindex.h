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
 * @brief Shared scaffolding for the temporal Discrete-Global-Grid-System
 * (DGGS) cell-index family: th3index, tquadbin, and any future ts2cell
 * @details All three are the same shape: a uint64 cell id sampled over time
 * with STEP
 * (never-interpolated) semantics — a `tbigint`-shaped temporal type. The
 * temporal machinery (I/O, constructors, accessors, comparison, lifting) is
 * therefore IDENTICAL across them; only the static-cell kernel differs.
 *
 * This file factors that shared machinery once. Each DGGS supplies a single
 * `DggsCellOps` descriptor — a table of Datum-convention static-cell function
 * pointers plus its catalog identity — and the generic temporal entry points
 * below lift those pointers with `tfunc_temporal`. The descriptor hides HOW a
 * DGGS sources its kernel:
 *
 * - th3index : linked C library (Uber libh3)
 * - tquadbin : first-party from the CARTO bit-spec (libm only, no vendoring)
 * - ts2cell  : first-party S2CellId subset (libm only) — see note below
 *
 * ---------------------------------------------------------------------------
 * ADDING A NEW DGGS (worked example: Google S2)
 * ---------------------------------------------------------------------------
 * 1. Catalog: add T_S2CELL / T_S2CELLSET / T_TS2CELL to MeosType, and the
 * T_TS2CELL case to `tcellindex_type()`.
 * 2. Static kernel: implement the S2CellId algebra (uint64 cell math). S2 has
 * no maintained C API and its full C++ library is a heavy Abseil-dependent
 * vendored blob; the recommended path mirrors quadbin — first-party the
 * cell-id subset (cube-face projection + Hilbert curve), libm only.
 * 3. Descriptor: define a `DggsCellOps s2_cellops` with `datum_s2_*` wrappers,
 * its point_temptype (T_TGEOGPOINT for S2's geodetic cells) and SRID.
 * 4. Register: add the `#if S2CELL case T_TS2CELL: return &s2_cellops;` line
 * to `dggs_cellops()`, and the matching `option(S2CELL ...)` beside
 * `option(H3 ...)`. The family option carries the STATIC TYPE's name, as
 * H3 carries h3index and QUADBIN carries quadbin: the grid's bare name
 * cannot serve here, because `S2` is a stab-line endpoint in the vendored
 * PostGIS geodetic code (liblwgeom/lwgeodetic.c, lwgeodetic_tree.c) that a
 * build-wide `-DS2=0|1` rewrites into a numeric constant.
 * No new temporal scaffolding, SQL boilerplate, or binding code is required:
 * the generic entry points below already cover the new type.
 */

#ifndef __TCELLINDEX_H__
#define __TCELLINDEX_H__

/* C */
#include <stdbool.h>
#include <stdint.h>
/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
/* The public generic accessors (tcellindex_get_resolution, …) are declared in
 * the umbrella header so bindings pick them up from it. */
#include <meos_cellindex.h>
#include "temporal/meos_catalog.h"

/*****************************************************************************
 * Per-DGGS descriptor — the ONLY thing a DGGS family must provide to plug
 * into the shared temporal cell-index machinery.
 *****************************************************************************/

/**
 * @brief Table of static-cell operations and catalog identity for one DGGS.
 *
 * The function pointers use the Datum calling convention so the generic
 * temporal entry points can pass them straight to `LiftedFunctionInfo.func`.
 * A NULL pointer means the DGGS does not offer that operation; the generic
 * wrapper then raises a not-implemented error rather than dereferencing it.
 */
typedef struct DggsCellOps
{
  /* Catalog identity */
  MeosType celltype;        /**< static cell type, e.g. T_QUADBIN */
  MeosType settype;         /**< cell set type, e.g. T_QUADBINSET */
  MeosType temptype;        /**< temporal type, e.g. T_TQUADBIN */
  int32    min_resolution;  /**< coarsest valid resolution */
  int32    max_resolution;  /**< finest valid resolution */

  /* Geometry result identity (H3 cells are geodetic -> tgeogpoint/4326;
   * quadbin cells are Web-Mercator -> tgeompoint/3857). */
  MeosType point_temptype;  /**< T_TGEOGPOINT or T_TGEOMPOINT */
  int32    point_srid;      /**< 4326 (H3/S2) or 3857 (quadbin) */

  /* Static-cell kernel, Datum convention. Bodies live in the DGGS family. */
  Datum (*get_resolution)(Datum cell);            /**< -> Int32  */
  Datum (*is_valid_cell)(Datum cell);             /**< -> Bool   */
  Datum (*cell_to_parent)(Datum cell, Datum res); /**< -> cell   */
  Datum (*cell_to_point)(Datum cell);             /**< -> GSERIALIZED point */
  Datum (*cell_to_boundary)(Datum cell);          /**< -> GSERIALIZED polygon */
  Datum (*cell_area)(Datum cell);                 /**< -> Float8 (m^2) */
  /** -> Bool: whether the region of the cell, with the boundary points it
   * owns, shares a point with a box (an STBox pointer), whose upper borders
   * are held where the third argument is true. The kernel of `atStbox`,
   * `minusStbox` and the box `?&&` and `%&&`, which are its SQL names; no SQL
   * function of its own */
  Datum (*cell_meets_box)(Datum cell, Datum box, Datum border_inc);
} DggsCellOps;

/*****************************************************************************
 * Catalog predicate + descriptor registry
 *****************************************************************************/

/**
 * @brief Return true if @p type is a temporal DGGS cell-index type
 * (T_TH3INDEX, T_TQUADBIN, or a future T_TS2CELL).
 */
extern bool tcellindex_type(MeosType type);

/**
 * @brief Ensure that @p type is a temporal DGGS cell-index type, or raise an
 * error.
 */
pg_nodiscard extern bool ensure_tcellindex_type(MeosType type);

/**
 * @brief Return the operations descriptor for a temporal cell-index type, or
 * raise an error if @p temptype is not a (compiled-in) DGGS type.
 */
extern const DggsCellOps *dggs_cellops(MeosType temptype);

/**
 * @brief Return a temporal cell restricted to (the complement of) a
 * spatiotemporal box
 */
extern Temporal *tcellindex_restrict_stbox(const Temporal *temp,
  const STBox *box, bool border_inc, bool atfunc);

/**
 * @brief Ensure that a resolution lies in the range of the grid of a temporal
 * cell-index type, or raise an error.
 */
pg_nodiscard extern bool ensure_valid_cell_resolution(MeosType temptype, int32 resolution);

/**
 * @brief Ensure that a 64-bit integer encodes a cell of the grid of a temporal
 * cell-index type, or raise an error.
 */
pg_nodiscard extern bool ensure_valid_cell(Datum value, MeosType temptype);

/**
 * @brief Ensure that every value of a temporal 64-bit integer encodes a cell
 * of the grid of a temporal cell-index type, or raise an error.
 */
pg_nodiscard extern bool ensure_valid_tcell(const Temporal *temp, MeosType temptype);

/**
 * @brief Return the cover of a trajectory without the cell it enters at its
 * last instant when the grid does not contain the upper border of its extent
 */
extern Temporal *tcellindex_cover_border(Temporal *cover, bool border_inc);

/*****************************************************************************
 * Generic temporal entry points — shared by every DGGS.
 *
 * Each dispatches on `temp->temptype` via `dggs_cellops()` and lifts the
 * descriptor's static kernel over the temporal value. SQL/bindings expose
 * these once and overload on the concrete temporal type.
 *****************************************************************************/

/* Declared in the umbrella header <meos_cellindex.h> (included above). */

/*****************************************************************************
 * Geodetic bounding box of a cell boundary — shared by every DGGS whose
 * cells are defined on the sphere.
 *****************************************************************************/

extern void dggs_lonlat_boundary_set_box(const double *lons,
  const double *lats, int count, bool north_pole, bool south_pole,
  double *xmin, double *ymin, double *xmax, double *ymax);
extern void dggs_lonlat_segment_extend_box(double lon1, double lat1,
  double lon2, double lat2, double *xmin, double *ymin, double *xmax,
  double *ymax);

/*****************************************************************************
 * Geodetic path of a segment — shared by every DGGS whose cells are defined
 * on the sphere.
 *****************************************************************************/

/**
 * @brief Great-circle path of a geodetic segment, the one a temporal geodetic
 * point moves along between two instants as `pointsegm_interpolate` places it
 */
typedef struct
{
  double lon;             /**< Longitude of the first endpoint, in radians */
  double lat;             /**< Latitude of the first endpoint, in radians */
  double dist;            /**< Angle of the path, in radians */
  double azimuth;         /**< Azimuth of the path at its first endpoint */
  double a[3];            /**< First endpoint, a unit vector */
  double normal[3];       /**< Unit normal of the circle of the path */
  double endlon[2];       /**< Longitudes of the endpoints as stated, in
                               degrees */
  double endlat[2];       /**< Latitudes of the endpoints as stated, in
                               degrees */
} DggsArc;

/**
 * @brief Straight path in longitude and latitude of a planar segment, the one
 * a temporal planar point moves along between two instants
 */
typedef struct
{
  double lon;             /**< Longitude of the first endpoint, in radians */
  double lat;             /**< Latitude of the first endpoint, in radians */
  double dlon;            /**< Step in longitude to the second endpoint */
  double dlat;            /**< Step in latitude to the second endpoint */
  double length;          /**< Length of the path in the plane, in radians */
  double curvature;       /**< Bound on the second derivative of the path */
} DggsLine;

/*****************************************************************************
 * Periods a trajectory holds its cells — shared by every DGGS walk.
 *****************************************************************************/

/**
 * @brief Stretch of a trajectory in one cell: the cell, and the period the
 * trajectory holds it with the bounds the grid's assignment of each crossing
 * position gives
 */
typedef struct
{
  Datum cell;             /**< Cell */
  TimestampTz lower;      /**< Instant the trajectory enters the cell */
  TimestampTz upper;      /**< Instant the trajectory leaves the cell */
  bool lower_inc;         /**< True when the cell holds its entry instant */
  bool upper_inc;         /**< True when the cell holds its exit instant */
} DggsVisit;

extern Temporal *dggs_visits_to_temporal(DggsVisit *visits, int count,
  MeosType temptype);

/*****************************************************************************
 * The planar walk on the straight-edged outlines — shared by every DGGS whose
 * planar cell is its outline joined by straight edges in longitude and
 * latitude.
 *****************************************************************************/

/** @brief Largest number of vertices of an outline, the `MAX_CELL_BNDRY_VERTS`
 * of the H3 library */
#define DGGS_OUTLINE_MAX 10

/**
 * @brief Canonical outline of a cell: its vertices in degrees, in the order
 * of its ring turning counter-clockwise, which two neighbours state with the
 * same doubles, and the cell across each edge
 */
typedef struct
{
  uint64 cell;                          /**< Cell */
  int count;                            /**< Number of vertices */
  double lon[DGGS_OUTLINE_MAX];         /**< Longitudes in degrees */
  double lat[DGGS_OUTLINE_MAX];         /**< Latitudes in degrees */
  uint64 across[DGGS_OUTLINE_MAX];      /**< Cell across the edge from
                                             vertex k to vertex k + 1 */
  int pole;                             /**< 1 for the cell around the north
                                             pole, -1 for the one around the
                                             south pole, 0 for any other */
} DggsOutline;

/**
 * @brief Planar walk of a grid: how it reads the outline of a cell, the cell
 * of a position, and the owner of each boundary point of a cell
 */
typedef struct DggsPlanarOps
{
  /** The outline of a cell, NULL when the grid reads none @nullable */
  const DggsOutline *(*outline)(uint64 cell);
  /** The planar cell of a resolution holding a position, 0 when none */
  uint64 (*point_cell)(double lon, double lat, int32 resolution);
  /** Whether a cell holds the edge of its outline from the vertex k */
  bool (*edge_held)(const DggsOutline *o, int k);
  /** Whether a cell holds the vertex k of its outline */
  bool (*vertex_held)(const DggsOutline *o, int k);
  /** The cell a segment lies in just after its start, where it is another
   * than the one holding the start, 0 otherwise; NULL for a grid whose
   * owner of a position always lies on the segment from it @nullable */
  uint64 (*start_cell)(double lon1, double lat1, double lon2, double lat2,
    int32 resolution);
} DggsPlanarOps;

/**
 * @brief The crossing of a planar walk into a cell: the line of the edge of
 * the outline crossed, its vertices and the exact offsets of their longitudes
 * in the chart of the segment, and which of the cells holds the crossing
 * position, the cell left, the cell entered, or at a vertex possibly neither
 */
typedef struct
{
  double ax, ay, oa;      /**< First vertex of the edge and its offset */
  double bx, by, ob;      /**< Second vertex of the edge and its offset */
  bool held_left;         /**< The cell left holds the crossing position */
  bool held_entered;      /**< The cell entered holds it */
  double av[3], bv[3];    /**< Geodetic positions of the vertices, read by
                              the geodetic walk only */
} DggsEdgeCross;

extern double dggs_lon_offset(double ref, double lon);
extern int64 dggs_outline_edge_offset(const DggsOutline *o, int k, double x0,
  double y0, double x1, double y1, int64 D, bool *whole);
extern bool dggs_outline_holds_point(const DggsPlanarOps *ops,
  const DggsOutline *o, double x, double y);
extern int dggs_segment_cells_planar(const DggsPlanarOps *ops, double lon1,
  double lat1, double lon2, double lat2, int32 resolution, uint64 *cells,
  double *enter, DggsEdgeCross *cross, int maxout);

/** @brief Capacity of the neighbours #DggsGeodeticOps names for a cell */
#define DGGS_GEO_NEIGHBOURS 12

struct SphereDir;

/**
 * @brief The answers a grid gives the geodetic walk of its cells
 * (#dggs_segment_cells_geodetic): its outlines on the sphere, bounded by
 * great-circle arcs, the vector of each vertex, the cell of a position, its
 * owner rule and the neighbours of a cell
 */
typedef struct
{
  /** The outline of a cell, NULL on an error; it may be overwritten by the
   * next call @nullable */
  const DggsOutline *(*outline)(uint64 cell);
  /** The outline of a cell, into the caller's copy */
  bool (*outline_copy)(uint64 cell, DggsOutline *out);
  /** The geodetic position of the vertex k of an outline */
  void (*vector)(const DggsOutline *o, int k, double *v);
  /** The cell holding a geodetic position given in degrees, 0 on an error */
  uint64 (*point_cell)(double lon, double lat, int32 resolution);
  /** The cell holding a direction, searched around a cell */
  uint64 (*dir_around)(uint64 cell, const struct SphereDir *p);
  /** The cell and the cells sharing a boundary point with it, at most
   * @p max, unused entries 0; the number of entries written */
  int (*neighbours)(uint64 cell, uint64 *out, int max);
  /** Whether a cell holds the edge of its outline from the vertex k */
  bool (*edge_held)(const DggsOutline *o, int k);
  /** Whether a cell holds the vertex k of its outline */
  bool (*vertex_held)(const DggsOutline *o, int k);
} DggsGeodeticOps;

extern void dggs_lonlat_vector(double lon, double lat, double *v);
extern bool dggs_outline_holds_dir(const DggsGeodeticOps *ops,
  const DggsOutline *o, const struct SphereDir *p);
extern bool dggs_outline_convex_geodetic(const DggsGeodeticOps *ops,
  const DggsOutline *o);
extern int64 dggs_geodetic_edge_offset(const double *p0, const double *p1,
  int64 D, const double *a, const double *b, double f, bool *whole);
extern int dggs_segment_cells_geodetic(const DggsGeodeticOps *ops,
  double lon1, double lat1, double lon2, double lat2, int32 resolution,
  uint64 *cells, double *enter, DggsEdgeCross *cross, int maxout);
extern bool dggs_cell_meets_box(const DggsGeodeticOps *ops, uint64 cell,
  const STBox *box, bool border_inc);

/*****************************************************************************
 * Membership of a temporal cell index in a cell set — shared by every DGGS.
 *
 * The walk reads the values of the temporal value and the set alone, so one
 * statement of it answers for every grid; each family's `ever_eq` entry point
 * validates its own two types and calls it, and each `always_eq` one its
 * always twin.
 *****************************************************************************/

extern bool tcellindex_ever_in_set(const Temporal *temp, const Set *cells);
extern bool tcellindex_always_in_set(const Temporal *temp, const Set *cells);

/*****************************************************************************
 * Compaction of a set of cells of a quadtree grid — shared by every DGGS whose
 * cell is exactly the union of its four children.
 *****************************************************************************/

extern Set *dggs_quadtree_compact_cells(const Set *cells, MeosType temptype);
extern Set *dggs_quadtree_uncompact_cells(const Set *cells, int32 resolution,
  MeosType temptype, uint64 *(*children)(uint64, uint32_t, int *));
extern Set *dggs_quadtree_cover_cells(const Set *cells, int32 resolution,
  MeosType temptype);

extern bool dggs_arc_init(double lon1, double lat1, double lon2, double lat2,
  DggsArc *arc);
extern bool dggs_arc_point(const DggsArc *arc, double t, double *lon,
  double *lat);
extern double dggs_arc_exit_param(const DggsArc *arc, const double *lons,
  const double *lats, int count, double tmin, uint32 entry, int *edge);
extern double dggs_arc_hemisphere_exit_param(const DggsArc *arc,
  const double *lons, const double *lats, int count, double tmin,
  uint32 entry, int *edge);
extern double dggs_arc_normals_exit_param(const DggsArc *arc,
  const double *normals, int count, double tmin, uint32 entry, int *edge);
extern bool dggs_line_init(double lon1, double lat1, double lon2,
  double lat2, DggsLine *line);
extern void dggs_line_point(const DggsLine *line, double t, double *lon,
  double *lat);
extern void dggs_cell_edge_planes(const double *lons, const double *lats,
  int count, double *normals, double *origins);
extern bool dggs_line_stays_in_planes(const DggsLine *line,
  const double *normals, const double *origins, int count);
extern double dggs_line_exit_param(const DggsLine *line, const double *lons,
  const double *lats, int count, double tmin, bool convex, uint32 entry,
  int *edge);
extern double dggs_line_normals_exit_param(const DggsLine *line,
  const double *normals, const double *origins, int count, double tmin,
  uint32 entry, int *edge);
extern double dggs_crossing_param(double tin, double tout, uint64 cell,
  uint64 (*cell_at)(void *, double), void *state);
extern int dggs_arc_plane_params(const DggsArc *arc, const double m[3],
  double c, double *params);
extern double dggs_arc_fraction_approx(const double *p0, const double *p1,
  const double *x);
extern double dggs_arc_plane_exit_param(const DggsArc *arc, const double m[3],
  double c, bool above, double tmin);
extern double dggs_arc_pole_param(const DggsArc *arc, bool north,
  double tmin);
extern double dggs_arc_plane_param(const DggsArc *arc, const double m[3],
  double c, double tmin);
extern bool dggs_arc_end_on_meridian(const DggsArc *arc, int end,
  double lon);
extern bool dggs_arc_end_on_parallel(const DggsArc *arc, int end,
  double lat);
extern bool dggs_arc_passes_through(const DggsArc *arc, double lon,
  double lat);
extern void dggs_arc_heading_at(const DggsArc *arc, double lon, double lat,
  int *east, int *north);
extern int dggs_arc_meridian_params(const DggsArc *arc, double lon,
  double *params);
extern int dggs_arc_parallel_params(const DggsArc *arc, double lat,
  double *params);
extern double dggs_arc_parallel_exit_param(const DggsArc *arc, double lat,
  bool above, double tmin);
extern int dggs_arc_lonlat_box_spans(const DggsArc *arc, double xmin,
  double ymin, double xmax, double ymax, bool border_inc, double *tin,
  double *tout, bool *tin_upper, bool *tout_upper, int maxout);

#endif /* __TCELLINDEX_H__ */
