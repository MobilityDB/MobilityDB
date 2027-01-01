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
 * @brief Statistics of spatial values from which the selectivity of their
 * operators is estimated
 * @details The statistics of the values of a spatial or a spatiotemporal type
 * are the multidimensional histogram of the boxes of the values.
 */

#include "geo/tspatial_stats.h"

/* C */
#include <assert.h>
#include <float.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>
#include "temporal/span_stats.h"
#include "temporal/stats_state.h"
#include "geo/geo_funcs.h"

/* Number of the counts the histogram states before its cells */
#define ND_STATS_NCOUNTS 5
/* Largest number of cells read from bytes. The histogram states its number of
 * cells as a float4, which holds every integer up to this one */
#define ND_STATS_MAXCELLS (1 << 24)

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @brief Return the statistics of an array of boxes
 * @details The histogram is NULL when no value has a box a `float4` holds
 * @param[in] boxes,nboxes Array of boxes and its number of elements
 * @param[in] count Number of values, those without a box included
 * @param[in] nbins Number of bins of a dimension
 * @param[in] type,srid Type and SRID of the values
 * @param[in] geodetic True when the boxes are geodetic
 */
static NDStats *
nd_stats_make(const STBox *boxes, int nboxes, int count, int nbins,
  MeosType type, int32_t srid, bool geodetic)
{
  NDStats *result = palloc0(sizeof(NDStats));
  result->type = (uint8) type;
  result->srid = srid;
  result->geodetic = geodetic;
  size_t size;
  if (nboxes > 0)
    result->histogram = nd_stats_build(boxes, nboxes, 0, nbins, count, count,
      NULL, &size);
  return result;
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the statistics of an array of spatiotemporal values
 * @details The statistics are the histogram of the spatial boxes of the
 * values, in two dimensions, or in three dimensions when a value has Z. A box
 * several standard deviations away from the mean of the boxes and a box beyond
 * the largest `float4` are not in the histogram.
 * @param[in] temparr Array of spatiotemporal values of the same type and SRID,
 * all of them geodetic or none
 * @param[in] count Number of elements in the array
 * @param[in] nbins Number of bins of a dimension from which the number of
 * cells of the histogram is computed
 * @errval NULL
 */
NDStats *
tspatial_stats_make(Temporal **temparr, int count, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temparr, NULL);
  if (! ensure_not_empty_array(count) || ! ensure_positive(nbins))
    return NULL;
  for (int i = 0; i < count; i++)
  {
    VALIDATE_TSPATIAL(temparr[i], NULL);
    if (! ensure_same_temporal_type(temparr[0], temparr[i]) ||
        ! ensure_same_srid(tspatial_srid(temparr[0]),
            tspatial_srid(temparr[i])) ||
        ! ensure_same_geodetic(temparr[0]->flags, temparr[i]->flags))
      return NULL;
  }

  /* A value whose box cannot be computed raises its error and leaves the box
   * without X */
  STBox *boxes = palloc0(sizeof(STBox) * count);
  bool valid = true;
  for (int i = 0; valid && i < count; i++)
  {
    tspatial_set_stbox(temparr[i], &boxes[i]);
    valid = MEOS_FLAGS_GET_X(boxes[i].flags);
  }
  NDStats *result = ! valid ? NULL :
    nd_stats_make(boxes, count, count, nbins, temparr[0]->temptype,
      tspatial_srid(temparr[0]), MEOS_FLAGS_GET_GEODETIC(boxes[0].flags));
  pfree(boxes);
  return result;
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the statistics of an array of geometries or geographies
 * @details The statistics are the histogram of the boxes of the values, in two
 * dimensions, or in three dimensions when a value has Z. An empty geometry has
 * no box and is not in the histogram, and neither are the boxes that
 * #tspatial_stats_make leaves out.
 * @param[in] geoarr Array of geometries or of geographies of the same SRID
 * @param[in] count Number of elements in the array
 * @param[in] nbins Number of bins of a dimension from which the number of
 * cells of the histogram is computed
 * @errval NULL
 */
NDStats *
geo_stats_make(const GSERIALIZED **geoarr, int count, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(geoarr, NULL);
  if (! ensure_not_empty_array(count) || ! ensure_positive(nbins))
    return NULL;
  for (int i = 0; i < count; i++)
  {
    VALIDATE_NOT_NULL(geoarr[i], NULL);
    if (! ensure_same_geodetic_geo(geoarr[0], geoarr[i]))
      return NULL;
  }
  if (! ensure_same_srid_geoarr(geoarr, count))
    return NULL;

  STBox *boxes = palloc(sizeof(STBox) * count);
  int nboxes = 0;
  bool valid = true;
  for (int i = 0; valid && i < count; i++)
  {
    if (gserialized_is_empty(geoarr[i]))
      continue;
    /* A geometry that cannot be read raises its error */
    valid = geo_set_stbox(geoarr[i], &boxes[nboxes++]);
  }
  bool geodetic = FLAGS_GET_GEODETIC(geoarr[0]->gflags);
  NDStats *result = ! valid ? NULL :
    nd_stats_make(boxes, nboxes, count, nbins,
      geodetic ? T_GEOGRAPHY : T_GEOMETRY, gserialized_get_srid(geoarr[0]),
      geodetic);
  pfree(boxes);
  return result;
}

/**
 * @brief Return the state that takes one more spatial value, a new one when
 * there is none
 * @param[in] state Current aggregate state, may be NULL
 * @param[in] type,srid,geodetic Type, SRID, and geodetic flag of the value
 * @param[in] nbins Number of bins
 */
static StatsState *
nd_stats_state(StatsState *state, MeosType type, int32_t srid, bool geodetic,
  int nbins)
{
  if (! state)
    return ensure_positive(nbins) ?
      stats_state_make(STATS_KIND_SPATIAL, type, srid, geodetic, nbins, 0) :
      NULL;
  if (! ensure_stats_state(state, STATS_KIND_SPATIAL, type) ||
      ! ensure_same_srid(state->srid, srid))
    return NULL;
  if (state->geodetic == geodetic)
    return state;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Operation on mixed planar and geodetic coordinates");
  return NULL;
}

/**
 * @brief Return the state with one more spatial value
 * @details A box that is not finite is left out as the histogram leaves it
 * out, and the value counts as one without a box.
 * @param[in] state State
 * @param[in] box Spatial box of the value, NULL for an empty geometry
 */
static StatsState *
nd_stats_add(StatsState *state, const STBox *box)
{
  GBOX gbox;
  if (box)
    stbox_set_gbox(box, &gbox);
  if (box && gbox_is_valid(&gbox))
    *((STBox *) stats_state_add(&state)) = *box;
  else
    state->count++;
  return state;
}

/**
 * @brief Return the statistics of the spatial values of a state
 * @param[in] state State
 * @param[in] valid True when the type of the values is one of the function
 * @errval NULL
 */
static NDStats *
nd_stats_finalfn(const StatsState *state, bool valid)
{
  if (! ensure_stats_state_kind(state, STATS_KIND_SPATIAL))
    return NULL;
  if (! valid)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "Invalid type of the statistics of spatial values: %s",
      meostype_name(state->type));
    return NULL;
  }
  return nd_stats_make(STATS_STATE_BOXES(state), state->nboxes, state->count,
    state->nbins, state->type, state->srid, state->geodetic);
}

/**
 * @ingroup meos_geo_stats
 * @brief Transition function of the aggregate building the statistics of
 * spatiotemporal values
 * @param[in,out] state Current aggregate state @nullable
 * @param[in] temp Spatiotemporal value
 * @param[in] nbins Number of bins of #tspatial_stats_make, read from the first
 * value
 * @return The state holding the value too, which is another one when the
 * space of the first one is full, the first one being freed
 * @errval NULL
 * @csqlfn #Tspatial_stats_transfn()
 * @csqlaggfn #tspatialStatsTransition()
 */
StatsState *
tspatial_stats_transfn(StatsState *state, const Temporal *temp, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL);
  /* A value whose box cannot be computed raises its error and leaves the box
   * without X */
  STBox box;
  memset(&box, 0, sizeof(STBox));
  tspatial_set_stbox(temp, &box);
  if (! MEOS_FLAGS_GET_X(box.flags))
    return NULL;
  state = nd_stats_state(state, temp->temptype, tspatial_srid(temp),
    MEOS_FLAGS_GET_GEODETIC(box.flags), nbins);
  if (! state)
    return NULL;
  return nd_stats_add(state, &box);
}

/**
 * @ingroup meos_geo_stats
 * @brief Final function of the aggregate building the statistics of
 * spatiotemporal values
 * @details The statistics are those #tspatial_stats_make returns for the array
 * of the values.
 * @param[in] state Current aggregate state
 * @errval NULL
 * @csqlfn #Tspatial_stats_finalfn()
 */
NDStats *
tspatial_stats_finalfn(const StatsState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL);
  return nd_stats_finalfn(state, tspatial_type(state->type));
}

/**
 * @ingroup meos_geo_stats
 * @brief Transition function of the aggregate building the statistics of
 * geometries or geographies
 * @param[in,out] state Current aggregate state @nullable
 * @param[in] gs Geometry or geography
 * @param[in] nbins Number of bins of #geo_stats_make, read from the first value
 * @return The state holding the value too, which is another one when the
 * space of the first one is full, the first one being freed
 * @errval NULL
 * @csqlfn #Geo_stats_transfn()
 * @csqlaggfn #geoStatsTransition()
 */
StatsState *
geo_stats_transfn(StatsState *state, const GSERIALIZED *gs, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  bool empty = gserialized_is_empty(gs);
  STBox box;
  memset(&box, 0, sizeof(STBox));
  /* A geometry that cannot be read raises its error */
  if (! empty && ! geo_set_stbox(gs, &box))
    return NULL;
  bool geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  state = nd_stats_state(state, geodetic ? T_GEOGRAPHY : T_GEOMETRY,
    gserialized_get_srid(gs), geodetic, nbins);
  if (! state)
    return NULL;
  return nd_stats_add(state, empty ? NULL : &box);
}

/**
 * @ingroup meos_geo_stats
 * @brief Final function of the aggregate building the statistics of
 * geometries or geographies
 * @details The statistics are those #geo_stats_make returns for the array of
 * the values.
 * @param[in] state Current aggregate state
 * @errval NULL
 * @csqlfn #Geo_stats_finalfn()
 */
NDStats *
geo_stats_finalfn(const StatsState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL);
  return nd_stats_finalfn(state, geo_basetype(state->type));
}

/**
 * @ingroup meos_geo_stats
 * @brief Free the statistics of an array of spatiotemporal values
 * @param[in] stats Statistics @nullable @freed
 */
void
tspatial_stats_free(NDStats *stats)
{
  if (! stats)
    return;
  if (stats->histogram)
    pfree(stats->histogram);
  pfree(stats);
  return;
}

/**
 * @ingroup meos_geo_stats
 * @brief Free the statistics of an array of geometries or geographies
 * @param[in] stats Statistics @nullable @freed
 */
void
geo_stats_free(NDStats *stats)
{
  tspatial_stats_free(stats);
  return;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_geo_stats
 * @brief Return the cells of the histogram of the statistics of spatiotemporal
 * values as an array of boxes
 * @details The box of a value that meets several cells is shared among them,
 * so the value of a cell is the number of boxes in it as a sum of shares. The
 * boxes in the histogram meet the union of its cells. A dimension in which all
 * the boxes have the same single value has one cell.
 * @param[in] stats Statistics
 * @param[out] values Values of the cells
 * @param[out] count Number of elements in the output arrays, 0 when the
 * histogram has no box
 * @errval NULL
 * @csqlfn #Tspatial_stats_histogram()
 */
STBox *
tspatial_stats_histogram(const NDStats *stats, double **values, int *count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL); VALIDATE_NOT_NULL(values, NULL);
  VALIDATE_NOT_NULL(count, NULL);

  *values = NULL;
  *count = 0;
  const ND_STATS *hist = stats->histogram;
  if (! hist)
    return NULL;

  int ndims = (int) hist->ndims, ncells = 1;
  ND_IBOX all;
  memset(&all, 0, sizeof(ND_IBOX));
  int at[ND_DIMS] = {0}, stride[ND_DIMS] = {0};
  for (int d = 0; d < ndims; d++)
  {
    all.max[d] = (int) hist->size[d] - 1;
    /* The cells of a dimension without width are the same one, stride 0 */
    if (hist->extent.min[d] < hist->extent.max[d])
    {
      stride[d] = ncells;
      ncells *= (int) hist->size[d];
    }
  }
  STBox *result = palloc(sizeof(STBox) * ncells);
  *values = palloc0(sizeof(double) * ncells);
  do
  {
    int i = 0;
    double min[ND_DIMS] = {0.0}, max[ND_DIMS] = {0.0};
    for (int d = 0; d < ndims; d++)
    {
      double lower = hist->extent.min[d];
      double size = (hist->extent.max[d] - lower) / hist->size[d];
      /* The extent is rounded to float4 values, so the first and the last
       * cell reach the next float4 outside it */
      min[d] = (stride[d] == 0 || at[d] == 0) ?
        nextafterf(hist->extent.min[d], -FLT_MAX) : lower + at[d] * size;
      max[d] = (stride[d] == 0 || at[d] == all.max[d]) ?
        nextafterf(hist->extent.max[d], FLT_MAX) : lower + (at[d] + 1) * size;
      i += at[d] * stride[d];
    }
    stbox_set(true, ndims == 3, stats->geodetic, stats->srid, min[0], max[0],
      min[1], max[1], min[2], max[2], NULL, &result[i]);
    (*values)[i] += hist->value[nd_stats_value_index(hist, at)];
  } while (nd_increment(&all, ndims, at));
  *count = ncells;
  return result;
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the cells of the histogram of the statistics of geometries or
 * geographies as an array of boxes
 * @details The cells are those #tspatial_stats_histogram states.
 * @param[in] stats Statistics
 * @param[out] values Values of the cells
 * @param[out] count Number of elements in the output arrays, 0 when the
 * histogram has no box
 * @errval NULL
 * @csqlfn #Geo_stats_histogram()
 */
STBox *
geo_stats_histogram(const NDStats *stats, double **values, int *count)
{
  return tspatial_stats_histogram(stats, values, count);
}

/*****************************************************************************
 * Input and output of the bytes
 *****************************************************************************/

/**
 * @ingroup meos_geo_stats
 * @brief Return the bytes of the statistics of spatiotemporal values, read
 * back by #tspatial_stats_deserialize
 * @details The bytes are the same on every machine:
 * - the header of the statistics of every type, as #span_stats_serialize
 *   states it, whose kind is 3 and whose type is that of the values
 * - the SRID, 1 when the boxes of the values are geodetic and 0 otherwise, and
 *   the number of dimensions as `int32`, 0 when the statistics have no
 *   histogram, whose bytes end here
 * - for each dimension, the number of cells as `int32` and, as `float64`, the
 *   lower and upper bounds of the histogram, the average width of the boxes, -1
 *   when it is not known, and the fraction of the boxes that have no width
 * - the numbers of values in the table, in the sample, with a box, and in the
 *   histogram, and the sum of the cells, as `float64`
 * - the values of the cells as `float64`, the first dimension varying first
 * @param[in] stats Statistics
 * @param[out] size_out Size of the result in bytes
 * @errval NULL
 */
uint8 *
tspatial_stats_serialize(const NDStats *stats, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL); VALIDATE_NOT_NULL(size_out, NULL);

  const ND_STATS *hist = stats->histogram;
  int ndims = hist ? (int) hist->ndims : 0;
  int ncells = hist ? (int) hist->histogram_cells : 0;
  size_t size = STATS_HEADER_SIZE + 3 * MEOS_WKB_INT4_SIZE;
  if (hist)
    size += (size_t) ndims * (MEOS_WKB_INT4_SIZE + 4 * MEOS_WKB_DOUBLE_SIZE) +
      ((size_t) ncells + ND_STATS_NCOUNTS) * MEOS_WKB_DOUBLE_SIZE;
  uint8_t *result = palloc(size);
  uint8_t *pos = stats_put_header(STATS_KIND_SPATIAL, stats->type, result);
  pos = int32_to_wkb_buf(stats->srid, pos, WKB_NDR);
  pos = int32_to_wkb_buf(stats->geodetic ? 1 : 0, pos, WKB_NDR);
  pos = int32_to_wkb_buf(ndims, pos, WKB_NDR);
  if (hist)
  {
    for (int d = 0; d < ndims; d++)
    {
      pos = int32_to_wkb_buf((int) hist->size[d], pos, WKB_NDR);
      pos = double_to_wkb_buf(hist->extent.min[d], pos, WKB_NDR);
      pos = double_to_wkb_buf(hist->extent.max[d], pos, WKB_NDR);
      pos = double_to_wkb_buf(nd_stats_widths(hist)[d], pos, WKB_NDR);
      pos = double_to_wkb_buf(nd_stats_widths(hist)[ND_DIMS + d], pos,
        WKB_NDR);
    }
    const double counts[ND_STATS_NCOUNTS] = {hist->table_features,
      hist->sample_features, hist->not_null_features,
      hist->histogram_features, hist->cells_covered};
    for (int i = 0; i < ND_STATS_NCOUNTS; i++)
      pos = double_to_wkb_buf(counts[i], pos, WKB_NDR);
    for (int i = 0; i < ncells; i++)
      pos = double_to_wkb_buf(hist->value[i], pos, WKB_NDR);
  }
  assert((size_t) (pos - result) == size);
  *size_out = size;
  return result;
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the bytes of the statistics of geometries or geographies, read
 * back by #geo_stats_deserialize
 * @details The bytes are those #tspatial_stats_serialize states.
 * @param[in] stats Statistics
 * @param[out] size_out Size of the result in bytes
 * @errval NULL
 */
uint8 *
geo_stats_serialize(const NDStats *stats, size_t *size_out)
{
  return tspatial_stats_serialize(stats, size_out);
}

/**
 * @brief Read a number the histogram holds as a `float4`
 * @return False if the number is not one a `float4` holds
 */
static bool
nd_stats_get_float(meos_wkb_parse_state *reader, float4 *result)
{
  double value = double_from_wkb_state(reader);
  if (reader->error || fabs(value) > FLT_MAX)
    return false;
  *result = (float4) value;
  return (double) *result == value;
}

/**
 * @brief Read the histogram of the bytes of statistics
 * @return NULL if the bytes are not those of a histogram
 */
static ND_STATS *
nd_stats_get(meos_wkb_parse_state *reader, int ndims)
{
  ND_STATS header;
  memset(&header, 0, sizeof(ND_STATS));
  float4 widths[2 * ND_DIMS] = {0.0};
  header.ndims = (float4) ndims;
  /* The bytes that are left bound the number of cells */
  size_t maxcells = Min(wkb_bytes_left(reader) / MEOS_WKB_DOUBLE_SIZE,
    (size_t) ND_STATS_MAXCELLS);
  size_t ncells = 1;
  for (int d = 0; d < ndims; d++)
  {
    int32_t size = int32_from_wkb_state(reader);
    if (reader->error || size < 1 || (size_t) size > maxcells / ncells ||
        ! nd_stats_get_float(reader, &header.extent.min[d]) ||
        ! nd_stats_get_float(reader, &header.extent.max[d]) ||
        header.extent.min[d] > header.extent.max[d] ||
        ! nd_stats_get_float(reader, &widths[d]) ||
        (widths[d] < 0.0 && widths[d] != -1.0) ||
        ! nd_stats_get_float(reader, &widths[ND_DIMS + d]) ||
        widths[ND_DIMS + d] < 0.0 || widths[ND_DIMS + d] > 1.0)
      return NULL;
    header.size[d] = (float4) size;
    ncells *= (size_t) size;
  }
  float4 *counts[ND_STATS_NCOUNTS] = {&header.table_features,
    &header.sample_features, &header.not_null_features,
    &header.histogram_features, &header.cells_covered};
  for (int i = 0; i < ND_STATS_NCOUNTS; i++)
    if (! nd_stats_get_float(reader, counts[i]) || *counts[i] < 0.0)
      return NULL;
  /* The histogram counts at least one of the values that have a box */
  if (header.histogram_features < 1.0 ||
      header.histogram_features > header.not_null_features ||
      header.not_null_features > header.sample_features)
    return NULL;
  if (ncells > wkb_bytes_left(reader) / MEOS_WKB_DOUBLE_SIZE)
    return NULL;
  header.histogram_cells = (float4) ncells;
  ND_STATS *result = palloc0(ND_STATS_SIZE(ncells));
  *result = header;
  memcpy(nd_stats_widths(result), widths, sizeof(widths));
  for (size_t i = 0; i < ncells; i++)
    if (! nd_stats_get_float(reader, &result->value[i]) ||
        result->value[i] < 0.0)
    {
      pfree(result);
      return NULL;
    }
  return result;
}

/**
 * @brief Return the statistics read from their bytes
 * @param[in] bytes,size Bytes and their size
 * @param[in] temporal True for the statistics of spatiotemporal values
 */
static NDStats *
nd_stats_deserialize(const uint8 *bytes, size_t size, bool temporal)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bytes, NULL);
  meos_wkb_parse_state reader;
  MeosType type = stats_get_header(bytes, size, STATS_KIND_SPATIAL, &reader);
  if (type == T_UNKNOWN)
    return NULL;
  if (temporal ? ! tspatial_type(type) : ! geo_basetype(type))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid type of the statistics of spatial values: %s",
      meostype_name(type));
    return NULL;
  }

  int32_t srid = int32_from_wkb_state(&reader);
  int32_t geodetic = reader.error ? 0 : int32_from_wkb_state(&reader);
  int32_t ndims = reader.error ? 0 : int32_from_wkb_state(&reader);
  ND_STATS *hist = NULL;
  bool valid = ! reader.error && (geodetic == 0 || geodetic == 1) &&
    (temporal || geodetic == (type == T_GEOGRAPHY)) &&
    (ndims == 0 || ndims == 2 || ndims == 3);
  if (valid && ndims)
  {
    hist = nd_stats_get(&reader, ndims);
    valid = hist != NULL;
  }
  if (! valid || wkb_bytes_left(&reader) > 0)
  {
    if (hist)
      pfree(hist);
    /* The functions reading the WKB raise their own error */
    if (! reader.error)
      meos_error(ERROR, MEOS_ERR_WKB_INPUT,
        "Invalid bytes of the statistics of spatial values");
    return NULL;
  }

  NDStats *result = palloc0(sizeof(NDStats));
  result->type = (uint8) type;
  result->srid = srid;
  result->geodetic = (geodetic == 1);
  result->histogram = hist;
  return result;
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the statistics of spatiotemporal values written by
 * #tspatial_stats_serialize
 * @param[in] bytes Bytes
 * @param[in] size Size of the bytes
 * @errval NULL
 */
NDStats *
tspatial_stats_deserialize(const uint8 *bytes, size_t size)
{
  return nd_stats_deserialize(bytes, size, true);
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the statistics of geometries or geographies written by
 * #geo_stats_serialize
 * @param[in] bytes Bytes
 * @param[in] size Size of the bytes
 * @errval NULL
 */
NDStats *
geo_stats_deserialize(const uint8 *bytes, size_t size)
{
  return nd_stats_deserialize(bytes, size, false);
}

/*****************************************************************************/
