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
 * @brief Selectivity of the operators of spatial values, estimated from the
 * multidimensional histogram of their boxes. The estimate of the operator
 * `&&` is the one of the PostGIS file `gserialized_estimate.c`
 */

#include "geo/nd_stats.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/span_stats.h"

/* Dimensions of the boxes */
#define X_DIM  0
#define Y_DIM  1
#define Z_DIM  2

/* Default estimate of a join */
#define DEFAULT_ND_JOINSEL 0.001
/* Estimates for an operator without a proportion function and for a false answer
 * of #nd_box_overlap */
#define FALLBACK_ND_SEL 0.2
#define FALLBACK_ND_JOINSEL 0.3

/**
 * @brief Return an estimate moved into [0,1], where rounding may take it out
 */
static inline double
clamp_probability(double selec)
{
  return selec < 0.0 ? 0.0 : (selec > 1.0 ? 1.0 : selec);
}

/*****************************************************************************
 * Boolean functions for the operators
 * PostGIS provides nd_box_intersects, which is copied in nd_stats.c
 *****************************************************************************/

/**
 * @brief Return true if a contains b, false otherwise
 */
static int
nd_box_contains(const ND_BOX *a, const ND_BOX *b, int ndims)
{
  int d;
  for (d = 0; d < ndims; d++)
  {
    if (! ((a->min[d] < b->min[d]) && (a->max[d] > b->max[d])))
      return false;
  }
  return true;
}

/**
 * @brief Return true if a is strictly to the left of b, false otherwise
 */
static bool
nd_box_left(const ND_BOX *a, const ND_BOX *b)
{
  return (a->max[X_DIM] < b->min[X_DIM]);
}

/**
 * @brief Return true if a does not extend to right of b, false otherwise
 */
static bool
nd_box_overleft(const ND_BOX *a, const ND_BOX *b)
{
  return (a->max[X_DIM] <= b->max[X_DIM]);
}

/**
 * @brief Return true if a is strictly to the right of b, false otherwise
 */
static bool
nd_box_right(const ND_BOX *a, const ND_BOX *b)
{
  return (a->min[X_DIM] > b->max[X_DIM]);
}

/**
 * @brief Return true if a does not extend to left of b, false otherwise
 */
static bool
nd_box_overright(const ND_BOX *a, const ND_BOX *b)
{
  return (a->min[X_DIM] >= b->min[X_DIM]);
}

/**
 * @brief Return true if a is strictly below of b, false otherwise
 */
static bool
nd_box_below(const ND_BOX *a, const ND_BOX *b)
{
  return (a->max[Y_DIM] < b->min[Y_DIM]);
}

/**
 * @brief Return true if a does not extend above of b, false otherwise
 */
static bool
nd_box_overbelow(const ND_BOX *a, const ND_BOX *b)
{
  return (a->max[Y_DIM] <= b->max[Y_DIM]);
}

/**
 * @brief Return true if a is strictly above b, false otherwise
 */
static bool
nd_box_above(const ND_BOX *a, const ND_BOX *b)
{
  return (a->min[Y_DIM] > b->max[Y_DIM]);
}

/**
 * @brief Return true if a does not extend below b, false otherwise
 */
static bool
nd_box_overabove(const ND_BOX *a, const ND_BOX *b)
{
  return (a->min[Y_DIM] >= b->min[Y_DIM]);
}

/**
 * @brief Return true if a is strictly in front of b, false otherwise
 */
static bool
nd_box_front(const ND_BOX *a, const ND_BOX *b)
{
  return (a->max[Z_DIM] < b->min[Z_DIM]);
}

/**
 * @brief Return true if a does not extend to the back of b, false otherwise
 */
static bool
nd_box_overfront(const ND_BOX *a, const ND_BOX *b)
{
  return (a->max[Z_DIM] <= b->max[Z_DIM]);
}

/**
 * @brief Return true if a strictly at the back of b, false otherwise
 */
static bool
nd_box_back(const ND_BOX *a, const ND_BOX *b)
{
  return (a->min[Z_DIM] > b->max[Z_DIM]);
}

/**
 * @brief Return true if a does not extend to the front of b, false otherwise
 */
static bool
nd_box_overback(const ND_BOX *a, const ND_BOX *b)
{
  return (a->min[Z_DIM] >= b->min[Z_DIM]);
}

/*****************************************************************************
 * Proportion functions for the operators
 * Function nd_box_ratio_overlaps is defined in nd_stats.c and is copied from
 * PostGIS function nd_box_ratio
 *****************************************************************************/

/**
 * @brief Return the proportion of b2 that is to the left of b1
 */
static double
nd_box_ratio_left(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_overright(b2, b1))
    return 0.0;
  else if (nd_box_left(b2, b1))
    return 1.0;

  /* b2 is partially to the left of b1 */
  delta = b1->min[X_DIM] - b2->min[X_DIM];
  width = b2->max[X_DIM] - b2->min[X_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is overleft of b1
 */
static double
nd_box_ratio_overleft(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_right(b2, b1))
    return 0.0;
  else if (nd_box_overleft(b2, b1))
    return 1.0;

  /* b2 is partially to the right of b1, the rest satisfies the operator */
  delta = b1->max[X_DIM] - b2->min[X_DIM];
  width = b2->max[X_DIM] - b2->min[X_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is to the right of b1
 */
static double
nd_box_ratio_right(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_overleft(b2, b1))
    return 0.0;
  else if (nd_box_right(b2, b1))
    return 1.0;

  /* b2 is partially to the right of b1 */
  delta = b2->max[X_DIM] - b1->max[X_DIM];
  width = b2->max[X_DIM] - b2->min[X_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is overright of b1
 */
static double
nd_box_ratio_overright(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_left(b2, b1))
    return 0.0;
  else if (nd_box_overright(b2, b1))
    return 1.0;

  /* b2 is partially to the left of b1, the rest satisfies the operator */
  delta = b2->max[X_DIM] - b1->min[X_DIM];
  width = b2->max[X_DIM] - b2->min[X_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is below b1
 */
static double
nd_box_ratio_below(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_overabove(b2, b1))
    return 0.0;
  else if (nd_box_below(b2, b1))
    return 1.0;

  /* b2 is partially to the below of b1 */
  delta = b1->min[Y_DIM] - b2->min[Y_DIM];
  width = b2->max[Y_DIM] - b2->min[Y_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is overbelow of b1
 */
static double
nd_box_ratio_overbelow(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_above(b2, b1))
    return 0.0;
  else if (nd_box_overbelow(b2, b1))
    return 1.0;

  /* b2 is partially to the above of b1, the rest satisfies the operator */
  delta = b1->max[Y_DIM] - b2->min[Y_DIM];
  width = b2->max[Y_DIM] - b2->min[Y_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is above b1
 */
static double
nd_box_ratio_above(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_overbelow(b2, b1))
    return 0.0;
  else if (nd_box_above(b2, b1))
    return 1.0;

  /* b2 is partially to the above of b1 */
  delta = b2->max[Y_DIM] - b1->max[Y_DIM];
  width = b2->max[Y_DIM] - b2->min[Y_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is overabove of b1
 */
static double
nd_box_ratio_overabove(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_below(b2, b1))
    return 0.0;
  else if (nd_box_overabove(b2, b1))
    return 1.0;

  /* b2 is partially to the below of b1, the rest satisfies the operator */
  delta = b2->max[Y_DIM] - b1->min[Y_DIM];
  width = b2->max[Y_DIM] - b2->min[Y_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is in front of b1
 */
static double
nd_box_ratio_front(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_overback(b2, b1))
    return 0.0;
  else if (nd_box_front(b2, b1))
    return 1.0;

  /* b2 is partially to the front of b1 */
  delta = b1->min[Z_DIM] - b2->min[Z_DIM];
  width = b2->max[Z_DIM] - b2->min[Z_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is overfront of b1
 */
static double
nd_box_ratio_overfront(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_back(b2, b1))
    return 0.0;
  else if (nd_box_overfront(b2, b1))
    return 1.0;

  /* b2 is partially to the back of b1, the rest satisfies the operator */
  delta = b1->max[Z_DIM] - b2->min[Z_DIM];
  width = b2->max[Z_DIM] - b2->min[Z_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is at the back of b1
 */
static double
nd_box_ratio_back(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_overfront(b2, b1))
    return 0.0;
  else if (nd_box_back(b2, b1))
    return 1.0;

  /* b2 is partially to the back of b1 */
  delta = b2->max[Z_DIM] - b1->max[Z_DIM];
  width = b2->max[Z_DIM] - b2->min[Z_DIM];
  return delta / width;
}

/**
 * @brief Return the proportion of b2 that is overback of b1
 */
static double
nd_box_ratio_overback(const ND_BOX *b1, const ND_BOX *b2)
{
  double delta, width;

  if (nd_box_front(b2, b1))
    return 0.0;
  else if (nd_box_overback(b2, b1))
    return 1.0;

  /* b2 is partially to the front of b1, the rest satisfies the operator */
  delta = b2->max[Z_DIM] - b1->min[Z_DIM];
  width = b2->max[Z_DIM] - b2->min[Z_DIM];
  return delta / width;
}

/**
 * @brief Dispatch function for the position operators
 */
static double
nd_box_ratio_position(const ND_BOX *b1, const ND_BOX *b2, MeosOper oper)
{
  if (oper == LEFT_OP)
    return nd_box_ratio_left(b1, b2);
  else if (oper == OVERLEFT_OP)
    return nd_box_ratio_overleft(b1, b2);
  else if (oper == RIGHT_OP)
    return nd_box_ratio_right(b1, b2);
  else if (oper == OVERRIGHT_OP)
    return nd_box_ratio_overright(b1, b2);
  else if (oper == BELOW_OP)
    return nd_box_ratio_below(b1, b2);
  else if (oper == OVERBELOW_OP)
    return nd_box_ratio_overbelow(b1, b2);
  else if (oper == ABOVE_OP)
    return nd_box_ratio_above(b1, b2);
  else if (oper == OVERABOVE_OP)
    return nd_box_ratio_overabove(b1, b2);
  else if (oper == FRONT_OP)
    return nd_box_ratio_front(b1, b2);
  else if (oper == OVERFRONT_OP)
    return nd_box_ratio_overfront(b1, b2);
  else if (oper == BACK_OP)
    return nd_box_ratio_back(b1, b2);
  else if (oper == OVERBACK_OP)
    return nd_box_ratio_overback(b1, b2);
  return FALLBACK_ND_SEL; /* make compiler quiet */
}

/*****************************************************************************
 * Restriction selectivity
 *****************************************************************************/

/**
 * @brief Initialize the ND_BOX in the last argument with a spatiotemporal box
 * @details The box has the X dimension, which the calling function ensures. Its
 * Z dimension is read when the box has Z or is geodetic, and is 0 otherwise.
 */
static void
nd_box_from_stbox(const STBox *box, ND_BOX *nd_box)
{
  int d = 0;

  nd_box_init(nd_box);
  nd_box->min[d] = (float4) box->xmin;
  nd_box->max[d] = (float4) box->xmax;
  d++;
  nd_box->min[d] = (float4) box->ymin;
  nd_box->max[d] = (float4) box->ymax;
  d++;
  if (MEOS_FLAGS_GET_GEODETIC(box->flags) ||
    MEOS_FLAGS_GET_Z(box->flags))
  {
    nd_box->min[d] = (float4) box->zmin;
    nd_box->max[d] = (float4) box->zmax;
  }
  return;
}

/**
 * @brief Return an estimate of the selectivity of a spatiotemporal search box
 * by looking at data in the ND_STATS structure
 * @details The selectivity is a float in [0,1] that estimates the proportion
 * of the rows in the table that will be returned as a result of the search
 * box. To get our estimate, we need sum up the values * the proportion of each
 * cell in the histogram that satisfies the operator wrt the search box,
 * then divide by the number of features that generated the histogram.
 * @note This function generalizes PostGIS function estimate_selectivity in
 * file gserialized_estimate.c
 */
double
nd_stats_sel(const ND_STATS *nd_stats, const STBox *box, MeosOper oper)
{
  int d; /* counter */
  ND_BOX nd_box;
  ND_IBOX nd_ibox, search_ibox;
  int at[ND_DIMS];
  double cell_size[ND_DIMS];
  double min[ND_DIMS];
  double max[ND_DIMS];
  double total_count = 0.0;
  int ndims;
  /*
   * The statistics currently collected by PostGIS does not allow us to
   * differentiate between the bounding box operators for computing the
   * selectivity.
   */
  bool bboxop = (oper == OVERLAPS_OP || oper == CONTAINS_OP ||
    oper == CONTAINED_OP || oper == SAME_OP);

  /* Calculate the number of common coordinate dimensions  on the histogram */
  ndims = (int) Min(nd_stats->ndims, MEOS_FLAGS_GET_Z(box->flags) ? 3 : 2);

  /* Initialize nd_box. */
  nd_box_from_stbox(box, &nd_box);

  /* Full histogram extent oper box is false? */
  if (bboxop)
  {
     if(! nd_box_intersects(&(nd_stats->extent), &nd_box, ndims))
      return 0.0;
  }
  else
  {
    if ((oper == LEFT_OP && nd_box_overright(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERLEFT_OP && nd_box_right(&(nd_stats->extent), &nd_box)) ||
      (oper == RIGHT_OP && nd_box_overleft(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERRIGHT_OP && nd_box_left(&(nd_stats->extent), &nd_box)) ||

      (oper == BELOW_OP && nd_box_overabove(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERBELOW_OP && nd_box_above(&(nd_stats->extent), &nd_box)) ||
      (oper == ABOVE_OP && nd_box_overbelow(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERABOVE_OP && nd_box_below(&(nd_stats->extent), &nd_box)) ||

      (oper == FRONT_OP && nd_box_overback(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERFRONT_OP && nd_box_back(&(nd_stats->extent), &nd_box)) ||
      (oper == BACK_OP && nd_box_overfront(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERBACK_OP && nd_box_front(&(nd_stats->extent), &nd_box)))
      return 0.0;
  }

  /* Full histogram extent oper box is true? */
  if (bboxop)
  {
     if(nd_box_contains(&nd_box, &(nd_stats->extent), ndims))
      return 1.0;
  }
  else
  {
    if ((oper == LEFT_OP && nd_box_left(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERLEFT_OP && nd_box_overleft(&(nd_stats->extent), &nd_box)) ||
      (oper == RIGHT_OP && nd_box_right(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERRIGHT_OP && nd_box_overright(&(nd_stats->extent), &nd_box)) ||

      (oper == BELOW_OP && nd_box_below(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERBELOW_OP && nd_box_overbelow(&(nd_stats->extent), &nd_box)) ||
      (oper == ABOVE_OP && nd_box_above(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERABOVE_OP && nd_box_overabove(&(nd_stats->extent), &nd_box)) ||

      (oper == FRONT_OP && nd_box_front(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERFRONT_OP && nd_box_overfront(&(nd_stats->extent), &nd_box)) ||
      (oper == BACK_OP && nd_box_back(&(nd_stats->extent), &nd_box)) ||
      (oper == OVERBACK_OP && nd_box_overback(&(nd_stats->extent), &nd_box)))
      return 1.0;
  }

  /* Calculate the overlap of the box on the histogram */
  if (! nd_box_overlap(nd_stats, &nd_box, &nd_ibox))
  {
    return FALLBACK_ND_SEL;
  }

  /* Work out some measurements of the histogram */
  for (d = 0; d < ndims; d++)
  {
    /* Cell size in each dim */
    min[d] = nd_stats->extent.min[d];
    max[d] = nd_stats->extent.max[d];
    cell_size[d] = (max[d] - min[d]) / nd_stats->size[d];
  }

  /* Determine the cells to traverse */
  memset(&search_ibox, 0, sizeof(ND_IBOX));
  if (bboxop)
  {
    /* Traverse only the cells that overlap the box */
    for (d = 0; d < ndims; d++)
    {
      search_ibox.min[d] = nd_ibox.min[d];
      search_ibox.max[d] = nd_ibox.max[d];
    }
    /* and all the cells of a dimension the box does not have */
    for (d = ndims; d < nd_stats->ndims; d++)
      search_ibox.max[d] = (int) (nd_stats->size[d] - 1);
  }
  else
  {
    /* Initialize to traverse all the cells */
    for (d = 0; d < nd_stats->ndims; d++)
    {
      search_ibox.min[d] = 0;
      search_ibox.max[d] = (int) (nd_stats->size[d] - 1);
      /* Initialize the counter */
      at[d] = search_ibox.min[d];
    }
    /* Restrict the cells according to the position operator */
    if (oper == LEFT_OP)
      search_ibox.max[X_DIM] = nd_ibox.min[X_DIM];
    else if (oper == OVERLEFT_OP)
      search_ibox.max[X_DIM] = nd_ibox.max[X_DIM];
    else if (oper == RIGHT_OP)
      search_ibox.min[X_DIM] = nd_ibox.max[X_DIM];
    else if (oper == OVERRIGHT_OP)
      search_ibox.min[X_DIM] = nd_ibox.min[X_DIM];
    else if (oper == BELOW_OP)
      search_ibox.max[Y_DIM] = nd_ibox.min[Y_DIM];
    else if (oper == OVERBELOW_OP)
      search_ibox.max[Y_DIM] = nd_ibox.max[Y_DIM];
    else if (oper == ABOVE_OP)
      search_ibox.min[Y_DIM] = nd_ibox.max[Y_DIM];
    else if (oper == OVERABOVE_OP)
      search_ibox.min[Y_DIM] = nd_ibox.min[Y_DIM];
    else if (oper == FRONT_OP)
      search_ibox.max[Z_DIM] = nd_ibox.min[Z_DIM];
    else if (oper == OVERFRONT_OP)
      search_ibox.max[Z_DIM] = nd_ibox.max[Z_DIM];
    else if (oper == BACK_OP)
      search_ibox.min[Z_DIM] = nd_ibox.max[Z_DIM];
    else if (oper == OVERBACK_OP)
      search_ibox.min[Z_DIM] = nd_ibox.min[Z_DIM];
  }

  /* Initialize the counter */
  memset(at, 0, sizeof(int) * ND_DIMS);
  for (d = 0; d < nd_stats->ndims; d++)
    at[d] = search_ibox.min[d];

  /* Move through all the overlap values and sum them */
  do
  {
    float cell_count, ratio;
    ND_BOX nd_cell;
    memset(&nd_cell, 0, sizeof(ND_BOX));

    /* We have to pro-rate partially overlapped cells. */
    for (d = 0; d < ndims; d++)
    {
      nd_cell.min[d] = (float4) (min[d] + (at[d]+0) * cell_size[d]);
      nd_cell.max[d] = (float4) (min[d] + (at[d]+1) * cell_size[d]);
    }

    if (bboxop)
      ratio = (float4) (nd_box_ratio_overlaps(&nd_box, &nd_cell, ndims));
    else
      ratio = (float4) (nd_box_ratio_position(&nd_box, &nd_cell, oper));
    cell_count = nd_stats->value[nd_stats_value_index(nd_stats, at)];

    /* Add the pro-rated count for this cell to the overall total */
    total_count += (double) cell_count * ratio;
  }
  while (nd_increment(&search_ibox, (int) nd_stats->ndims, at));

  /* Scale by the number of features in our histogram to get the proportion */
  return clamp_probability(total_count / nd_stats->histogram_features);
}

/*****************************************************************************
 * Join selectivity
 *****************************************************************************/

/**
 * @brief Return the dimension a position operator compares, -1 for the other
 * operators
 */
int
position_oper_dim(MeosOper oper)
{
  switch (oper)
  {
    case LEFT_OP:
    case OVERLEFT_OP:
    case RIGHT_OP:
    case OVERRIGHT_OP:
      return X_DIM;
    case BELOW_OP:
    case OVERBELOW_OP:
    case ABOVE_OP:
    case OVERABOVE_OP:
      return Y_DIM;
    case FRONT_OP:
    case OVERFRONT_OP:
    case BACK_OP:
    case OVERBACK_OP:
      return Z_DIM;
    default:
      return -1;
  }
}

/**
 * @brief Return an array with the sum of the cells of a histogram at each
 * position along a dimension
 * @param[in] stats Histogram
 * @param[in] dim Dimension
 * @param[out] size Number of elements in the output array
 */
static double *
nd_stats_dim_counts(const ND_STATS *stats, int dim, int *size)
{
  int ncells = (int) roundf(stats->histogram_cells);
  int stride = 1;
  for (int d = 0; d < dim; d++)
    stride *= (int) roundf(stats->size[d]);
  *size = (int) roundf(stats->size[dim]);
  double *result = palloc0(sizeof(double) * *size);
  for (int i = 0; i < ncells; i++)
    result[(i / stride) % *size] += stats->value[i];
  return result;
}

/**
 * @brief Return the probability that a value of a range is less than one of
 * another range, both uniformly distributed
 */
static double
range_prob_before(double min1, double max1, double min2, double max2)
{
  double width1 = max1 - min1, width2 = max2 - min2;
  if (max1 < min2)
    return 1.0;
  if (min1 >= max2)
    return 0.0;
  /* A range without width is a single value */
  if (width1 <= 0.0)
    return Min((max2 - min1) / width2, 1.0);
  if (width2 <= 0.0)
    return Min((min2 - min1) / width1, 1.0);
  /* Integrate over the second range the part of the first one before it */
  double from = Max(min1, min2), to = Min(max1, max2);
  double result = 0.0;
  if (to > from)
    result = (to - from) * ((from + to) / 2 - min1) / width1;
  if (max2 > max1)
    result += max2 - Max(max1, min2);
  return result / width2;
}

/**
 * @brief Given two statistics histograms, what is the selectivity
 * of a join driven by a position operator?
 * @details The operator compares a single dimension. The cells of each
 * histogram are thus summed along it, and the products of the sums are added
 * up, each weighted by the probability that the position in the first
 * histogram satisfies the operator with respect to the one in the second.
 */
static double
nd_stats_joinsel_position(const ND_STATS *s1, const ND_STATS *s2, MeosOper oper)
{
  int dim = position_oper_dim(oper);
  assert(dim >= 0);
  /* The default estimate of a position operator when a column lacks the
   * dimension */
  if (dim >= (int) roundf(s1->ndims) || dim >= (int) roundf(s2->ndims))
    return DEFAULT_INEQ_SEL;

  /* Not to extend after a value is not to have it before, and conversely */
  bool after = (oper == RIGHT_OP || oper == ABOVE_OP || oper == BACK_OP ||
    oper == OVERLEFT_OP || oper == OVERBELOW_OP || oper == OVERFRONT_OP);
  bool over = (oper == OVERLEFT_OP || oper == OVERBELOW_OP ||
    oper == OVERFRONT_OP || oper == OVERRIGHT_OP || oper == OVERABOVE_OP ||
    oper == OVERBACK_OP);

  int size1, size2;
  double *counts1 = nd_stats_dim_counts(s1, dim, &size1);
  double *counts2 = nd_stats_dim_counts(s2, dim, &size2);
  double min1 = s1->extent.min[dim], min2 = s2->extent.min[dim];
  double cellsize1 = (s1->extent.max[dim] - min1) / size1;
  double cellsize2 = (s2->extent.max[dim] - min2) / size2;
  double val = 0.0;
  for (int i = 0; i < size1; i++)
  {
    double from1 = min1 + i * cellsize1, to1 = min1 + (i + 1) * cellsize1;
    for (int j = 0; j < size2; j++)
    {
      double from2 = min2 + j * cellsize2, to2 = min2 + (j + 1) * cellsize2;
      double prob = after ? range_prob_before(from2, to2, from1, to1) :
        range_prob_before(from1, to1, from2, to2);
      val += counts1[i] * counts2[j] * (over ? 1.0 - prob : prob);
    }
  }
  pfree(counts1); pfree(counts2);

  double result = val /
    ((double) s1->histogram_features * s2->histogram_features);
  return isfinite(result) ? clamp_probability(result) : DEFAULT_INEQ_SEL;
}

/**
 * @brief Return the size of the cells of a histogram along a dimension, 0 when
 * all the boxes have the same single value in it
 */
static double
nd_stats_cell_size(const ND_STATS *stats, int d)
{
  return ((double) stats->extent.max[d] - stats->extent.min[d]) /
    roundf(stats->size[d]);
}

/**
 * @brief Return true if the average widths of the boxes of two histograms tell
 * how many of them meet, that is, if they are known and some boxes have a width
 * in a dimension that both histograms have
 */
static bool
nd_stats_have_widths(const ND_STATS *s1, const ND_STATS *s2, int ndims)
{
  const float4 *widths1 = nd_stats_widths(s1), *widths2 = nd_stats_widths(s2);
  bool result = false;
  for (int d = 0; d < ndims; d++)
  {
    if (widths1[d] < 0.0 || widths2[d] < 0.0)
      return false;
    result |= widths1[d] > 0.0 || widths2[d] > 0.0;
  }
  return result;
}

/**
 * @brief Return the integral up to a position of the cumulative sum of cells
 * @param[in] cells,ncells Cells, the i-th one from the position i to i + 1
 * @param[in] sums,areas The cumulative sum and its integral at each position
 * @param[in] pos Position
 */
static double
cells_area_until(const double *cells, int ncells, const double *sums,
  const double *areas, double pos)
{
  if (pos <= 0.0)
    return 0.0;
  if (pos >= ncells)
    return areas[ncells] + sums[ncells] * (pos - ncells);
  int i = (int) pos;
  double part = pos - i;
  return areas[i] + part * (sums[i] + part * cells[i] / 2);
}

/**
 * @brief Return the sum of the cells up to a position
 */
static double
cells_sum_until(const double *cells, int ncells, const double *sums,
  double pos)
{
  if (pos <= 0.0)
    return 0.0;
  if (pos >= ncells)
    return sums[ncells];
  int i = (int) pos;
  return sums[i] + (pos - i) * cells[i];
}

/**
 * @brief Return the number of boxes of a line of cells that are in the same
 * cell as a box, the larger cell of the two histograms
 * @param[in] cells,ncells,min,cellsize Line of cells along a dimension
 * @param[in] sums Cumulative sum of the cells
 * @param[in] from,to Cell of the box
 * @param[in] last True if the cell is the last one of its histogram
 */
static double
cells_same(const double *cells, int ncells, double min, double cellsize,
  const double *sums, double from, double to, bool last)
{
  /* All the boxes of the line are at one position */
  if (cellsize <= 0.0)
  {
    bool same = (from >= to) ? from == min :
      from <= min && (min < to || (last && min <= to));
    return same ? sums[ncells] : 0.0;
  }
  double pos1 = (from - min) / cellsize, pos2 = (to - min) / cellsize;
  if (from >= to)
    return (pos1 >= 0.0 && pos1 <= ncells) ?
      cells[Min((int) pos1, ncells - 1)] : 0.0;
  return (cells_sum_until(cells, ncells, sums, pos2) -
    cells_sum_until(cells, ncells, sums, pos1)) *
    Max(cellsize / (to - from), 1.0);
}

/**
 * @brief Return the average number of boxes of a line of cells whose center is
 * at most at a distance of the one of a box, when the centers are uniformly
 * distributed in their cells
 * @param[in] cells,ncells,min,cellsize Line of cells along a dimension
 * @param[in] sums,areas Cumulative sum of the cells and its integral
 * @param[in] from,to Cell of the box
 * @param[in] dist Distance
 */
static double
cells_near(const double *cells, int ncells, double min, double cellsize,
  const double *sums, const double *areas, double from, double to, double dist)
{
  /* All the boxes of the line are at one position */
  if (cellsize <= 0.0)
  {
    if (from >= to)
      return fabs(from - min) <= dist ? sums[ncells] : 0.0;
    double part = Min(to, min + dist) - Max(from, min - dist);
    return sums[ncells] * Max(part, 0.0) / (to - from);
  }
  double pos1 = (from - min) / cellsize, pos2 = (to - min) / cellsize;
  double reach = dist / cellsize;
  double result = (from >= to) ?
    cells_sum_until(cells, ncells, sums, pos1 + reach) -
      cells_sum_until(cells, ncells, sums, pos1 - reach) :
    (cells_area_until(cells, ncells, sums, areas, pos2 + reach) -
      cells_area_until(cells, ncells, sums, areas, pos1 + reach) -
      cells_area_until(cells, ncells, sums, areas, pos2 - reach) +
      cells_area_until(cells, ncells, sums, areas, pos1 - reach)) /
      (pos2 - pos1);
  return Max(result, 0.0);
}

/**
 * @brief Return the number of pairs of boxes of two histograms that meet, from
 * the average widths of the boxes
 * @details Two boxes meet when their centers are at most half the sum of their
 * widths away in every dimension. The probability of this for two boxes of the
 * average widths, whose centers are uniformly distributed in their cells, is a
 * product over the dimensions. Two boxes without width in a dimension meet when
 * they are equal in it, which the histograms do not tell, as the positions may
 * be those of a few stops or floors: they are said to meet in the same cell.
 *
 * The cells of the second histogram are replaced along one dimension after the
 * other by those of the first one. The dimensions that the replacement reduces
 * the most come first, so that the number of cells never exceeds that of the
 * two histograms. The cells of a dimension that only one of the histograms has
 * are added up.
 */
static double
nd_stats_meet_widths(const ND_STATS *s1, const ND_STATS *s2, int ndims)
{
  int ncells1 = (int) roundf(s1->histogram_cells);
  int ncells2 = (int) roundf(s2->histogram_cells);
  int size1[ND_DIMS], size[ND_DIMS];
  bool done[ND_DIMS] = {false};
  int ncells = 1, maxsize2 = 1;
  for (int d = 0; d < ndims; d++)
  {
    size1[d] = (int) roundf(s1->size[d]);
    size[d] = (int) roundf(s2->size[d]);
    ncells *= size[d];
    maxsize2 = Max(maxsize2, size[d]);
  }
  double *cells = palloc0(sizeof(double) * ncells);
  for (int i = 0; i < ncells2; i++)
    cells[i % ncells] += s2->value[i];

  /* A line of cells, their cumulative sum, and the integral of the sum */
  double *line = palloc(sizeof(double) * maxsize2);
  double *sums = palloc0(sizeof(double) * ((size_t) maxsize2 + 1));
  double *areas = palloc0(sizeof(double) * ((size_t) maxsize2 + 1));
  for (int n = 0; n < ndims; n++)
  {
    int dim = 0;
    for (int d = 1; d < ndims; d++)
      if (! done[d] && (done[dim] || (double) size1[d] * size[dim] <
          (double) size1[dim] * size[d]))
        dim = d;
    done[dim] = true;
    /* The cells before the dimension and after it in the order of the array */
    int before = 1;
    for (int d = 0; d < dim; d++)
      before *= size[d];
    int after = ncells / (before * size[dim]);
    int newncells = before * size1[dim] * after;
    double *result = palloc(sizeof(double) * newncells);
    double min1 = s1->extent.min[dim], min2 = s2->extent.min[dim];
    double cellsize1 = nd_stats_cell_size(s1, dim);
    double cellsize2 = nd_stats_cell_size(s2, dim);
    /* Fraction of the pairs of boxes without width, and half the average of the
     * sum of the widths of the other pairs */
    double same = (double) nd_stats_widths(s1)[ND_DIMS + dim] *
      nd_stats_widths(s2)[ND_DIMS + dim];
    double dist = (same < 1.0) ? ((double) nd_stats_widths(s1)[dim] +
      nd_stats_widths(s2)[dim]) / 2 / (1.0 - same) : 0.0;
    for (int k = 0; k < after; k++)
      for (int l = 0; l < before; l++)
      {
        for (int j = 0; j < size[dim]; j++)
        {
          double value = cells[(k * size[dim] + j) * before + l];
          line[j] = value;
          areas[j + 1] = areas[j] + sums[j] + value / 2;
          sums[j + 1] = sums[j] + value;
        }
        for (int i = 0; i < size1[dim]; i++)
        {
          double from = min1 + i * cellsize1, to = min1 + (i + 1) * cellsize1;
          /* A difference of cumulative sums has no precision left over a cell
           * that is negligible for the other histogram: take its position */
          if (to - from < cellsize2 * 1e-6)
            from = to = (from + to) / 2;
          double value = 0.0;
          if (same > 0.0)
            value += same * cells_same(line, size[dim], min2, cellsize2, sums,
              from, to, i == size1[dim] - 1);
          if (same < 1.0)
            value += (1.0 - same) * cells_near(line, size[dim], min2,
              cellsize2, sums, areas, from, to, dist);
          result[(k * size1[dim] + i) * before + l] = value;
        }
      }
    pfree(cells);
    cells = result;
    ncells = newncells;
    size[dim] = size1[dim];
  }

  double result = 0.0;
  for (int i = 0; i < ncells1; i++)
    result += s1->value[i] * cells[i % ncells];
  pfree(cells); pfree(line); pfree(sums); pfree(areas);
  return result;
}

/**
 * @brief Given two statistics histograms, what is the selectivity
 * of a join driven by an operator?
 * @details Join selectivity is defined as the number of rows returned by the
 * join operator divided by the number of rows that an unconstrained join
 * would return (nrows1*nrows2).
 *
 * To get the estimate of join rows, we walk through the cells
 * of one histogram, and multiply the cell value by the
 * proportion of the cells in the other histogram the cell
 * overlaps: val += val1 * ( val2 * overlap_ratio )
 *
 * The operator compares the dimensions both sides have. All the cells of a
 * dimension only one of the histograms has are thus traversed.
 *
 * This counts a pair of boxes by the part of them that a cell holds. The &&
 * operator is thus estimated by #nd_stats_meet_widths when the widths of the
 * boxes are known. The estimate of a position operator is that of
 * #nd_stats_joinsel_position.
 */
double
nd_stats_joinsel(const ND_STATS *s1, const ND_STATS *s2, MeosOper oper)
{
  int ncells1, ncells2;
  int ndims1, ndims2, ndims;
  double ntuples_max;
  double ntuples_not_null1, ntuples_not_null2;

  ND_BOX extent1, extent2;
  ND_IBOX ibox1, ibox2;
  int at1[ND_DIMS];
  int at2[ND_DIMS];
  double min1[ND_DIMS];
  double width1[ND_DIMS];
  double cellsize1[ND_DIMS];
  int size2[ND_DIMS];
  double min2[ND_DIMS];
  double width2[ND_DIMS];
  double cellsize2[ND_DIMS];
  int size1[ND_DIMS];
  int d;
  double val = 0;
  double selectivity;

  if ( position_oper_dim(oper) >= 0 )
    return nd_stats_joinsel_position(s1, s2, oper);

  /* We need to know how many cells each side has... */
  ncells1 = (int) roundf(s1->histogram_cells);
  ncells2 = (int) roundf(s2->histogram_cells);

  /* ...so that we can drive the summation loop with the smaller histogram. */
  if ( ncells1 > ncells2 )
  {
    const ND_STATS *stats_tmp = s1;
    s1 = s2;
    s2 = stats_tmp;
  }

  /* Q: What's the largest possible join size these relations can create? */
  /* A: The product of the # of non-null rows in each relation. */
  ntuples_not_null1 = (double) s1->table_features *
    (s1->not_null_features / s1->sample_features);
  ntuples_not_null2 = (double) s2->table_features *
    (s2->not_null_features / s2->sample_features);
  ntuples_max = ntuples_not_null1 * ntuples_not_null2;

  /* Get the ndims as ints */
  ndims1 = (int) roundf(s1->ndims);
  ndims2 = (int) roundf(s2->ndims);
  /* The operator compares the dimensions both sides have */
  ndims = Min(ndims1, ndims2);

  /* Get the extents */
  extent1 = s1->extent;
  extent2 = s2->extent;

  /* If relation stats do not intersect, join is very very selective. */
  if ( ! nd_box_intersects(&extent1, &extent2, ndims) )
    return 0.0;

  if ( oper == OVERLAPS_OP && nd_stats_have_widths(s1, s2, ndims) )
  {
    double result = nd_stats_meet_widths(s1, s2, ndims) /
      ((double) s1->not_null_features * s2->not_null_features);
    return isfinite(result) ? clamp_probability(result) : DEFAULT_ND_JOINSEL;
  }

  /*
   * First find the index range of the part of the smaller
   * histogram that overlaps the larger one.
   */
  if ( ! nd_box_overlap(s1, &extent2, &ibox1) )
    return FALLBACK_ND_JOINSEL;
  /* Traverse all the cells of a dimension the other histogram does not have */
  for ( d = ndims; d < ndims1; d++ )
  {
    ibox1.min[d] = 0;
    ibox1.max[d] = (int) roundf(s1->size[d]) - 1;
  }

  /* Initialize counters / constants on s1 */
  for ( d = 0; d < ndims1; d++ )
  {
    at1[d] = ibox1.min[d];
    min1[d] = s1->extent.min[d];
    width1[d] = s1->extent.max[d] - s1->extent.min[d];
    size1[d] = (int)roundf(s1->size[d]);
    cellsize1[d] = width1[d] / size1[d];
  }

  /* Initialize counters / constants on s2 */
  for ( d = 0; d < ndims2; d++ )
  {
    min2[d] = s2->extent.min[d];
    width2[d] = s2->extent.max[d] - s2->extent.min[d];
    size2[d] = (int)roundf(s2->size[d]);
    cellsize2[d] = width2[d] / size2[d];
  }

  /* For each affected cell of s1... */
  do
  {
    double val1;
    /* Construct the bounds of this cell */
    ND_BOX nd_cell1;
    nd_box_init(&nd_cell1);
    for ( d = 0; d < ndims1; d++ )
    {
      nd_cell1.min[d] = (float4) (min1[d] + (at1[d]+0) * cellsize1[d]);
      nd_cell1.max[d] = (float4) (min1[d] + (at1[d]+1) * cellsize1[d]);
    }

    /* Find the cells of s2 that cell1 overlaps.. */
    nd_box_overlap(s2, &nd_cell1, &ibox2);
    /* and all the cells of a dimension s1 does not have */
    for ( d = ndims; d < ndims2; d++ )
    {
      ibox2.min[d] = 0;
      ibox2.max[d] = size2[d] - 1;
    }

    /* Initialize counter */
    for ( d = 0; d < ndims2; d++ )
    {
      at2[d] = ibox2.min[d];
    }

    /* Get the value at this cell */
    val1 = s1->value[nd_stats_value_index(s1, at1)];

    /* For each overlapped cell of s2... */
    do
    {
      double ratio2;
      double val2;

      /* Construct the bounds of this cell */
      ND_BOX nd_cell2;
      nd_box_init(&nd_cell2);
      for ( d = 0; d < ndims2; d++ )
      {
        nd_cell2.min[d] = (float4) (min2[d] + (at2[d]+0) * cellsize2[d]);
        nd_cell2.max[d] = (float4) (min2[d] + (at2[d]+1) * cellsize2[d]);
      }

      /* Calculate overlap ratio of the cells */
      ratio2 = nd_box_ratio_overlaps(&nd_cell1, &nd_cell2, ndims);

      /* Multiply the cell counts, scaled by overlap ratio */
      val2 = s2->value[nd_stats_value_index(s2, at2)];
      val += val1 * (val2 * ratio2);
    }
    while ( nd_increment(&ibox2, ndims2, at2) );

  }
  while( nd_increment(&ibox1, ndims1, at1) );

  /*
   * In order to compare our total cell count "val" to the
   * ntuples_max, we need to scale val up to reflect a full
   * table estimate. So, multiply by ratio of table size to
   * sample size.
   */
  val *= (s1->table_features / s1->sample_features);
  val *= (s2->table_features / s2->sample_features);

  /*
   * Finally, the selectivity is the estimated number of
   * rows to be returned divided by the maximum possible
   * number of rows that can be returned.
   */
  selectivity = val / ntuples_max;

  /* Guard against over-estimates and crazy numbers :) */
  if ( isnan(selectivity) || ! isfinite(selectivity) || selectivity < 0.0 )
    selectivity = DEFAULT_ND_JOINSEL;
  else if ( selectivity > 1.0 )
    selectivity = 1.0;

  return selectivity;
}

/*****************************************************************************/
