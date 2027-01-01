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
 * @brief A simple program that tests trgeometry_in(), the public MEOS entry
 * point for reading a temporal rigid geometry from its text representation
 * @details A trgeometry value carries a leading reference geometry ahead of
 * its
 * temporal (pose) part. This test exercises trgeometry_in() directly on a
 * well-formed value and checks that the result round-trips through
 * trgeometry_out(). It also exercises the restriction of a trgeometry to a
 * base value and to a set of base values, whose base values are poses, and
 * the construction of a trgeometry with gaps, which leaves nothing allocated
 * once its result is freed.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o trgeo_test trgeo_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <float.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>
#include <meos_pose.h>
#include <meos_rgeo.h>

/*
 * Counting allocator, which serves every block from the C library's malloc
 * and frees it with its free, so a block it serves and one the default
 * allocator serves are freed alike and it can be installed for a stretch of
 * the program: the bytes a constructor leaves allocated once its result is
 * freed are the tracked live bytes
 */
static size_t live_bytes = 0;

static void *
counting_malloc(size_t size)
{
  void *p = malloc(size);
  if (p)
    live_bytes += malloc_usable_size(p);
  return p;
}

static void *
counting_realloc(void *ptr, size_t size)
{
  size_t old = ptr ? malloc_usable_size(ptr) : 0;
  void *p = realloc(ptr, size);
  if (p)
  {
    live_bytes += malloc_usable_size(p);
    live_bytes -= old;
  }
  return p;
}

static void
counting_free(void *ptr)
{
  if (ptr)
  {
    live_bytes -= malloc_usable_size(ptr);
    free(ptr);
  }
}

/* Main program */
int main(void)
{
  size_t size_out;
  /* Initialize MEOS, using the noexit error handler so a parse failure
   * returns NULL instead of exiting the process */
  meos_initialize();
  meos_initialize_noexit_error_handler();
  meos_initialize_timezone("UTC");

  int result = 0;

  /* Well-formed trgeometry value: a reference geometry followed by the
   * ';'-delimited temporal (pose) part */
  const char *trgeo1_in =
    "Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 2),0.5)@2001-01-01";

  /* Temporal *trgeometry_in(const char *str); */
  Temporal *trgeo1 = trgeometry_in(trgeo1_in);
  if (! trgeo1)
  {
    printf("FAILED: trgeometry_in(%s) returned NULL\n", trgeo1_in);
    result = 1;
  }
  else
  {
    /* char *trgeometry_out(const Temporal *temp, int maxdd, size_t *size_out); */
    char *trgeo1_out = trgeometry_out(trgeo1, 15, &size_out);
    printf("trgeometry_in(%s): %s\n", trgeo1_in, trgeo1_out);

    /* Round-trip: parse the rendered representation again and check that
     * rendering it a second time yields the same string */
    Temporal *trgeo2 = trgeometry_in(trgeo1_out);
    if (! trgeo2)
    {
      printf("FAILED: trgeometry_in(%s) (round-trip) returned NULL\n",
        trgeo1_out);
      result = 1;
    }
    else
    {
      char *trgeo2_out = trgeometry_out(trgeo2, 15, &size_out);
      if (strcmp(trgeo1_out, trgeo2_out) != 0)
      {
        printf("FAILED: round-trip mismatch: %s != %s\n", trgeo1_out,
          trgeo2_out);
        result = 1;
      }
      else
        printf("OK: trgeometry_in/trgeometry_out round-trip matches\n");
      meos_free(trgeo2); meos_free(trgeo2_out);
    }
    meos_free(trgeo1); meos_free(trgeo1_out);
  }

  /* The base values of a trgeometry are poses, so it is restricted to a set
   * of poses */
  static const char *trgeo3_in =
    "Polygon((0 0,1 0,1 1,0 1,0 0));"
    "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02, "
    "Pose(Point(20 0),0)@2001-01-03]";
  static const char *at_expected =
    "POLYGON((0 0,1 0,1 1,0 1,0 0));"
    "{[Pose(POINT(10 0),0)@2001-01-02 00:00:00+00]}";

  Temporal *trgeo3 = trgeometry_in(trgeo3_in);
  Set *poseset1 = poseset_in("{\"Pose(Point(10 0),0)\"}");
  if (! trgeo3 || ! poseset1)
  {
    printf("FAILED: could not build the trgeometry and the poseset\n");
    result = 1;
  }
  else
  {
    /* Restricting to a pose the value takes keeps the instant at which it
     * takes it, with the reference geometry back on the result */
    meos_errno_reset();
    Temporal *at = temporal_at_values(trgeo3, poseset1);
    if (! at)
    {
      printf("FAILED: temporal_at_values returned NULL, errno %d\n",
        meos_errno());
      result = 1;
    }
    else
    {
      char *at_out = trgeometry_as_text(at, 6, &size_out);
      if (strcmp(at_out, at_expected) != 0)
      {
        printf("FAILED: temporal_at_values: %s != %s\n", at_out,
          at_expected);
        result = 1;
      }
      else
        printf("OK: temporal_at_values(trgeometry, poseset): %s\n", at_out);
      meos_free(at); meos_free(at_out);
    }

    /* The complement keeps everything else, and the two together give back the
     * time of the value */
    meos_errno_reset();
    Temporal *minus = temporal_minus_values(trgeo3, poseset1);
    if (! minus)
    {
      printf("FAILED: temporal_minus_values returned NULL, errno %d\n",
        meos_errno());
      result = 1;
    }
    else
    {
      char *minus_out = trgeometry_as_text(minus, 6, &size_out);
      printf("OK: temporal_minus_values(trgeometry, poseset): %s\n",
        minus_out);
      meos_free(minus); meos_free(minus_out);
    }

    /* A set of another base type is rejected, rather than reaching the
     * restriction and being rejected there */
    Set *geomset1 = geomset_in("{\"Point(0 0)\", \"Point(1 1)\"}");
    meos_errno_reset();
    Temporal *bad = temporal_at_values(trgeo3, geomset1);
    if (bad || meos_errno() == 0)
    {
      printf("FAILED: temporal_at_values accepted a geomset\n");
      result = 1;
    }
    else
      printf("OK: temporal_at_values(trgeometry, geomset) rejected, "
        "errno %d\n", meos_errno());
    meos_free(bad); meos_free(geomset1);
    meos_errno_reset();

    /* The singular restrictions take a base value, that is, a pose */
    Pose *pose1 = pose_in("Pose(Point(10 0),0)");
    meos_errno_reset();
    Temporal *at_value = trgeometry_at_value(trgeo3, pose1);
    if (! at_value)
    {
      printf("FAILED: trgeometry_at_value returned NULL, errno %d\n",
        meos_errno());
      result = 1;
    }
    else
    {
      char *at_value_out = trgeometry_as_text(at_value, 6, &size_out);
      if (strcmp(at_value_out, at_expected) != 0)
      {
        printf("FAILED: trgeometry_at_value: %s != %s\n", at_value_out,
          at_expected);
        result = 1;
      }
      else
        printf("OK: trgeometry_at_value(trgeometry, pose): %s\n",
          at_value_out);
      meos_free(at_value); meos_free(at_value_out);
    }

    /* The complement keeps everything else */
    meos_errno_reset();
    Temporal *minus_value = trgeometry_minus_value(trgeo3, pose1);
    if (! minus_value)
    {
      printf("FAILED: trgeometry_minus_value returned NULL, errno %d\n",
        meos_errno());
      result = 1;
    }
    else
    {
      char *minus_value_out = trgeometry_as_text(minus_value, 6, &size_out);
      printf("OK: trgeometry_minus_value(trgeometry, pose): %s\n",
        minus_value_out);
      meos_free(minus_value); meos_free(minus_value_out);
    }

    /* A temporal value of another type is rejected */
    Temporal *tpose1 = trgeometry_to_tpose(trgeo3);
    meos_errno_reset();
    Temporal *bad_value = trgeometry_at_value(tpose1, pose1);
    if (bad_value || meos_errno() == 0)
    {
      printf("FAILED: trgeometry_at_value accepted a temporal pose\n");
      result = 1;
    }
    else
      printf("OK: trgeometry_at_value(tpose, pose) rejected, errno %d\n",
        meos_errno());
    meos_free(bad_value); meos_free(tpose1); meos_free(pose1);
    meos_errno_reset();
  }
  meos_free(trgeo3); meos_free(poseset1);

  /* The nearest approach distance answers the sentinel of its return type
   * where the temporal distance underneath it is not computed, rather than
   * reading a value that is not there. Three inputs reach that: a geometry
   * whose type the distance does not support, and a three-dimensional body
   * against a point and against a box, which the planar computation declines */
  static const char *trgeo4_in =
    "Polygon((0 0,1 0,1 1,0 1,0 0));"
    "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2 0),0)@2001-01-02]";
  static const char *trgeo5_in =
    "PolyhedralSurface(((0 0 0,0 1 0,1 1 0,1 0 0,0 0 0)));"
    "[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, Pose(Point(2 0 0),1,0,0,0)@2001-01-02]";

  Temporal *trgeo4 = trgeometry_in(trgeo4_in);
  Temporal *trgeo5 = trgeometry_in(trgeo5_in);
  GSERIALIZED *curve = geom_in("CircularString(9 9,10 10,11 9)", -1);
  GSERIALIZED *point3d = geom_in("Point(9 9 9)", -1);
  GSERIALIZED *point2d = geom_in("Point(9 9)", -1);
  STBox *box3d = stbox_in("STBOX ZT(((5,5,5),(6,6,6)),[2001-01-01, 2001-01-02])");
  if (! trgeo4 || ! trgeo5 || ! curve || ! point3d || ! point2d || ! box3d)
  {
    printf("FAILED: could not build the nearest approach distance arguments\n");
    result = 1;
  }
  else
  {
    meos_errno_reset();
    if (nad_trgeometry_geo(trgeo4, curve) != -1.0 || meos_errno() == 0)
    {
      printf("FAILED: nad_trgeometry_geo(trgeometry, curve)\n");
      result = 1;
    }
    else
      printf("OK: nad_trgeometry_geo(trgeometry, collection) answers the "
        "sentinel, errno %d\n", meos_errno());

    meos_errno_reset();
    if (nad_trgeometry_geo(trgeo5, point3d) != -1.0 || meos_errno() == 0)
    {
      printf("FAILED: nad_trgeometry_geo(3D trgeometry, 3D point)\n");
      result = 1;
    }
    else
      printf("OK: nad_trgeometry_geo(3D trgeometry, 3D point) answers the "
        "sentinel, errno %d\n", meos_errno());

    meos_errno_reset();
    if (nad_trgeometry_stbox(trgeo5, box3d) != -1.0 || meos_errno() == 0)
    {
      printf("FAILED: nad_trgeometry_stbox(3D trgeometry, 3D box)\n");
      result = 1;
    }
    else
      printf("OK: nad_trgeometry_stbox(3D trgeometry, 3D box) answers the "
        "sentinel, errno %d\n", meos_errno());

    /* A computable distance still answers it */
    meos_errno_reset();
    double nad = nad_trgeometry_geo(trgeo4, point2d);
    if (nad == -1.0 || meos_errno() != 0)
    {
      printf("FAILED: nad_trgeometry_geo(trgeometry, point) answered the "
        "sentinel, errno %d\n", meos_errno());
      result = 1;
    }
    else
      printf("OK: nad_trgeometry_geo(trgeometry, point): %g\n", nad);
    meos_errno_reset();
  }
  meos_free(trgeo4); meos_free(trgeo5); meos_free(curve); meos_free(point3d); meos_free(point2d);
  meos_free(box3d);

  /* The constructor accepts a polyhedral surface as a reference geometry, but
   * the temporal distance needs a convex polygon without holes.  The distance
   * of any other reference gives an error, for all subtypes */
  {
    Temporal *psurf = trgeometry_in("PolyhedralSurface(((0 0,0 1,1 1,1 0,"
      "0 0)));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2 0),0.5)@2001-01-02]");
    GSERIALIZED *away = geom_in("Point(9 9)", -1);
    if (! psurf || ! away)
    {
      printf("FAILED: the polyhedral surface witness did not parse\n");
      result = 1;
    }
    else
    {
      meos_errno_reset();
      Temporal *dist = tdistance_trgeometry_geo(psurf, away);
      if (dist != NULL || meos_errno() == 0)
      {
        printf("FAILED: tdistance_trgeometry_geo(polyhedral surface, point) "
          "answered, errno %d\n", meos_errno());
        result = 1;
      }
      else
        printf("OK: tdistance_trgeometry_geo(polyhedral surface, point) is "
          "reported, errno %d\n", meos_errno());
      /* An instant needs no walk, but it gives the same error.  Thus the
       * result does not depend on the subtype of the value */
      meos_errno_reset();
      Temporal *inst = trgeometry_in("PolyhedralSurface(((0 0,0 1,1 1,1 0,"
        "0 0)));Pose(Point(0 0),0)@2001-01-01");
      Temporal *idist = inst ? tdistance_trgeometry_geo(inst, away) : NULL;
      if (! inst || idist != NULL || meos_errno() == 0)
      {
        printf("FAILED: tdistance_trgeometry_geo(polyhedral surface instant, "
          "point) answered, errno %d\n", meos_errno());
        result = 1;
      }
      else
        printf("OK: tdistance_trgeometry_geo(polyhedral surface instant, "
          "point) is reported, errno %d\n", meos_errno());
      meos_free(idist); meos_free(inst);
    }
    meos_free(psurf); meos_free(away);
    meos_errno_reset();
  }

  /* Merging two temporal rigid geometries answers a rigid geometry, and the
   * body it answers is the body they share. A value rebuilt from instants
   * carries no reference geometry of its own, so a merge that does not attach
   * one answers a value that claims to be a rigid geometry while holding no
   * body: reading it aborts on the assertion where the build carries one, and
   * runs off the end of the value where it does not. Temporally DISJOINT
   * operands are what reaches the sequence-set path. */
  {
    const char *body = "POLYGON((0 0,1 0,1 1,0 1,0 0))";
    Temporal *m1 = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(5 0), 0.0)@2001-01-02]");
    Temporal *m2 = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(0 0), 0.0)@2001-01-04, Pose(Point(5 0), 0.0)@2001-01-05]");
    if (! m1 || ! m2)
    {
      printf("FAILED: the two rigid geometries to merge did not parse\n");
      result = 1;
    }
    else
    {
      meos_errno_reset();
      Temporal *merged = temporal_merge(m1, m2);
      if (! merged)
      {
        printf("FAILED: merging two rigid geometries answered NULL, errno "
          "%d\n", meos_errno());
        result = 1;
      }
      else
      {
        /* Reading the body is what a caller does next, and it is what a
         * bodiless answer cannot serve */
        GSERIALIZED *geo = trgeometry_geom(merged);
        char *wkt = geo ? geo_as_text(geo, 6, &size_out) : NULL;
        if (! wkt || strcmp(wkt, body) != 0)
        {
          printf("FAILED: the merged rigid geometry answers body %s, wanted "
            "%s\n", wkt ? wkt : "none", body);
          result = 1;
        }
        else
          printf("OK: merging two rigid geometries keeps the body %s\n", wkt);
        meos_free(wkt); meos_free(geo);

        /* The array form takes the same path one call along */
        Temporal *arr[2] = {m1, m2};
        meos_errno_reset();
        Temporal *marr = temporal_merge_array(arr, 2);
        GSERIALIZED *ageo = marr ? trgeometry_geom(marr) : NULL;
        char *awkt = ageo ? geo_as_text(ageo, 6, &size_out) : NULL;
        if (! awkt || strcmp(awkt, body) != 0)
        {
          printf("FAILED: merging an array of rigid geometries answers body "
            "%s, wanted %s\n", awkt ? awkt : "none", body);
          result = 1;
        }
        else
          printf("OK: merging an array of rigid geometries keeps the body\n");
        meos_free(awkt); meos_free(ageo); meos_free(marr);
        meos_free(merged);
      }
    }
    meos_free(m1); meos_free(m2);
    meos_errno_reset();
  }

  /* Inserting one temporal rigid geometry into another, and updating one with
   * another, answer a rigid geometry carrying the body the two share. Two
   * values carrying DIFFERENT bodies combine into nothing, since the result
   * carries a single one */
  {
    const char *body = "POLYGON((0 0,1 0,1 1,0 1,0 0))";
    Temporal *i1 = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(5 0), 0.0)@2001-01-02]");
    Temporal *i2 = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(0 0), 0.0)@2001-01-04, Pose(Point(5 0), 0.0)@2001-01-05]");
    Temporal *i3 = trgeometry_in("Polygon((0 0,2 0,2 2,0 2,0 0));"
      "[Pose(Point(0 0), 0.0)@2001-01-04, Pose(Point(5 0), 0.0)@2001-01-05]");
    if (! i1 || ! i2 || ! i3)
    {
      printf("FAILED: the rigid geometries to insert did not parse\n");
      result = 1;
    }
    else
    {
      meos_errno_reset();
      Temporal *ins = temporal_insert(i1, i2, true);
      GSERIALIZED *igeo = ins ? trgeometry_geom(ins) : NULL;
      char *iwkt = igeo ? geo_as_text(igeo, 6, &size_out) : NULL;
      if (! iwkt || strcmp(iwkt, body) != 0)
      {
        printf("FAILED: inserting a rigid geometry answers body %s, wanted "
          "%s\n", iwkt ? iwkt : "none", body);
        result = 1;
      }
      else
        printf("OK: inserting a rigid geometry keeps the body\n");
      meos_free(iwkt); meos_free(igeo); meos_free(ins);

      meos_errno_reset();
      Temporal *upd = temporal_update(i1, i2, true);
      GSERIALIZED *ugeo = upd ? trgeometry_geom(upd) : NULL;
      char *uwkt = ugeo ? geo_as_text(ugeo, 6, &size_out) : NULL;
      if (! uwkt || strcmp(uwkt, body) != 0)
      {
        printf("FAILED: updating a rigid geometry answers body %s, wanted "
          "%s\n", uwkt ? uwkt : "none", body);
        result = 1;
      }
      else
        printf("OK: updating a rigid geometry keeps the body\n");
      meos_free(uwkt); meos_free(ugeo); meos_free(upd);

      /* Two different bodies do not combine, and say so rather than answering
       * a value that carries neither */
      meos_errno_reset();
      Temporal *bad = temporal_insert(i1, i3, true);
      if (bad)
      {
        printf("FAILED: inserting a rigid geometry of another body answered "
          "a value\n");
        result = 1;
        meos_free(bad);
      }
      else
        printf("OK: two rigid geometries of different bodies do not insert\n");
    }
    meos_free(i1); meos_free(i2); meos_free(i3);
    meos_errno_reset();
  }

  /* Constructing a temporal rigid geometry with gaps answers one sequence per
   * stretch between two gaps, by time or by distance, and leaves nothing
   * allocated once the result is freed. Instants out of time order answer
   * NULL. The bytes left are counted on every case: under the counting
   * allocator, the first call fills the caches a later call reuses, and the
   * second call leaves the live bytes as it found them, the points whose
   * distance a gap by distance measures included, since liblwgeom allocates
   * them with the allocator of MEOS */
  {
    GSERIALIZED *gbody = geom_in("Polygon((0 0,1 0,1 1,0 1,0 0))", -1);
    Interval *gap = interval_in("2 days", -1);
    const double xs[5] = {0, 1, 20, 21, 50};
    const char *ts[5] = {"2001-01-01", "2001-01-02", "2001-01-05",
      "2001-01-06", "2001-01-09"};
    TInstant *ginsts[5];
    for (int i = 0; i < 5; i++)
    {
      Pose *pose = pose_make_2d(xs[i], 0.0, 0.0, false, 0);
      ginsts[i] = trgeometryinst_make(gbody, pose, timestamptz_in(ts[i], -1));
      meos_free(pose);
    }
    /* Each case: the gap interval, the gap distance, the sequences wanted */
    const Interval *maxts[3] = {gap, NULL, gap};
    const double maxdists[3] = {0.0, 5.0, 5.0};
    const int wanted[3] = {3, 3, 3};
    for (int c = 0; c < 3; c++)
    {
      meos_initialize_allocator(counting_malloc, counting_realloc,
        counting_free);
      TSequenceSet *warm = trgeometryseqset_make_gaps(gbody, ginsts, 5,
        LINEAR, maxts[c], maxdists[c]);
      meos_free(warm);
      size_t before = live_bytes;
      TSequenceSet *ss = trgeometryseqset_make_gaps(gbody, ginsts, 5, LINEAR,
        maxts[c], maxdists[c]);
      int nseqs = ss ? temporal_num_sequences((Temporal *) ss) : -1;
      meos_free(ss);
      meos_initialize_allocator(NULL, NULL, NULL);
      long left = (long) (live_bytes - before);
      if (nseqs != wanted[c] || left != 0)
      {
        printf("FAILED: constructing a rigid geometry with gaps (case %d) "
          "answers %d sequences and leaves %ld bytes, wanted %d and 0\n", c,
          nseqs, left, wanted[c]);
        result = 1;
      }
      else
        printf("OK: constructing a rigid geometry with gaps (case %d) answers "
          "%d sequences and leaves nothing allocated\n", c, nseqs);
    }
    /* Instants out of time order */
    TInstant *swapped[3] = {ginsts[0], ginsts[2], ginsts[1]};
    meos_errno_reset();
    TSequenceSet *bad = trgeometryseqset_make_gaps(gbody, swapped, 3, LINEAR,
      gap, 0.0);
    if (bad)
    {
      printf("FAILED: constructing a rigid geometry with gaps from instants "
        "out of time order answered a value\n");
      result = 1;
      meos_free(bad);
    }
    else
      printf("OK: instants out of time order construct no rigid geometry "
        "with gaps\n");
    meos_errno_reset();
    for (int i = 0; i < 5; i++)
      meos_free(ginsts[i]);
    meos_free(gap); meos_free(gbody);
  }

  /* A temporal rigid geometry in 2D reads a 3D operand in 2D */
  {
    Temporal *body = trgeometry_in(trgeo1_in);
    GSERIALIZED *g2 = geom_in("Point(9 9)", -1);
    GSERIALIZED *g3 = geom_in("Point(9 9 5)", -1);
    Temporal *pt2 = tgeompoint_in("Point(9 9)@2001-01-01");
    Temporal *pt3 = tgeompoint_in("Point(9 9 5)@2001-01-01");
    double dg = nad_trgeometry_geo(body, g2);
    double dp = nad_trgeometry_tpoint(body, pt2);
    if (dg <= 0.0 || nad_trgeometry_geo(body, g3) != dg || dp <= 0.0 ||
        nad_trgeometry_tpoint(body, pt3) != dp || meos_errno() != 0)
    {
      printf("FAILED: a 3D operand of a temporal rigid geometry\n");
      result = 1;
    }
    meos_free(body); meos_free(g2); meos_free(g3); meos_free(pt2); meos_free(pt3);
  }

  /* Two bodies are one where every coordinate is equal: merging bodies a
   * vertex of which differs by 1e-10, or surfaces of which one has fewer
   * faces, in either order, is refused, and 0 and -0 are one vertex */
  {
    const char *pairs[][2] = {
      {"Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01",
       "Polygon((0 0,1.0000000001 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-02"},
      {"PolyhedralSurface Z(((0 0 0,1 0 0,1 1 0,0 0 0)),((0 0 0,1 1 0,0 1 0,0 0 0)));"
         "Pose(Point(0 0 0),1,0,0,0)@2001-01-01",
       "PolyhedralSurface Z(((0 0 0,1 0 0,1 1 0,0 0 0)));"
         "Pose(Point(0 0 0),1,0,0,0)@2001-01-02"},
      {"PolyhedralSurface Z(((0 0 0,1 0 0,1 1 0,0 0 0)));"
         "Pose(Point(0 0 0),1,0,0,0)@2001-01-01",
       "PolyhedralSurface Z(((0 0 0,1 0 0,1 1 0,0 0 0)),((0 0 0,1 1 0,0 1 0,0 0 0)));"
         "Pose(Point(0 0 0),1,0,0,0)@2001-01-02"},
      {"Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01",
       "Polygon((-0 0,1 0,1 1,0 1,-0 0));Pose(Point(0 0),0)@2001-01-02"} };
    const bool merges[] = {false, false, false, true};
    for (int i = 0; i < 4; i++)
    {
      Temporal *a = trgeometry_in(pairs[i][0]);
      Temporal *b = trgeometry_in(pairs[i][1]);
      meos_errno_reset();
      Temporal *m = temporal_merge(a, b);
      bool merged = m != NULL && meos_errno() == 0;
      if (merged != merges[i])
      {
        printf("FAILED: merging the bodies of pair %d %s\n", i,
          merged ? "answers" : "is refused");
        result = 1;
      }
      meos_free(a); meos_free(b); meos_free(m);
      meos_errno_reset();
    }
  }

  /* The restriction of a body with holes in linear motion reads its holes:
   * the small square lies in the hole until 02:24 and leaves the body at
   * 06:00. The united traversed area of a body with holes that translates is
   * what its placements and the edges of its rings sweep, the point (2 2) in
   * the hole of the first placement crossed by a wall; in step interpolation
   * it answers */
  {
    const char *holed = "Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));"
      "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]";
    const char *holed_step = "Interp=Step;Polygon((0 0,4 0,4 4,0 4,0 0),"
      "(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, "
      "Pose(Point(10 0),0)@2001-01-02]";
    Temporal *lin = trgeometry_in(holed), *step = trgeometry_in(holed_step);
    GSERIALIZED *inner = geom_in("Polygon((2 2,2.5 2,2.5 2.5,2 2.5,2 2))", -1);
    GSERIALIZED *hole = geom_in("Point(2 2)", -1);
    GSERIALIZED *past = geom_in("Point(15 2)", -1);
    meos_errno_reset();
    Temporal *at = trgeometry_at_geom(lin, inner);
    bool read = at && meos_errno() == 0 &&
      temporal_start_timestamptz(at) ==
        timestamptz_in("2001-01-01 02:24:00", -1) &&
      temporal_end_timestamptz(at) == timestamptz_in("2001-01-01 06:00:00", -1);
    meos_errno_reset();
    GSERIALIZED *area = trgeometry_traversed_area(lin, true);
    bool swept = area && meos_errno() == 0 && geom_covers(area, hole) &&
      ! geom_covers(area, past);
    meos_errno_reset();
    GSERIALIZED *area_step = trgeometry_traversed_area(step, true);
    if (! read || ! swept || ! area_step || meos_errno() != 0)
    {
      printf("FAILED: a body with holes in linear motion is restricted by its "
        "exterior ring alone, or its united traversed area is not its sweep\n");
      result = 1;
    }
    meos_free(lin); meos_free(step); meos_free(inner); meos_free(hole); meos_free(past); meos_free(at);
    meos_free(area); meos_free(area_step);
    meos_errno_reset();
  }

  /* The united traversed area of a value with Z is the ground it covers: a
   * cube translating covers the corridor between its placements, a cube in
   * step interpolation its placements on the ground, with no Z, and a body
   * turning in linear motion is refused */
  {
#define TRGEO_TEST_CUBE "PolyhedralSurface Z(((0 0 0,0 1 0,1 1 0,1 0 0,0 0 0))," \
  "((0 0 1,1 0 1,1 1 1,0 1 1,0 0 1)),((0 0 0,1 0 0,1 0 1,0 0 1,0 0 0))," \
  "((1 0 0,1 1 0,1 1 1,1 0 1,1 0 0)),((1 1 0,0 1 0,0 1 1,1 1 1,1 1 0))," \
  "((0 1 0,0 0 0,0 0 1,0 1 1,0 1 0)))"
#define TRGEO_TEST_POSES "[Pose(Point Z(0 0 0),1,0,0,0)@2001-01-01, " \
  "Pose(Point Z(4 2 1),1,0,0,0)@2001-01-03]"
    Temporal *lin = trgeometry_in(TRGEO_TEST_CUBE ";" TRGEO_TEST_POSES);
    Temporal *step = trgeometry_in("Interp=Step;" TRGEO_TEST_CUBE ";"
      TRGEO_TEST_POSES);
    Temporal *turn = trgeometry_in("Polygon Z((0 0 0,1 0 0,1 1 0,0 1 0,0 0 0));"
      "[Pose(Point Z(0 0 0),1,0,0,0)@2001-01-01, "
      "Pose(Point Z(4 0 0),0,0,0,1)@2001-01-03]");
#undef TRGEO_TEST_CUBE
#undef TRGEO_TEST_POSES
    GSERIALIZED *mid = geom_in("Point(2.5 1.5)", -1);
    meos_errno_reset();
    GSERIALIZED *area = trgeometry_traversed_area(lin, true);
    GSERIALIZED *area_step = trgeometry_traversed_area(step, true);
    bool corridor = area && geom_covers(area, mid);
    bool ground = area_step && ! FLAGS_GET_Z(area_step->gflags) &&
      ! geom_covers(area_step, mid);
    int err = meos_errno();
    GSERIALIZED *area_turn = trgeometry_traversed_area(turn, true);
    if (! corridor || ! ground || err != 0 || area_turn ||
        meos_errno() == 0)
    {
      printf("FAILED: the united traversed area of a value with Z is not the "
        "ground it covers\n");
      result = 1;
    }
    meos_free(lin); meos_free(step); meos_free(turn); meos_free(mid); meos_free(area); meos_free(area_step);
    meos_free(area_turn);
    meos_errno_reset();
  }

  /* The united traversed area of a sequence set covers what each sequence
   * sweeps and nothing in the gap between them */
  {
    Temporal *set = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02], "
      "[Pose(Point(5 0),0)@2001-01-03, Pose(Point(6 0),0)@2001-01-04]}");
    GSERIALIZED *in1 = geom_in("Point(1.5 0.5)", -1);
    GSERIALIZED *in2 = geom_in("Point(6.5 0.5)", -1);
    GSERIALIZED *gap = geom_in("Point(3.5 0.5)", -1);
    GSERIALIZED *area = trgeometry_traversed_area(set, true);
    if (! area || ! geom_covers(area, in1) || ! geom_covers(area, in2) ||
        geom_covers(area, gap))
    {
      printf("FAILED: the united traversed area of a sequence set covers a "
        "gap between its sequences\n");
      result = 1;
    }
    meos_free(set); meos_free(in1); meos_free(in2); meos_free(gap); meos_free(area);
    meos_errno_reset();
  }

  /* The relationships of a temporal rigid geometry read a 3D geometry in 2D,
   * as its distances do, in linear and in step interpolation */
  {
    const char *bodies[] = {
      "Polygon((0 0,1 0,1 1,0 1,0 0));"
        "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]",
      "Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, "
        "Pose(Point(2 0),0)@2001-01-03, Pose(Point(4 0),0)@2001-01-05]" };
    const char *geos2[] = { "Point(2.5 0.5)", "Point(9 9)" };
    const char *geos3[] = { "Point(2.5 0.5 7)", "Point(9 9 7)" };
    for (int i = 0; i < 2; i++)
    {
      Temporal *body = trgeometry_in(bodies[i]);
      for (int j = 0; j < 2; j++)
      {
        GSERIALIZED *g2 = geom_in(geos2[j], -1);
        GSERIALIZED *g3 = geom_in(geos3[j], -1);
        Temporal *ti2 = tintersects_trgeometry_geo(body, g2);
        Temporal *ti3 = tintersects_trgeometry_geo(body, g3);
        Temporal *td2 = tdisjoint_trgeometry_geo(body, g2);
        Temporal *td3 = tdisjoint_trgeometry_geo(body, g3);
        Temporal *tw2 = tdwithin_trgeometry_geo(body, g2, 0.1);
        Temporal *tw3 = tdwithin_trgeometry_geo(body, g3, 0.1);
        int ei2 = eintersects_trgeometry_geo(body, g2);
        if (ei2 != (j == 0 ? 1 : 0) ||
            eintersects_trgeometry_geo(body, g3) != ei2 ||
            aintersects_trgeometry_geo(body, g3) !=
              aintersects_trgeometry_geo(body, g2) ||
            edisjoint_trgeometry_geo(body, g3) !=
              edisjoint_trgeometry_geo(body, g2) ||
            adisjoint_trgeometry_geo(body, g3) !=
              adisjoint_trgeometry_geo(body, g2) ||
            edwithin_trgeometry_geo(body, g3, 0.1) !=
              edwithin_trgeometry_geo(body, g2, 0.1) ||
            adwithin_trgeometry_geo(body, g3, 20.0) !=
              adwithin_trgeometry_geo(body, g2, 20.0) ||
            ! ti2 || ! ti3 || ! temporal_eq(ti2, ti3) ||
            ! td2 || ! td3 || ! temporal_eq(td2, td3) ||
            ! tw2 || ! tw3 || ! temporal_eq(tw2, tw3) || meos_errno() != 0)
        {
          printf("FAILED: a relationship of a temporal rigid geometry and the "
            "3D geometry %s\n", geos3[j]);
          result = 1;
        }
        meos_free(g2); meos_free(g3); meos_free(ti2); meos_free(ti3); meos_free(td2); meos_free(td3);
        meos_free(tw2); meos_free(tw3);
        meos_errno_reset();
      }
      meos_free(body);
    }
  }

  /* The temporal contains, covers and touches of a square that goes through a
   * region in linear motion, the region being given as a geometry and as a
   * body at rest: inside it from a quarter to five eighths of the day, and
   * touching it when it reaches it and when it leaves it */
  {
    Temporal *body = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]");
    Temporal *still = trgeometry_in("Polygon((0 -1,4 -1,4 2,0 2,0 -1));"
      "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]");
    GSERIALIZED *region = geom_in("Polygon((0 -1,4 -1,4 2,0 2,0 -1))", -1);
    Temporal *inside = tbool_in("{[f@2001-01-01, t@2001-01-01 06:00:00, "
      "t@2001-01-01 15:00:00], (f@2001-01-01 15:00:00, f@2001-01-02]}");
    Temporal *never = tbool_in("[f@2001-01-01, f@2001-01-02]");
    Temporal *reach = tbool_in("{[f@2001-01-01, t@2001-01-01 03:00:00], "
      "(f@2001-01-01 03:00:00, t@2001-01-01 18:00:00], "
      "(f@2001-01-01 18:00:00, f@2001-01-02]}");
    Temporal *rels[] = {
      tcontains_geo_trgeometry(region, body), inside,
      tcontains_trgeometry_geo(body, region), never,
      tcontains_trgeometry_trgeometry(still, body), inside,
      tcovers_geo_trgeometry(region, body), inside,
      tcovers_trgeometry_geo(body, region), never,
      tcovers_trgeometry_trgeometry(still, body), inside,
      ttouches_geo_trgeometry(region, body), reach,
      ttouches_trgeometry_geo(body, region), reach,
      ttouches_trgeometry_trgeometry(still, body), reach };
    for (int i = 0; i < 18; i += 2)
    {
      if (! rels[i] || ! temporal_eq(rels[i], rels[i + 1]))
      {
        printf("FAILED: temporal relationship %d of a body in linear "
          "motion\n", i / 2);
        result = 1;
      }
      meos_free(rels[i]);
    }
    if (ecovers_geo_trgeometry(region, body) != 1 ||
        acovers_geo_trgeometry(region, body) != 0 ||
        econtains_geo_trgeometry(region, body) != 1 ||
        acontains_geo_trgeometry(region, body) != 0 ||
        ecovers_trgeometry_geo(body, region) != 0 ||
        etouches_trgeometry_geo(body, region) != 1 ||
        atouches_trgeometry_geo(body, region) != 0 || meos_errno() != 0)
    {
      printf("FAILED: an ever or always relationship of a body in linear "
        "motion\n");
      result = 1;
    }
    meos_free(body); meos_free(still); meos_free(region);
    meos_free(inside); meos_free(never); meos_free(reach);
    meos_errno_reset();
  }

  /* A region with holes restricts a body in step interpolation by its
   * placements, the hole read as outside, and a body in linear interpolation
   * by its motion: it is inside the hole from 38.4 to 57.6 hours on, and
   * touches the region at these two instants */
  {
    const char *step = "Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2.5 0),0)@2001-01-03, "
      "Pose(Point(5 0),0)@2001-01-05]";
    const char *lin = "Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 0),0)@2001-01-05]";
    Temporal *tstep = trgeometry_in(step), *tlin = trgeometry_in(lin);
    GSERIALIZED *region = geom_in("Polygon((0 -2,6 -2,6 2,0 2,0 -2),"
      "(2 -1,4 -1,4 1.5,2 1.5,2 -1))", -1);
    meos_errno_reset();
    Temporal *at = trgeometry_at_geom(tstep, region);
    int err_step = meos_errno();
    meos_errno_reset();
    Temporal *at_lin = trgeometry_at_geom(tlin, region);
    int err_lin = meos_errno();
    SpanSet *ss = at ? temporal_time(at) : NULL;
    int count = ss ? spanset_num_spans(ss) : -1;
    SpanSet *ss_lin = at_lin ? temporal_time(at_lin) : NULL;
    SpanSet *ss_true = tstzspanset_in("{[2001-01-01, 2001-01-02 14:24:00], "
      "[2001-01-03 09:36:00, 2001-01-05]}");
    if (! at || err_step != 0 || count != 2 || ! ss_lin || err_lin != 0 ||
        ! spanset_eq(ss_lin, ss_true))
    {
      printf("FAILED: a region with holes is not read by the restriction of "
        "a body in step or in linear interpolation\n");
      result = 1;
    }
    meos_free(ss_lin); meos_free(ss_true);
    meos_free(tstep); meos_free(tlin); meos_free(region); meos_free(at); meos_free(at_lin); meos_free(ss);
    meos_errno_reset();
  }

  /* A body in linear motion meets a box where its distance to it is zero: a
   * box flat in x from the first instant to a quarter of the day, and a box
   * touched on its border at the first instant alone */
  {
    Temporal *flat = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(3 0),0)@2001-01-01, Pose(Point(7 2),0)@2001-01-02]");
    Temporal *touch = trgeometry_in("Polygon((0 0,1 0,1 1,0 1,0 0));"
      "[Pose(Point(4 1),0)@2001-01-01, Pose(Point(2 -3),0)@2001-01-02]");
    STBox *b1 = stbox_in("STBOX X((4,0),(4,3))");
    STBox *b2 = stbox_in("STBOX X((5,1),(8,2))");
    Temporal *at1 = trgeometry_at_stbox(flat, b1, true);
    Temporal *at2 = trgeometry_at_stbox(touch, b2, true);
    /* A quarter of a day in microseconds */
    TimestampTz quarter = (TimestampTz) 6 * 3600 * 1000000;
    if (! at1 || temporal_end_timestamptz(at1) -
          temporal_start_timestamptz(at1) != quarter ||
        ! at2 || temporal_num_instants(at2) != 1)
    {
      printf("FAILED: a body in linear motion meeting a flat box, or touching "
        "a box at one instant, is not read\n");
      result = 1;
    }
    meos_free(flat); meos_free(touch); meos_free(b1); meos_free(b2); meos_free(at1); meos_free(at2);
  }

  /* A box is read on the dimensions it shares with a value with Z: a step
   * value against a box without Z on the plane, and a value translating at
   * z = 1 against a box flat in x as its projection to the ground, from the
   * first instant to a quarter of the day */
  {
    Temporal *step = trgeometry_in("Interp=Step;Polygon Z((0 0 0,1 0 0,"
      "1 1 0,0 1 0,0 0 0));[Pose(Point Z(0 0 2),1,0,0,0)@2001-01-01, "
      "Pose(Point Z(5 0 2),1,0,0,0)@2001-01-02]");
    Temporal *lin = trgeometry_in("Polygon Z((0 0 0,1 0 0,1 1 0,0 1 0,"
      "0 0 0));[Pose(Point Z(3 0 1),1,0,0,0)@2001-01-01, "
      "Pose(Point Z(7 2 1),1,0,0,0)@2001-01-02]");
    STBox *b1 = stbox_in("STBOX X((0,0),(2,2))");
    STBox *b2 = stbox_in("STBOX X((4,0),(4,3))");
    meos_errno_reset();
    Temporal *at1 = trgeometry_at_stbox(step, b1, true);
    Temporal *at2 = trgeometry_at_stbox(lin, b2, true);
    TimestampTz quarter = (TimestampTz) 6 * 3600 * 1000000;
    if (meos_errno() != 0 || ! at1 || ! at2 ||
        temporal_end_timestamptz(at2) - temporal_start_timestamptz(at2) !=
          quarter)
    {
      printf("FAILED: a value with Z is not read on the plane against a box "
        "without Z\n");
      result = 1;
    }
    meos_free(step); meos_free(lin); meos_free(b1); meos_free(b2); meos_free(at1); meos_free(at2);
    meos_errno_reset();
  }

  /* A value in step interpolation reads back from what each writer writes,
   * the interpolation, and the SRID before it, preceding the reference
   * geometry as the parser reads them; the values are compared, not their
   * text, whose timestamps the session time zone writes */
  {
    static const char *step_in[] = {
      "Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));"
        "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2 0),0.5)@2001-01-02]",
      "SRID=3812,Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));"
        "{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2 0),0.5)@2001-01-02], "
        "[Pose(Point(3 0),1)@2001-01-03, Pose(Point(4 0),1.5)@2001-01-04]}",
    };
    for (int i = 0; i < 2; i++)
    {
      Temporal *t = trgeometry_in(step_in[i]);
      char *written[3];
      written[0] = t ? trgeometry_out(t, 15, &size_out) : NULL;
      written[1] = t ? trgeometry_as_ewkt(t, 15, &size_out) : NULL;
      /* The text writes no SRID, so it reads back the value without one */
      written[2] = (t && i == 0) ? trgeometry_as_text(t, 15, &size_out) : NULL;
      for (int k = 0; k < 3; k++)
      {
        if (k == 2 && i != 0)
          continue;
        meos_errno_reset();
        Temporal *u = written[k] ? trgeometry_in(written[k]) : NULL;
        if (! u || ! temporal_eq(t, u))
        {
          printf("FAILED: a value in step interpolation does not read back "
            "from %s\n", written[k] ? written[k] : "NULL");
          result = 1;
        }
        meos_free(u); meos_free(written[k]);
      }
      meos_free(t);
    }
    meos_errno_reset();
  }

  /* GeoJSON states no polyhedral surface, so the MF-JSON of a body that is a
   * surface writes it as the multipolygon of its faces, which is read back as
   * the surface */
  {
    Temporal *tsurf = trgeometry_in("PolyhedralSurface Z(((0 0 0,2 0 0,"
      "2 2 0,0 0 0)),((0 0 0,2 2 0,0 0 2,0 0 0)));[Pose(Point(1 1 5),1,0,0,0)"
      "@2001-01-01, Pose(Point(2 2 5),0.96,0,0,0.28)@2001-01-02]");
    size_t size;
    char *mfjson = tsurf ? temporal_as_mfjson(tsurf, 0, 0, 15, NULL, &size) :
      NULL;
    Temporal *back = mfjson ? trgeometry_from_mfjson(mfjson) : NULL;
    if (! back || ! strstr(mfjson, "\"MultiPolygon\"") ||
        ! temporal_eq(tsurf, back))
    {
      printf("FAILED: the MF-JSON of a body that is a polyhedral surface is "
        "not read back as the value\n");
      result = 1;
    }
    else
      printf("OK: the MF-JSON of a body that is a polyhedral surface is read "
        "back as the value\n");
    meos_free(tsurf); meos_free(mfjson); meos_free(back);
    meos_errno_reset();
  }

  /* A closed polyhedral surface bounds a solid: a point inside the body meets
   * it, through the text of the value as well, while an open surface is its
   * faces */
  {
    const char *closed = "PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),"
      "((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),"
      "((1 0 0,0 1 0,0 0 1,1 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01";
    const char *open = "PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),"
      "((0 0 0,0 0 1,0 1 0,0 0 0)));Pose(Point(0 0 0),1,0,0,0)@2001-01-01";
    Temporal *solid = trgeometry_in(closed);
    Temporal *faces = trgeometry_in(open);
    GSERIALIZED *inside = geom_in("Point(0.1 0.1 0.1)", -1);
    GSERIALIZED *outside = geom_in("Point(1 1 1)", -1);
    size_t len;
    char *text = trgeometry_out(solid, 15, &len);
    Temporal *back = text ? trgeometry_in(text) : NULL;
    if (eintersects_trgeometry_geo(solid, inside) != 1 ||
        eintersects_trgeometry_geo(solid, outside) != 0 ||
        eintersects_trgeometry_geo(faces, inside) != 0 ||
        ! back || eintersects_trgeometry_geo(back, inside) != 1 ||
        meos_errno() != 0)
    {
      printf("FAILED: a point inside the solid a closed surface bounds\n");
      result = 1;
    }
    meos_free(solid); meos_free(faces); meos_free(inside); meos_free(outside); meos_free(text);
    meos_free(back);
    meos_errno_reset();
  }

  /* Finalize MEOS */
  meos_finalize();

  return result;
}
