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
 * @brief Functions for spatiotemporal bounding boxes
 */

#ifndef __TPOINT_TILE_H__
#define __TPOINT_TILE_H__

/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>

#define MAXDIMS 4

/*****************************************************************************/

/**
 * Structure for storing a bit matrix
 */
typedef struct
{
  int ndims;             /**< Number of dimensions */
  int count[MAXDIMS];    /**< Number of elements in each dimension */
  uint8_t byte[1];       /**< beginning of variable-length data */
} BitMatrix;

/**
 * Struct for storing the state that persists across multiple calls generating
 * a multidimensional grid
 */
typedef struct STboxGridState
{
  bool done;               /**< True when all tiles have been processed */
  bool hasx;               /**< True when tiles have X dimension */
  bool spacegrid;          /**< True when the grid lays tiles in space */
  bool hasz;               /**< True when tiles have Z dimension */
  bool hast;               /**< True when tiles have T dimension */
  int i;                   /**< Number of current tile */
  double xsize;            /**< Size of the x dimension */
  double ysize;            /**< Size of the y dimension */
  double zsize;            /**< Size of the z dimension, 0 for 2D */
  int64 tunits;            /**< Size of the time dimension, 0 for spatial only
                              and for bins of the calendar */
  TimestampTz *bounds;     /**< Bounds of the bins of the calendar, or NULL */
  STBox box;               /**< Bounding box of the grid */
  const Temporal *temp;    /**< Optional temporal point to be split */
  BitMatrix *bm;           /**< Optional bit matrix for speeding up the
                              computation of the split functions */
  double x;                /**< Minimum x value of the current tile */
  double y;                /**< Minimum y value of the current tile */
  double z;                /**< Minimum z value of the current tile, if any */
  TimestampTz t;           /**< Minimum t value of the current tile, if any */
  int ntiles;              /**< Total number of tiles */
  int max_coords[MAXDIMS]; /**< Maximum coordinates of the tiles */
  int coords[MAXDIMS];     /**< Coordinates of the current tile */
} STboxGridState;

/*****************************************************************************/

extern BitMatrix *bitmatrix_make(const int *count, int ndims);
extern int tpoint_set_tiles(const Temporal *temp, const STboxGridState *state,
  BitMatrix *bm);

extern void stbox_tile_state_set(double x, double y, double z, double xsize,
  double ysize, double zsize, TimestampTz lower, TimestampTz upper, bool hasx,
  bool hasz, bool hast, bool geodetic, int32 srid, STBox *result);
extern STboxGridState *stbox_tile_state_make(const Temporal *temp,
  const STBox *box, double xsize, double ysize, double zsize, 
  const Interval *duration, POINT3DZ sorigin, TimestampTz torigin, 
  bool border_inc, const text *zone);
extern void stbox_tile_state_free(STboxGridState *state);
extern void stbox_tile_state_next(STboxGridState *state);
extern bool stbox_tile_state_get(STboxGridState *state, STBox *box);

/**
 * @brief Restriction of a temporal value to a spatiotemporal box, which is the
 * one step of the tiling that differs between families
 */
typedef Temporal *(*TileRestrictFn)(const Temporal *temp, const STBox *box,
  bool border_inc, bool atfunc);

extern STBox *tspatial_space_time_boxes(const Temporal *temp, double xsize,
  double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, bool bitmatrix,
  bool border_inc, const text *zone, TileRestrictFn restrfn, int *count);
extern STBox *tgeo_space_time_boxes_intl(const Temporal *temp, double xsize,
  double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, bool bitmatrix,
  bool border_inc, const text *zone, int *count);

extern STboxGridState *tgeo_space_time_tile_init(const Temporal *temp,
  double xsize, double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, bool bitmatrix, 
  bool border_inc, const text *zone, int *ntiles);

extern STBox *stbox_space_time_tile(const GSERIALIZED *point, TimestampTz t,
  double xsize, double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, const text *zone,
  bool hasx, bool hast);

extern STboxGridState *stbox_space_time_tile_init(const STBox *bounds,
  double xsize, double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, bool border_inc,
  const text *zone, bool hasx, bool hast, int *ntiles);
extern STboxGridState *tgeo_space_time_split_init(const Temporal *temp,
  double xsize, double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, bool bitmatrix,
  bool border_inc, const text *zone, int *ntiles);

/*****************************************************************************/

#endif
