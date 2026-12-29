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

#ifndef __TEMPORAL_TILE_H__
#define __TEMPORAL_TILE_H__

/* MEOS */
#include <meos.h>
#include "temporal/meos_catalog.h"

/*****************************************************************************/

/**
 * @brief Struct for storing the state for tiling operations
 */
typedef struct TboxGridState
{
  bool done;            /**< True when the state is consumed */
  int i;                /**< Current tile number */
  bool valuegrid;       /**< True when a grid divides the value dimension */
  Datum vsize;          /**< Value size, 0 when the value dimension is not
                         * divided */
  int64 tunits;         /**< Time size, 0 for bins of the calendar */
  TimestampTz *bounds;  /**< Bounds of the bins of the calendar, or NULL */
  TBox box;             /**< Bounding box */
  const Temporal *temp; /**< Optional temporal number to be split */
  Datum value;          /**< Current value */
  TimestampTz t;        /**< Current time */
  int ntiles;           /**< Total number of tiles */
  int max_coords[2];    /**< Maximum coordinates of the tiles */
  int coords[2];        /**< Coordinates of the current tile */
} TboxGridState;

/*****************************************************************************/

extern int span_num_bins(const Span *s, Datum size, Datum origin,
  bool border_inc, Datum *start_bin, Datum *end_bin);
extern bool tile_count_mult(int *ntiles, double count, int *dimcount);

extern Span *span_bins(const Span *s, Datum vsize, Datum vorigin, bool border_inc, int *count);
extern Span *spanset_bins(const SpanSet *ss, Datum vsize, Datum vorigin, bool border_inc, int *count);

extern Temporal **temporal_time_split_intl(const Temporal *temp,
  const Temporal *orig, const TimestampTz *bounds, int count,
  TimestampTz **bins, int *newcount);

extern TboxGridState *tbox_tile_state_make(const Temporal *temp,
  const TBox *box, Datum vsize, const Interval *duration, Datum xorigin,
  TimestampTz torigin, bool border_inc, const text *zone);
extern void tbox_tile_state_free(TboxGridState *state);
extern void tbox_tile_state_next(TboxGridState *state);
extern bool tbox_tile_state_set(Datum value, Datum vsize, bool hast,
  TimestampTz lower, TimestampTz upper, MeosType basetype, MeosType spantype,
  TBox *box);

/*****************************************************************************/

/**
 * @brief Struct for storing the bins of time of a width, an origin and a time
 * zone
 * @details One of the three sizes is not 0. The bins of months, and of days in
 * a zone other than UTC, are those of the calendar of the zone, numbered from
 * the origin; the others last a fixed number of microseconds
 */
typedef struct TimeGrid
{
  int32 months;         /**< Number of months of a bin, or 0 */
  int32 days;           /**< Number of days of the calendar of a bin, or 0 */
  int64 tunits;         /**< Number of microseconds of a bin, or 0 */
  TimestampTz origin;   /**< Origin of the bins */
  Timestamp local;      /**< Local time of the origin in the zone */
  const text *zone;     /**< Time zone, NULL for UTC */
} TimeGrid;

/** Number of months or of days of a bin of the calendar */
#define TIME_GRID_SIZE(grid) ((grid)->months ? (grid)->months : (grid)->days)

extern bool time_grid_set(const Interval *duration, TimestampTz torigin,
  const text *zone, TimeGrid *grid);
extern bool time_grid_lower(const TimeGrid *grid, TimestampTz t,
  TimestampTz *lower);
extern bool time_grid_bin(const TimeGrid *grid, TimestampTz t,
  TimestampTz *lower, TimestampTz *upper);
extern Span *tstzspan_bins_zone(const Span *s, const Interval *duration,
  TimestampTz torigin, bool border_inc, const text *zone, int *count);
extern int tstzspan_time_grid(const Span *s, const Interval *duration,
  TimestampTz torigin, bool border_inc, const text *zone, int *ntiles,
  int64 *tunits, TimestampTz **bounds, TimestampTz *start, TimestampTz *last,
  TimestampTz *end);
extern TimestampTz *tstzspan_bin_bounds(const Span *s,
  const Interval *duration, TimestampTz torigin, bool border_inc,
  const text *zone, int *ntiles, int *count);

extern int64 interval_units(const Interval *interval);
extern TimestampTz timestamptz_bin_start(TimestampTz timestamp, int64 tunits,
  TimestampTz torigin);
extern Datum datum_bin(Datum value, Datum size, Datum offset,
  MeosType basetype);

extern TboxGridState *tnumber_value_time_tile_init(const Temporal *temp,
  Datum vsize, const Interval *duration, Datum vorigin, TimestampTz torigin,
  bool border_inc, const text *zone, int *ntiles);
extern TboxGridState *tnumber_value_time_split_init(const Temporal *temp,
  Datum vsize, const Interval *duration, Datum vorigin, TimestampTz torigin,
  bool border_inc, const text *zone, int *ntiles);
extern TboxGridState *tbox_value_time_tile_init(const TBox *box, Datum vsize,
  const Interval *duration, Datum vorigin, TimestampTz torigin,
  MeosType basetype, bool border_inc, const text *zone, int *ntiles);
extern bool tbox_tile_state_get(TboxGridState *state, TBox *box);

/*****************************************************************************/
#endif /* __TEMPORAL_TILE_H__ */

