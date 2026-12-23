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
 * @brief Bounding box functions for temporal H3 cell indices
 * @details An H3 cell is a hexagon of the grid the H3 specification builds on
 * the
 * planar faces of a sphere-circumscribed icosahedron and projects back onto
 * the sphere, whose coordinate reference system is spherical coordinates with
 * the WGS84/EPSG:4326 authalic radius — a sphere, not the WGS84 ellipsoid, so
 * SRID 4326 names the coordinates this tree emits rather than the model H3
 * measures on (https://h3geo.org/docs/core-library/overview/). The cells are
 * therefore always geodetic and always lat/lon, and the bounding box of a
 * th3index value is a
 * geodetic STBox (X/Y set, GEODETIC flag set, no Z, T set from the time
 * span), matching the pattern of tgeogpoint and tcbuffer.
 *
 * The static helper `th3index_cell_set_stbox` converts a single H3Index
 * cell to a geodetic STBox by iterating the cell boundary vertices returned
 * by `cellToBoundary`. The per-instant wrapper `th3indexinst_set_stbox` adds
 * the timestamp to the T dimension. The array helper
 * `th3indexinstarr_set_stbox` computes the union over an array of instants.
 * The expand helper `th3indexseq_expand_stbox` is used during sequence
 * construction. The public MEOS-level function `th3index_set_stbox` drives
 * dispatch over all three subtypes and is declared in the internal header.
 */

#include "h3/th3index_boxops.h"

/* C */
#include <float.h>
#include <string.h>
/* H3 */
#include <h3api.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/span.h"
#include "temporal/tcellindex.h"
#include "h3/h3index.h"
#include "h3/th3index_internal.h"  /* h3_cell_outline,
                                     h3_cell_boundary_lonlat */

/*****************************************************************************
 * Static helper: convert a single H3 cell to a geodetic STBox (XY only,
 * no T dimension — caller merges the time)
 *****************************************************************************/

/** Number of H3 resolutions, 0 to the finest the h3index descriptor carries */
#define H3_RESOLUTION_COUNT  16

/* The cells holding the two poles at each resolution. Which cell holds a pole
 * is a property of the grid alone, while the box of a temporal cell value is
 * taken once per instant, so each thread answers the question from a table it
 * fills the first time a resolution is asked for. MEOS_TLS gives every thread
 * its own table, so concurrent callers neither race on it nor share it. */
static MEOS_TLS H3Index MEOS_H3_POLE_CELL[2][H3_RESOLUTION_COUNT];
static MEOS_TLS bool MEOS_H3_POLE_CELL_SET[H3_RESOLUTION_COUNT];

/**
 * @brief Return in the last two arguments the cells holding the north and the
 * south pole at a resolution
 * @param[in] res H3 resolution
 * @param[out] north,south The cell holding the respective pole, or 0 for a
 *   resolution outside the grid or a lookup libh3 refuses
 */
void
h3index_pole_cells(int32_t res, H3Index *north, H3Index *south)
{
  if (res < 0 || res >= H3_RESOLUTION_COUNT)
  {
    *north = *south = (H3Index) 0;
    return;
  }
  if (! MEOS_H3_POLE_CELL_SET[res])
  {
    LatLng pole;
    pole.lng = 0.0;
    pole.lat = degsToRads(90.0);
    if (latLngToCell(&pole, res, &MEOS_H3_POLE_CELL[0][res]) != E_SUCCESS)
      MEOS_H3_POLE_CELL[0][res] = (H3Index) 0;
    pole.lat = degsToRads(-90.0);
    if (latLngToCell(&pole, res, &MEOS_H3_POLE_CELL[1][res]) != E_SUCCESS)
      MEOS_H3_POLE_CELL[1][res] = (H3Index) 0;
    MEOS_H3_POLE_CELL_SET[res] = true;
  }
  *north = MEOS_H3_POLE_CELL[0][res];
  *south = MEOS_H3_POLE_CELL[1][res];
}

/**
 * @brief Return in the last argument the bounds of the box of an H3 cell:
 * xmin, ymin, xmax, ymax, in degrees
 * @details The box bounds the region of the cell, the one its canonical
 * outline encloses (#h3_cell_outline), which decides the cell holding a
 * point and whether the cell meets a box: the outline states a vertex two
 * neighbours share once for both, where the boundary of a cell
 * (#h3_cell_boundary_lonlat, the points of `cellToBoundary`) states it
 * for each cell from the formula of that cell
 * @return False on an error of the H3 library, which it raises
 */
static bool
th3index_cell_bounds(H3Index cell, double *bounds)
{
  DggsOutline o;
  if (! h3_cell_outline(cell, &o))
  {
    /* The error the library gives an index that is not a cell */
    CellBoundary bnd;
    if (! ensure_h3_success(cellToBoundary(cell, &bnd)))
      return false;
    /* An index the library reads that is not a cell, a directed edge, a
     * vertex or the null index, which a set or a temporal value carries
     * (#h3index_set_stbox), has no box of a cell */
    return false;
  }
  /* A cell holding a pole reaches it and spans every longitude, which its
   * vertices do not state */
  dggs_lonlat_boundary_set_box(o.lon, o.lat, o.count, o.pole == 1,
    o.pole == -1, &bounds[0], &bounds[1], &bounds[2], &bounds[3]);
  return true;
}

/** @brief Cell of the last box #th3index_cell_set_stbox computed, per
 * thread, or 0 when none */
static MEOS_TLS H3Index MEOS_H3_BOX_CELL = 0;
/** @brief Bounds of the box of #MEOS_H3_BOX_CELL: xmin, ymin, xmax, ymax */
static MEOS_TLS double MEOS_H3_BOX[4];

/**
 * @brief Set the X/Y geodetic part of a spatiotemporal box from an H3 cell
 * @details The box is a function of the cell alone, so the bounds of the
 * last cell computed answer again for it: the instants of a temporal value
 * mostly come in runs on one cell
 * @param[in] cell H3 cell index (must be a valid, non-zero cell)
 * @param[out] box Spatiotemporal box (caller-initialised; this function
 *   sets xmin/xmax/ymin/ymax, the X/Y/geodetic flags and the SRID)
 */
static void
th3index_cell_set_stbox(H3Index cell, STBox *box)
{
  if (cell == (H3Index) 0 || cell != MEOS_H3_BOX_CELL)
  {
    double bounds[4];
    if (! th3index_cell_bounds(cell, bounds))
      return;
    memcpy(MEOS_H3_BOX, bounds, sizeof(bounds));
    MEOS_H3_BOX_CELL = cell;
  }
  box->xmin = MEOS_H3_BOX[0];
  box->ymin = MEOS_H3_BOX[1];
  box->xmax = MEOS_H3_BOX[2];
  box->ymax = MEOS_H3_BOX[3];
  /* H3 cells are geographic (lat/lng, EPSG:4326); the box SRID must match
   * `spatial_srid(h3index)` so the standalone cell and the temporal value
   * agree under the spatial same-SRID checks (e.g. atValues / atValue). */
  box->srid = SRID_DEFAULT;
  MEOS_FLAGS_SET_X(box->flags, true);
  MEOS_FLAGS_SET_Z(box->flags, false);
  MEOS_FLAGS_SET_T(box->flags, false);
  MEOS_FLAGS_SET_GEODETIC(box->flags, true);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from a
 * single H3 cell (the geodetic X/Y box of the cell, no T dimension)
 * @param[in] cell H3 cell index (must be a valid, non-zero cell)
 * @param[out] box Spatiotemporal box
 * @note Mirrors `cbuffer_set_stbox` / `quadbin_set_stbox`; the helper the
 *   central `spatial_set_stbox` dispatch calls for an h3index value.
 * @note This helper does not require its argument to be a cell, unlike the
 *   conversions below. It is the bounding-box hook for every h3index-valued
 *   set and temporal value, and those legitimately carry directed edges and
 *   vertices: `h3_origin_to_directed_edges` and `h3_cell_to_vertexes` both
 *   return sets whose elements are not cells. Bounding such a value still
 *   reaches `cellToBoundary`, which is the wrong primitive for those two
 *   modes and yields a box that does not describe the value — a defect that
 *   predates the per-mode validators and needs a mode-aware box, not a
 *   rejection here, since rejecting would break both operations outright.
 */
bool
h3index_set_stbox(H3Index cell, STBox *box)
{
  assert(box);
  memset(box, 0, sizeof(STBox));
  th3index_cell_set_stbox(cell, box);
  return true;
}

/**
 * @ingroup meos_h3_conversion
 * @brief Return the spatiotemporal bounding box of an H3 cell
 * @param[in] cell H3 cell index
 * @return The geodetic X/Y bounding box of the cell (SRID 4326, no T dimension)
 * @csqlfn #H3index_to_stbox()
 */
STBox *
h3index_to_stbox(H3Index cell)
{
  /* Ensure the validity of the arguments */
  VALIDATE_H3INDEX_CELL(cell, NULL);
  STBox box;
  if (! h3index_set_stbox(cell, &box))
    return NULL;
  return stbox_copy(&box);
}

/**
 * @ingroup meos_h3_conversion
 * @brief Return the spatiotemporal bounding box of an H3 cell and a timestamptz
 * @param[in] cell H3 cell index
 * @param[in] t Timestamp
 * @csqlfn #H3index_timestamptz_to_stbox()
 */
STBox *
h3index_timestamptz_to_stbox(H3Index cell, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_H3INDEX_CELL(cell, NULL);
  STBox box;
  if (! h3index_set_stbox(cell, &box))
    return NULL;
  span_set(TimestampTzGetDatum(t), TimestampTzGetDatum(t), true, true,
    T_TIMESTAMPTZ, T_TSTZSPAN, &box.period);
  MEOS_FLAGS_SET_T(box.flags, true);
  return stbox_copy(&box);
}

/**
 * @ingroup meos_h3_conversion
 * @brief Return the spatiotemporal bounding box of an H3 cell and a timestamptz
 * span
 * @param[in] cell H3 cell index
 * @param[in] s Timestamptz span
 * @csqlfn #H3index_tstzspan_to_stbox()
 */
STBox *
h3index_tstzspan_to_stbox(H3Index cell, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  VALIDATE_H3INDEX_CELL(cell, NULL);
  STBox box;
  if (! h3index_set_stbox(cell, &box))
    return NULL;
  memcpy(&box.period, s, sizeof(Span));
  MEOS_FLAGS_SET_T(box.flags, true);
  return stbox_copy(&box);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a spatiotemporal box constructed from an
 * array of H3 cells (the geodetic X/Y union, no T dimension)
 * @param[in] values H3 cell Datums
 * @param[in] count Number of elements in the array
 * @param[out] box Spatiotemporal box
 * @note Mirrors `cbufferarr_set_stbox`; the helper the central
 *   `spatialarr_set_bbox` dispatch calls for an h3index set.
 */
void
h3indexarr_set_stbox(const Datum *values, int count, STBox *box)
{
  assert(values); assert(count > 0); assert(box);
  h3index_set_stbox(DatumGetH3Index(values[0]), box);
  for (int i = 1; i < count; i++)
  {
    STBox box1;
    h3index_set_stbox(DatumGetH3Index(values[i]), &box1);
    stbox_expand(&box1, box);
  }
}

/*****************************************************************************
 * Per-instant, per-array, and per-sequence stbox functions
 *****************************************************************************/

/**
 * @brief Return in the last argument the spatiotemporal box of a temporal H3
 * cell instant
 * @param[in] inst Temporal H3 cell instant
 * @param[out] box Spatiotemporal box
 */
void
th3indexinst_set_stbox(const TInstant *inst, STBox *box)
{
  assert(inst); assert(box);
  memset(box, 0, sizeof(STBox));
  H3Index cell = DatumGetH3Index(tinstant_value_p(inst));
  th3index_cell_set_stbox(cell, box);
  span_set(TimestampTzGetDatum(inst->t), TimestampTzGetDatum(inst->t),
    true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &box->period);
  MEOS_FLAGS_SET_T(box->flags, true);
}

/**
 * @brief Return in the last argument a spatiotemporal box constructed from an
 * array of temporal H3 cell instants
 * @param[in] instants Temporal instant values
 * @param[in] count Number of elements in the array
 * @param[out] box Spatiotemporal box
 */
void
th3indexinstarr_set_stbox(TInstant **instants, int count, STBox *box)
{
  assert(instants); assert(count > 0); assert(box);
  th3indexinst_set_stbox(instants[0], box);
  for (int i = 1; i < count; i++)
  {
    STBox box1;
    th3indexinst_set_stbox(instants[i], &box1);
    stbox_expand(&box1, box);
  }
}

/**
 * @brief Expand the bounding box of a temporal H3 cell sequence with a new
 * instant
 * @param[in] seq Temporal sequence (its stored bbox is expanded in place)
 * @param[in] inst New temporal instant
 */
void
th3indexseq_expand_stbox(const TSequence *seq, const TInstant *inst)
{
  assert(seq); assert(inst);
  STBox box;
  th3indexinst_set_stbox(inst, &box);
  stbox_expand(&box, (STBox *) TSEQUENCE_BBOX_PTR(seq));
}

/*****************************************************************************/
