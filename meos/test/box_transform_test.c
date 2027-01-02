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
 * @brief A program that tests that the transform of a spatiotemporal box holds
 * the transform of every position of the box
 * @details The positions are on a grid that takes in the corners and the edges,
 * each transformed by #geo_transform or #geo_transform_pipeline, which state
 * the answer. The pairs of systems take in the projections whose extremes
 * #stbox_transform knows, others, a change of datum, a box across the central
 * meridian, one that holds a pole, and a pipeline in both directions.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o box_transform_test box_transform_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>

/* The pipeline of the projection UTM zone 31N */
#define PIPELINE "urn:ogc:def:coordinateOperation:EPSG::16031"
/* Intervals of a side of a box, and those a pipeline is read at */
#define STEPS 24
#define STEPS_PIPELINE 4

/* A box and the system it is transformed to */
typedef struct
{
  int32_t from, to;
  double xmin, ymin, xmax, ymax;
} Case;

static const Case CASES[] =
{
  {4326, 3812, 2.5, 49.5, 6.4, 51.5},       /* conic, across its meridian */
  {4326, 3812, 4.2, 50.7, 4.5, 51.0},
  {4326, 25832, 8.0, 54.0, 15.0, 58.0},     /* transverse */
  {4326, 32631, -2.0, -3.0, 7.0, 4.0},      /* the same across the equator */
  {4326, 5676, 13.0, 52.3, 13.8, 52.7},     /* and another datum */
  {4326, 3857, 2.5, 49.5, 6.4, 51.5},       /* cylindrical */
  {4326, 3995, -60.0, 60.0, 100.0, 80.0},   /* polar */
  {4326, 3035, 2.5, 49.5, 6.4, 51.5},       /* azimuthal */
  {4326, 2048, 18.0, -34.0, 20.0, -32.0},   /* south oriented */
  {4326, 6800, -123.5, 42.5, -123.0, 43.0}, /* an operation of its authority */
  {3812, 4326, 500000, 500000, 800000, 750000},
  {25832, 4326, 300000, 6000000, 900000, 6400000},
  {3995, 4326, -1000000, -1000000, 1000000, 1000000}, /* holds the pole */
  {31370, 3812, 100000, 100000, 200000, 200000},
  /* Across the antimeridian, whose positions are answered on both its sides */
  {4326, 4230, 170.0, 50.0, 190.0, 60.0},
  {4326, 4269, 170.0, 50.0, 190.0, 60.0},
  {4267, 4326, 190.0, 55.0, 215.0, 70.0},
  {4326, 2193, 166.0, -47.5, 183.0, -34.0},
  {4326, 4807, 0.0, 40.0, 10.0, 85.0},      /* in grads */
  /* The pole is a line of the map */
  {5070, 4326, -3000000, -1000000, 3000000, 6000000},
  {3995, 4807, -1000000, -1000000, 1000000, 1000000},
  /* Extremes inside the box, and a box that holds the whole map */
  {4326, 4978, -10.0, -10.0, 10.0, 10.0},
  {4978, 4326, 6370000, -100000, 6390000, 100000},
  {6932, 4326, -13510600, -13510600, 13510600, 13510600},
  {6931, 4326, 11000000, -3000000, 14000000, 5000000},
  /* A corner outside the map */
  {5070, 4326, -400000, 5400000, 400000, 6400000},
  {3035, 4326, 0, 0, 15000000, 15000000},
  /* In no area of the operations between its two datums */
  {102008, 4326, -264000, -2083000, 51700, -1930600},
  {3857, 4230, -20037508.342789244, -1000000, 20037508.342789244, 1000000},
};

/**
 * @brief Return true when the box holds the positions of another one
 */
static bool
holds(const STBox *box, const Case *c, bool hasz, const char *pipeline,
  bool forward)
{
  int held = 0, outside = 0, steps = pipeline ? STEPS_PIPELINE : STEPS;
  for (int i = 0; i <= steps; i++)
  {
    for (int j = 0; j <= steps; j++)
    {
      double x = c->xmin + (c->xmax - c->xmin) * i / steps;
      double y = c->ymin + (c->ymax - c->ymin) * j / steps;
      GSERIALIZED *gs = hasz ?
        geompoint_make3dz(c->from, x, y, (i + j) % 2 ? 0.0 : 900.0) :
        geompoint_make2d(c->from, x, y);
      GSERIALIZED *res = pipeline ?
        geo_transform_pipeline(gs, pipeline, c->to, forward) :
        geo_transform(gs, c->to);
      meos_free(gs);
      if (! res)
      {
        /* The map of the system ends before this position */
        meos_errno_reset();
        outside++;
        continue;
      }
      STBox *position = geo_to_stbox(res);
      if (! position)
      {
        meos_errno_reset();
        meos_free(res);
        outside++;
        continue;
      }
      if (contains_stbox_stbox(box, position))
        held++;
      meos_free(res); meos_free(position);
    }
  }
  return held > 0 && held + outside == (steps + 1) * (steps + 1);
}

/**
 * @brief Return a box of a case
 */
static STBox *
case_box(const Case *c, bool hasz)
{
  return stbox_make(true, hasz, false, c->from, c->xmin, c->xmax, c->ymin,
    c->ymax, 0.0, 900.0, NULL);
}

/**
 * @brief Return true when two boxes have the same bounds
 */
static bool
same_bounds(const STBox *box1, const STBox *box2, bool hasz)
{
  double a[6] = {0}, b[6] = {0};
  bool found = stbox_xmin(box1, &a[0]) && stbox_xmax(box1, &a[1]) &&
    stbox_ymin(box1, &a[2]) && stbox_ymax(box1, &a[3]) &&
    stbox_xmin(box2, &b[0]) && stbox_xmax(box2, &b[1]) &&
    stbox_ymin(box2, &b[2]) && stbox_ymax(box2, &b[3]);
  if (hasz)
    found = found && stbox_zmin(box1, &a[4]) && stbox_zmax(box1, &a[5]) &&
      stbox_zmin(box2, &b[4]) && stbox_zmax(box2, &b[5]);
  for (int i = 0; i < 6; i++)
    found = found && a[i] == b[i];
  return found;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();
  meos_initialize_timezone("UTC");

  for (size_t i = 0; i < sizeof(CASES) / sizeof(Case); i++)
  {
    for (int hasz = 0; hasz < 2; hasz++)
    {
      STBox *box = case_box(&CASES[i], hasz);
      STBox *res = stbox_transform(box, CASES[i].to);
      assert(res && meos_errno() == 0);
      bool found = holds(res, &CASES[i], hasz, NULL, true);
      if (! found)
        printf("%d -> %d\n", CASES[i].from, CASES[i].to);
      assert(found);
      /* A geodetic box has the same bounds */
      STBox *geod = stbox_make(true, hasz, true, CASES[i].from, CASES[i].xmin,
        CASES[i].xmax, CASES[i].ymin, CASES[i].ymax, 0.0, 900.0, NULL);
      STBox *geodres = geod ? stbox_transform(geod, CASES[i].to) : NULL;
      assert(geodres && meos_errno() == 0 && same_bounds(res, geodres, hasz));
      meos_free(geod); meos_free(geodres);
      meos_free(box); meos_free(res);
    }
  }

  /* A pipeline in both directions */
  const Case forward = {4326, 32631, -0.1, 50.8, 4.3, 51.5};
  const Case inverse = {32631, 4326, 300000, 5600000, 600000, 5800000};
  STBox *box = case_box(&forward, false);
  STBox *res = stbox_transform_pipeline(box, PIPELINE, 32631, true);
  assert(res);
  assert(holds(res, &forward, false, PIPELINE, true));
  /* The transform back holds the initial box */
  STBox *back = stbox_transform_pipeline(res, PIPELINE, 4326, false);
  assert(back && contains_stbox_stbox(back, box));
  meos_free(box); meos_free(res); meos_free(back);
  box = case_box(&inverse, false);
  res = stbox_transform_pipeline(box, PIPELINE, 4326, false);
  assert(res);
  assert(holds(res, &inverse, false, PIPELINE, false));
  meos_free(box); meos_free(res);

  /* The pole takes every longitude */
  box = case_box(&CASES[12], false);
  res = stbox_transform(box, 4326);
  double xmin, xmax, ymax;
  bool found = stbox_xmin(res, &xmin) && stbox_xmax(res, &xmax) &&
    stbox_ymax(res, &ymax);
  assert(found);
  assert(xmin == -180.0 && xmax == 180.0 && ymax == 90.0);
  meos_free(box); meos_free(res);

  /* The longitudes of the whole world stay those of one turn */
  box = stbox_make(true, false, false, 4326, -180.0, 180.0, -90.0, 90.0, 0.0,
    0.0, NULL);
  res = stbox_transform(box, 4269);
  found = stbox_xmin(res, &xmin) && stbox_xmax(res, &xmax);
  assert(found);
  assert(xmin > -181.0 && xmax < 181.0);
  meos_free(box); meos_free(res);

  /* A box with a period alone takes the SRID, whatever the position (0,0) */
  box = stbox_in("SRID=27200;STBOX T([2001-01-01,2001-01-02])");
  res = stbox_transform(box, 4326);
  assert(res && ! stbox_hasx(res) && stbox_hast(res));
  meos_free(box); meos_free(res);

  /* A box without a position in the map is an error */
  box = stbox_make(true, false, false, 6932, 20000000, 21000000, 20000000,
    21000000, 0.0, 0.0, NULL);
  res = stbox_transform(box, 4326);
  assert(res == NULL && meos_errno() != 0);
  meos_errno_reset();
  meos_free(box);

  /* The box of a position is the box of its transform */
  GSERIALIZED *gs = geompoint_make2d(4326, 4.35, 50.85);
  GSERIALIZED *gs_res = geo_transform(gs, 3812);
  STBox *position = geo_to_stbox(gs_res);
  box = geo_to_stbox(gs);
  res = stbox_transform(box, 3812);
  assert(stbox_eq(res, position));
  meos_free(gs); meos_free(gs_res); meos_free(position);
  meos_free(box); meos_free(res);

  meos_finalize();
  printf("box_transform_test: OK\n");
  return EXIT_SUCCESS;
}
