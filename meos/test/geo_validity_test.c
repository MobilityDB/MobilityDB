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
 * @brief A program that tests how the geo constructors report an erroneous
 * argument under the noexit error handler
 * @details A public MEOS function tests the conditions its internal form
 * asserts, so a
 * binding calling it with a null pointer or a count out of range receives an
 * error it can raise in its host language. An assertion cannot carry that
 * contract: it is compiled out under NDEBUG, which leaves the release build a
 * binding links against with no check at all.
 *
 * The program verifies that #tpointseq_make_coords reports a null array of
 * coordinates or timestamps and a count that is not positive by returning
 * NULL and setting #meos_errno, and that a valid call still answers with no
 * error left behind, a geodetic sequence stating no SRID being in WGS84 as a
 * geography read from its text is. It also verifies that an empty geometry is reported by
 * the constructors of a temporal instant and of a sequence from a timestamptz
 * span, and a geometry that is not a point by the temporal point one. It
 * verifies as well that the elevation restriction refuses a temporal geometry
 * whose values are not points and restricts a temporal point, and that a
 * geography refuses a curve, as the value or a member of a collection.
 * Finally, it verifies that #tpoint_to_geomeas and #tpoint_tfloat_to_geomeas
 * report a null point or measure and answer the geometry with M measure of a
 * point, its M encoding the time or the measure. And it verifies that
 * #line_locate_point answers -1.0 with no error for an empty line or point,
 * which have no position to locate, as `doc/specs/meos-empty-geometries.md`
 * states. Last, it verifies that #geo_stboxes, #geo_split_n_stboxes and
 * #geo_split_each_n_stboxes report a null count rather than write through it.
 * And it verifies that a serialized geometry whose member states a type word
 * no geometry type has, here 260, whose low byte is the one of a multipoint,
 * is refused by #geo_num_points, #geo_is_empty and #tspatial_to_stbox with an
 * error naming the word as no type.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geo_validity_test geo_validity_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

/* First error message received since the last reset of #first_error */
static char first_error[256];

/* Record the first error message, and the code of an error as a host does */
static void
first_error_handler(int errlevel, int errcode, const char *errmsg)
{
  if (errlevel != MEOS_ERROR)
    return;
  meos_errno_set(errcode);
  if (! first_error[0])
    snprintf(first_error, sizeof(first_error), "%s", errmsg);
  return;
}

/* Replace in @p size bytes from @p b the type word of the multipoint member
 * of GEOMETRYCOLLECTION(MULTIPOINT(1 1)), the words 7, 1 and 4 of a
 * collection of one member that is a multipoint, by @p word */
static bool
set_member_type_word(uint8_t *b, int size, uint32_t word)
{
  const uint32_t member[3] = {7, 1, 4};
  for (int off = 0; off + 12 <= size; off += 4)
    if (memcmp(b + off, member, 12) == 0)
    {
      memcpy(b + off + 8, &word, 4);
      return true;
    }
  return false;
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

  double xs[2] = {1.0, 2.0};
  double ys[2] = {1.0, 2.0};
  TimestampTz ts[2];
  ts[0] = timestamptz_in("2001-01-01", -1);
  ts[1] = timestamptz_in("2001-01-02", -1);
  meos_errno_reset();

  /* A null array of x coordinates is reported rather than read */
  TSequence *seq = tpointseq_make_coords(NULL, ys, NULL, ts, 2, 0, false,
    true, true, LINEAR, true);
  printf("tpointseq_make_coords(NULL, ys, NULL, ts, 2, ...): %s, errno %d\n",
    seq ? "a value" : "NULL", meos_errno());
  assert(seq == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* A null array of y coordinates is reported rather than read */
  seq = tpointseq_make_coords(xs, NULL, NULL, ts, 2, 0, false, true, true,
    LINEAR, true);
  printf("tpointseq_make_coords(xs, NULL, NULL, ts, 2, ...): %s, errno %d\n",
    seq ? "a value" : "NULL", meos_errno());
  assert(seq == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* A null array of timestamps is reported rather than read */
  seq = tpointseq_make_coords(xs, ys, NULL, NULL, 2, 0, false, true, true,
    LINEAR, true);
  printf("tpointseq_make_coords(xs, ys, NULL, NULL, 2, ...): %s, errno %d\n",
    seq ? "a value" : "NULL", meos_errno());
  assert(seq == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* A count that is not positive is reported rather than answered by a
   * NULL that carries no error */
  seq = tpointseq_make_coords(xs, ys, NULL, ts, 0, 0, false, true, true,
    LINEAR, true);
  printf("tpointseq_make_coords(xs, ys, NULL, ts, 0, ...): %s, errno %d\n",
    seq ? "a value" : "NULL", meos_errno());
  assert(seq == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();

  /* A valid call still answers a sequence of two instants, and the guards
   * leave no error behind */
  seq = tpointseq_make_coords(xs, ys, NULL, ts, 2, 0, false, true, true,
    LINEAR, true);
  printf("tpointseq_make_coords(xs, ys, NULL, ts, 2, ...): %s, %d instants, "
    "errno %d\n", seq ? "a value" : "NULL",
    seq ? temporal_num_instants((Temporal *) seq) : 0, meos_errno());
  assert(seq != NULL);
  assert(temporal_num_instants((Temporal *) seq) == 2);
  assert(meos_errno() == 0);
  meos_free(seq);

  /* A geodetic sequence stating no SRID is in WGS84, as a geography read from
   * its text is, a geodetic one keeps the SRID it states, and a planar one
   * keeps the unknown SRID */
  static const struct { int32_t srid; bool geodetic; int32_t expected; }
    srids[] = {{0, true, 4326}, {-1, true, 4326}, {4269, true, 4269},
      {0, false, 0}};
  for (int i = 0; i < 4; i++)
  {
    seq = tpointseq_make_coords(xs, ys, NULL, ts, 2, srids[i].srid,
      srids[i].geodetic, true, true, LINEAR, true);
    int32_t srid = seq ? tspatial_srid((Temporal *) seq) : -2;
    printf("tpointseq_make_coords(..., srid %d, geodetic %s, ...): SRID %d\n",
      srids[i].srid, srids[i].geodetic ? "true" : "false", srid);
    assert(srid == srids[i].expected);
    meos_free(seq);
  }
  Temporal *geog = tgeogpoint_in("[POINT(1 1)@2001-01-01, POINT(2 2)@2001-01-02]");
  printf("tgeogpoint_in(...): SRID %d\n", tspatial_srid(geog));
  assert(tspatial_srid(geog) == 4326);
  meos_free(geog);
  meos_errno_reset();

  /* An empty geometry is reported by every constructor of a temporal value,
   * as for a point read in place as for a geometry walked, and a point that
   * is not empty still answers */
  Span *period = tstzspan_in("[2001-01-01, 2001-01-02]");
  static const char *empties[] = {"POINT EMPTY", "POINT Z EMPTY",
    "LINESTRING EMPTY"};
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *empty = geom_in(empties[i], -1);
    meos_errno_reset();
    TInstant *inst = tgeoinst_make(empty, ts[0]);
    printf("tgeoinst_make(%s, t): %s, errno %d\n", empties[i],
      inst ? "a value" : "NULL", meos_errno());
    assert(inst == NULL);
    assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
    meos_errno_reset();
    seq = tgeoseq_from_base_tstzspan(empty, period, LINEAR);
    printf("tgeoseq_from_base_tstzspan(%s, ...): %s, errno %d\n", empties[i],
      seq ? "a value" : "NULL", meos_errno());
    assert(seq == NULL);
    assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
    meos_errno_reset();
    seq = tpointseq_from_base_tstzspan(empty, period, LINEAR);
    printf("tpointseq_from_base_tstzspan(%s, ...): %s, errno %d\n",
      empties[i], seq ? "a value" : "NULL", meos_errno());
    assert(seq == NULL);
    assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
    meos_errno_reset();
    meos_free(empty);
  }
  /* The point variant also refuses a geometry that is not a point */
  GSERIALIZED *line = geom_in("LINESTRING(1 1,2 2)", -1);
  seq = tpointseq_from_base_tstzspan(line, period, LINEAR);
  printf("tpointseq_from_base_tstzspan(LINESTRING, ...): %s, errno %d\n",
    seq ? "a value" : "NULL", meos_errno());
  assert(seq == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  meos_free(line);
  GSERIALIZED *point = geom_in("POINT(1 1)", -1);
  TInstant *inst = tpointinst_make(point, ts[0]);
  seq = tpointseq_from_base_tstzspan(point, period, LINEAR);
  printf("tpointinst_make(POINT(1 1), t): %s, "
    "tpointseq_from_base_tstzspan(POINT(1 1), ...): %s, errno %d\n",
    inst ? "a value" : "NULL", seq ? "a value" : "NULL", meos_errno());
  assert(inst != NULL && seq != NULL);
  assert(meos_errno() == 0);
  meos_free(inst); meos_free(seq); meos_free(point); meos_free(period);

  /* A geometry cannot vary linearly between samples, so a temporal geometry
   * built over a span set with linear interpolation is refused for every
   * span and nothing is constructed */
  GSERIALIZED *geo = geom_in("LINESTRING(1 1,2 2)", -1);
  SpanSet *periods = tstzspanset_in("{[2001-01-01, 2001-01-02], "
    "[2001-01-03, 2001-01-04]}");
  TSequenceSet *seqset = tgeoseqset_from_base_tstzspanset(geo, periods,
    LINEAR);
  printf("tgeoseqset_from_base_tstzspanset(LINESTRING, ..., LINEAR): %s, "
    "errno %d\n", seqset ? "a value" : "NULL", meos_errno());
  assert(seqset == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  seqset = tgeoseqset_from_base_tstzspanset(geo, periods, STEP);
  assert(seqset != NULL);
  assert(meos_errno() == 0);
  meos_free(seqset); meos_free(periods); meos_free(geo);

  /* The elevation restriction reads the Z coordinate of a point, so it
   * refuses a temporal geometry whose values are polygons, and restricts a
   * temporal point */
  Span *zspan = floatspan_in("[0, 5]");
  Temporal *tpoly = tgeometry_in("[Polygon((0 0 1,1 0 1,1 1 1,0 0 1))@2001-01-01, "
    "Polygon((0 0 10,1 0 10,1 1 10,0 0 10))@2001-01-02]");
  Temporal *elev = tpoint_at_elevation(tpoly, zspan);
  printf("tpoint_at_elevation(tgeometry of polygons, [0, 5]): %s, errno %d\n",
    elev ? "a value" : "NULL", meos_errno());
  assert(elev == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  Temporal *tpt = tgeompoint_in("[Point(1 1 1)@2001-01-01, "
    "Point(2 2 10)@2001-01-02]");
  elev = tpoint_at_elevation(tpt, zspan);
  printf("tpoint_at_elevation(tgeompoint, [0, 5]): %s, errno %d\n",
    elev ? "a value" : "NULL", meos_errno());
  assert(elev != NULL);
  assert(meos_errno() == 0);
  meos_free(elev); meos_free(tpt); meos_free(tpoly); meos_free(zspan);

  /* A geography holds points, lines, polygons, their multi variants and
   * collections of these, so a curve is refused whether it is the value or a
   * member of a collection, by the input, by the cast from a geometry and by
   * the input of a temporal geography, and a collection of a point and a line
   * is read */
  GSERIALIZED *gcurve = geog_in("CircularString(0 0,1 1,2 0)", -1);
  int gcurve_errno = meos_errno();
  printf("geog_in(CircularString): %s, errno %d\n",
    gcurve ? "a value" : "NULL", gcurve_errno);
  assert(gcurve == NULL && gcurve_errno == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  GSERIALIZED *gnested = geog_in("GeometryCollection(GeometryCollection("
    "CircularString(0 0,1 1,2 0)))", -1);
  int gnested_errno = meos_errno();
  printf("geog_in(collection of a collection of a curve): %s, errno %d\n",
    gnested ? "a value" : "NULL", gnested_errno);
  assert(gnested == NULL && gnested_errno == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  GSERIALIZED *mcurve = geom_in("GeometryCollection(Point(1 1),"
    "CircularString(0 0,1 1,2 0))", -1);
  assert(mcurve != NULL);
  GSERIALIZED *mcast = geom_to_geog(mcurve);
  int mcast_errno = meos_errno();
  printf("geom_to_geog(collection holding a curve): %s, errno %d\n",
    mcast ? "a value" : "NULL", mcast_errno);
  assert(mcast == NULL && mcast_errno == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  Temporal *tcurve = tgeography_in("{Point(1 1)@2001-01-01, "
    "CircularString(0 0,1 1,2 0)@2001-01-02}");
  int tcurve_errno = meos_errno();
  printf("tgeography_in(an instant holding a curve): %s, errno %d\n",
    tcurve ? "a value" : "NULL", tcurve_errno);
  assert(tcurve == NULL && tcurve_errno == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  GSERIALIZED *gcoll = geog_in("GeometryCollection(Point(1 1),"
    "LineString(0 0,1 1))", -1);
  printf("geog_in(collection of a point and a line): %s, errno %d\n",
    gcoll ? "a value" : "NULL", meos_errno());
  assert(gcoll != NULL && meos_errno() == 0);
  meos_free(mcurve); meos_free(gcoll);

  /* The geometry with M measure of a temporal point, one function encoding
   * its time and one encoding a temporal float */
  Temporal *trip = tgeompoint_in("[Point(1 1)@2001-01-01, "
    "Point(2 2)@2001-01-02]");
  Temporal *meas = tfloat_in("[10@2001-01-01, 20@2001-01-02]");
  assert(trip && meas);
  meos_errno_reset();
  GSERIALIZED *gm = tpoint_to_geomeas(NULL, false);
  printf("tpoint_to_geomeas(NULL): %s, errno %d\n", gm ? "a value" : "NULL",
    meos_errno());
  assert(gm == NULL && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  bool found = tpoint_tfloat_to_geomeas(trip, NULL, false, &gm);
  printf("tpoint_tfloat_to_geomeas(trip, NULL): %s, errno %d\n",
    found ? "true" : "false", meos_errno());
  assert(! found && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  gm = tpoint_to_geomeas(trip, false);
  char *gm_text = geo_as_text(gm, 6, &size_out);
  printf("tpoint_to_geomeas(trip): %s, errno %d\n", gm_text, meos_errno());
  assert(strcmp(gm_text, "LINESTRING M (1 1 978307200,2 2 978393600)") == 0 &&
    meos_errno() == 0);
  meos_free(gm_text); meos_free(gm);
  found = tpoint_tfloat_to_geomeas(trip, meas, false, &gm);
  gm_text = geo_as_text(gm, 6, &size_out);
  printf("tpoint_tfloat_to_geomeas(trip, meas): %s, errno %d\n", gm_text,
    meos_errno());
  assert(found && strcmp(gm_text, "LINESTRING M (1 1 10,2 2 20)") == 0 &&
    meos_errno() == 0);
  meos_free(gm_text); meos_free(gm); meos_free(trip); meos_free(meas);

  /* Touches is planar, so it refuses two temporal geographies as contains
   * does, and answers two temporal geometries */
  meos_errno_reset();
  Temporal *tgg1 = tgeography_in("[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, "
    "Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-02]");
  Temporal *tgg2 = tgeography_in("[Polygon((2 0,4 0,4 2,2 2,2 0))@2001-01-01, "
    "Polygon((2 0,4 0,4 2,2 2,2 0))@2001-01-02]");
  int rtouches = etouches_tgeo_tgeo(tgg1, tgg2);
  int touches_errno = meos_errno();
  printf("etouches_tgeo_tgeo(two temporal geographies): %d, errno %d\n",
    rtouches, touches_errno);
  assert(rtouches == -1 && touches_errno == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  Temporal *tgm1 = tgeometry_in("[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, "
    "Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-02]");
  Temporal *tgm2 = tgeometry_in("[Polygon((2 0,4 0,4 2,2 2,2 0))@2001-01-01, "
    "Polygon((2 0,4 0,4 2,2 2,2 0))@2001-01-02]");
  rtouches = etouches_tgeo_tgeo(tgm1, tgm2);
  printf("etouches_tgeo_tgeo(two temporal geometries): %d, errno %d\n",
    rtouches, meos_errno());
  assert(rtouches == 1 && meos_errno() == 0);
  meos_free(tgg1); meos_free(tgg2); meos_free(tgm1); meos_free(tgm2);

  /* An empty line or point has no position to locate: the location answers
   * -1.0 and raises nothing, while a line and a point locate the fraction */
  GSERIALIZED *lline = geom_in("Linestring(0 0,4 0,4 3)", -1);
  GSERIALIZED *lpoint = geom_in("Point(4 4)", -1);
  GSERIALIZED *eline = geom_in("Linestring empty", -1);
  GSERIALIZED *epoint = geom_in("Point empty", -1);
  double frac = line_locate_point(eline, lpoint, true);
  printf("line_locate_point(Linestring empty, Point(4 4)): %g, errno %d\n",
    frac, meos_errno());
  assert(frac == -1.0 && meos_errno() == 0);
  frac = line_locate_point(lline, epoint, true);
  printf("line_locate_point(line, Point empty): %g, errno %d\n", frac,
    meos_errno());
  assert(frac == -1.0 && meos_errno() == 0);
  frac = line_locate_point(lline, lpoint, true);
  printf("line_locate_point(line, Point(4 4)): %g, errno %d\n", frac,
    meos_errno());
  assert(frac == 1.0 && meos_errno() == 0);
  meos_free(lline); meos_free(lpoint); meos_free(eline); meos_free(epoint);

  /* The functions splitting a line into boxes report a null count rather
   * than write through it */
  GSERIALIZED *bline = geom_in("Linestring(0 0,1 1,2 0)", -1);
  STBox *boxes = geo_stboxes(bline, NULL);
  printf("geo_stboxes(line, NULL): %s, errno %d\n",
    boxes ? "a value" : "NULL", meos_errno());
  assert(boxes == NULL && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  boxes = geo_split_n_stboxes(bline, 1, NULL);
  printf("geo_split_n_stboxes(line, 1, NULL): %s, errno %d\n",
    boxes ? "a value" : "NULL", meos_errno());
  assert(boxes == NULL && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  boxes = geo_split_each_n_stboxes(bline, 1, NULL);
  printf("geo_split_each_n_stboxes(line, 1, NULL): %s, errno %d\n",
    boxes ? "a value" : "NULL", meos_errno());
  assert(boxes == NULL && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* A null line is reported and the count is left at zero, and a valid call
   * still answers one box per segment with no error left behind */
  int count = -1;
  boxes = geo_stboxes(NULL, &count);
  printf("geo_stboxes(NULL, &count): %s, count %d, errno %d\n",
    boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes == NULL && count == 0 && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  boxes = geo_stboxes(bline, &count);
  printf("geo_stboxes(line, &count): %s, count %d, errno %d\n",
    boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes != NULL && count == 2 && meos_errno() == 0);
  meos_free(boxes); meos_free(bline);

  /* A member whose type word is 260 states no geometry type, though the low
   * byte of the word is the one of a multipoint: the readers refuse it with
   * an error naming the word as no type, and the collection holding it is
   * refused whole */
  meos_initialize_error_handler(&first_error_handler);
  GSERIALIZED *badgeo = geom_in("GEOMETRYCOLLECTION(MULTIPOINT(1 1))", -1);
  Temporal *badtemp = (Temporal *) tgeoinst_make(badgeo, ts[0]);
  bool setgeo = set_member_type_word((uint8_t *) badgeo,
    geo_mem_size(badgeo), 260);
  bool settemp = set_member_type_word((uint8_t *) badtemp,
    temporal_mem_size(badtemp), 260);
  assert(setgeo && settemp);
  meos_errno_reset();
  first_error[0] = '\0';
  int badnpoints = geo_num_points(badgeo);
  printf("geo_num_points(member of type word 260): %d, errno %d, %s\n",
    badnpoints, meos_errno(), first_error);
  assert(badnpoints == -1 && meos_errno() != 0);
  assert(strcmp(first_error, "Unknown geometry type: 260 - Invalid type") == 0);
  meos_errno_reset();
  first_error[0] = '\0';
  bool badempty = geo_is_empty(badgeo);
  printf("geo_is_empty(member of type word 260): %s, errno %d, %s\n",
    badempty ? "true" : "false", meos_errno(), first_error);
  assert(meos_errno() != 0);
  assert(strcmp(first_error, "Unknown geometry type: 260 - Invalid type") == 0);
  meos_errno_reset();
  first_error[0] = '\0';
  STBox *badbox = tspatial_to_stbox(badtemp);
  printf("tspatial_to_stbox(member of type word 260): errno %d, %s\n",
    meos_errno(), first_error);
  assert(meos_errno() != 0);
  assert(strcmp(first_error, "Unknown geometry type: 260 - Invalid type") == 0);
  meos_errno_reset();
  meos_free(badbox); meos_free(badtemp); meos_free(badgeo);
  meos_initialize_noexit_error_handler();

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
