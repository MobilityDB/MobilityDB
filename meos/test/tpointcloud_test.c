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
 * @brief A program that tests the temporal point cloud types in a program that
 * states the pgPointCloud schema of the pcid its values name itself
 * @details A pcpoint and a pcpatch carry a pcid and nothing else about their
 * layout, and the schema that pcid resolves to lives in a catalog table only
 * a PostgreSQL backend can scan. A standalone program has neither that
 * catalog nor, until it registers one, any schema at all, which is the state
 * every binding starts in. The text of a value is the pgPointCloud
 * Well-Known Binary (WKB) of its points, whose data the schema lays out, so
 * the program checks that a value is not read before its schema is
 * registered, as the type input function of pgPointCloud refuses it, that it
 * is read and written back once the schema is registered, and that a
 * question that must decode a coordinate reports a schema that is gone.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tpointcloud_test tpointcloud_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <float.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include <meos_pointcloud.h>

/* A pcpoint of pcid 1 holding X=1.0 Y=2.0 Z=3.0, and a pcpatch of pcid 1
 * holding the two points (1,1,1) and (2,2,2), each at one timestamp. Both
 * are the hex WKB the type output functions of pgPointCloud write, the data
 * laid out by schema 1 of meos/src/pointcloud/pointcloud_schemas.xml: three
 * int32 dimensions at scale 0.01 */
#define TPCPOINT_IN \
  "010100000064000000C80000002C010000@2024-01-01"
#define TPCPATCH_IN \
  "01010000000000000002000000640000006400000064000000C8000000C8000000" \
  "C8000000@2024-01-01"

/* Main program */
int main(void)
{
  size_t size_out;
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting, the handler every binding uses */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* No schema is registered and no hook is installed: the state a program
   * outside a PostgreSQL backend starts in */
  meos_pc_schema_clear();
  assert(meos_errno() == 0);

  /* The data of a value is laid out by the schema of its pcid, so with no
   * schema registered a value is not read */
  Temporal *unread = temporal_in(TPCPOINT_IN, T_TPCPOINT);
  printf("errno reading a value with no schema registered: %d\n",
    meos_errno());
  assert(unread == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();

  /* With the schema of pcid 1 registered, a temporal point cloud point is
   * read and written back to the text it was read from */
  PCDimensionSpec dims1[3] = {
    { "X", NULL, 1, "int32_t", 0.01, 0, true },
    { "Y", NULL, 2, "int32_t", 0.01, 0, true },
    { "Z", NULL, 3, "int32_t", 0.01, 0, true }
  };
  assert(meos_pc_schema_register_dims(1, 0, "none", dims1, 3));
  Temporal *tpcpoint = temporal_in(TPCPOINT_IN, T_TPCPOINT);
  assert(tpcpoint != NULL);
  assert(meos_errno() == 0);
  char *tpcpoint_out = temporal_out(tpcpoint, 15, &size_out);
  printf("tpcpoint: %s\n", tpcpoint_out);
  Temporal *tpcpoint2 = temporal_in(tpcpoint_out, T_TPCPOINT);
  assert(tpcpoint2 != NULL && temporal_eq(tpcpoint, tpcpoint2));

  /* And so is a temporal point cloud patch */
  Temporal *tpcpatch = temporal_in(TPCPATCH_IN, T_TPCPATCH);
  assert(tpcpatch != NULL);
  assert(meos_errno() == 0);
  char *tpcpatch_out = temporal_out(tpcpatch, 15, &size_out);
  printf("tpcpatch: %s\n", tpcpatch_out);
  Temporal *tpcpatch2 = temporal_in(tpcpatch_out, T_TPCPATCH);
  assert(tpcpatch2 != NULL && temporal_eq(tpcpatch, tpcpatch2));

  /* The SRID of a point and of a patch is the one of the schema, and the
   * points of a temporal patch are returned with their timestamps */
  Pcpatch *patch1 = pcpatch_from_hexwkb("01010000000000000002000000640000006400000"
    "064000000C8000000C8000000C8000000");
  assert(patch1 != NULL);
  Pcpoint *pt1 = pcpatch_point_n(patch1, 1);
  assert(pt1 != NULL);
  assert(pcpatch_srid(patch1) == 0 && pcpoint_srid(pt1) == 0);
  assert(meos_errno() == 0);
  assert(pcpoint_srid(NULL) == SRID_INVALID && meos_errno() != 0);
  meos_errno_reset();
  int npatchpts;
  TimestampTz *patchtimes;
  Pcpoint **patchpts = tpcpatch_points(tpcpatch, &patchtimes, &npatchpts);
  assert(patchpts != NULL && patchtimes != NULL && npatchpts == 2);
  assert(pcpoint_eq(patchpts[0], pt1) && ! pcpoint_eq(patchpts[1], pt1));
  assert(patchtimes[0] == temporal_start_timestamptz(tpcpatch) &&
    patchtimes[1] == patchtimes[0]);
  printf("tpcpatch_points: %d points\n", npatchpts);
  for (int i = 0; i < npatchpts; i++)
    free(patchpts[i]);
  free(patchpts); free(patchtimes); free(pt1); free(patch1);
  assert(tpcpatch_points(tpcpoint, &patchtimes, &npatchpts) == NULL);
  assert(patchtimes == NULL && npatchpts == 0 && meos_errno() != 0);
  meos_errno_reset();

  /* A patch is restricted to the points that intersect a geometry of its
   * SRID, and a geometry of another SRID is refused */
  GSERIALIZED *unit = geom_in("Polygon((0 0,1.5 0,1.5 1.5,0 1.5,0 0))", -1);
  GSERIALIZED *unit4326 =
    geom_in("SRID=4326;Polygon((0 0,1.5 0,1.5 1.5,0 1.5,0 0))", -1);
  Temporal *patchat = tpcpatch_at_geometry(tpcpatch, unit);
  Temporal *patchminus = tpcpatch_minus_geometry(tpcpatch, unit);
  assert(patchat != NULL && tpcpatch_num_points(patchat) == 1);
  assert(patchminus != NULL && tpcpatch_num_points(patchminus) == 1);
  assert(eintersects_tpcpatch_geo(tpcpatch, unit));
  assert(! eintersects_tpcpatch_geo(patchminus, unit));
  assert(meos_errno() == 0);
  assert(tpcpatch_at_geometry(tpcpatch, unit4326) == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();
  assert(tpcpatch_minus_geometry(tpcpatch, unit4326) == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();
  assert(! eintersects_tpcpatch_geo(tpcpatch, unit4326));
  assert(meos_errno() != 0);
  meos_errno_reset();
  free(patchat); free(patchminus); free(unit); free(unit4326);

  /* The position of a temporal point cloud point is compared with a geometry
   * over every instant, as its temporal geometry point answers it, and a
   * value of another temporal type is refused with an error */
  GSERIALIZED *line = geom_in("Linestring(0 0, 3 3)", -1);
  Temporal *tgp = tgeompoint_in("[Point(1 1)@2001-01-01, "
    "Point(2 2)@2001-01-02]");
  Temporal *pcseq = temporal_in("{" TPCPOINT_IN ", "
    "010100000064000000C80000002C010000@2024-01-02}", T_TPCPOINT);
  assert(line != NULL && tgp != NULL && pcseq != NULL);
  double nad = nad_tpcpoint_geo(tpcpoint, line);
  bool inter = eintersects_tpcpoint_geo(tpcpoint, line);
  printf("nad_tpcpoint_geo: %g, eintersects_tpcpoint_geo: %d\n", nad, inter);
  assert(nad >= 0.0 && meos_errno() == 0);
  Temporal *pcseq_tgp = tpcpoint_to_tgeompoint(pcseq);
  assert(pcseq_tgp != NULL);
  double seqnad = nad_tpcpoint_geo(pcseq, line);
  bool seqinter = eintersects_tpcpoint_geo(pcseq, line);
  printf("sequence: nad_tpcpoint_geo %g, eintersects_tpcpoint_geo %d\n",
    seqnad, seqinter);
  assert(meos_errno() == 0);
  assert(seqnad == nad_tgeo_geo(pcseq_tgp, line, false));
  assert(seqinter == (eintersects_tgeo_geo(pcseq_tgp, line) == 1));
  meos_free(pcseq_tgp);
  const Temporal *refused[2] = { tgp, tpcpatch };
  for (int i = 0; i < 2; i++)
  {
    assert(nad_tpcpoint_geo(refused[i], line) == -1.0);
    assert(meos_errno() != 0);
    meos_errno_reset();
    assert(! eintersects_tpcpoint_geo(refused[i], line));
    assert(meos_errno() != 0);
    meos_errno_reset();
  }
  meos_free(line); meos_free(tgp); meos_free(pcseq);

  /* The point (1,2,3) is to the left of, below, in front of and before a box
   * spanning 5 to 6 on each axis at a later time, the box answers the
   * converse, and the point only does not extend past itself */
  TPCBox *away = tpcbox_in("TPCBOX(ZT(((5,5,5),(6,6,6)),"
    "[2030-01-01,2030-01-02]), 1)");
  assert(away != NULL);
  struct {
    const char *op;
    bool (*box_temp)(const TPCBox *, const Temporal *);
    bool (*temp_box)(const Temporal *, const TPCBox *);
    bool (*temp_temp)(const Temporal *, const Temporal *);
    bool point_first, self;
  } posops[] = {
    { "left", left_tpcbox_tpointcloud, left_tpointcloud_tpcbox,
      left_tpointcloud_tpointcloud, true, false },
    { "overleft", overleft_tpcbox_tpointcloud, overleft_tpointcloud_tpcbox,
      overleft_tpointcloud_tpointcloud, true, true },
    { "right", right_tpcbox_tpointcloud, right_tpointcloud_tpcbox,
      right_tpointcloud_tpointcloud, false, false },
    { "overright", overright_tpcbox_tpointcloud, overright_tpointcloud_tpcbox,
      overright_tpointcloud_tpointcloud, false, true },
    { "below", below_tpcbox_tpointcloud, below_tpointcloud_tpcbox,
      below_tpointcloud_tpointcloud, true, false },
    { "overbelow", overbelow_tpcbox_tpointcloud, overbelow_tpointcloud_tpcbox,
      overbelow_tpointcloud_tpointcloud, true, true },
    { "above", above_tpcbox_tpointcloud, above_tpointcloud_tpcbox,
      above_tpointcloud_tpointcloud, false, false },
    { "overabove", overabove_tpcbox_tpointcloud, overabove_tpointcloud_tpcbox,
      overabove_tpointcloud_tpointcloud, false, true },
    { "front", front_tpcbox_tpointcloud, front_tpointcloud_tpcbox,
      front_tpointcloud_tpointcloud, true, false },
    { "overfront", overfront_tpcbox_tpointcloud, overfront_tpointcloud_tpcbox,
      overfront_tpointcloud_tpointcloud, true, true },
    { "back", back_tpcbox_tpointcloud, back_tpointcloud_tpcbox,
      back_tpointcloud_tpointcloud, false, false },
    { "overback", overback_tpcbox_tpointcloud, overback_tpointcloud_tpcbox,
      overback_tpointcloud_tpointcloud, false, true },
    { "before", before_tpcbox_tpointcloud, before_tpointcloud_tpcbox,
      before_tpointcloud_tpointcloud, true, false },
    { "overbefore", overbefore_tpcbox_tpointcloud,
      overbefore_tpointcloud_tpcbox, overbefore_tpointcloud_tpointcloud,
      true, true },
    { "after", after_tpcbox_tpointcloud, after_tpointcloud_tpcbox,
      after_tpointcloud_tpointcloud, false, false },
    { "overafter", overafter_tpcbox_tpointcloud, overafter_tpointcloud_tpcbox,
      overafter_tpointcloud_tpointcloud, false, true },
  };
  for (size_t i = 0; i < sizeof(posops) / sizeof(posops[0]); i++)
  {
    bool temp_box = posops[i].temp_box(tpcpoint, away);
    bool box_temp = posops[i].box_temp(away, tpcpoint);
    bool temp_temp = posops[i].temp_temp(tpcpoint, tpcpoint);
    printf("%s: point-box %d, box-point %d, point-point %d\n", posops[i].op,
      temp_box, box_temp, temp_temp);
    assert(temp_box == posops[i].point_first);
    assert(box_temp == ! posops[i].point_first);
    assert(temp_temp == posops[i].self);
    assert(meos_errno() == 0);
  }
  meos_free(away);

  /* The schema is cleared again, the state a value read earlier meets when
   * its schema is gone */
  meos_pc_schema_clear();
  assert(meos_errno() == 0);

  /* The reference system of a point cloud value is stated by its schema, so
   * with none registered the value reports the SRID that names none, and
   * reporting it is not itself an error */
  int32_t srid = tspatial_srid(tpcpoint);
  printf("SRID with no schema registered: %d\n", srid);
  assert(meos_errno() == 0);

  /* A question that must decode a coordinate reports the missing schema
   * rather than answering from one that does not exist */
  TPCBox *box = tpcbox_in("TPCBOX(XT(((1,1),(3,3)),[2024-01-01,2024-01-02]), 1)");
  assert(box != NULL);
  meos_errno_reset();
  (void) same_tpointcloud_tpcbox(tpcpoint, box);
  printf("errno after a question needing the schema: %d\n", meos_errno());
  assert(meos_errno() != 0);
  meos_errno_reset();

  /* With no schema registered a box still writes its plain WKB and its EWKB,
   * as every spatial type does, and reads either back: reading a value needs
   * no catalog */
  size_t wkb_size, ewkb_size;
  uint8_t *wkb = tpcbox_as_wkb(box, 0, &wkb_size);
  uint8_t *ewkb = tpcbox_as_ewkb(box, 0, &ewkb_size);
  assert(wkb != NULL && ewkb != NULL);
  TPCBox *from_wkb = tpcbox_from_wkb(wkb, wkb_size);
  TPCBox *from_ewkb = tpcbox_from_wkb(ewkb, ewkb_size);
  assert(from_wkb != NULL && from_ewkb != NULL);
  char *from_wkb_out = tpcbox_out(from_wkb, 6, &size_out);
  char *from_ewkb_out = tpcbox_out(from_ewkb, 6, &size_out);
  printf("tpcbox_as_wkb read back with no schema: %s\n", from_wkb_out);
  printf("tpcbox_as_ewkb read back with no schema: %s\n", from_ewkb_out);
  assert(meos_errno() == 0);
  meos_free(wkb); meos_free(ewkb); meos_free(from_wkb); meos_free(from_ewkb);
  meos_free(from_wkb_out); meos_free(from_ewkb_out);

  /* The extent of two boxes of one schema expands a copy of the first */
  TPCBox *box2 = tpcbox_in("TPCBOX(XT(((2,2),(5,5)),[2024-01-02,2024-01-03]), 1)");
  TPCBox *ext = tpcbox_extent_transfn(NULL, box);
  ext = tpcbox_extent_transfn(ext, box2);
  assert(ext != NULL);
  char *ext_out = tpcbox_out(ext, 6, &size_out);
  printf("tpcbox_extent_transfn: %s\n", ext_out);
  assert(meos_errno() == 0);
  meos_free(ext); meos_free(ext_out); meos_free(box2);

  /* With a schema registered, a patch built from its points answers which
   * point stands at a given position */
  PCDimensionSpec dims[3] = {
    { "X", NULL, 1, "int32_t", 1, 0, true },
    { "Y", NULL, 2, "int32_t", 1, 0, true },
    { "Z", NULL, 3, "int32_t", 1, 0, true }
  };
  assert(meos_pc_schema_register_dims(2, 4326, "none", dims, 3));
  double v1[3] = {1, 1, 1}, v2[3] = {2, 2, 2}, v3[3] = {3, 3, 3};
  Pcpoint *p1 = pcpoint_make(2, v1, 3);
  Pcpoint *p2 = pcpoint_make(2, v2, 3);
  Pcpoint *p3 = pcpoint_make(2, v3, 3);
  assert(p1 != NULL && p2 != NULL && p3 != NULL);
  const Pcpoint *pts[3] = { p1, p2, p3 };
  Pcpatch *pa = pcpatch_make(pts, 3);
  assert(pa != NULL);
  assert(pcpatch_num_points(pa) == 3);

  /* A point and a patch are read in the schema their pcid names, so the
   * coordinates of a point and the SRID of a box are the ones that schema
   * states */
  double x, y, z, dim;
  assert(pcpoint_get_x(p3, &x) && pcpoint_get_y(p3, &y) &&
    pcpoint_get_z(p3, &z) && pcpoint_get_dim(p3, "Z", &dim));
  printf("pcpoint_get_x/y/z/dim: %g %g %g %g\n", x, y, z, dim);
  assert(x == 3 && y == 3 && z == 3 && dim == 3);
  TPCBox *ptbox = pcpoint_to_tpcbox(p1);
  TPCBox *pabox = pcpatch_to_tpcbox(pa);
  assert(ptbox != NULL && pabox != NULL);
  assert(tpcbox_srid(ptbox) == 4326 && tpcbox_srid(pabox) == 4326);
  meos_free(ptbox); meos_free(pabox);

  /* A temporal point cloud point projects onto the temporal geometry point
   * of its coordinates, in the SRID its schema states */
  TInstant *pinst = tpcpointinst_make(p3, timestamptz_in("2024-01-01", -1));
  Temporal *proj_exp = tgeompoint_in("SRID=4326;Point(3 3 3)@2024-01-01");
  assert(pinst != NULL && proj_exp != NULL);
  Temporal *proj = tpcpoint_to_tgeompoint((Temporal *) pinst);
  assert(proj != NULL && meos_errno() == 0);
  char *proj_out = tspatial_as_ewkt(proj, 15, &size_out);
  printf("tpcpoint_to_tgeompoint: %s\n", proj_out);
  assert(temporal_eq(proj, proj_exp));

  /* The bounding box of a temporal point cloud point is a point cloud box in
   * the SRID its schema states, which the value overlaps and equals */
  TPCBox *pinstbox = tpointcloud_to_tpcbox((Temporal *) pinst);
  assert(pinstbox != NULL && meos_errno() == 0);
  assert(tpcbox_srid(pinstbox) == 4326);
  assert(overlaps_tpointcloud_tpcbox((Temporal *) pinst, pinstbox));
  assert(same_tpointcloud_tpcbox((Temporal *) pinst, pinstbox));
  meos_free(pinstbox);
  meos_free(pinst); meos_free(proj_exp); meos_free(proj); meos_free(proj_out);

  /* A coordinate is the stored value of its dimension scaled by the schema,
   * so a finite value a schema scales beyond the doubles reads back as no
   * number: the point holding it is refused as a value out of range, and a
   * point within the doubles projects onto its coordinates */
  PCDimensionSpec wide[2] = {
    { "X", NULL, 1, "int32_t", 1e308, 0, true },
    { "Y", NULL, 2, "int32_t", 1e308, 0, true }
  };
  assert(meos_pc_schema_register_dims(3, 4326, "none", wide, 2));
  double vin[2] = {1e308, 1e308}, vout[2] = {1e308, 1.7e308};
  Pcpoint *pin = pcpoint_make(3, vin, 2);
  assert(pin != NULL && meos_errno() == 0);
  Pcpoint *pout = pcpoint_make(3, vout, 2);
  printf("errno making a point of a coordinate scaled beyond the doubles: "
    "%d\n", meos_errno());
  assert(pout == NULL && meos_errno() == MEOS_ERR_VALUE_OUT_OF_RANGE);
  meos_errno_reset();
  TInstant *wide_inst = tpcpointinst_make(pin,
    timestamptz_in("2024-01-01", -1));
  assert(wide_inst != NULL);
  Temporal *wide_in = tpcpoint_to_tgeompoint((Temporal *) wide_inst);
  assert(wide_in != NULL && meos_errno() == 0);
  meos_free(wide_in); meos_free(wide_inst); meos_free(pin);

  /* The nearest approach distance of two boxes of a schema is the one of
   * their spatial extents over the time they share, two boxes sharing no time
   * have none, and a point is measured to a box and to another point at the
   * instant they share */
  TPCBox *near1 = tpcbox_in("TPCBOX(XT(((1,1),(3,3)),[2024-01-01,2024-01-02]), 2)");
  TPCBox *near2 = tpcbox_in("TPCBOX(XT(((6,7),(8,9)),[2024-01-02,2024-01-03]), 2)");
  TPCBox *later = tpcbox_in("TPCBOX(XT(((6,7),(8,9)),[2024-02-01,2024-02-02]), 2)");
  TPCBox *cube = tpcbox_in("TPCBOX(ZT(((5,5,5),(6,6,6)),[2024-01-01,2024-01-02]), 2)");
  assert(near1 != NULL && near2 != NULL && later != NULL && cube != NULL);
  TInstant *at1 = tpcpointinst_make(p1, timestamptz_in("2024-01-01", -1));
  TInstant *at3 = tpcpointinst_make(p3, timestamptz_in("2024-01-01", -1));
  assert(at1 != NULL && at3 != NULL);
  double nad_boxes = nad_tpcbox_tpcbox(near1, near2);
  double nad_point_box = nad_tpointcloud_tpcbox((Temporal *) at1, cube);
  double nad_points = nad_tpointcloud_tpointcloud((Temporal *) at1,
    (Temporal *) at3);
  printf("nad_tpcbox_tpcbox: %g, nad_tpointcloud_tpcbox: %g, "
    "nad_tpointcloud_tpointcloud: %g\n", nad_boxes, nad_point_box, nad_points);
  assert(meos_errno() == 0);
  assert(nad_boxes == 5.0);
  assert(nad_point_box > 6.9282 && nad_point_box < 6.9283);
  assert(nad_points > 3.4641 && nad_points < 3.4642);
  assert(nad_tpcbox_tpcbox(near1, later) == -1.0 && meos_errno() == 0);
  meos_free(near1); meos_free(near2); meos_free(later); meos_free(cube); meos_free(at1); meos_free(at3);

  /* A box built from a pcid takes the SRID the schema of the pcid states;
   * pcid 0 names no schema and states SRID 0, and a box with no spatial
   * dimension states SRID 0 whatever its pcid */
  Span *period = tstzspan_in("[2024-01-01, 2024-01-02]");
  TPCBox *mkbox = tpcbox_make(true, false, false, 2, 1, 2, 1, 2, 0, 0,
    NULL);
  TPCBox *mkbox0 = tpcbox_make(true, false, false, 0, 1, 2, 1, 2, 0, 0,
    NULL);
  TPCBox *tbox7 = tpcbox_make(false, false, false, 7, 0, 0, 0, 0, 0, 0,
    period);
  assert(mkbox != NULL && mkbox0 != NULL && tbox7 != NULL);
  printf("tpcbox_make SRIDs: pcid 2 %d, pcid 0 %d, time only %d\n",
    tpcbox_srid(mkbox), tpcbox_srid(mkbox0), tpcbox_srid(tbox7));
  assert(tpcbox_srid(mkbox) == 4326 && tpcbox_srid(mkbox0) == 0 &&
    tpcbox_srid(tbox7) == 0);
  assert(meos_errno() == 0);
  meos_free(mkbox); meos_free(mkbox0); meos_free(tbox7);

  /* A box with a spatial dimension built from a pcid naming no registered
   * schema is an error rather than a box with an assumed SRID */
  TPCBox *unknown = tpcbox_make(true, false, false, 7, 1, 2, 1, 2, 0, 0,
    NULL);
  printf("errno building a box of a pcid with no schema: %d\n", meos_errno());
  assert(unknown == NULL && meos_errno() != 0);
  meos_errno_reset();
  meos_free(period);

  /* The position is one-based, and a negative one counts from the end, which
   * is the indexing pgPointCloud defines for PC_PointN */
  Pcpoint *first = pcpatch_point_n(pa, 1);
  Pcpoint *last = pcpatch_point_n(pa, 3);
  Pcpoint *last_from_end = pcpatch_point_n(pa, -1);
  Pcpoint *first_from_end = pcpatch_point_n(pa, -3);
  assert(first != NULL && last != NULL);
  assert(last_from_end != NULL && first_from_end != NULL);
  assert(pcpoint_eq(first, p1));
  assert(pcpoint_eq(last, p3));
  assert(pcpoint_eq(last_from_end, last));
  assert(pcpoint_eq(first_from_end, first));

  /* A position addressing no point of the patch is answered with NULL, and
   * asking for one is not an error */
  assert(pcpatch_point_n(pa, 0) == NULL);
  assert(pcpatch_point_n(pa, 4) == NULL);
  assert(pcpatch_point_n(pa, -4) == NULL);
  assert(meos_errno() == 0);

  /* The array form holds the same points in the same order */
  int count;
  Pcpoint **points = pcpatch_points(pa, &count);
  assert(points != NULL);
  assert(count == (int) pcpatch_num_points(pa));
  for (int i = 0; i < count; i++)
  {
    Pcpoint *nth = pcpatch_point_n(pa, i + 1);
    assert(pcpoint_eq(points[i], nth));
    meos_free(nth); meos_free(points[i]);
  }
  printf("a patch of %d points answers each of them by its position\n", count);
  meos_free(points);
  meos_free(first); meos_free(last); meos_free(last_from_end); meos_free(first_from_end);
  meos_free(p1); meos_free(p2); meos_free(p3); meos_free(pa);

  /* The point count and density aggregates sum the patches instant by
   * instant */
  SkipList *npstate = tpcpatch_tnum_points_transfn(NULL, tpcpatch);
  npstate = tpcpatch_tnum_points_transfn(npstate, tpcpatch2);
  Temporal *np = temporal_tagg_finalfn(npstate);
  assert(np != NULL);
  char *np_out = temporal_out(np, 6, &size_out);
  printf("tpcpatch_tnum_points_transfn: %s\n", np_out);
  SkipList *dstate = tpcpatch_tdensity_transfn(NULL, tpcpatch);
  Temporal *dens = temporal_tagg_finalfn(dstate);
  assert(dens != NULL);
  char *dens_out = temporal_out(dens, 6, &size_out);
  printf("tpcpatch_tdensity_transfn: %s\n", dens_out);
  assert(meos_errno() == 0);
  meos_free(np); meos_free(np_out); meos_free(dens); meos_free(dens_out);

  /* The pcid of a temporal value is the pcid of its values, and the point
   * counts of a temporal patch are those of its start and end values and
   * their sum over every instant, here a sequence of a patch of 2 points
   * then one of 3 */
  assert(tpcpoint_pcid(tpcpoint) == 1);
  assert(tpcpatch_pcid(tpcpatch) == 1);
  assert(tpcpatch_start_num_points(tpcpatch) == 2);
  assert(tpcpatch_end_num_points(tpcpatch) == 2);
  assert(tpcpatch_num_points(tpcpatch) == 2);
  assert(meos_errno() == 0);
  pts[0] = p1 = pcpoint_make(2, v1, 3);
  pts[1] = p2 = pcpoint_make(2, v2, 3);
  pts[2] = p3 = pcpoint_make(2, v3, 3);
  Pcpatch *pa2 = pcpatch_make(pts, 2);
  Pcpatch *pa3 = pcpatch_make(pts, 3);
  assert(pa2 != NULL && pa3 != NULL);
  TInstant *pinsts[2] = {
    tpcpatchinst_make(pa2, timestamptz_in("2024-01-01", -1)),
    tpcpatchinst_make(pa3, timestamptz_in("2024-01-02", -1))
  };
  TSequence *pseq = tsequence_make(pinsts, 2, true, true, STEP, false);
  assert(pseq != NULL);
  uint32_t seq_pcid = tpcpatch_pcid((Temporal *) pseq);
  uint32_t seq_start = tpcpatch_start_num_points((Temporal *) pseq);
  uint32_t seq_end = tpcpatch_end_num_points((Temporal *) pseq);
  int64 seq_total = tpcpatch_num_points((Temporal *) pseq);
  printf("tpcpatch sequence: pcid %u, start %u, end %u, total %ld points\n",
    seq_pcid, seq_start, seq_end, (long) seq_total);
  assert(seq_pcid == 2 && seq_start == 2 && seq_end == 3 && seq_total == 5);
  assert(meos_errno() == 0);

  /* A value of the other temporal point cloud type is refused */
  assert(tpcpoint_pcid(tpcpatch) == UINT32_MAX);
  assert(meos_errno() != 0);
  meos_errno_reset();
  assert(tpcpatch_start_num_points(tpcpoint) == UINT32_MAX);
  assert(meos_errno() != 0);
  meos_errno_reset();
  assert(tpcpatch_num_points(tpcpoint) == -1);
  assert(meos_errno() != 0);
  meos_errno_reset();

  /* Each dimension of a dimensionally compressed patch holds the bytes its
   * compression reads for the points of the patch: a patch of three points
   * whose run-length, significant-bits or zlib dimensions hold fewer, or
   * more, is refused, and one holding them is read */
  PCDimensionSpec xy[2] = {
    { "X", NULL, 1, "int32_t", 1, 0, true },
    { "Y", NULL, 2, "int32_t", 1, 0, true }
  };
  assert(meos_pc_schema_register_dims(97, 4326, "dimensional", xy, 2));
  const char *bound_ok[3] = {
    /* runs covering the three points */
    "016100000001000000030000000105000000036400000001050000000364000000",
    /* 32 unique bits and three words */
    "016100000001000000030000000214000000200000000000000064000000C8000000"
    "2C0100000214000000200000000000000064000000C80000002C010000",
    /* a stream of three values */
    "016100000001000000030000000312000000789C4B6160603801C43A8C0C0C000BAF01"
    "5A0312000000789C4B6160603801C43A8C0C0C000BAF015A"
  };
  for (int i = 0; i < 3; i++)
  {
    Pcpatch *pb = pcpatch_from_hexwkb(bound_ok[i]);
    assert(pb != NULL && pcpatch_num_points(pb) == 3 && meos_errno() == 0);
    meos_free(pb);
  }
  const char *bound_bad[7] = {
    /* a run covering one point */
    "016100000001000000030000000105000000016400000001050000000164000000",
    /* a run whose value holds two of its four bytes */
    "0161000000010000000300000001030000000364000103000000036400",
    /* 32 unique bits and no word */
    "016100000001000000030000000208000000200000000000000002080000002000000000"
    "000000",
    /* 33 unique bits in words of 32 */
    "016100000001000000030000000214000000210000000000000001000000020000000300"
    "000002140000002100000000000000010000000200000003000000",
    /* 33 unique bits in words of 32, in the other byte order */
    "000000006100000001000000030200000014000000210000000000000001000000020000"
    "000302000000140000002100000000000000010000000200000003",
    /* a stream of one value */
    "01610000000100000003000000030C000000789C4B616060000001940065030C000000"
    "789C4B616060000001940065",
    /* a stream of four values */
    "016100000001000000030000000315000000789C4B6160603801C43A8C0C0C13801800"
    "135A01EB0315000000789C4B6160603801C43A8C0C0C13801800135A01EB"
  };
  /* The constructor from HexWKB refuses them as a WKB input error, as
   * temporal_from_hexwkb does, and the text input of the type, which reads
   * the same hex, as a text input error */
  int nrefused = 0;
  for (int i = 0; i < 7; i++)
  {
    Pcpatch *pb = pcpatch_from_hexwkb(bound_bad[i]);
    bool wkb_refused = pb == NULL && meos_errno() == MEOS_ERR_WKB_INPUT;
    meos_free(pb);
    meos_errno_reset();
    pb = pcpatch_hex_in(bound_bad[i]);
    bool text_refused = pb == NULL && meos_errno() == MEOS_ERR_TEXT_INPUT;
    meos_free(pb);
    meos_errno_reset();
    if (wkb_refused && text_refused)
      nrefused++;
  }
  printf("patches whose dimensions hold other bytes than they read refused: "
    "%d of 7\n", nrefused);
  assert(nrefused == 7);

  /* The pcid and the point counts are read from the values themselves, so
   * with no schema registered they are answered all the same */
  meos_pc_schema_clear();
  assert(meos_errno() == 0);
  assert(tpcpoint_pcid(tpcpoint) == 1);
  assert(tpcpatch_pcid((Temporal *) pseq) == 2);
  assert(tpcpatch_start_num_points((Temporal *) pseq) == 2);
  assert(tpcpatch_end_num_points((Temporal *) pseq) == 3);
  assert(tpcpatch_num_points((Temporal *) pseq) == 5);
  printf("errno reading the pcid and point counts with no schema "
    "registered: %d\n", meos_errno());
  assert(meos_errno() == 0);
  meos_free(pinsts[0]); meos_free(pinsts[1]); meos_free(pseq);
  meos_free(pa2); meos_free(pa3); meos_free(p1); meos_free(p2); meos_free(p3);

  meos_free(tpcpoint); meos_free(tpcpoint2); meos_free(tpcpoint_out);
  meos_free(tpcpatch); meos_free(tpcpatch2); meos_free(tpcpatch_out);
  meos_free(box);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
