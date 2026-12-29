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
 * @brief Functions for spatial and spatiotemporal tiles
 */

#include "geo/tgeo_tile.h"

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
#include <float.h>
#include <math.h>
#include <utils/timestamp.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/temporal.h"
#include "temporal/temporal_tile.h"
#include "geo/geo_funcs.h"
#include "geo/stbox.h"
#include "geo/tgeo_restrict.h"
#include "geo/tgeo_spatialfuncs.h"

/*****************************************************************************
 * Bit Matrix implementation based on
 * https://www.pvladov.com/2012/05/bit-matrix-in-c-sharp.html
 *****************************************************************************/

/**
 * @brief Create a bit matrix
 */
BitMatrix *
bitmatrix_make(const int *count, int ndims)
{
  /* Calculate the needed number of bits and bytes */
  int i, bitCount = 1;
  for (i = 0; i < ndims; i++)
    bitCount *= count[i];
  int byteCount = bitCount >> 3;
  if (bitCount % 8 != 0)
    byteCount++;
  /* Allocate the needed number of bytes taking into account that there is
   * already one byte allocated in the struct */
  size_t size = sizeof(BitMatrix) + byteCount - 1;
  /* palloc0 to set all bits to 0 */
  BitMatrix *result = palloc0(size);
  /* Fill the structure */
  result->ndims = ndims;
  for (i = 0; i < ndims; i++)
    result->count[i] = count[i];
  return result;
}

/**
 * @brief Get the value of the bit in the bit matrix
 */
static bool
bitmatrix_get(const BitMatrix *bm, const int *coords)
{
  int i, j;
  for (i = 0; i < bm->ndims; i++)
    assert(coords[i] <= bm->count[i]);
  int pos = 0;
  for (i = 0; i < bm->ndims; i++)
  {
    int offset = coords[i];
    for (j = i + 1; j < bm->ndims; j++)
    {
      offset *= bm->count[j];
    }
    pos += offset;
  }
  int index = pos % 8;
  pos >>= 3;
  return (bm->byte[pos] & (((uint8_t)1) << index)) != 0;
}

/**
 * @brief Set the value of the bit in the bit matrix
 * @details A position on an upper border the grid leaves out lies in the tile
 * just past the last one #tile_dim_count lays along that dimension, which the
 * matrix does not hold, so it sets no bit
 */
static void
bitmatrix_set_cell(BitMatrix *bm, const int *coords, bool value)
{
  int i, j, pos = 0;
  for (i = 0; i < bm->ndims; i++)
  {
    assert(coords[i] >= 0 && coords[i] <= bm->count[i]);
    if (coords[i] == bm->count[i])
      return;
  }
  for (i = 0; i < bm->ndims - 1; i++)
  {
    int offset = coords[i];
    for (j = i + 1; j < bm->ndims; j++)
      offset *= bm->count[j];
    pos += offset;
  }
  pos += coords[bm->ndims - 1];
  int index = pos % 8;
  pos >>= 3;
  bm->byte[pos] &= (unsigned char)(~(1 << index));
  if (value)
    bm->byte[pos] |= (uint8_t)(1 << index);
  return;
}

#if DEBUG_BUILD
/**
 * @brief Print a 2D bit matrix
 * @note This function is only used for debugging purposes
 */
void
bitmatrix_print2D(const BitMatrix *bm, int *coords)
{
  int i, j;
  int dim = bm->ndims - 2;
  /* Print the 2D matrix */
  if (bm->count[dim + 1] / 10 > 0)
  {
    printf("\n      ");
    for (j = 0; j < bm->count[dim + 1] / 10; j++)
    {
      printf("         %1d", j + 1);
    }
  }
  printf("\n     ");
  for (j = 0; j < bm->count[dim + 1]; j++)
  {
    printf("%1d", j % 10);
  }
  printf("\n-----");
  for (j = 0; j < bm->count[dim + 1]; j++)
    printf("-");
  printf("\n");
  for (i = 0; i < bm->count[dim + 0]; i++)
  {
    if (i / 10 > 0 && i % 10 == 0)
      printf("%1d", i / 10);
    else
      printf(" ");
    printf("%1d | ", i % 10);
    coords[dim + 0] = i;
    for (j = 0; j < bm->count[dim + 1]; j++)
    {
      coords[dim + 1] = j;
      if (bitmatrix_get(bm, coords))
        printf("1");
      else
        printf(".");
    }
    printf("\n");
  }
  printf("-----");
  for (j = 0; j < bm->count[dim + 1]; j++)
    printf("-");
  if (bm->count[dim + 1] / 10 > 0)
  {
    printf("\n      ");
    for (j = 0; j < bm->count[dim + 1] / 10; j++)
    {
      printf("         %1d", j + 1);
    }
  }
  printf("\n     ");
  for (j = 0; j < bm->count[dim + 1]; j++)
    printf("%1d", j % 10);
  printf("\n");
  return;
}

/**
 * @brief Print the bit matrix
 * @note This function is only used for debugging purposes
 */
void
bitmatrix_print(const BitMatrix *bm)
{
  int i, j, k, l, coords[MAXDIMS];
  memset(&coords, 0, sizeof(coords));
  int totalcount = 1;
  for (i = 0; i < bm->ndims; i++)
    totalcount *= bm->count[i];
  int count = 0;
  for (i = 0; i < bm->count[0]; i++)
  {
    coords[0] = i;
    for (j = 0; j < bm->count[1]; j++)
    {
      coords[1] = j;
      if (bm->ndims >= 3)
      {
        for (k = 0; k < bm->count[2]; k++)
        {
          coords[2] = k;
          if (bm->ndims >= 4)
          {
            for (l = 0; l < bm->count[3]; l++)
            {
              coords[3] = l;
              if (bitmatrix_get(bm, coords))
              {
                printf("%d %d %d %d: %c\n", i, j, k, l, '1');
                count++;
              }
            }
          }
          else
          {
            if (bitmatrix_get(bm, coords))
            {
              printf("%d %d %d: %c\n", i, j, k, '1');
              count++;
            }
          }
        }
      }
      else
      {
        if (bitmatrix_get(bm, coords))
        {
          printf("%d %d: %c\n", i, j, '1');
          count++;
        }
      }
    }
  }
  printf("Total tiles: %d, Tiles set: %d\n", totalcount, count);
  return;
}
#endif /* DEBUG_BUILD */

/*****************************************************************************
 * Grid functions
 *****************************************************************************/

/**
 * @brief Return the number of tiles a grid lays along one dimension of a box
 * @details The tiles run from the one holding the lower bound of the box,
 * which starts at `binmin`, to the one holding its upper bound, which starts
 * at `binmax`. A box that does not contain its upper border meets the last of
 * them only where its upper bound IS the lower bound of that tile and the box
 * extends along the dimension: that tile then holds nothing of the box but
 * the border it leaves out, and is no part of the grid. A tile the upper bound
 * lies inside holds the box up to that bound, and is part of it. The two
 * tiles are tiles of one grid, so the quotient of their difference over the
 * size is a whole number up to the rounding of the tiles, read as the nearest
 * one, as #span_num_bins counts the bins of a span
 * @param[in] lower,upper Bounds of the box along the dimension
 * @param[in] binmin,binmax Lower bounds of the tiles holding them
 * @param[in] size Tile size
 * @param[in] border_inc True when the box contains its upper border
 */
static double
tile_dim_count(double lower, double upper, double binmin, double binmax,
  double size, bool border_inc)
{
  /* Counted in a double, which #tile_count_mult refuses past the largest
   * integer before it is read as one */
  double result = rint((binmax - binmin) / size) + 1;
  if (! border_inc && upper > lower && upper == binmax)
    result--;
  return result;
}

/**
 * @brief Create the initial state that persists across multiple calls of the
 * function
 * @param[in] temp Temporal point to split @nullable
 * @param[in] box Bounds for generating the multidimensional grid
 * @param[in] xsize,ysize,zsize Tile sizes for the spatial dimensions in the
 * units of the SRID, may be 0 for a time only grid
 * @param[in] duration Tile size for the temporal dimension as an interval,
 * `NULL` for a space only grid @nullable
 * @param[in] sorigin Spatial origin of the tiles
 * @param[in] torigin Time origin of the tiles
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box
 * @param[in] zone Time zone in which the months and days are counted @nullable
 */
STboxGridState *
stbox_tile_state_make(const Temporal *temp, const STBox *box, double xsize,
  double ysize, double zsize, const Interval *duration, POINT3DZ sorigin,
  TimestampTz torigin, bool border_inc, const text *zone)
{
  assert(box); assert(xsize > 0 || duration);
  assert(xsize <= 0 || (MEOS_FLAGS_GET_X(box->flags) && ysize > 0));
  /* A spatial grid over a box with Z divides its Z, and #grid_sizes_resolve
   * gives a zsize to a box with Z alone */
  assert(xsize <= 0 || ! MEOS_FLAGS_GET_Z(box->flags) || zsize > 0);
  assert(zsize <= 0 || MEOS_FLAGS_GET_Z(box->flags));
  /* When the interval is not NULL, the box must have T dimension */
  assert(! duration || (zone && MEOS_FLAGS_GET_T(box->flags)));
  /* palloc0 to initialize the missing dimensions to 0 */
  STboxGridState *state = palloc0(sizeof(STboxGridState));
  /* Fill in state */
  state->i = 1;
  state->ntiles = 1;
  /* Notice that the dimensions are "compacted", that is, for both XYZ and XYT
   * the last dimension Z or T are in coords[2], while for only T only
   * coords[0] is used */
  int dim = 0;
  /* Fill in space grid */
  if (xsize > 0)
  {
    state->hasx = true;
    state->spacegrid = true;
    state->xsize = xsize;
    state->ysize = ysize;
    state->box.xmin = float_get_bin(box->xmin, xsize, sorigin.x);
    state->box.xmax = float_get_bin(box->xmax, xsize, sorigin.x);
    if (! tile_count_mult(&state->ntiles, tile_dim_count(box->xmin,
          box->xmax, state->box.xmin, state->box.xmax, xsize, border_inc),
          &state->max_coords[0]))
    {
      pfree(state);
      return NULL;
    }
    state->box.ymin = float_get_bin(box->ymin, ysize, sorigin.y);
    state->box.ymax = float_get_bin(box->ymax, ysize, sorigin.y);
    if (! tile_count_mult(&state->ntiles, tile_dim_count(box->ymin,
          box->ymax, state->box.ymin, state->box.ymax, ysize, border_inc),
          &state->max_coords[1]))
    {
      pfree(state);
      return NULL;
    }
    state->box.srid = box->srid;
    state->box.flags = box->flags;
    state->x = state->box.xmin;
    state->y = state->box.ymin;
    dim = 2;
    /* If there is Z dimension */
    if (MEOS_FLAGS_GET_Z(box->flags))
    {
      state->hasz = true;
      state->zsize = zsize;
      state->box.zmin = float_get_bin(box->zmin, zsize, sorigin.z);
      state->box.zmax = float_get_bin(box->zmax, zsize, sorigin.z);
      if (! tile_count_mult(&state->ntiles, tile_dim_count(box->zmin,
            box->zmax, state->box.zmin, state->box.zmax, zsize, border_inc),
            &state->max_coords[dim]))
      {
        pfree(state);
        return NULL;
      }
      state->z = state->box.zmin;
      dim++;
    }
    /* Set X dimension */
    MEOS_FLAGS_SET_X(state->box.flags, true);
  }
  else
  {
    state->hasx = true;
    state->xsize = box->xmax - box->xmin + 1;
    state->ysize = box->ymax - box->ymin + 1;
    state->box.xmin = box->xmin;
    state->box.xmax = box->xmax;
    state->box.ymin = box->ymin;
    state->box.ymax = box->ymax;
    state->max_coords[0] = state->max_coords[1] = 0;
    state->box.srid = box->srid;
    state->box.flags = box->flags;
    state->x = state->box.xmin;
    state->y = state->box.ymin;
    dim = 2;
    /* If there is Z dimension */
    if (MEOS_FLAGS_GET_Z(box->flags))
    {
      state->box.zmin = box->zmin;
      state->box.zmax = box->zmax;
      state->max_coords[2] = 0;
    }
  }
  if (MEOS_FLAGS_GET_T(box->flags))
  {
    if (duration)
    {
      state->hast = true;
      /* The period of a box can exclude its upper bound, contrary to its
       * spatial dimensions, and has no tile starting at a bound it excludes */
      TimestampTz start, last, end;
      state->max_coords[dim] = tstzspan_time_grid(&box->period, duration,
        torigin, border_inc, zone, &state->ntiles, &state->tunits,
        &state->bounds, &start, &last, &end);
      if (state->max_coords[dim] < 0)
      {
        pfree(state);
        return NULL;
      }
      state->box.period.lower = TimestampTzGetDatum(start);
      state->box.period.upper = TimestampTzGetDatum(last);
      state->t = DatumGetTimestampTz(state->box.period.lower);
    }
    else
      MEOS_FLAGS_SET_T(state->box.flags, false);
  }
  state->temp = temp;
  return state;
}

/**
 * @brief Free the state of #stbox_tile_state_make, with its bit matrix, if any
 */
void
stbox_tile_state_free(STboxGridState *state)
{
  if (state->bm)
    pfree(state->bm);
  if (state->bounds)
    pfree(state->bounds);
  pfree(state);
  return;
}

/**
 * @brief Return the end of the current bin of time, the start of the next one
 * that #stbox_tile_state_next moves to
 * @details The time dimension follows the spatial dimensions the grid divides
 */
static TimestampTz
stbox_tile_state_upper(const STboxGridState *state)
{
  return state->bounds ? state->bounds[state->coords[state->hasz ? 3 : 2] + 1] :
    state->t + state->tunits;
}

/**
 * @brief Generate a tile from the current state of the multidimensional grid
 * @param[in] x,y,z Start coordinates of the tile to output
 * @param[in] xsize,ysize,zsize Tile sizes for the spatial dimensions in the
 * units of the SRID, may be 0 for a time only grid
 * @param[in] lower,upper Start and end timestamps of the tile to output, read
 * only for a tile with T dimension
 * @param[in] hasx True when the tile has spatial dimension
 * @param[in] hasz True when the tile has Z dimension
 * @param[in] hast True when the tile has T dimension
 * @param[in] srid SRID of the spatial dimension
 * @param[out] result Box representing the tile
 */
void
stbox_tile_state_set(double x, double y, double z, double xsize, double ysize,
  double zsize, TimestampTz lower, TimestampTz upper, bool hasx, bool hasz,
  bool hast, bool geodetic, int32_t srid, STBox *result)
{
  assert(hasx || hast);

  /* Initialize to 0 the missing dimensions */
  double xmin = 0, xmax = 0, ymin = 0, ymax = 0, zmin = 0, zmax = 0;
  Span p;
  if (hasx)
  {
    xmin = x;
    xmax = xmin + xsize;
    ymin = y;
    ymax = ymin + ysize;
    if (hasz)
    {
      zmin = z;
      zmax = zmin + zsize;
    }
  }
  if (hast)
  {
    span_set(TimestampTzGetDatum(lower), TimestampTzGetDatum(upper), true,
      false, T_TIMESTAMPTZ, T_TSTZSPAN, &p);
  }
  /* A tile of a grid laid on a geodetic value is itself geodetic, so that the
   * restriction of the value to the tile reads two values of one kind */
  stbox_set(hasx, hasz, geodetic, srid, xmin, xmax, ymin, ymax, zmin, zmax,
    hast ? &p : NULL, result);
  return;
}

/**
 * @brief Increment the current state to the next tile of the multidimensional
 * grid
 * @param[in] state State to increment
 */
void
stbox_tile_state_next(STboxGridState *state)
{
  if (! state || state->done)
    return;
  /* Move to the next tile */
  state->i++;
  /* Advance the current values for the available dimensions.
   * Notice that the dimensions are "compacted", that is, for both XYZ and XYT
   * the last dimension Z or T are in coords[2] */
  assert(state->hasx);

  /* X dimension */
  state->x += state->xsize;
  state->coords[0]++;
  if (state->coords[0] >= state->max_coords[0])
  {
    state->x = state->box.xmin;
    state->coords[0] = 0;
    state->y += state->ysize;
    state->coords[1]++;
    if (state->coords[1] >= state->max_coords[1])
    {
      if (state->hasz)
      {
        /* has Z */
        state->y = state->box.ymin;
        state->coords[1] = 0;
        state->z += state->zsize;
        state->coords[2]++;
        if (state->coords[2] >= state->max_coords[2])
        {
          if (state->hast)
          {
            /* has Z and has T */
            state->z = state->box.zmin;
            state->coords[2] = 0;
            state->t = stbox_tile_state_upper(state);
            state->coords[3]++;
            if (state->coords[3] >= state->max_coords[3])
            {
              state->done = true;
              return;
            }
          }
          else
          {
            /* has Z and does not have T */
            state->done = true;
            return;
          }
        }
      }
      else
      {
        if (state->hast)
        {
          /* does not have Z and has T */
          state->y = state->box.ymin;
          state->coords[1] = 0;
          state->t = stbox_tile_state_upper(state);
          state->coords[2]++;
          if (state->coords[2] >= state->max_coords[2])
          {
            state->done = true;
            return;
          }
        }
        else
        {
          /* does not have Z and does not have T */
          state->done = true;
          return;
        }
      }
    }
  }
  return;
}

/**
 * @brief Get the current tile of the multidimensional grid
 * @param[in] state State to increment
 * @param[out] box Current tile
 */
bool
stbox_tile_state_get(STboxGridState *state, STBox *box)
{
  if (! state || state->done)
    return false;
  /* Get the box of the current tile.
   * If there is a bit matrix for speeding up the computation, the while loop
     finds the next tile that is set in the matrix, if any */
  if (state->bm)
  {
    while (! bitmatrix_get(state->bm, state->coords))
    {
      stbox_tile_state_next(state);
      if (state->done)
        return false;
    }
  }
  TimestampTz upper = state->hast ? stbox_tile_state_upper(state) : 0;
  /* A grid laid over a box with no space dimension keeps the spatial extent
   * of the box in every tile, Z included */
  if (! state->spacegrid && ! state->temp)
    stbox_tile_state_set(state->box.xmin, state->box.ymin, state->box.zmin,
      state->box.xmax - state->box.xmin, state->box.ymax - state->box.ymin,
      state->box.zmax - state->box.zmin, state->t, upper, state->hasx,
      MEOS_FLAGS_GET_Z(state->box.flags), state->hast,
      MEOS_FLAGS_GET_GEODETIC(state->box.flags), state->box.srid, box);
  else
    stbox_tile_state_set(state->x, state->y, state->z, state->xsize,
      state->ysize, state->zsize, state->t, upper, state->hasx, state->hasz,
      state->hast, MEOS_FLAGS_GET_GEODETIC(state->box.flags), state->box.srid,
      box);
  return true;
}

/**
 * @brief Ensure that a grid size is a finite number that is not negative
 * @details The size check #ensure_bin_duration states for the time
 * dimension, stated for a spatial one, whose 0 is a size left out
 * @param[in] size Size
 * @param[in] name Name of the argument, for the message
 */
pg_nodiscard static bool
ensure_valid_grid_size(double size, const char *name)
{
  if (isfinite(size) && size >= 0)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The argument %s must be a finite number that is not negative", name);
  return false;
}

/**
 * @brief Ensure the validity of the sizes of a spatiotemporal grid
 * @details An `xsize` of 0 lays no spatial grid, and a grid needs at least one
 * dimension, so a `duration` must then be given. A `ysize` or `zsize` of 0 is
 * a size the caller leaves out, which #grid_sizes_resolve reads as `xsize`
 * @param[in] xsize,ysize,zsize Size of the spatial dimensions
 * @param[in] duration Size of the time dimension @nullable
 */
pg_nodiscard static bool
ensure_valid_grid_sizes(double xsize, double ysize, double zsize,
  const Interval *duration)
{
  if (! ensure_valid_grid_size(xsize, "xsize") ||
      ! ensure_valid_grid_size(ysize, "ysize") ||
      ! ensure_valid_grid_size(zsize, "zsize"))
    return false;
  if (xsize == 0 && ! duration)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG,
      "At least one of the arguments xsize or duration must be given");
    return false;
  }
  if (duration && ! ensure_bin_duration(duration))
    return false;
  return true;
}

/**
 * @brief Ensure that the origin of a spatial grid is a point that is not
 * empty
 * @param[in] sorigin Origin
 */
pg_nodiscard static bool
ensure_valid_grid_origin_point(const GSERIALIZED *sorigin)
{
  VALIDATE_NOT_NULL(sorigin, false);
  return ensure_not_empty(sorigin) && ensure_point_type(sorigin);
}

/**
 * @brief Ensure that the origin of a spatial grid fits the value the grid is
 * laid over
 * @details The checks #ensure_valid_stbox_geo states for a geometry laid
 * against a box, stated for the point placing a grid: the origin states the
 * SRID of the value or none, and a value with Z needs an origin with Z to
 * place the grid along it; the Z of an origin laid over a value without Z is
 * not read
 * @param[in] sorigin Origin, a point that is not empty
 * @param[in] srid SRID of the value
 * @param[in] hasz True when the value has Z
 */
pg_nodiscard static bool
ensure_valid_grid_origin(const GSERIALIZED *sorigin, int32_t srid, bool hasz)
{
  int32_t gs_srid = gserialized_get_srid(sorigin);
  if (gs_srid != SRID_UNKNOWN && ! ensure_same_srid(srid, gs_srid))
    return false;
  if (hasz && ! ensure_has_Z_geo(sorigin))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a spatiotemporal value and the grid laid over
 * it
 * @details The pair validator of a value and its grid, as
 * #ensure_valid_tspatial_geo is that of a value and a geometry
 * @param[in] temp Temporal value
 * @param[in] xsize,ysize,zsize Size of the spatial dimensions
 * @param[in] duration Size of the time dimension @nullable
 * @param[in] sorigin Origin of the spatial dimensions, read when `xsize` is
 * not 0
 */
pg_nodiscard static bool
ensure_valid_tspatial_grid(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin)
{
  VALIDATE_TSPATIAL(temp, false);
  if (! ensure_valid_grid_sizes(xsize, ysize, zsize, duration) ||
      (xsize > 0 &&
        (! ensure_valid_grid_origin_point(sorigin) ||
         /* The temporal value states its geodetic flag in the MEOS flags and
          * the origin states it in the PostGIS ones, which keep it in another
          * bit, so the two are read by the function that takes a value of
          * each kind */
         ! ensure_same_geodetic_tspatial_geo(temp, sorigin))) ||
      /* Generic 3D geometries cannot be tiled */
      (tgeo_type(temp->temptype) &&
        ! ensure_has_not_Z(temp->temptype, temp->flags)) ||
      (xsize > 0 && ! ensure_valid_grid_origin(sorigin, tspatial_srid(temp),
        MEOS_FLAGS_GET_Z(temp->flags))))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a spatiotemporal box and the grid laid over it
 * @details The pair validator of a box and its grid, as
 * #ensure_valid_stbox_geo is that of a box and a geometry
 * @param[in] box Spatiotemporal box
 * @param[in] xsize,ysize,zsize Size of the spatial dimensions
 * @param[in] duration Size of the time dimension @nullable
 * @param[in] sorigin Origin of the spatial dimensions, `NULL` for the
 * point at the origin of the coordinates @nullable
 */
pg_nodiscard static bool
ensure_valid_stbox_grid(const STBox *box, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin)
{
  VALIDATE_NOT_NULL(box, false);
  if (! ensure_valid_grid_sizes(xsize, ysize, zsize, duration) ||
      (xsize > 0 &&
        (! ensure_has_X(T_STBOX, box->flags) ||
         ! ensure_not_geodetic(box->flags) ||
         (sorigin &&
           (! ensure_valid_grid_origin_point(sorigin) ||
            (MEOS_FLAGS_GET_Z(box->flags) &&
              ! ensure_same_spatial_dimensionality_stbox_geo(box, sorigin)) ||
            ! ensure_valid_grid_origin(sorigin, box->srid, false))))) ||
      (duration && ! ensure_has_T(T_STBOX, box->flags)))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a point and the grid whose tile holding it is
 * asked for
 * @details The pair validator of a point and its grid, as
 * #ensure_valid_stbox_geo is that of a box and a geometry
 * @param[in] point Point, read when `xsize` is not 0
 * @param[in] xsize,ysize,zsize Size of the spatial dimensions
 * @param[in] duration Size of the time dimension @nullable
 * @param[in] sorigin Origin of the spatial dimensions, read when `xsize` is
 * not 0
 */
pg_nodiscard static bool
ensure_valid_geo_grid(const GSERIALIZED *point, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin)
{
  if (xsize > 0)
  {
    VALIDATE_NOT_NULL(point, false);
    if (! ensure_point_type(point))
      return false;
  }
  if (! ensure_valid_grid_sizes(xsize, ysize, zsize, duration) ||
      (xsize > 0 &&
        (! ensure_valid_grid_origin_point(sorigin) ||
         ! ensure_valid_grid_origin(sorigin, gserialized_get_srid(point),
           (bool) FLAGS_GET_Z(point->gflags)))))
    return false;
  return true;
}

/**
 * @brief Resolve the sizes of a spatial grid a caller leaves out
 * @details A `ysize` or `zsize` of 0 takes `xsize`. A grid divides the
 * dimensions of the value it is laid over, so `zsize` is read only for a
 * value with Z and is 0 otherwise, the reading #stbox_tile_state_make gives a
 * box without Z. The sizes are those #ensure_valid_grid_sizes accepts
 * @param[in] xsize Size of the X dimension, 0 for no spatial grid
 * @param[in,out] ysize,zsize Size of the Y and Z dimensions
 * @param[in] hasz True when the value has Z
 */
static void
grid_sizes_resolve(double xsize, double *ysize, double *zsize, bool hasz)
{
  assert(ysize); assert(zsize);
  assert(xsize >= 0 && *ysize >= 0 && *zsize >= 0);
  if (xsize == 0)
  {
    *ysize = *zsize = 0;
    return;
  }
  if (*ysize == 0)
    *ysize = xsize;
  *zsize = ! hasz ? 0 : (*zsize == 0 ? xsize : *zsize);
  return;
}

/**
 * @brief Read the origin of a spatial grid as the point the grid state
 * places its tiles from
 * @details An origin without Z places the Z of the grid at 0, and a missing
 * origin is the point at the origin of the coordinates. The grid reads the Z
 * of the origin only over a value with Z, as #stbox_tile_state_make reads it
 * @param[in] sorigin Origin validated by #ensure_valid_grid_origin @nullable
 * @param[out] pt Point
 */
static void
grid_origin_point(const GSERIALIZED *sorigin, POINT3DZ *pt)
{
  assert(pt);
  memset(pt, 0, sizeof(POINT3DZ));
  if (! sorigin)
    return;
  if (FLAGS_GET_Z(sorigin->gflags))
  {
    const POINT3DZ *p3d = GSERIALIZED_POINT3DZ_P(sorigin);
    pt->x = p3d->x;
    pt->y = p3d->y;
    pt->z = p3d->z;
  }
  else
  {
    const POINT2D *p2d = GSERIALIZED_POINT2D_P(sorigin);
    pt->x = p2d->x;
    pt->y = p2d->y;
  }
  return;
}

/**
 * @brief Set the state with a spatiotemporal box and a space and possibly
 * time grid for obtaining its tiles
 * @details The arguments are validated and the sizes left out resolved here,
 * once for every function laying a grid over a box, as
 * #tbox_value_time_tile_init does for a temporal box
 * @param[in] bounds Bounds
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension; a `ysize`
 * or `zsize` of 0 takes `xsize`, and `zsize` is read only for a box with Z
 * @param[in] duration Size of the time dimension as an interval, NULL when
 * @p hast is false
 * @param[in] sorigin Origin for the space dimension, NULL when @p hasx is
 * false
 * @param[in] torigin Origin for the time dimension
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] zone Time zone in which the months and days are counted, NULL when
 * @p hast is false
 * @param[in] hasx True when the grid lays the space dimension, which then
 * takes a positive `xsize`
 * @param[in] hast True when the grid lays the time dimension, which then
 * takes a duration
 * @param[out] ntiles Number of tiles
 */
STboxGridState *
stbox_space_time_tile_init(const STBox *bounds, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool border_inc, const text *zone, bool hasx, bool hast,
  int *ntiles)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(ntiles, NULL);
  *ntiles = 0;
  /* Ensure the validity of the arguments */
  if (hast)
  {
    VALIDATE_NOT_NULL(duration, NULL); VALIDATE_NOT_NULL(zone, NULL);
  }
  if ((hasx && ! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8)) ||
      ! ensure_valid_stbox_grid(bounds, xsize, ysize, zsize, duration,
        sorigin))
    return NULL;
  grid_sizes_resolve(xsize, &ysize, &zsize, MEOS_FLAGS_GET_Z(bounds->flags));
  POINT3DZ pt;
  grid_origin_point(sorigin, &pt);
  STboxGridState *result = stbox_tile_state_make(NULL, bounds, xsize, ysize,
    zsize, duration, pt, torigin, border_inc, zone);
  if (! result)
    return NULL;
  *ntiles = result->ntiles;
  return result;
}

/**
 * @brief Return the tiles of a grid laid over a spatiotemporal box
 * @details The grid lays the dimensions @p spacegrid and @p timegrid state,
 * which #stbox_space_time_tile_init validates
 * @param[in] bounds Bounds
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension; a `ysize`
 * or `zsize` of 0 takes `xsize`, and `zsize` is read only for a value with Z
 * @param[in] duration Size of the time dimension as an interval @nullable
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted @nullable
 * @param[in] spacegrid True when the grid lays the space dimension
 * @param[in] timegrid True when the grid lays the time dimension
 * @param[out] count Number of values in the output array
 */
static STBox *
stbox_space_time_tiles_intl(const STBox *bounds, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool border_inc, const text *zone, bool spacegrid,
  bool timegrid, int *count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(count, NULL);
  /* The out parameter is defined even when a later check fails */
  *count = 0;
  int ntiles;
  STboxGridState *state = stbox_space_time_tile_init(bounds, xsize, ysize,
    zsize, duration, sorigin, torigin, border_inc, zone, spacegrid,
    timegrid, &ntiles);
  if (! state)
    return NULL;
  bool hasx = MEOS_FLAGS_GET_X(state->box.flags);
  bool hasz = MEOS_FLAGS_GET_Z(state->box.flags);
  bool hast = MEOS_FLAGS_GET_T(state->box.flags);
  /* The grid states the tiles it lays over the box, and the number of them,
   * which leaves out the tiles holding only an upper border the box does not
   * contain */
  int count1 = state->ntiles;
  STBox *result = palloc0(sizeof(STBox) * count1);
  /* Stop when we've used up all the grid tiles */
  for (int i = 0; i < count1; i++)
  {
    /* A grid with no space dimension keeps the spatial extent of the box in
     * every tile, from the lower to the upper bound of each spatial
     * dimension */
    TimestampTz upper = hast ? stbox_tile_state_upper(state) : 0;
    if (state->spacegrid)
      stbox_tile_state_set(state->x, state->y, state->z, state->xsize,
        state->ysize, state->zsize, state->t, upper, hasx, hasz, hast,
        MEOS_FLAGS_GET_GEODETIC(state->box.flags), state->box.srid,
        &result[i]);
    else
      stbox_tile_state_set(state->box.xmin, state->box.ymin, state->box.zmin,
        state->box.xmax - state->box.xmin, state->box.ymax - state->box.ymin,
        state->box.zmax - state->box.zmin, state->t, upper, hasx, hasz, hast,
        MEOS_FLAGS_GET_GEODETIC(state->box.flags), state->box.srid,
        &result[i]);
    stbox_tile_state_next(state);
  }
  *count = count1;
  stbox_tile_state_free(state);
  return result;
}

/**
 * @ingroup meos_geo_tile
 * @brief Return the spatiotemporal grid of a spatiotemporal box
 * @param[in] bounds Bounds
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension, `xsize`
 * being positive; a `ysize` or `zsize` of 0 takes `xsize`, and `zsize` is
 * read only for a value with Z
 * @param[in] duration Size of the time dimension as an interval, which must
 * be positive
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted
 * @param[out] count Number of values in the output array
 * @csqlfn #Stbox_space_time_tiles()
 */
STBox *
stbox_space_time_tiles(const STBox *bounds, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool border_inc, const text *zone, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  *count = 0;
  VALIDATE_NOT_NULL(duration, NULL);
  VALIDATE_NOT_NULL(zone, NULL);
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8))
    return NULL;
  return stbox_space_time_tiles_intl(bounds, xsize, ysize, zsize, duration,
    sorigin, torigin, border_inc, zone, true, true, count);
}

/**
 * @ingroup meos_geo_tile
 * @brief Return the spatial grid of a spatiotemporal box
 * @param[in] bounds Bounds
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension; a `ysize`
 * or `zsize` of 0 takes `xsize`, and `zsize` is read only for a value with Z
 * @param[in] sorigin Origin for the space dimension
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[out] count Number of values in the output array
 * @csqlfn #Stbox_space_tiles()
 */
STBox *
stbox_space_tiles(const STBox *bounds, double xsize, double ysize, double zsize,
  const GSERIALIZED *sorigin,  bool border_inc, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8))
    return NULL;
  return stbox_space_time_tiles_intl(bounds, xsize, ysize, zsize, NULL,
    sorigin, 0, border_inc, NULL, true, false, count);
}

/**
 * @ingroup meos_geo_tile
 * @brief Return the spatiotemporal grid of a spatiotemporal box
 * @param[in] bounds Bounds
 * @param[in] duration Size of the time dimension as an interval
 * @param[in] torigin Origin for the time dimension
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted
 * @param[out] count Number of values in the output array
 * @csqlfn #Stbox_time_tiles()
 */
STBox *
stbox_time_tiles(const STBox *bounds, const Interval *duration,
  TimestampTz torigin, bool border_inc, const text *zone, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(duration, NULL);
  VALIDATE_NOT_NULL(zone, NULL);
  return stbox_space_time_tiles_intl(bounds, 0.0, 0.0, 0.0, duration, NULL,
    torigin, border_inc, zone, false, true, count);
}

/**
 * @brief Return a tile in the multidimensional grid of a spatiotemporal box
 * @param[in] point Point @nullable
 * @param[in] t Timestamp
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension
 * @param[in] duration Size of the time dimension as an interval
 * @param[in] sorigin Origin for the space dimension @nullable
 * @param[in] torigin Origin for the time dimension @nullable
 * @param[in] zone Time zone in which the months and days are counted @nullable
 * @param[in] hasx True when spliting by space
 * @param[in] hast True when spliting by time
 */
STBox *
stbox_space_time_tile(const GSERIALIZED *point, TimestampTz t, double xsize,
  double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, const text *zone, bool hasx,
  bool hast)
{
  /* The external functions validated the arguments and resolved the sizes
   * (#ensure_valid_geo_grid, #grid_sizes_resolve) */
  assert(! hasx || (point && sorigin && xsize > 0 && ysize > 0));
  assert(! hasx || ! FLAGS_GET_Z(point->gflags) ||
    (zsize > 0 && FLAGS_GET_Z(sorigin->gflags)));
  assert(! hast || (duration && zone));

  /* Initialize to 0 missing dimensions */
  double xmin = 0, ymin = 0, zmin = 0;
  bool hasz = false;
  TimestampTz lower = 0, upper = 0;
  TimeGrid grid;
  if (hast && (! time_grid_set(duration, torigin, zone, &grid) ||
      ! time_grid_bin(&grid, t, &lower, &upper)))
    return NULL;
  int32_t srid = hasx ? gserialized_get_srid(point) : SRID_UNKNOWN;
  POINT3DZ pt, ptorig;
  if (hasx)
  {
    memset(&pt, 0, sizeof(POINT3DZ));
    memset(&ptorig, 0, sizeof(POINT3DZ));
    hasz = (bool) FLAGS_GET_Z(point->gflags);
    if (hasz)
    {
      const POINT3DZ *p1 = GSERIALIZED_POINT3DZ_P(point);
      pt.x = p1->x;
      pt.y = p1->y;
      pt.z = p1->z;
      const POINT3DZ *p2 = GSERIALIZED_POINT3DZ_P(sorigin);
      ptorig.x = p2->x;
      ptorig.y = p2->y;
      ptorig.z = p2->z;
    }
    else
    {
      const POINT2D *p1 = GSERIALIZED_POINT2D_P(point);
      pt.x = p1->x;
      pt.y = p1->y;
      const POINT2D *p2 = GSERIALIZED_POINT2D_P(sorigin);
      ptorig.x = p2->x;
      ptorig.y = p2->y;
    }
    xmin = float_get_bin(pt.x, xsize, ptorig.x);
    ymin = float_get_bin(pt.y, ysize, ptorig.y);
    if (hasz)
      zmin = float_get_bin(pt.z, zsize, ptorig.z);
  }
  STBox *result = palloc0(sizeof(STBox));
  /* A time only tile is given no point, so it states planar coordinates as it
   * states no coordinate at all */
  stbox_tile_state_set(xmin, ymin, zmin, xsize, ysize, zsize, lower, upper,
    hasx, hasz, hast,
    hasx ? (bool) FLAGS_GET_GEODETIC(point->gflags) : false, srid, result);
  return result;
}

/**
 * @ingroup meos_geo_tile
 * @brief Return a tile in the spatiotemporal grid of a spatiotemporal box
 * @details A `ysize` or `zsize` of 0 takes `xsize`, and `zsize` is read only
 * for a point with Z, as #stbox_space_time_tiles reads them
 * @param[in] point Point
 * @param[in] t Timestamp
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension
 * @param[in] duration Size of the time dimension as an interval
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] zone Time zone in which the months and days are counted
 * @csqlfn #Stbox_get_space_time_tile()
 */
STBox *
stbox_get_space_time_tile(const GSERIALIZED *point, TimestampTz t,
  double xsize, double ysize, double zsize, const Interval *duration,
  const GSERIALIZED *sorigin, TimestampTz torigin, const text *zone)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(duration, NULL);
  VALIDATE_NOT_NULL(zone, NULL);
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8) ||
      ! ensure_valid_geo_grid(point, xsize, ysize, zsize, duration, sorigin))
    return NULL;
  /* An empty point lies in no tile, as #geo_to_stbox gives it no box */
  if (gserialized_is_empty(point))
    return NULL;
  grid_sizes_resolve(xsize, &ysize, &zsize, (bool) FLAGS_GET_Z(point->gflags));
  return stbox_space_time_tile(point, t, xsize, ysize, zsize, duration,
    sorigin, torigin, zone, true, true);
}

/**
 * @ingroup meos_geo_tile
 * @brief Return a tile in the spatial grid of a spatiotemporal box
 * @details A `ysize` or `zsize` of 0 takes `xsize`, and `zsize` is read only
 * for a point with Z, as #stbox_get_space_time_tile reads them
 * @param[in] point Point
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension
 * @param[in] sorigin Origin for the space dimension
 * @csqlfn #Stbox_get_space_tile()
 */
STBox *
stbox_get_space_tile(const GSERIALIZED *point, double xsize, double ysize,
  double zsize, const GSERIALIZED *sorigin)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8) ||
      ! ensure_valid_geo_grid(point, xsize, ysize, zsize, NULL, sorigin))
    return NULL;
  /* An empty point lies in no tile, as #geo_to_stbox gives it no box */
  if (gserialized_is_empty(point))
    return NULL;
  grid_sizes_resolve(xsize, &ysize, &zsize, (bool) FLAGS_GET_Z(point->gflags));
  return stbox_space_time_tile(point, 0, xsize, ysize, zsize, NULL, sorigin,
    0, NULL, true, false);
}

/**
 * @ingroup meos_geo_tile
 * @brief Return a tile in the temporal grid of a spatiotemporal box
 * @details The duration is validated as #stbox_get_space_time_tile validates
 * it
 * @param[in] t Timestamp
 * @param[in] duration Size of the time dimension as an interval
 * @param[in] torigin Origin for the time dimension
 * @param[in] zone Time zone in which the months and days are counted
 * @csqlfn #Stbox_get_time_tile()
 */
STBox *
stbox_get_time_tile(TimestampTz t, const Interval *duration,
  TimestampTz torigin, const text *zone)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(duration, NULL);
  VALIDATE_NOT_NULL(zone, NULL);
  if (! ensure_valid_geo_grid(NULL, 0, 0, 0, duration, NULL))
    return NULL;
  return stbox_space_time_tile(NULL, t, 0, 0, 0, duration, NULL, torigin,
    zone, false, true);
}

/*****************************************************************************
 * Boxes functions
 *****************************************************************************/

/**
 * @brief Return the spatiotemporal boxes of a temporal value with a spatial
 * bounding box, split with respect to a space and possibly a time grid
 * @details Every family lays its values on the grid the same way and differs
 * only in how a value is read against one tile, so the restriction is the
 * parameter: a temporal geo passes #tgeo_restrict_stbox, a temporal rigid
 * geometry the restriction that reads its body. A family whose values cover a
 * region MUST NOT pass a restriction reading a point, since the boxes would
 * then answer where the point goes instead of where the value is
 * @param[in] temp Temporal value
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension
 * @param[in] duration Size of the time dimension as an interval @nullable
 * @param[in] sorigin Origin for the space dimension @nullable
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] zone Time zone in which the months and days are counted @nullable
 * @param[in] restrfn Restriction of the value to one tile
 * @param[out] count Number of elements in the output array
 */
STBox *
tspatial_space_time_boxes(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  TileRestrictFn restrfn, int *count)
{
  assert(temp); assert(restrfn); assert(count);

  /* Initialize state */
  int ntiles;
  STboxGridState *state = tgeo_space_time_tile_init(temp, xsize, ysize,
    zsize, duration, sorigin, torigin, bitmatrix, border_inc, zone,
    &ntiles);
  if (! state)
    return NULL;

  /* We need to loop since atStbox may be NULL */
  int i = 0;
  STBox *result = palloc(sizeof(STBox) * ntiles);
  while (true)
  {
    /* Stop when we have used up all the grid tiles */
    if (state->done)
    {
      stbox_tile_state_free(state);
      break;
    }

    /* Get current tile (if any) and advance state
     * It is necessary to test if we found a tile since the previous tile
     * may be the last one set in the associated bit matrix */
    STBox box;
    bool found = stbox_tile_state_get(state, &box);
    if (! found)
    {
      stbox_tile_state_free(state);
      break;
    }
    stbox_tile_state_next(state);

    /* Restrict the value to the box and compute its bounding box */
    Temporal *atstbox = restrfn(state->temp, &box, BORDER_EXC, REST_AT);
    if (atstbox == NULL)
      continue;
    tspatial_set_stbox(atstbox, &box);
    pfree(atstbox);

    /* Copy the box to the result */
    memcpy(&result[i++], &box, sizeof(STBox));
  }
  *count = i;
  return result;
}

/**
 * @ingroup meos_internal_geo_tile
 * @brief Return the spatiotemporal boxes of a temporal geo split with
 * respect to a space grid and, when a duration is given, a time grid
 * @details The internal twin of #tgeo_space_time_boxes and #tgeo_space_boxes,
 * which test their arguments; a multi-entry index calls it with the sizes the
 * options of its class state
 * @param[in] temp Temporal geo
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension
 * @param[in] duration Size of the time dimension, NULL for a space grid alone
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] zone Time zone in which the months and days are counted @nullable
 * @param[out] count Number of elements in the output array
 */
STBox *
tgeo_space_time_boxes_intl(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  int *count)
{
  assert(temp); assert(count); assert(tgeo_type_all(temp->temptype));
  assert(xsize > 0);
  return tspatial_space_time_boxes(temp, xsize, ysize, zsize, duration,
    sorigin, torigin, bitmatrix, border_inc, zone, &tgeo_restrict_stbox,
    count);
}

/**
 * @ingroup meos_geo_bbox_split
 * @brief Return the spatiotemporal boxes of a temporal point split with
 * respect to a space and a time grid
 * @param[in] temp Temporal point
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension, `xsize`
 * being positive; a `ysize` or `zsize` of 0 takes `xsize`, and `zsize` is
 * read only for a value with Z
 * @param[in] duration Size of the time dimension as an interval, which must
 * be positive
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted
 * @param[out] count Number of elements in the output array
 * @csqlfn #Tgeo_space_time_boxes()
 */
STBox *
tgeo_space_time_boxes(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  *count = 0;
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(duration, NULL);
  VALIDATE_NOT_NULL(zone, NULL);
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8))
    return NULL;
  return tgeo_space_time_boxes_intl(temp, xsize, ysize, zsize, duration,
    sorigin, torigin, bitmatrix, border_inc, zone, count);
}

/**
 * @ingroup meos_geo_tile
 * @brief Return the spatiotemporal boxes of a temporal geo split with
 * respect to a space grid
 * @param[in] temp Temporal geo
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension; a `ysize`
 * or `zsize` of 0 takes `xsize`, and `zsize` is read only for a value with Z
 * @param[in] sorigin Origin for the space dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[out] count Number of elements in the output array
 * @csqlfn #Tgeo_space_boxes()
 */
STBox *
tgeo_space_boxes(const Temporal *temp, double xsize, double ysize,
  double zsize, const GSERIALIZED *sorigin, bool bitmatrix, bool border_inc,
  int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  *count = 0;
  VALIDATE_TGEO(temp, NULL);
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8))
    return NULL;
  return tgeo_space_time_boxes_intl(temp, xsize, ysize, zsize, NULL, sorigin,
    0, bitmatrix, border_inc, NULL, count);
}

/**
 * @ingroup meos_geo_tile
 * @brief Return the spatiotemporal boxes of a temporal geo split with
 * respect to a time grid
 * @param[in] temp Temporal geo
 * @param[in] duration Size of the time dimension as an interval, which must
 * be positive
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted
 * @param[out] count Number of elements in the output array
 * @csqlfn #Tgeo_time_boxes()
 */
STBox *
tgeo_time_boxes(const Temporal *temp, const Interval *duration,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  *count = 0;
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(duration, NULL);
  VALIDATE_NOT_NULL(zone, NULL);
  return tspatial_space_time_boxes(temp, 0.0, 0.0, 0.0, duration, NULL,
    torigin, bitmatrix, border_inc, zone, &tgeo_restrict_stbox, count);
}

/*****************************************************************************
 * Split functions
 *****************************************************************************/

/**
 * @brief Bounds of the tiles of a grid along each dimension, as the grid
 * lays its tiles
 * @details Along a spatial dimension, the lower bound of a tile is the one of
 * the tile before it plus the size, as #stbox_tile_state_next advances, and
 * its upper bound is its lower bound plus the size, as
 * #stbox_tile_state_set builds it: the upper bound of a tile is the lower
 * bound of the next one, bit for bit. The bounds of the time dimension are
 * integers, exact
 */
typedef struct
{
  int ndims;                /**< Number of dimensions of the matrix */
  int nspace;               /**< Number of spatial dimensions, 2 or 3 */
  bool hast;                /**< True when the grid has a time dimension */
  int count[MAXDIMS];       /**< Number of tiles along each dimension */
  double *bounds[3];        /**< Bounds of the spatial dimensions, count + 1 */
  TimestampTz tlower;       /**< Lower bound of the time dimension */
  int64 tunits;             /**< Size of the time dimension */
  const TimestampTz *tbounds; /**< Bounds of the bins of the calendar of the
                              state of the grid, or NULL for a fixed size */
} TileBounds;

/**
 * @brief Set the bounds of the tiles of a grid
 */
static void
tile_bounds_set(const STboxGridState *state, bool hasz, bool hast,
  TileBounds *tb)
{
  const double min[3] = {state->box.xmin, state->box.ymin, state->box.zmin};
  const double size[3] = {state->xsize, state->ysize, state->zsize};
  tb->nspace = hasz ? 3 : 2;
  tb->hast = hast;
  tb->ndims = tb->nspace + (hast ? 1 : 0);
  for (int k = 0; k < tb->ndims; k++)
    tb->count[k] = state->max_coords[k];
  for (int k = 0; k < tb->nspace; k++)
  {
    tb->bounds[k] = palloc(sizeof(double) * (tb->count[k] + 1));
    tb->bounds[k][0] = min[k];
    for (int i = 0; i < tb->count[k]; i++)
      tb->bounds[k][i + 1] = tb->bounds[k][i] + size[k];
  }
  tb->tlower = hast ? DatumGetTimestampTz(state->box.period.lower) : 0;
  tb->tunits = state->tunits;
  tb->tbounds = state->bounds;
  return;
}

/**
 * @brief Free the bounds of the tiles of a grid
 */
static void
tile_bounds_free(TileBounds *tb)
{
  for (int k = 0; k < tb->nspace; k++)
    pfree(tb->bounds[k]);
  return;
}

/**
 * @brief Return the tile of a grid holding a coordinate along a spatial
 * dimension: the last one whose lower bound is not above it, decided by
 * comparing the coordinate with the bounds the grid lays
 */
static int
tile_bounds_index(const TileBounds *tb, int k, double v)
{
  int lo = 0, hi = tb->count[k] - 1;
  while (lo < hi)
  {
    int mid = (lo + hi + 1) / 2;
    if (tb->bounds[k][mid] <= v)
      lo = mid;
    else
      hi = mid - 1;
  }
  return lo;
}

/**
 * @brief Return the tile of a grid holding a timestamp
 */
static int
tile_bounds_tindex(const TileBounds *tb, TimestampTz t)
{
  if (tb->tbounds)
  {
    int lo = 0, hi = tb->count[tb->nspace] - 1;
    while (lo < hi)
    {
      int mid = (lo + hi + 1) / 2;
      if (tb->tbounds[mid] <= t)
        lo = mid;
      else
        hi = mid - 1;
    }
    return lo;
  }
  int i = (int) ((t - tb->tlower) / tb->tunits);
  return Min(Max(i, 0), tb->count[tb->nspace] - 1);
}

/**
 * @brief Set the matrix coordinates of the tile holding a temporal point
 * instant
 */
static void
tpointinst_tile_coords(const TInstant *inst, const TileBounds *tb,
  int *coords)
{
  POINT4D p;
  datum_point4d(tinstant_value_p(inst), &p);
  const double c[3] = {p.x, p.y, p.z};
  for (int k = 0; k < tb->nspace; k++)
    coords[k] = tile_bounds_index(tb, k, c[k]);
  if (tb->hast)
    coords[tb->nspace] = tile_bounds_tindex(tb, inst->t);
  return;
}

/**
 * @brief A plane of the grid a segment reaches: the bound `bound` of the
 * spatial dimension `axis`, or the time bound `toff` microseconds after the
 * start of the segment where `axis` is the time dimension
 */
typedef struct
{
  int axis;
  double bound;
  TimestampTz toff;
} TilePlane;

/**
 * @brief Return the sign of the comparison of the parameters at which a
 * segment reaches two planes of the grid
 * @details Two spatial planes compare by #clip_plane_param_cmp. A spatial
 * plane `axis = h` and the time bound reached at `k` microseconds compare as
 * `(h - c1) / (c2 - c1)` and `k / duration`, whose difference, times
 * `(c2 - c1) * duration`, is the cross product of `(h, k) - (c1, 0)` and
 * `(c2, duration) - (c1, 0)` (#cross_product_sign) on the input
 */
static int
tile_plane_cmp(const double *c1, const double *c2, TimestampTz duration,
  int nspace, TilePlane a, TilePlane b)
{
  bool ta = (a.axis == nspace), tbt = (b.axis == nspace);
  if (ta && tbt)
    return (a.toff > b.toff) - (a.toff < b.toff);
  if (ta)
    return - tile_plane_cmp(c1, c2, duration, nspace, b, a);
  if (! tbt)
  {
    ClipPlane pa = {a.axis, a.bound}, pb = {b.axis, b.bound};
    return clip_plane_param_cmp(c1, c2, pa, pb);
  }
  int sd = (c2[a.axis] > c1[a.axis]) ? 1 : -1;
  return sd * cross_product_sign(c1[a.axis], 0.0, a.bound, (double) b.toff,
    c1[a.axis], 0.0, c2[a.axis], (double) duration);
}

/**
 * @brief Set in the bit matrix the tiles a segment of a temporal point
 * passes through
 * @details The walk starts in the tile of the first instant and crosses, one
 * after the other, the planes of the grid the segment reaches up to its end:
 * moving up along a dimension it enters the next tile at its lower bound,
 * which that tile holds; moving down it leaves its tile past the lower bound
 * of the tile, which the tile holds. Which plane comes first is decided by
 * exact signs on the input (#tile_plane_cmp); planes reached at one
 * parameter are crossed together, and every tile meeting that corner is set,
 * so the matrix holds every tile the segment touches. The restriction to
 * each tile then states what the segment does there
 * @return Number of tiles set
 */
static int
tpointsegm_set_tiles(const TInstant *inst1, const TInstant *inst2,
  const TileBounds *tb, BitMatrix *bm)
{
  POINT4D p1, p2;
  datum_point4d(tinstant_value_p(inst1), &p1);
  datum_point4d(tinstant_value_p(inst2), &p2);
  const double c1[3] = {p1.x, p1.y, p1.z}, c2[3] = {p2.x, p2.y, p2.z};
  TimestampTz duration = inst2->t - inst1->t;
  int coords[MAXDIMS], result = 0;
  tpointinst_tile_coords(inst1, tb, coords);
  bitmatrix_set_cell(bm, coords, true);
  result++;
  ClipPlane endplane = {-1, 1.0};
  while (true)
  {
    /* The next plane along each dimension the segment moves along */
    TilePlane next[MAXDIMS];
    int step[MAXDIMS], nnext = 0;
    for (int k = 0; k < tb->nspace; k++)
    {
      if (c1[k] == c2[k])
        continue;
      bool up = c2[k] > c1[k];
      int to = coords[k] + (up ? 1 : -1);
      if (to < 0 || to >= tb->count[k])
        continue;
      TilePlane pl = {k, tb->bounds[k][up ? to : coords[k]], 0};
      ClipPlane cp = {k, pl.bound};
      if (clip_plane_param_cmp(c1, c2, cp, endplane) > 0)
        continue;
      next[nnext] = pl;
      step[nnext++] = up ? 1 : -1;
    }
    if (tb->hast && coords[tb->nspace] + 1 < tb->count[tb->nspace])
    {
      int to = coords[tb->nspace] + 1;
      TimestampTz toff = (tb->tbounds ? tb->tbounds[to] :
        tb->tlower + (TimestampTz) to * tb->tunits) - inst1->t;
      if (toff <= duration)
      {
        TilePlane pl = {tb->nspace, 0.0, toff};
        next[nnext] = pl;
        step[nnext++] = 1;
      }
    }
    if (nnext == 0)
      break;
    /* The planes reached first */
    int first = 0;
    for (int j = 1; j < nnext; j++)
      if (tile_plane_cmp(c1, c2, duration, tb->nspace, next[j],
            next[first]) < 0)
        first = j;
    int tied[MAXDIMS], ntied = 0;
    for (int j = 0; j < nnext; j++)
      if (j == first || tile_plane_cmp(c1, c2, duration, tb->nspace, next[j],
            next[first]) == 0)
        tied[ntied++] = j;
    /* Every tile meeting the corner where they cross */
    for (int mask = 1; mask < (1 << ntied); mask++)
    {
      int cell[MAXDIMS];
      memcpy(cell, coords, sizeof(int) * tb->ndims);
      for (int j = 0; j < ntied; j++)
        if (mask & (1 << j))
          cell[next[tied[j]].axis] += step[tied[j]];
      bitmatrix_set_cell(bm, cell, true);
      result++;
    }
    for (int j = 0; j < ntied; j++)
      coords[next[tied[j]].axis] += step[tied[j]];
  }
  return result;
}

/**
 * @brief Set the bit corresponding to the tiles intersecting a temporal point
 * sequence with discrete interpolation or of one instant, which lies at its
 * instants
 * @param[in] seq Temporal point
 * @param[in] tb Bounds of the tiles of the grid
 * @param[out] bm Bit matrix
 */
static int
tpointseq_disc_set_tiles(const TSequence *seq, const TileBounds *tb,
  BitMatrix *bm)
{
  int coords[MAXDIMS], result = 0;
  memset(coords, 0, sizeof(coords));
  for (int i = 0; i < seq->count; i++)
  {
    tpointinst_tile_coords(TSEQUENCE_INST_N(seq, i), tb, coords);
    bitmatrix_set_cell(bm, coords, true);
    result++;
  }
  return result;
}

/**
 * @brief Set the bit corresponding to the tiles intersecting a temporal point
 * sequence with step interpolation
 * @details The value stays at the position of an instant up to the next
 * instant, so the tile of that position is set, as #tpointseq_disc_set_tiles
 * sets it, in every time bin from the one of the instant to the one of the
 * next instant, the bins #tpointsegm_set_tiles crosses for a segment
 * @param[in] seq Temporal point
 * @param[in] tb Bounds of the tiles of the grid
 * @param[out] bm Bit matrix
 */
static int
tpointseq_step_set_tiles(const TSequence *seq, const TileBounds *tb,
  BitMatrix *bm)
{
  assert(seq); assert(tb);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == STEP);
  int coords[MAXDIMS], result = 0;
  memset(coords, 0, sizeof(coords));
  for (int i = 0; i < seq->count; i++)
  {
    tpointinst_tile_coords(TSEQUENCE_INST_N(seq, i), tb, coords);
    bitmatrix_set_cell(bm, coords, true);
    result++;
    if (! tb->hast || i == seq->count - 1)
      continue;
    int last = tile_bounds_tindex(tb, TSEQUENCE_INST_N(seq, i + 1)->t);
    while (coords[tb->nspace] < last)
    {
      coords[tb->nspace]++;
      bitmatrix_set_cell(bm, coords, true);
      result++;
    }
  }
  return result;
}

/**
 * @brief Set the bit corresponding to the tiles intersecting a temporal point
 * sequence with linear interpolation
 * @param[in] seq Temporal point
 * @param[in] tb Bounds of the tiles of the grid
 * @param[out] bm Bit matrix
 */
static int
tpointseq_cont_set_tiles(const TSequence *seq, const TileBounds *tb,
  BitMatrix *bm)
{
  assert(seq); assert(tb);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);
  int result = 0;
  for (int i = 1; i < seq->count; i++)
    result += tpointsegm_set_tiles(TSEQUENCE_INST_N(seq, i - 1),
      TSEQUENCE_INST_N(seq, i), tb, bm);
  return result;
}

/**
 * @brief Set the bit corresponding to the tiles intersecting the temporal
 * point sequence
 * @details A sequence of one instant lies at its instant whatever its
 * interpolation, as a sequence of a sequence set may, and takes the tile of
 * its instant as #tpointseq_disc_set_tiles sets it
 * @param[in] seq Temporal point
 * @param[in] tb Bounds of the tiles of the grid
 * @param[out] bm Bit matrix
 */
static inline int
tpointseq_set_tiles(const TSequence *seq, const TileBounds *tb, BitMatrix *bm)
{
  if (seq->count == 1 || MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
    return tpointseq_disc_set_tiles(seq, tb, bm);
  return MEOS_FLAGS_LINEAR_INTERP(seq->flags) ?
    tpointseq_cont_set_tiles(seq, tb, bm) :
    tpointseq_step_set_tiles(seq, tb, bm);
}

/**
 * @brief Set the bit corresponding to the tiles intersecting a temporal point
 * @param[in] temp Temporal point
 * @param[in] state Grid definition
 * @param[out] bm Bit matrix
 * @return Number of tiles set
 */
int
tpoint_set_tiles(const Temporal *temp, const STboxGridState *state,
  BitMatrix *bm)
{
  /* The usage of bitmatrix is disallowed for instantaneous temporal values */
  assert(temporal_num_instants(temp) > 1);
  assert(temp->subtype == TSEQUENCE || temp->subtype == TSEQUENCESET);
  TileBounds tb;
  tile_bounds_set(state, MEOS_FLAGS_GET_Z(state->box.flags),
    state->hast, &tb);
  int result = 0;
  if (temp->subtype == TSEQUENCE)
    result = tpointseq_set_tiles((TSequence *) temp, &tb, bm);
  else
  {
    const TSequenceSet *ss = (const TSequenceSet *) temp;
    for (int i = 0; i < ss->count; i++)
      result += tpointseq_set_tiles(TSEQUENCESET_SEQ_N(ss, i), &tb, bm);
  }
  tile_bounds_free(&tb);
  return result;
}

/*****************************************************************************/

/**
 * @brief Set the state with a temporal point and a space and possibly time
 * grid for splitting or obtaining a set of spatiotemporal boxes
 * @details The arguments are validated and the sizes left out resolved here,
 * once for every function laying a grid over a temporal value, as
 * #tbox_value_time_tile_init does for a temporal box
 * @param[in] temp Temporal point
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension; a `ysize`
 * or `zsize` of 0 takes `xsize`, and `zsize` is read only for a value with Z
 * @param[in] duration Size of the time dimension as an interval
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted @nullable
 * @param[out] ntiles Number of tiles
 */
STboxGridState *
tgeo_space_time_tile_init(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  int *ntiles)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(ntiles, NULL);
  *ntiles = 0;
  /* Every value with a spatial bounding box can be laid on a spatial grid;
   * what differs between the families is which restriction reads the value,
   * which is the caller's to supply */
  if (! ensure_valid_tspatial_grid(temp, xsize, ysize, zsize, duration,
        sorigin))
    return NULL;
  grid_sizes_resolve(xsize, &ysize, &zsize, MEOS_FLAGS_GET_Z(temp->flags));

  /* Set bounding box */
  STBox bounds;
  tspatial_set_stbox(temp, &bounds);

  /* A geodetic trip is laid on the tiles of each period as the part of it in
   * that period, which the restriction to a tile cuts at the bounds of the
   * period and whose arcs from those cuts carry extremes of their own: the
   * box of the part reads them, as #tgeo_restrict_stbox reads them for the
   * part. The grid therefore holds the box of the part in every period
   * besides the box of the trip, which reads the extremes of its whole arcs
   * alone, so a part reaching past the box of the trip by the rounding of an
   * extreme lies in a tile of the grid */
  if (xsize && duration && MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      temporal_num_instants(temp) > 1)
  {
    int nbins;
    Span *bins = tstzspan_bins_zone(&bounds.period, duration, torigin, true,
      zone, &nbins);
    if (! bins)
      return NULL;
    for (int i = 0; i < nbins; i++)
    {
      Temporal *part = temporal_restrict_tstzspan(temp, &bins[i], REST_AT);
      if (! part)
        continue;
      STBox b;
      tspatial_set_stbox(part, &b);
      stbox_expand(&b, &bounds);
      pfree(part);
    }
    pfree(bins);
  }

  /* Disable the usage of bitmatrix for instantaneous temporal values, for
   * time only bins, for a value covering a region, or for a geodetic point:
   * the matrix is filled from the segments a POINT traverses in longitude and
   * latitude, which is not what such a value occupies. A geodetic point
   * travels the great circle between two positions, and that circle leaves
   * the straight line the matrix is filled from, so the matrix holds fewer
   * tiles than the trajectory enters. The bounding box of a geodetic value
   * holds the great circles it travels, so every tile the box spans is read
   * and the restriction to each tile states what the trajectory does there */
  if (! xsize || temporal_num_instants(temp) == 1 ||
      tspatial_body_type(temp->temptype) ||
      MEOS_FLAGS_GET_GEODETIC(temp->flags))
      bitmatrix = false;

  /* A time only grid reads no origin, and the point stays at 0 */
  POINT3DZ pt;
  grid_origin_point(xsize ? sorigin : NULL, &pt);
  bool hasz = xsize && MEOS_FLAGS_GET_Z(temp->flags);

  /* Disallow T dimension for generating a spatial only grid */
  if (! duration)
    MEOS_FLAGS_SET_T(bounds.flags, false);

  /* Create function state */
  STboxGridState *state = stbox_tile_state_make(temp, &bounds, xsize, ysize,
    zsize, duration, pt, torigin, border_inc, zone);
  if (! state)
    return NULL;
  /* If a bit matrix is used to speed up the process
   * Notice that bitmatrix is set to 0 above if there is not space dimension */
  if (bitmatrix)
  {
    assert(tpoint_type(temp->temptype));
    /* Create the bit matrix and set the tiles traversed by the temporal point */
    int ndims = 2 + (hasz ? 1 : 0) + (duration ? 1 : 0);
    state->bm = bitmatrix_make(state->max_coords, ndims);
    *ntiles = tpoint_set_tiles(temp, state, state->bm);
  }
  else
    *ntiles = state->ntiles;
  return state;
}

/**
 * @brief Set the state with a temporal point and a space and possibly time
 * grid for splitting it
 * @details A split states the space bin of each fragment, so it lays a
 * spatial grid, which the state of #tgeo_space_time_tile_init lays for any
 * positive `xsize`
 * @param[in] temp Temporal point
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension
 * @param[in] duration Size of the time dimension as an interval @nullable
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] zone Time zone in which the months and days are counted @nullable
 * @param[out] ntiles Number of tiles
 */
STboxGridState *
tgeo_space_time_split_init(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  int *ntiles)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ntiles, NULL);
  *ntiles = 0;
  /* Without a duration, #tgeo_space_time_tile_init requires the spatial
   * grid the split lays */
  if (duration && ! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8))
    return NULL;
  return tgeo_space_time_tile_init(temp, xsize, ysize, zsize, duration,
    sorigin, torigin, bitmatrix, border_inc, zone, ntiles);
}

/**
 * @brief Return the fragments a temporal geo split according to a space and
 * possibly a time grid
 * @param[in] temp Temporal geo
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension; a `ysize`
 * or `zsize` of 0 takes `xsize`, and `zsize` is read only for a value with Z
 * @param[in] duration Size of the time dimension as an interval @nullable
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted @nullable
 * @param[out] space_bins Array of space bins, parallel to the fragments @nullable
 * @param[out] time_bins Array of time bins, parallel to the fragments, `NULL`
 * when no duration is given @nullable
 * @param[out] count Number of elements in the output arrays
 * @return Array of fragments
 * @note The test for the validity of the arguments is done in
 * #tgeo_space_time_split_init
 */
static Temporal **
tgeo_space_time_split_intl(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  GSERIALIZED ***space_bins, TimestampTz **time_bins, int *count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(count, NULL);
  /* The out parameter is defined even when a later check fails */
  *count = 0;
  VALIDATE_TGEO(temp, NULL);

  /* Initialize state */
  int ntiles;
  STboxGridState *state = tgeo_space_time_split_init(temp, xsize, ysize,
    zsize, duration, sorigin, torigin, bitmatrix, border_inc, zone,
    &ntiles);
  if (! state)
    return NULL;

  /* The bins are built only for the arrays the caller asks for */
  GSERIALIZED **spaces = NULL;
  if (space_bins)
    spaces = palloc(sizeof(GSERIALIZED *) * ntiles);
  TimestampTz *times = NULL;
  if (duration && time_bins)
    times = palloc(sizeof(TimestampTz) * ntiles);
  Temporal **result = palloc(sizeof(Temporal *) * ntiles);
  bool hasz = MEOS_FLAGS_GET_Z(state->temp->flags);
  int i = 0;
  /* We need to loop since atStbox may be NULL */
  while (true)
  {
    /* Stop when we have used up all the grid tiles */
    if (state->done)
    {
      stbox_tile_state_free(state);
      break;
    }

    /* Get current tile (if any) and advance state
     * It is necessary to test if we found a tile since the previous tile
     * may be the last one set in the associated bit matrix */
    STBox box;
    bool found = stbox_tile_state_get(state, &box);
    if (! found)
    {
      stbox_tile_state_free(state);
      break;
    }
    stbox_tile_state_next(state);

    /* Restrict the temporal point to the box */
    Temporal *atstbox = tgeo_restrict_stbox(state->temp, &box, BORDER_EXC,
      REST_AT);
    if (atstbox == NULL)
      continue;

    /* Construct value of the result */
    if (spaces)
      spaces[i] = geopoint_make(box.xmin, box.ymin, box.zmin, hasz, false,
        box.srid);
    if (times)
      times[i] = DatumGetTimestampTz(box.period.lower);
    result[i++] = atstbox;
  }
  *count = i;
  if (space_bins)
    *space_bins = spaces;
  if (time_bins)
    *time_bins = times;
  return result;
}

/**
 * @ingroup meos_geo_tile
 * @brief Return the fragments a temporal geo split according to a space and
 * a time grid
 * @param[in] temp Temporal geo
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension, `xsize`
 * being positive; a `ysize` or `zsize` of 0 takes `xsize`, and `zsize` is
 * read only for a value with Z
 * @param[in] duration Size of the time dimension as an interval, which must
 * be positive
 * @param[in] sorigin Origin for the space dimension
 * @param[in] torigin Origin for the time dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] zone Time zone in which the months and days are counted
 * @param[out] space_bins Array of space bins, parallel to the fragments @nullable
 * @param[out] time_bins Array of time bins, parallel to the fragments @nullable
 * @param[out] count Number of elements in the output arrays
 * @return Array of fragments
 * @note This function in MEOS corresponds to the MobilityDB function
 * #Tgeo_space_time_split
 * @csqlfn #Tgeo_space_time_split()
 */
Temporal **
tgeo_space_time_split(const Temporal *temp, double xsize, double ysize,
  double zsize, const Interval *duration, const GSERIALIZED *sorigin,
  TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone,
  GSERIALIZED ***space_bins, TimestampTz **time_bins, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  *count = 0;
  VALIDATE_NOT_NULL(duration, NULL);
  VALIDATE_NOT_NULL(zone, NULL);
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8))
    return NULL;
  return tgeo_space_time_split_intl(temp, xsize, ysize, zsize, duration,
    sorigin, torigin, bitmatrix, border_inc, zone, space_bins, time_bins,
    count);
}

/**
 * @ingroup meos_geo_tile
 * @brief Return the fragments a temporal geo split according to a space and
 * possibly a time grid
 * @param[in] temp Temporal geo
 * @param[in] xsize,ysize,zsize Size of the corresponding dimension; a `ysize`
 * or `zsize` of 0 takes `xsize`, and `zsize` is read only for a value with Z
 * @param[in] sorigin Origin for the space dimension
 * @param[in] bitmatrix True when using a bitmatrix to speed up the computation
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[out] space_bins Array of space bins, parallel to the fragments @nullable
 * @param[out] count Number of elements in the output arrays
 * @return Array of fragments
 * @csqlfn #Tgeo_space_split()
 */
Temporal **
tgeo_space_split(const Temporal *temp, double xsize, double ysize,
  double zsize, const GSERIALIZED *sorigin, bool bitmatrix, bool border_inc,
  GSERIALIZED ***space_bins, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  if (! ensure_finite(xsize) || ! ensure_finite(ysize) ||
      ! ensure_finite(zsize))
    return NULL;
  if (! ensure_positive_datum(Float8GetDatum(xsize), T_FLOAT8))
    return NULL;
  return tgeo_space_time_split_intl(temp, xsize, ysize, zsize, NULL, sorigin,
    0, bitmatrix, border_inc, NULL, space_bins, NULL, count);
}

/*****************************************************************************/
