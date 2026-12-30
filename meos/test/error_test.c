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
 * @brief A program that tests the error status functions of the MEOS API
 * @details The error status is only observable once
 * #meos_initialize_noexit_error_handler is installed — the handler every
 * language binding uses, since a binding must return an exception to its host
 * rather than terminate it. The program verifies that a failing call sets
 * #meos_errno, that #meos_errno_reset clears it and returns its previous
 * value, and that #meos_errno_restore puts back a stored value, which is the
 * sequence documented for monitoring a section of code for new errors. It
 * also verifies that a notice or a warning, which accompanies an answer,
 * leaves the error number clear, and that a handler receives each message
 * with the level #errorLevel names.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o error_test error_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_internal.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>
#include <meos_h3.h>
#include <meos_pose.h>

/* Level of the last message the recording handler received */
static int errtest_level;

/* Record the level of each message, and the code of an error as a host does */
static void
errtest_record_handler(int errlevel, int errcode, const char *errmsg)
{
  (void) errmsg;
  errtest_level = errlevel;
  if (errlevel == MEOS_ERROR)
    meos_errno_set(errcode);
  return;
}

/* Main program */
int main(void)
{
  size_t size_out;
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* A fresh error status is clear */
  assert(meos_errno() == 0);

  /* A failing call sets the error status */
  Temporal *bad = tfloat_in("this is not a temporal float");
  assert(bad == NULL);
  int failed_errno = meos_errno();
  printf("errno after a failed call: %d\n", failed_errno);
  assert(failed_errno != 0);

  /* Resetting returns the previous value and clears the status */
  int previous = meos_errno_reset();
  printf("meos_errno_reset() returned %d, errno is now %d\n", previous,
    meos_errno());
  assert(previous == failed_errno);
  assert(meos_errno() == 0);

  /* A succeeding call leaves the status clear */
  Temporal *good = tfloat_in("{77@2001-01-01}");
  assert(good != NULL);
  char *good_out = temporal_out(good, 6, &size_out);
  printf("tfloat_in(\"{77@2001-01-01}\"): %s, errno %d\n", good_out,
    meos_errno());
  assert(meos_errno() == 0);

  /* Restoring puts back a stored value, so that a function which reset the
   * status to monitor a section of code can hand the caller's error back */
  meos_errno_restore(failed_errno);
  printf("meos_errno_restore(%d): errno is now %d\n", failed_errno,
    meos_errno());
  assert(meos_errno() == failed_errno);

  /* And the status can be cleared again afterwards */
  assert(meos_errno_reset() == failed_errno);
  assert(meos_errno() == 0);

  /* A value is read while an earlier error is still pending, the state a
   * binding thread is in when it does not reset the error number between
   * calls: a reader telling its own failure by the error number clears it
   * first and puts the pending one back, so a value it reads is not refused
   * for an error raised before, and the pending error stays to be read */
  assert(tfloat_in("this is not a temporal float") == NULL);
  int pending = meos_errno();
  assert(pending != 0);
  Temporal *tb = tbool_in("t@2001-01-01");
  printf("tbool_in with an error pending: %s, errno %d\n",
    tb ? "a value" : "NULL", meos_errno());
  assert(tb != NULL);
  assert(meos_errno() == pending);
  Temporal *th = th3index_in("831c02fffffffff@2001-01-01");
  printf("th3index_in with an error pending: %s, errno %d\n",
    th ? "a value" : "NULL", meos_errno());
  assert(th != NULL);
  assert(meos_errno() == pending);
  Temporal *ti = tint_in("1@2001-01-01");
  printf("tint_in with an error pending: %s, errno %d\n",
    ti ? "a value" : "NULL", meos_errno());
  assert(ti != NULL);
  assert(meos_errno() == pending);
  meos_free(tb); meos_free(th); meos_free(ti);
  meos_errno_reset();

  /* A function returning an array through a count out parameter leaves that
   * count defined when it rejects its arguments, so a caller reading the count
   * of a failed call sees no elements rather than whatever the variable held.
   * Only the noexit handler reaches this: the default one ends the process
   * inside the rejected check. The count starts at a value the functions never
   * produce, so that leaving it untouched is distinguishable from setting it. */
  int count = -559038737;
  Temporal *inst = tint_in("1@2001-01-01");
  assert(inst != NULL);
  meos_errno_reset();
  /* temporal_segments takes a sequence (set), so an instant is rejected */
  assert(temporal_segments(inst, &count) == NULL);
  printf("temporal_segments(instant): NULL, count %d, errno %d\n", count,
    meos_errno());
  assert(count == 0);

  count = -559038737;
  Temporal *seq = tint_in("{1@2001-01-01, 2@2001-01-02}");
  assert(seq != NULL);
  meos_errno_reset();
  /* a span count of zero is rejected */
  assert(temporal_split_n_spans(seq, 0, &count) == NULL);
  printf("temporal_split_n_spans(0): NULL, count %d, errno %d\n", count,
    meos_errno());
  assert(count == 0);

  /* The count is defined whichever argument the function rejects, not only
   * when the count itself is the one at fault, so it is checked here on a
   * rejection of another argument as well */
  count = -559038737;
  meos_errno_reset();
  assert(temporal_segments(NULL, &count) == NULL);
  printf("temporal_segments(NULL): NULL, count %d, errno %d\n", count,
    meos_errno());
  assert(count == 0);

  count = -559038737;
  Temporal *num = tint_in("{1@2001-01-01}");
  assert(num != NULL);
  meos_errno_reset();
  /* the two values must share a type, so a temporal float is rejected */
  assert(temporal_frechet_distance_path(num, good, true, &count) == NULL);
  printf("temporal_frechet_distance_path(mixed types): NULL, count %d, "
    "errno %d\n", count, meos_errno());
  assert(count == 0);

  /* A NULL count is itself rejected, rather than written through */
  meos_errno_reset();
  assert(temporal_frechet_distance_path(num, num, true, NULL) == NULL);
  printf("temporal_frechet_distance_path(count NULL): NULL, errno %d\n",
    meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);

  /* A set operation between a spatial set and a value of another frame is
   * rejected rather than answered, as every other operation mixing two
   * spatial reference systems is. The set operations of a spatial set take
   * the value through the same validity check as the rest of the library */
  Set *gset = geomset_in("{\"SRID=4326;Point(1 1)\"}");
  GSERIALIZED *other = geom_in("SRID=3812;Point(1 1)", -1);
  assert(gset != NULL); assert(other != NULL);
  meos_errno_reset();
  assert(contains_set_geo(gset, other) == false);
  printf("contains_set_geo(mixed SRID): false, errno %d\n", meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);

  /* The same holds when the two agree on the SRID but not on whether their
   * coordinates are planar or geodetic */
  GSERIALIZED *geodetic = geog_in("SRID=4326;Point(1 1)", -1);
  assert(geodetic != NULL);
  meos_errno_reset();
  assert(contains_set_geo(gset, geodetic) == false);
  printf("contains_set_geo(mixed planar/geodetic): false, errno %d\n",
    meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);

  Set *pset = poseset_in("{\"SRID=4326;Pose(Point(1 1),0.5)\"}");
  Pose *pose_other = pose_in("SRID=3812;Pose(Point(1 1),0.5)");
  assert(pset != NULL); assert(pose_other != NULL);
  meos_errno_reset();
  assert(contains_set_pose(pset, pose_other) == false);
  printf("contains_set_pose(mixed SRID): false, errno %d\n", meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);

  /* The binary of a collection one of whose members has a type that is none, or
   * dimensions that are not its own, has no serialized form: it is refused with
   * the error of liblwgeom, and no value holding what the reader left unwritten
   * comes out of it */
  const char *formless[] = {
    /* A collection with Z of a member of type 353 */
    "010700008001000000016101008001000000010f000080",
    /* A collection with Z of a point without Z */
    "0107000080010000000101000000000000000000f03f0000000000000040",
    /* A polyhedral surface with Z of a face with M */
    "010F0000800100000001030000400100000004000000"
    "000000000000000000000000000000000000000000000000"
    "000000000000F03F00000000000000000000000000000000"
    "000000000000F03F000000000000F03F0000000000000000"
    "000000000000000000000000000000000000000000000000"};
  for (size_t i = 0; i < sizeof(formless) / sizeof(formless[0]); i++)
  {
    meos_errno_reset();
    GSERIALIZED *member = geom_in(formless[i], -1);
    printf("geom_in(member that has no form %zu): %s, errno %d\n", i,
      member ? "answered" : "refused", meos_errno());
    assert(member == NULL);
    assert(meos_errno() != 0);
  }
  /* The value of a temporal geometry is refused as the geometry is */
  meos_errno_reset();
  Temporal *formless_wkb = temporal_from_hexwkb(
    "013C001101EF030000010000000101000000000000000000F03F0000000000000040"
    "0000000000000840009C57D3C11C0000");
  printf("temporal_from_hexwkb(member that has no form): %s, errno %d\n",
    formless_wkb ? "answered" : "refused", meos_errno());
  assert(formless_wkb == NULL);
  assert(meos_errno() != 0);

  /* A geometry that GeoJSON cannot state, or a collection holding one, has no
   * GeoJSON and a temporal geometry of it no MF-JSON: the error of liblwgeom is
   * the answer, and no text of the part that was written comes out of it */
  const char *unstated[] = {
    "CircularString(0 0,1 1,2 0)",
    "PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)))",
    "GeometryCollection(Point(1 1),CircularString(0 0,1 1,2 0))",
    "GeometryCollection(GeometryCollection(Point(1 1)))"};
  for (size_t i = 0; i < sizeof(unstated) / sizeof(unstated[0]); i++)
  {
    GSERIALIZED *geom = geom_in(unstated[i], -1);
    assert(geom != NULL);
    meos_errno_reset();
    char *json = geo_as_geojson(geom, 0, 15, NULL, &size_out);
    printf("geo_as_geojson(%s): %s, errno %d\n", unstated[i],
      json ? "answered" : "refused", meos_errno());
    assert(json == NULL);
    assert(meos_errno() != 0);
    char value[256];
    for (int j = 0; j < 3; j++)
    {
      snprintf(value, sizeof(value), j == 0 ? "%s@2001-01-01" :
        (j == 1 ? "[%s@2001-01-01]" : "{[%s@2001-01-01]}"), unstated[i]);
      Temporal *temp = tgeometry_in(value);
      assert(temp != NULL);
      meos_errno_reset();
      /* Without and with the flags that lay the text out */
      for (int flags = 0; flags < 2; flags++)
      {
        char *mfjson = temporal_as_mfjson(temp, 0, flags, 15, NULL, &size_out);
        assert(mfjson == NULL);
        assert(meos_errno() != 0);
        meos_errno_reset();
      }
      meos_free(temp);
    }
    meos_free(geom);
  }

  /* A coordinate transformation PROJ cannot perform is reported by liblwgeom,
   * whose errors reach the same channel. Under the no-exit handler the caller
   * keeps its process and reads the failure from meos_errno, which is what a
   * binding needs from a foreign thread. EPSG:22300 has no operation from
   * EPSG:4326, so the transformation is declined rather than answered with the
   * original coordinates relabelled */
  GSERIALIZED *wgs84 = geom_in("SRID=4326;Point(6 51)", -1);
  assert(wgs84 != NULL);
  meos_errno_reset();
  GSERIALIZED *declined = geo_transform(wgs84, 22300);
  printf("geo_transform(4326 -> 22300): %s, errno %d\n",
    declined ? "answered" : "declined", meos_errno());
  assert(declined == NULL);
  assert(meos_errno() != 0);

  /* A transformation PROJ can perform still answers, so the decline above
   * discriminates */
  meos_errno_reset();
  GSERIALIZED *webmerc = geo_transform(wgs84, 3857);
  assert(webmerc != NULL);
  assert(meos_errno() == 0);
  char *webmerc_ewkt = geo_as_ewkt(webmerc, 2, &size_out);
  printf("geo_transform(4326 -> 3857): %s\n", webmerc_ewkt);
  meos_free(webmerc_ewkt);

  /* An ordered comparison admits only a temporal type whose base type carries
   * an order. A geometry has a B-tree order so that it can be indexed, which is
   * not a meaning to compare over time, so the call declines */
  meos_errno_reset();
  Temporal *tpt1 = tgeompoint_in("[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]");
  Temporal *tpt2 = tgeompoint_in("[Point(2 2)@2001-01-01, Point(3 3)@2001-01-02]");
  assert(tpt1 != NULL && tpt2 != NULL && meos_errno() == 0);
  Temporal *unordered = tlt_temporal_temporal(tpt1, tpt2);
  printf("tlt_temporal_temporal(tgeompoint, tgeompoint): %s, errno %d\n",
    unordered ? "answered" : "declined", meos_errno());
  assert(unordered == NULL);
  assert(meos_errno() != 0);

  /* The same comparison over a temporal integer answers, so the decline above
   * discriminates */
  meos_errno_reset();
  Temporal *ordered = tlt_temporal_temporal(num, num);
  assert(ordered != NULL);
  assert(meos_errno() == 0);
  printf("tlt_temporal_temporal(tint, tint): answered, errno %d\n",
    meos_errno());
  meos_free(ordered);

  /* Restricting a temporal value to where it takes its minimum or its maximum
   * reads the same order, so it admits the same types. A geometry and a pose
   * carry a B-tree order for indexing and no order to take an extremum over,
   * and the four entries decline them */
  meos_errno_reset();
  assert(temporal_at_min(tpt1) == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  assert(temporal_at_max(tpt1) == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  assert(temporal_minus_min(tpt1) == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  assert(temporal_minus_max(tpt1) == NULL);
  printf("temporal_at_min/at_max/minus_min/minus_max(tgeompoint): declined, "
    "errno %d\n", meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);

  /* A temporal pose declines them for the same reason, and a pose is the value
   * a temporal rigid geometry carries */
  meos_errno_reset();
  Temporal *tps = tpose_in("[Pose(Point(0 0),0)@2001-01-01, "
    "Pose(Point(2 2),0.5)@2001-01-02]");
  assert(tps != NULL && meos_errno() == 0);
  assert(temporal_minus_max(tps) == NULL);
  printf("temporal_minus_max(tpose): declined, errno %d\n", meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_free(tps);

  /* The same restriction over a temporal integer answers, so the declines
   * above discriminate */
  meos_errno_reset();
  Temporal *extremum = temporal_at_max(num);
  assert(extremum != NULL);
  assert(meos_errno() == 0);
  printf("temporal_at_max(tint): answered, errno %d\n", meos_errno());
  meos_free(extremum);

  /* A base type carrying no decimal has no round function, and the two
   * entries that lift one report the decline instead of calling it: a cell
   * index identifier is an integer with nothing to round */
  meos_errno_reset();
  Set *cellset = h3index_to_set((H3Index) 0x831c02fffffffffULL);
  assert(cellset != NULL && meos_errno() == 0);
  assert(set_round(cellset, 2) == NULL);
  printf("set_round(h3indexset): declined, errno %d\n", meos_errno());
  assert(meos_errno() == MEOS_ERR_INTERNAL_TYPE_ERROR);
  meos_free(cellset);

  meos_errno_reset();
  Temporal *cell = th3index_in("[831c02fffffffff@2001-01-01]");
  assert(cell != NULL && meos_errno() == 0);
  assert(temporal_round(cell, 2) == NULL);
  printf("temporal_round(th3index): declined, errno %d\n", meos_errno());
  assert(meos_errno() == MEOS_ERR_INTERNAL_TYPE_ERROR);
  meos_free(cell);

  /* A set of floats rounds, so the two declines discriminate */
  meos_errno_reset();
  Set *fset = floatset_in("{1.234567, 2.345678}");
  assert(fset != NULL);
  Set *frounded = set_round(fset, 2);
  assert(frounded != NULL && meos_errno() == 0);
  char *ftext = set_out(frounded, 6, &size_out);
  printf("set_round(floatset): answered %s\n", ftext);
  assert(strcmp(ftext, "{1.23, 2.35}") == 0);
  meos_free(ftext); meos_free(frounded); meos_free(fset);
  meos_errno_reset();

  /* An aggregation whose values disagree at a timestamp they share reports the
   * disagreement, and under the noexit handler that report RETURNS. The step
   * that raises answers a negative count; folding it into the running length
   * walked that length backwards and handed the normalization a number that is
   * not how many sequences there are, so the process ended inside
   * tseqarr_normalize instead of at the caller's check */
  meos_errno_reset();
  Temporal *magg1 = tint_in("{[1@2001-01-01, 3@2001-01-03]}");
  Temporal *magg2 = tint_in("{[7@2001-01-01, 9@2001-01-03]}");
  assert(magg1 != NULL && magg2 != NULL && meos_errno() == 0);
  SkipList *mst1 = temporal_merge_transfn(NULL, magg1);
  SkipList *mst2 = temporal_merge_transfn(NULL, magg2);
  assert(mst1 != NULL && mst2 != NULL && meos_errno() == 0);
  SkipList *mcomb = temporal_merge_combinefn(mst1, mst2);
  printf("merge combine of values disagreeing at a shared timestamp: "
    "declined, errno %d\n", meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  /* The combine answers a state either way, and which of the two it keeps is
   * what says whose storage is still the caller's */
  if (mst1 != mcomb)
    skiplist_free(mst1);
  if (mst2 != mcomb)
    skiplist_free(mst2);
  if (mcomb)
    skiplist_free(mcomb);
  meos_free(magg1); meos_free(magg2);
  meos_errno_reset();

  /* The minimum, maximum and sum combines read the type of the values from
   * the states, so two states of different types have no comparison or sum
   * in common, and each combine declines them rather than applying the one
   * of the first state to the values of the second */
  Temporal *cagg1 = tint_in("[1@2001-01-01, 3@2001-01-03]");
  Temporal *cagg2 = tfloat_in("[1.5@2001-01-02, 2.5@2001-01-04]");
  assert(cagg1 != NULL && cagg2 != NULL && meos_errno() == 0);
  SkipList *(*ccombines[])(SkipList *, SkipList *) = {
    &temporal_tmin_combinefn, &temporal_tmax_combinefn,
    &tnumber_tsum_combinefn };
  const char *ccombnames[] = { "temporal_tmin_combinefn",
    "temporal_tmax_combinefn", "tnumber_tsum_combinefn" };
  for (int i = 0; i < 3; i++)
  {
    SkipList *cst1 = temporal_to_taggstate(cagg1);
    SkipList *cst2 = temporal_to_taggstate(cagg2);
    assert(cst1 != NULL && cst2 != NULL && meos_errno() == 0);
    SkipList *ccomb = ccombines[i](cst1, cst2);
    int cerr = meos_errno();
    printf("%s of a tint and a tfloat state: declined, errno %d\n",
      ccombnames[i], cerr);
    assert(ccomb == NULL && cerr == MEOS_ERR_AGGREGATION_ERROR);
    skiplist_free(cst1); skiplist_free(cst2);
    meos_errno_reset();
  }
  meos_free(cagg1); meos_free(cagg2);

  /* A sequence set is held to ONE temporal type. tsequenceset_make_exp labels
   * the result with the type of the FIRST sequence and sizes its bounding box
   * from it, and tseqarr_compute_bbox then dispatches on that type and reads
   * every other sequence's box as if it were the same. A TBox is 56 bytes and
   * an STBox 80, so a mixed array reads past what it owns. The array reaches
   * this entry only from a caller building it directly: the SQL constructors
   * take a homogeneous array of a single type */
  meos_errno_reset();
  Temporal *mixf = tfloat_in("[1@2001-01-01, 2@2001-01-02]");
  Temporal *mixi = tint_in("[1@2001-01-03, 2@2001-01-04]");
  Temporal *mixg = tgeompoint_in("[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]");
  Temporal *mixf2 = tfloat_in("[3@2001-01-03, 4@2001-01-04]");
  Temporal *mixg2 = tgeompoint_in("[Point(3 3)@2001-01-05, Point(4 4)@2001-01-06]");
  assert(mixf && mixi && mixg && mixf2 && mixg2 && meos_errno() == 0);

  /* A number beside a number of another type, in both orders: neither
   * operand's position makes the pair acceptable */
  TSequence *mix_fi[2] = { (TSequence *) mixf, (TSequence *) mixi };
  assert(tsequenceset_make(mix_fi, 2, false) == NULL);
  printf("tsequenceset_make({tfloat, tint}): declined, errno %d\n",
    meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();

  TSequence *mix_if[2] = { (TSequence *) mixi, (TSequence *) mixf };
  assert(tsequenceset_make(mix_if, 2, false) == NULL);
  printf("tsequenceset_make({tint, tfloat}): declined, errno %d\n",
    meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();

  /* The pair whose boxes are of DIFFERENT SIZE, which is what a read past the
   * allocation needs */
  TSequence *mix_fg[2] = { (TSequence *) mixf, (TSequence *) mixg };
  assert(tsequenceset_make(mix_fg, 2, false) == NULL);
  printf("tsequenceset_make({tfloat, tgeompoint}): declined, errno %d\n",
    meos_errno());
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();

  /* The controls, without which a block expecting only refusals cannot fail:
   * each type paired with ITSELF is built rather than declined */
  TSequence *same_f[2] = { (TSequence *) mixf, (TSequence *) mixf2 };
  TSequenceSet *ss_f = tsequenceset_make(same_f, 2, false);
  printf("tsequenceset_make({tfloat, tfloat}): %s, errno %d\n",
    ss_f ? "built" : "NULL", meos_errno());
  assert(ss_f != NULL && meos_errno() == 0);
  meos_free(ss_f);

  TSequence *same_g[2] = { (TSequence *) mixg, (TSequence *) mixg2 };
  TSequenceSet *ss_g = tsequenceset_make(same_g, 2, false);
  printf("tsequenceset_make({tgeompoint, tgeompoint}): %s, errno %d\n",
    ss_g ? "built" : "NULL", meos_errno());
  assert(ss_g != NULL && meos_errno() == 0);
  meos_free(ss_g);

  meos_free(mixf); meos_free(mixi); meos_free(mixg); meos_free(mixf2); meos_free(mixg2);
  meos_errno_reset();

  /* A notice or a warning accompanies an answer, so it leaves the error
   * number clear, while an error sets it. liblwgeom notices that a shortest
   * line between a 2D and a 3D geometry regards the missing Z as any value,
   * the MF-JSON reader warns that it takes a non-boolean bound flag as true,
   * and geo_from_text warns that it read an SRID from EWKT */
  GSERIALIZED *pt2d = geom_in("POINT(0 0)", -1);
  GSERIALIZED *pt3d = geom_in("POINT Z(1 1 1)", -1);
  meos_errno_reset();
  GSERIALIZED *line = geom_shortestline3d(pt2d, pt3d);
  int line_errno = meos_errno();
  printf("geom_shortestline3d(2D, 3D), a notice: %s, errno %d\n",
    line ? "answered" : "NULL", line_errno);
  assert(line != NULL && line_errno == 0);
  meos_errno_reset();
  Temporal *mfjson = tint_from_mfjson("{\"type\":\"MovingInteger\","
    "\"values\":[1,2],\"datetimes\":[\"2001-01-01T00:00:00+00\","
    "\"2001-01-02T00:00:00+00\"],\"lower_inc\":\"yes\",\"upper_inc\":true,"
    "\"interpolation\":\"Step\"}");
  int mfjson_errno = meos_errno();
  printf("tint_from_mfjson(lower_inc \"yes\"), a warning: %s, errno %d\n",
    mfjson ? "answered" : "NULL", mfjson_errno);
  assert(mfjson != NULL && mfjson_errno == 0);
  meos_errno_reset();
  GSERIALIZED *ewkt = geo_from_text("SRID=4326;POINT(1 1)", 3857);
  int ewkt_errno = meos_errno();
  printf("geo_from_text(EWKT, 3857), a warning: %s, SRID %d, errno %d\n",
    ewkt ? "answered" : "NULL", ewkt ? geo_srid(ewkt) : 0, ewkt_errno);
  assert(ewkt != NULL && geo_srid(ewkt) == 3857 && ewkt_errno == 0);

  /* A handler receives each message with its level, which the public
   * errorLevel names, so that a host records the code of an error and logs
   * the other levels */
  meos_initialize_error_handler(&errtest_record_handler);
  GSERIALIZED *line2 = geom_shortestline3d(pt2d, pt3d);
  printf("handler level of the liblwgeom notice: %d\n", errtest_level);
  assert(errtest_level == MEOS_NOTICE);
  Temporal *mfjson2 = tint_from_mfjson("{\"type\":\"MovingInteger\","
    "\"values\":[1,2],\"datetimes\":[\"2001-01-01T00:00:00+00\","
    "\"2001-01-02T00:00:00+00\"],\"lower_inc\":true,\"upper_inc\":1,"
    "\"interpolation\":\"Step\"}");
  printf("handler level of the MF-JSON warning: %d\n", errtest_level);
  assert(errtest_level == MEOS_WARNING);
  Temporal *refused = tint_in("abc@2001-01-01");
  printf("handler level of the refused input: %d\n", errtest_level);
  assert(refused == NULL && errtest_level == MEOS_ERROR);
  meos_initialize_noexit_error_handler();
  meos_errno_reset();
  meos_free(pt2d); meos_free(pt3d); meos_free(line); meos_free(line2); meos_free(mfjson);
  meos_free(mfjson2); meos_free(ewkt);

  meos_free(tpt1); meos_free(tpt2);

  meos_errno_reset();

  meos_free(wgs84); meos_free(webmerc);
  meos_free(gset); meos_free(other); meos_free(geodetic);
  meos_free(pset); meos_free(pose_other);
  meos_free(num);
  meos_free(inst); meos_free(seq);
  meos_free(good); meos_free(good_out);

  /* Finalize MEOS */
  meos_finalize();

  return 0;
}
