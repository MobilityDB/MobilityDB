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
 * @brief Tests of the selectivity of the operators of spatial and
 * spatiotemporal values: each estimate is compared with the fraction of the
 * values, or of the pairs of values, that satisfy the operator, counted by the
 * operator itself on their boxes
 */

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

#define COUNT 2000
#define JOIN_COUNT 300
#define NUM_BOXES 5
/* Largest difference between an estimate and the fraction it estimates */
#define TOLERANCE 0.02

/* A handler of a host: it counts the errors */
static int errors = 0;
static void
host_handler(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

static int failures = 0, cases = 0;

static void
check(bool ok, bool error, const char *what)
{
  cases++;
  if (! ok || (errors != 0) != error)
  {
    printf("  %s: %s, %d error(s)\n", what, ok ? "true" : "false", errors);
    failures++;
  }
  errors = 0;
}

/* The first types are spatiotemporal */
static const char *type_names[] = {"tgeompoint", "tgeompoint Z", "tgeogpoint",
  "geometry", "geometry Z", "geography"};
#define NUM_TYPES 6
#define NUM_TSPATIAL 3
#define HASZ(k) ((k) == 1 || (k) == 4)
#define GEODETIC(k) ((k) == 2 || (k) == 5)

/* Value of the k-th type whose coordinates and date are independent. Those of
 * the second array are greater */
static void *
make_value(int k, int i, int shift)
{
  char str[256], coords[2][64];
  double x = shift + (i * 3571) % 1009 / 7.0, y = (shift + (i * 2741) % 997) / 13.0;
  int z = shift + (i * 4561) % 991, hour = shift + (i * 5557) % 4999;
  for (int j = 0; j < 2; j++)
    if (HASZ(k))
      snprintf(coords[j], sizeof(coords[j]), "%.6f %.6f %d", x + j / 7.0, y + j / 13.0, z + j);
    else
      snprintf(coords[j], sizeof(coords[j]), "%.6f %.6f", x + j / 7.0, y + j / 13.0);
  if (k < NUM_TSPATIAL)
  {
    size_t size;
    TimestampTz t = hour * INT64_C(3600000000);
    char *t1 = timestamptz_out(t, &size),
      *t2 = timestamptz_out(t + INT64_C(3600000000), &size);
    snprintf(str, sizeof(str), "[Point(%s)@%s, Point(%s)@%s]", coords[0], t1,
      coords[1], t2);
    free(t1); free(t2);
    return k == 2 ? tgeogpoint_in(str) : tgeompoint_in(str);
  }
  snprintf(str, sizeof(str), "Linestring(%s,%s)", coords[0], coords[1]);
  return k == 5 ? geog_in(str, -1) : geom_in(str, -1);
}

static STBox *
make_box(int k, const void *value)
{
  return k < NUM_TSPATIAL ? tspatial_to_stbox(value) : geo_to_stbox(value);
}

/* Statistics of values of the k-th type, those of the time of a type that has
 * it */
typedef struct
{
  NDStats *space;
  TemporalStats *time;
} Stats;

static Stats
make_stats(int k, void **values, int count)
{
  Stats result = {NULL, NULL};
  if (k < NUM_TSPATIAL)
  {
    result.space = tspatial_stats_make((Temporal **) values, count, 100);
    result.time = temporal_stats_make((Temporal **) values, count, 100);
  }
  else
    result.space = geo_stats_make((const GSERIALIZED **) values, count, 100);
  return result;
}

static void
free_stats(int k, Stats stats)
{
  if (k < NUM_TSPATIAL)
  {
    tspatial_stats_free(stats.space);
    temporal_stats_free(stats.time);
  }
  else
    geo_stats_free(stats.space);
}

static double
stats_sel(int k, Stats stats, MeosOper oper, const STBox *box)
{
  return k < NUM_TSPATIAL ?
    tspatial_stats_sel(stats.space, stats.time, oper, box) :
    geo_stats_sel(stats.space, oper, box);
}

static double
stats_joinsel(int k, Stats stats1, MeosOper oper, Stats stats2)
{
  return k < NUM_TSPATIAL ?
    tspatial_stats_joinsel(stats1.space, stats1.time, oper, stats2.space,
      stats2.time) :
    geo_stats_joinsel(stats1.space, oper, stats2.space);
}

typedef struct
{
  MeosOper oper;      /* Operator */
  char dim;           /* Dimension, 'a' for all of them */
  bool (*boxes)(const STBox *box1, const STBox *box2);
  const char *name;
} OperTest;

static const OperTest opers[] =
{
  {OVERLAPS_OP, 'a', overlaps_stbox_stbox, "&&"},
  {LEFT_OP, 'x', left_stbox_stbox, "<<"},
  {OVERLEFT_OP, 'x', overleft_stbox_stbox, "&<"},
  {RIGHT_OP, 'x', right_stbox_stbox, ">>"},
  {OVERRIGHT_OP, 'x', overright_stbox_stbox, "&>"},
  {BELOW_OP, 'y', below_stbox_stbox, "<<|"},
  {OVERBELOW_OP, 'y', overbelow_stbox_stbox, "&<|"},
  {ABOVE_OP, 'y', above_stbox_stbox, "|>>"},
  {OVERABOVE_OP, 'y', overabove_stbox_stbox, "|&>"},
  {FRONT_OP, 'z', front_stbox_stbox, "<</"},
  {OVERFRONT_OP, 'z', overfront_stbox_stbox, "&</"},
  {BACK_OP, 'z', back_stbox_stbox, "/>>"},
  {OVERBACK_OP, 'z', overback_stbox_stbox, "/&>"},
  {BEFORE_OP, 't', before_stbox_stbox, "<<#"},
  {OVERBEFORE_OP, 't', overbefore_stbox_stbox, "&<#"},
  {AFTER_OP, 't', after_stbox_stbox, "#>>"},
  {OVERAFTER_OP, 't', overafter_stbox_stbox, "#&>"},
};
#define NUM_OPERS ((int) (sizeof(opers) / sizeof(OperTest)))

/* The operators whose estimate is not the fraction of the values */
static const MeosOper others[] = {CONTAINS_OP, CONTAINED_OP, SAME_OP,
  ADJACENT_OP, LT_OP, LE_OP, GT_OP, GE_OP};

/* Bounds of the constants, x, y, z, and the hours of the period */
static const double boxes[NUM_BOXES][8] = {
  {60, 90, 30, 45, 400, 600, 2000, 3000}, {-1, 170, -1, 80, -1, 1100, 0, 6000},
  {70, 72, 38, 39, 500, 510, 2500, 2520}, {-20, 10, -10, 5, -50, 100, -50, 300},
  {15, 130, 8, 70, 100, 900, 500, 4500}};

static bool
has_dim(int k, char dim)
{
  return dim == 'z' ? HASZ(k) : (dim != 't' || k < NUM_TSPATIAL);
}

/* The operators of the X dimension refuse geodetic boxes */
static bool
is_defined(int k, char dim)
{
  return ! (GEODETIC(k) && dim == 'x') && ! (dim == 't' && k >= NUM_TSPATIAL);
}

static double
random_double(double max)
{
  return max * ((double) rand() / (double) RAND_MAX);
}

/* Boxes whose widths are up to a number of units out of 100 in X and in Y, as
 * polygons of two dimensions, or as lines of three. The positions in Y and in Z
 * are one of a number of levels, or any when it is 0 */
typedef struct
{
  double width, height;
  int ylevels, zlevels;
  bool hasz;
} Wide;

static double
random_level(int levels)
{
  return levels ? (rand() % levels) * 100.0 / levels : random_double(100);
}

static void
make_wide_boxes(const Wide *wide, void **values)
{
  char str[256];
  for (int i = 0; i < COUNT; i++)
  {
    double x = random_double(100), y = random_level(wide->ylevels),
      z = random_level(wide->zlevels), w = random_double(wide->width),
      h = random_double(wide->height),
      l = wide->zlevels ? 0.0 : random_double(wide->width);
    if (wide->hasz)
      snprintf(str, sizeof(str), "Linestring(%f %f %f,%f %f %f)", x, y, z,
        x + w, y + h, z + l);
    else
      snprintf(str, sizeof(str), "Polygon((%f %f,%f %f,%f %f,%f %f,%f %f))",
        x, y, x + w, y, x + w, y + h, x, y + h, x, y);
    values[i] = geom_in(str, -1);
  }
}

/* Statistics read from the bytes of others where a number replaces the average
 * width of the boxes in each dimension, NULL when they are refused */
static NDStats *
replace_widths(const NDStats *stats, int ndims, double width)
{
  /* The bytes of the statistics without a histogram end where those of the
   * dimensions begin: a number of cells, two bounds, the width, and the
   * fraction of the boxes without width */
  GSERIALIZED *empty = geom_in("Point empty", -1);
  NDStats *none = geo_stats_make((const GSERIALIZED **) &empty, 1, 10);
  size_t start, size;
  free(geo_stats_serialize(none, &start));
  uint8 *bytes = geo_stats_serialize(stats, &size);
  uint64_t bits;
  memcpy(&bits, &width, sizeof(bits));
  for (int d = 0; d < ndims; d++)
    for (int j = 0; j < 8; j++)
      bytes[start + d * 36 + 20 + j] = (uint8) (bits >> (8 * j));
  NDStats *result = geo_stats_deserialize(bytes, size);
  free(empty); geo_stats_free(none); free(bytes);
  return result;
}

/* Joins of boxes by the && operator, whose estimate depends on their widths */
static void
test_wide_joins(void)
{
  static const Wide joins[][2] = {
    {{40, 40, 0, 0, false}, {40, 40, 0, 0, false}},
    {{20, 20, 0, 0, false}, {20, 20, 0, 0, false}},
    {{4, 4, 0, 0, false}, {4, 4, 0, 0, false}},
    {{40, 10, 0, 0, false}, {30, 15, 0, 0, false}},
    {{0, 0, 0, 0, false}, {40, 40, 0, 0, false}},
    {{40, 40, 0, 0, false}, {0, 0, 0, 0, false}},
    {{40, 40, 0, 0, true}, {40, 40, 0, 0, true}},
    {{20, 20, 0, 0, true}, {40, 40, 0, 0, false}},
    {{40, 40, 0, 0, false}, {20, 20, 0, 0, true}},
    /* The boxes are wide in X on one side and in Y on the other one */
    {{40, 0, 0, 0, false}, {0, 40, 0, 0, false}},
    /* The boxes have no width in Z or in Y, and few positions in it, which the
     * histogram does not tell from any other positions in a cell */
    {{40, 40, 0, 3, true}, {40, 40, 0, 3, true}},
    {{40, 0, 5, 0, false}, {40, 0, 5, 0, false}}};
  char what[160];
  double worst = 1.0;
  srand(1);
  for (int t = 0; t < (int) (sizeof(joins) / sizeof(joins[0])); t++)
  {
    void **values[2];
    STBox **vboxes[2];
    NDStats *stats[2];
    for (int a = 0; a < 2; a++)
    {
      values[a] = malloc(sizeof(void *) * COUNT);
      vboxes[a] = malloc(sizeof(STBox *) * COUNT);
      make_wide_boxes(&joins[t][a], values[a]);
      for (int i = 0; i < COUNT; i++)
        vboxes[a][i] = geo_to_stbox(values[a][i]);
      stats[a] = geo_stats_make((const GSERIALIZED **) values[a], COUNT, 100);
    }
    int actual = 0;
    for (int i = 0; i < COUNT; i++)
      for (int j = 0; j < COUNT; j++)
        actual += overlaps_stbox_stbox(vboxes[0][i], vboxes[1][j]);
    double fraction = (double) actual / ((double) COUNT * COUNT);
    double selec = geo_stats_joinsel(stats[0], OVERLAPS_OP, stats[1]);
    double ratio = selec / fraction;
    if (! joins[t][0].ylevels && ! joins[t][0].zlevels)
      worst = fmax(worst, fmax(ratio, 1.0 / ratio));
    snprintf(what, sizeof(what), "join %d of wide boxes: %g for %g", t, selec,
      fraction);
    printf("  %s\n", what);
    bool levels = joins[t][0].ylevels || joins[t][0].zlevels;
    check(ratio > 0.8 && ratio < (levels ? 6.0 : 1.25), false, what);
    double back = geo_stats_joinsel(stats[1], OVERLAPS_OP, stats[0]);
    check(fabs(selec - back) < 1e-9, false, "a join in the other order");

    /* Without the widths of one side a pair counts by its part in a cell */
    int ndims = joins[t][0].hasz ? 3 : 2;
    NDStats *unknown = replace_widths(stats[0], ndims, -1.0);
    check(unknown, false, "statistics without the widths");
    if (unknown && t == 0)
      check(geo_stats_joinsel(unknown, OVERLAPS_OP, stats[1]) < fraction / 4,
        false, "a join without the widths");
    check(! replace_widths(stats[0], ndims, -2.0), true, "a negative width");
    check(! replace_widths(stats[0], ndims, NAN), true, "a width not a number");
    geo_stats_free(unknown);
    for (int a = 0; a < 2; a++)
    {
      for (int i = 0; i < COUNT; i++)
      {
        free(values[a][i]); free(vboxes[a][i]);
      }
      free(values[a]); free(vboxes[a]); geo_stats_free(stats[a]);
    }
  }
  printf("largest ratio of a join of wide boxes %.3f\n", worst);
}

/* A narrow box among points repeated at a few positions, which meet since they
 * are equal, does not change the estimate of their join */
static void
test_repeated_points(void)
{
  void *values[COUNT];
  double selec[2];
  for (int a = 0; a < 2; a++)
  {
    for (int i = 0; i < COUNT; i++)
    {
      char str[64];
      int stop = i % 10;
      if (a && i == 0)
        snprintf(str, sizeof(str), "Linestring(0 0,0.001 0.001)");
      else
        snprintf(str, sizeof(str), "Point(%d %d)", stop * 10, stop * 7 % 10);
      values[i] = geom_in(str, -1);
    }
    NDStats *stats = geo_stats_make((const GSERIALIZED **) values, COUNT, 100);
    selec[a] = geo_stats_joinsel(stats, OVERLAPS_OP, stats);
    geo_stats_free(stats);
    for (int i = 0; i < COUNT; i++)
      free(values[i]);
  }
  check(fabs(selec[0] - 0.1) < 0.01 && fabs(selec[1] - 0.1) < 0.01, false,
    "a join of repeated points");
}

/* Lines along one row, whose position in Y several cells of the histogram have
 * since the lines are evenly spaced in X, and lines whose extent in X is
 * negligible for the cells of the other side */
static void
test_equal_positions(void)
{
  void *values[COUNT];
  NDStats *stats[3];
  for (int a = 0; a < 3; a++)
  {
    for (int i = 0; i < COUNT; i++)
    {
      char str[128];
      if (a == 0)
        snprintf(str, sizeof(str), "Linestring(%d 50,%d 50)", i % 50,
          i % 50 + 1);
      else
      {
        double x = a == 1 ? random_double(1e-12) : random_double(2e6) - 1e6;
        snprintf(str, sizeof(str), "Linestring(%.17g 50,%.17g 50)", x,
          x + (a == 1 ? 1e-12 : 5e4));
      }
      values[i] = geom_in(str, -1);
    }
    stats[a] = geo_stats_make((const GSERIALIZED **) values, COUNT, 100);
    for (int i = 0; i < COUNT; i++)
      free(values[i]);
  }
  /* A line meets those of its position and the next ones, which touch it */
  double selec = geo_stats_joinsel(stats[0], OVERLAPS_OP, stats[0]);
  check(selec > 0.02 && selec < 0.08, false, "a join of lines along a row");
  for (int a = 0; a < 2; a++)
  {
    selec = geo_stats_joinsel(stats[1 + a], OVERLAPS_OP, stats[2 - a]);
    check(selec > 0.015 && selec < 0.035, false,
      "a join with a negligible extent");
  }
  for (int a = 0; a < 3; a++)
    geo_stats_free(stats[a]);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(&host_handler);

  char what[160];
  double worst = 0.0, worst_join = 0.0;
  for (int k = 0; k < NUM_TYPES; k++)
  {
    void **values[2];
    STBox **vboxes[2];
    for (int a = 0; a < 2; a++)
    {
      values[a] = malloc(sizeof(void *) * COUNT);
      vboxes[a] = malloc(sizeof(STBox *) * COUNT);
      for (int i = 0; i < COUNT; i++)
      {
        values[a][i] = make_value(k, i, a * 20);
        vboxes[a][i] = make_box(k, values[a][i]);
      }
    }
    Stats stats = make_stats(k, values[0], COUNT);
    check(stats.space, false, "statistics");
    int32 srid = stbox_srid(vboxes[0][0]);

    /* Restrictions by a box with the space, the time, and both */
    for (int b = 0; b < NUM_BOXES; b++)
      for (int d = 1; d <= (k < NUM_TSPATIAL ? 3 : 1); d++)
      {
        Span *p = tstzspan_make((TimestampTz) boxes[b][6] * INT64_C(3600000000),
          (TimestampTz) boxes[b][7] * INT64_C(3600000000), true, false);
        STBox *box = stbox_make(d & 1, (d & 1) && HASZ(k), GEODETIC(k), srid,
          boxes[b][0], boxes[b][1], boxes[b][2], boxes[b][3], boxes[b][4],
          boxes[b][5], d & 2 ? p : NULL);
        for (int o = 0; o < NUM_OPERS; o++)
        {
          double selec = stats_sel(k, stats, opers[o].oper, box);
          char dim = opers[o].dim;
          snprintf(what, sizeof(what), "%s %s box %d dimensions %d: %g",
            type_names[k], opers[o].name, b, d, selec);
          /* The default estimate where the values or the box lack the
           * dimension of the operator */
          if (! has_dim(k, dim) ||
              (dim != 'a' && ! (d & (dim == 't' ? 2 : 1))))
          {
            check(fabs(selec - 1.0 / 3) < 1e-9, false, what);
            continue;
          }
          if (! is_defined(k, dim))
          {
            check(selec >= 0.0 && selec <= 1.0, false, what);
            continue;
          }
          int actual = 0;
          for (int i = 0; i < COUNT; i++)
            actual += opers[o].boxes(vboxes[0][i], box);
          double diff = fabs(selec - (double) actual / COUNT);
          worst = fmax(worst, diff);
          snprintf(what, sizeof(what), "%s %s box %d dimensions %d: %g for %g",
            type_names[k], opers[o].name, b, d, selec, (double) actual / COUNT);
          check(selec >= 0.0 && selec <= 1.0 && diff <= TOLERANCE, false, what);
        }
        for (int o = 0; o < (int) (sizeof(others) / sizeof(MeosOper)); o++)
        {
          double selec = stats_sel(k, stats, others[o], box);
          check(selec >= 0.0 && selec <= 1.0, false, "another operator");
        }
        free(box); free(p);
      }

    /* Joins in both orders of the operands */
    Stats jstats[2] = {make_stats(k, values[0], JOIN_COUNT),
      make_stats(k, values[1], JOIN_COUNT)};
    for (int a = 0; a < 2; a++)
    {
      for (int o = 0; o < NUM_OPERS; o++)
      {
        double selec = stats_joinsel(k, jstats[a], opers[o].oper, jstats[1 - a]);
        snprintf(what, sizeof(what), "%s join %s %d: %g", type_names[k],
          opers[o].name, a, selec);
        if (! is_defined(k, opers[o].dim))
        {
          check(selec >= 0.0 && selec <= 1.0, false, what);
          continue;
        }
        if (! has_dim(k, opers[o].dim))
        {
          check(fabs(selec - 1.0 / 3) < 1e-9, false, what);
          continue;
        }
        int actual = 0;
        for (int i = 0; i < JOIN_COUNT; i++)
          for (int j = 0; j < JOIN_COUNT; j++)
            actual += opers[o].boxes(vboxes[a][i], vboxes[1 - a][j]);
        double fraction = (double) actual / ((double) JOIN_COUNT * JOIN_COUNT);
        double diff = fabs(selec - fraction);
        worst_join = fmax(worst_join, diff);
        snprintf(what, sizeof(what), "%s join %s %d: %g for %g", type_names[k],
          opers[o].name, a, selec, fraction);
        check(selec >= 0.0 && selec <= 1.0 && diff <= TOLERANCE, false, what);
      }
      for (int o = 0; o < (int) (sizeof(others) / sizeof(MeosOper)); o++)
      {
        double selec = stats_joinsel(k, jstats[a], others[o], jstats[1 - a]);
        check(selec >= 0.0 && selec <= 1.0, false,
          "another operator of a join");
      }
    }

    /* Invalid arguments */
    int other = k < NUM_TSPATIAL ? (k + 1) % NUM_TSPATIAL :
      NUM_TSPATIAL + (k - NUM_TSPATIAL + 2) % (NUM_TYPES - NUM_TSPATIAL);
    STBox *planar = stbox_make(true, false, ! GEODETIC(k), srid, 1, 2, 1, 2, 0,
      0, NULL);
    check(stats_sel(k, stats, OVERLAPS_OP, planar) == DBL_MAX, true,
      "a box of other coordinates");
    STBox *srid_box = stbox_make(true, false, GEODETIC(k),
      GEODETIC(k) ? 4267 : 3857, 1, 2, 1, 2, 0, 0, NULL);
    check(stats_sel(k, stats, OVERLAPS_OP, srid_box) == DBL_MAX, true,
      "a box of another SRID");
    check(stats_sel(k, stats, OVERLAPS_OP, NULL) == DBL_MAX, true, "no box");
    Stats none = {NULL, NULL};
    check(stats_sel(k, none, OVERLAPS_OP, vboxes[0][0]) == DBL_MAX, true,
      "no statistics");
    check(stats_joinsel(k, stats, OVERLAPS_OP, none) == DBL_MAX, true,
      "no second statistics");
    check(stats_joinsel(k, none, OVERLAPS_OP, stats) == DBL_MAX, true,
      "no first statistics");
    if (GEODETIC(k) != GEODETIC(other))
    {
      void *value = make_value(other, 1, 0);
      Stats ostats = make_stats(other, &value, 1);
      check(stats_joinsel(k, stats, OVERLAPS_OP, ostats) == DBL_MAX, true,
        "statistics of another type");
      free_stats(other, ostats); free(value);
    }
    if (k < NUM_TSPATIAL)
    {
      Temporal *number = tint_in("1@2001-01-01");
      TemporalStats *tstats = temporal_stats_make(&number, 1, 100);
      check(tspatial_stats_sel(stats.space, tstats, OVERLAPS_OP,
        vboxes[0][0]) == DBL_MAX, true, "statistics of the time of a tint");
      check(tspatial_stats_joinsel(stats.space, tstats, OVERLAPS_OP,
        stats.space, stats.time) == DBL_MAX, true,
        "a join with statistics of the time of a tint");
      temporal_stats_free(tstats); free(number);
    }
    else
    {
      STBox *period = stbox_in("STBOX T([2001-01-01,2001-01-02])");
      check(geo_stats_sel(stats.space, OVERLAPS_OP, period) == DBL_MAX, true,
        "a box without space");
      free(period);
    }

    free(planar); free(srid_box);
    free_stats(k, stats); free_stats(k, jstats[0]); free_stats(k, jstats[1]);
    for (int a = 0; a < 2; a++)
    {
      for (int i = 0; i < COUNT; i++)
      {
        free(values[a][i]); free(vboxes[a][i]);
      }
      free(values[a]); free(vboxes[a]);
    }
  }

  test_wide_joins();
  test_repeated_points();
  test_equal_positions();

  /* Statistics without a histogram give a default estimate */
  GSERIALIZED *empty = geom_in("Point empty", -1);
  NDStats *stats = geo_stats_make((const GSERIALIZED **) &empty, 1, 10);
  STBox *box = stbox_in("STBOX X((1,1),(2,2))");
  check(geo_stats_sel(stats, OVERLAPS_OP, box) == 0.005, false,
    "no histogram");
  check(geo_stats_joinsel(stats, OVERLAPS_OP, stats) == 0.005, false,
    "a join without a histogram");
  free(empty); free(box); geo_stats_free(stats);

  printf("largest difference of a restriction %.4f, of a join %.4f\n", worst,
    worst_join);
  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures == 0 ? 0 : 1;
}
