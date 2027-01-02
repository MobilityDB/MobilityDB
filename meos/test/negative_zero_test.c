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
 * @brief A program that tests that a MEOS value holds one zero: -0.0 and 0.0
 * are the same number with different bytes, and every value stores 0.0
 * @details Each value is read with -0 and with 0. The two values are asserted
 * to be equal, to compare as 0, to have the same hash, the same seeded hash
 * and the same sort key, which `DISTINCT`, `GROUP BY` and an index read, and
 * the same bytes, and neither to print a -0. The values are then asked of the
 * C constructors, which take a -0.0 as it is, of the binary readers, whose
 * bytes are those of 0 with the sign bit set, and of the operations that make
 * a -0.0 of other numbers: a product, a quotient, a negation and a rounding.
 *
 * A geometry and a point of PostgreSQL keep the -0 their own types store. They
 * are made here by setting the sign bit of the zeros of a value of MEOS, and
 * the values built from them are asserted to hold 0.
 *
 * The route of the network points comes from the ways file the environment
 * variable MEOS_WAYS_CSV names, as in cbuffer_npoint_sortkey_test.c.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o negative_zero_test negative_zero_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_cbuffer.h>
#include <meos_npoint.h>
#include <meos_pointcloud.h>
#include <meos_pose.h>
#include <meos_rgeo.h>

static int failures;

/* Report a failed test, as #refused of nan_input_test.c reports one */
static void
check(const char *what, const char *test, bool ok)
{
  if (ok)
    return;
  printf("FAIL %s: %s\n", what, test);
  failures++;
}

/* Whether a text holds a -0, a minus before a zero no digit but 0 follows */
static bool
prints_negzero(const char *str)
{
  for (const char *p = strstr(str, "-0"); p; p = strstr(p + 1, "-0"))
  {
    /* A date holds -0 after a digit, a number never does */
    if (p > str && p[-1] >= '0' && p[-1] <= '9')
      continue;
    const char *q = p + 1;
    while (*q == '0' || *q == '.')
      q++;
    if (*q < '1' || *q > '9')
      return true;
  }
  return false;
}

/* The hexadecimal digits of the eight bytes of -0.0 and of 0.0 */
#define NEGZERO_HEX "0000000000000080"

/* Assert that a value of a type, read with -0, is the one read with 0 */
#define SAME(type, what, neg, pos) \
  do { \
    size_t n1, n2; \
    meos_errno_reset(); \
    void *a = (neg), *b = (pos); \
    check(what, "both values are built", a && b && meos_errno() == 0); \
    if (a && b) \
    { \
      check(what, "equal", type##_eq(a, b)); \
      check(what, "compared as 0", type##_cmp(a, b) == 0); \
      check(what, "the same hash", type##_hash(a) == type##_hash(b)); \
      check(what, "the same seeded hash", \
        type##_hash_extended(a, 42) == type##_hash_extended(b, 42)); \
      char *h1 = type##_as_hexwkb(a, 1, &n1); \
      char *h2 = type##_as_hexwkb(b, 1, &n2); \
      check(what, "the same bytes", strcmp(h1, h2) == 0); \
      free(h1); free(h2); \
      char *t1 = type##_out(a, 15, &n1), *t2 = type##_out(b, 15, &n2); \
      check(what, "no -0 printed", ! prints_negzero(t1)); \
      check(what, "the same text", strcmp(t1, t2) == 0); \
      free(t1); free(t2); \
    } \
    free(a); free(b); \
  } while (0)

/* Assert that the sort keys of two values of a type are the same bytes */
#define SAME_KEY(type, what, neg, pos) \
  do { \
    size_t n1, n2; \
    void *a = (neg), *b = (pos); \
    check(what, "both values are built", a && b); \
    if (a && b) \
    { \
      uint8 *k1 = type##_sortkey(a, &n1), *k2 = type##_sortkey(b, &n2); \
      check(what, "the same sort key", \
        n1 == n2 && memcmp(k1, k2, n1) == 0); \
      free(k1); free(k2); \
    } \
    free(a); free(b); \
  } while (0)

#define SAME_TEXT(type, in, neg, pos) \
  SAME(type, #in " " neg, in(neg), in(pos))
#define SAME_TEXT_KEY(type, in, neg, pos) \
  do { \
    SAME_TEXT(type, in, neg, pos); \
    SAME_KEY(type, #in " " neg, in(neg), in(pos)); \
  } while (0)

/* Assert that a temporal float is read from its bytes with the sign of its
 * zero set as the value with 0 */
static void
binary_reader(void)
{
  size_t size;
  Temporal *one = tfloat_in("1234.5@2001-01-01");
  char *hex = temporal_as_hexwkb(one, 1, &size);
  char *at = strstr(hex, "00000000004A9340");
  check("tfloat from WKB", "the value is found in its bytes", at != NULL);
  if (at)
  {
    memcpy(at, NEGZERO_HEX, strlen(NEGZERO_HEX));
    SAME(temporal, "tfloat from WKB", temporal_from_hexwkb(hex),
      tfloat_in("0@2001-01-01"));
  }
  free(hex); free(one);
}

/* The result of a function on a value the macro frees */
static Temporal *
tfloat_op(const char *str, Temporal *(*func)(const Temporal *, double),
  double arg)
{
  Temporal *temp = tfloat_in(str);
  Temporal *result = func(temp, arg);
  free(temp);
  return result;
}

/* The rounding of a value the macro frees, as #tfloat_op */
static Temporal *
rounded(Temporal *temp)
{
  Temporal *result = temporal_round(temp, 0);
  free(temp);
  return result;
}

/* Write as -0.0 every 0.0 of a value of eight-byte numbers after an offset,
 * as a value of PostGIS or pgPointCloud holds it */
static void *
host_value(void *value, size_t size, size_t offset)
{
  const double zero = 0.0, negzero = -0.0;
  for (size_t i = offset; i + sizeof(double) <= size; i += sizeof(double))
    if (memcmp((char *) value + i, &zero, sizeof(double)) == 0)
      memcpy((char *) value + i, &negzero, sizeof(double));
  return value;
}

/* The size of a value with a header of four bytes */
static size_t
var_size(const void *value)
{
  uint32_t header;
  memcpy(&header, value, sizeof(header));
  return header >> 2;
}

/* Assert that two values of one size hold the same bytes, and free them */
static void
same_bytes(const char *what, void *a, void *b, size_t size)
{
  check(what, "both values are built", a && b);
  if (a && b)
    check(what, "the same bytes", memcmp(a, b, size) == 0);
  free(a); free(b);
}

/* The reference geometry of a temporal rigid geometry is stored without the
 * -0 of the geometry it is built from, in each of its subtypes */
static void
rigid_geometry(void)
{
  GSERIALIZED *geom = geom_in("Polygon((0 0,1 0,1 1,0 0))", -1);
  /* The coordinates follow the header, the box and the counts */
  GSERIALIZED *host = geo_copy(geom);
  host_value(host, var_size(host), 40);
  check("a host polygon", "it holds -0",
    memcmp(host, geom, var_size(geom)) != 0);
  const char *poses[3] = {"Pose(Point(0 0),0)@2001-01-01",
    "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]",
    "{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]}"};
  for (int i = 0; i < 3; i++)
  {
    Temporal *tpose = tpose_in(poses[i]);
    SAME(temporal, "the geometry of a trgeometry",
      geometry_tpose_to_trgeometry(host, tpose),
      geometry_tpose_to_trgeometry(geom, tpose));
    free(tpose);
  }
  free(host); free(geom);
}

/* The box a geometry stores has the bounds of the geometry without -0 */
static void
geometry_box(void)
{
  GSERIALIZED *line = geom_in("Linestring(0 0,1 1,2 3)", -1);
  GSERIALIZED *neg = geo_scale(line, -1, 1, 1);
  GSERIALIZED *pos = geom_in("Linestring(0 0,-1 1,-2 3)", -1);
  same_bytes("the box of a scaled line", neg, pos, var_size(pos));
  free(line);
}

/* The points of a set are ordered and told apart by their values, whichever
 * zero the point given holds, and a set holds the point it is built from */
static void
point_set(void)
{
  PCDimensionSpec dims[2] = {{"X", "", 1, "double", 1, 0, true},
    {"Y", "", 2, "double", 1, 0, true}};
  PCDimensionSpec wide[5] = {{"X", "", 1, "double", 1, 0, true},
    {"Y", "", 2, "double", 1, 0, true}, {"A", "", 3, "double", 1, 0, true},
    {"B", "", 4, "double", 1, 0, true}, {"C", "", 5, "double", 1, 0, true}};
  check("a schema", "it is registered",
    meos_pc_schema_register_dims(1, 0, "none", dims, 2));
  double zero[2] = {0, 1}, two[2] = {2, 1};
  Pcpoint *p0 = pcpoint_make(1, zero, 2), *p2 = pcpoint_make(1, two, 2);
  Pcpoint *host = pcpoint_copy(p0);
  host_value(host, var_size(host), 8);
  check("a host point", "it holds -0",
    memcmp(host, p0, 8 + 2 * sizeof(double)) != 0);
  check("a host point", "equal", pcpoint_eq(host, p0));
  check("a host point", "the same hash",
    pcpoint_hash(host) == pcpoint_hash(p0));
  check("a host point", "the same seeded hash",
    pcpoint_hash_extended(host, 42) == pcpoint_hash_extended(p0, 42));
  Pcpoint *hosts[2] = {host, p2}, *points[2] = {p0, p2}, *both[2] = {host, p0};
  SAME(set, "a set of points", pcpointset_make(hosts, 2),
    pcpointset_make(points, 2));
  SAME(set, "a set of two zeros", pcpointset_make(both, 2),
    pcpointset_make(points, 1));
  Set *set = pcpointset_make(hosts, 2);
  check("a set of points", "it holds the point given",
    contains_set_pcpoint(set, host));
  check("a set of points", "it holds its first point",
    contains_set_pcpoint(set, p0));
  check("a set of points", "it holds its second point",
    contains_set_pcpoint(set, p2));
  free(set);

  /* The comparison and the hash of a point ask nothing of its schema: they
   * answer without an error where the schema is not known, and read no more
   * than the point where the schema states more bytes than it holds */
  check("a larger schema", "it is registered",
    meos_pc_schema_register_dims(2, 0, "none", wide, 5));
  const uint32_t pcids[2] = {99, 2};
  for (int i = 0; i < 2; i++)
  {
    Pcpoint *other = pcpoint_copy(host);
    memcpy((char *) other + sizeof(uint32_t), &pcids[i], sizeof(uint32_t));
    meos_errno_reset();
    check("a point without its schema", "equal to itself",
      pcpoint_cmp(other, other) == 0);
    check("a point without its schema", "the same hash",
      pcpoint_hash(other) == pcpoint_hash(other));
    check("a point without its schema", "ordered by its pcid",
      pcpoint_cmp(host, other) < 0);
    check("a point without its schema", "no error", meos_errno() == 0);
    free(other);
  }
  free(host); free(p0); free(p2);

  /* A stored 0 is read as -0 under a negative scale and no offset */
  PCDimensionSpec turned[2] = {{"X", "", 1, "int32_t", -0.01, 0, true},
    {"Y", "", 2, "int32_t", -0.01, 0, true}};
  check("a negative scale", "it is registered",
    meos_pc_schema_register_dims(3, 0, "none", turned, 2));
  double origin[2] = {0, 0};
  Pcpoint *pt = pcpoint_make(3, origin, 2);
  TInstant *inst = tpcpointinst_make(pt, 0);
  TPCBox *box = tpointcloud_to_tpcbox((Temporal *) inst);
  check("the box of a tpcpoint", "no bound is -0", box &&
    ! signbit(box->xmin) && ! signbit(box->xmax) && ! signbit(box->ymin) &&
    ! signbit(box->ymax));
  free(box); free(inst); free(pt);

  same_bytes("tpcbox_make",
    tpcbox_make(true, false, false, 1, -0.0, 1, -0.0, 1, 0, 0, NULL),
    tpcbox_make(true, false, false, 1, 0.0, 1, 0.0, 1, 0, 0, NULL),
    sizeof(TPCBox));
}

int
main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();
  const char *ways = getenv("MEOS_WAYS_CSV");
  meos_set_ways_csv(ways ? ways : "../examples/data/ways1000.csv");

  /* Text */
  SAME_TEXT_KEY(set, floatset_in, "{-0, 1}", "{0, 1}");
  SAME_TEXT_KEY(span, floatspan_in, "[-0, 1]", "[0, 1]");
  SAME_TEXT_KEY(spanset, floatspanset_in, "{[-1, -0], [1, 2]}",
    "{[-1, 0], [1, 2]}");
  SAME_TEXT_KEY(tbox, tbox_in, "TBOXFLOAT X([-0, 1])", "TBOXFLOAT X([0, 1])");
  SAME_TEXT_KEY(stbox, stbox_in, "STBOX Z((-0,-0,-0),(1,1,1))",
    "STBOX Z((0,0,0),(1,1,1))");
  SAME_TEXT_KEY(temporal, tfloat_in, "[-0@2001-01-01, 1@2001-01-02]",
    "[0@2001-01-01, 1@2001-01-02]");
  SAME_TEXT_KEY(set, geomset_in, "{\"Point(-0 1)\", \"Linestring(-0 0,1 1)\"}",
    "{\"Point(0 1)\", \"Linestring(0 0,1 1)\"}");
  SAME_TEXT_KEY(temporal, tgeompoint_in, "Point(-0 1 -0)@2001-01-01",
    "Point(0 1 0)@2001-01-01");
  SAME_TEXT_KEY(temporal, tgeogpoint_in, "Point(-0 1)@2001-01-01",
    "Point(0 1)@2001-01-01");
  SAME_TEXT_KEY(temporal, tgeometry_in,
    "Polygon((-0 0,1 0,1 1,0 0))@2001-01-01",
    "Polygon((0 0,1 0,1 1,0 0))@2001-01-01");
  SAME_TEXT(cbuffer, cbuffer_in, "Cbuffer(Point(-0 1),-0)",
    "Cbuffer(Point(0 1),0)");
  SAME_TEXT_KEY(set, cbufferset_in, "{\"Cbuffer(Point(-0 1),0.5)\"}",
    "{\"Cbuffer(Point(0 1),0.5)\"}");
  SAME_TEXT_KEY(temporal, tcbuffer_in, "Cbuffer(Point(-0 1),-0)@2001-01-01",
    "Cbuffer(Point(0 1),0)@2001-01-01");
  SAME_TEXT(pose, pose_in, "Pose(Point(-0 1),-0)", "Pose(Point(0 1),0)");
  SAME_TEXT_KEY(temporal, tpose_in, "Pose(Point(-0 1),-0)@2001-01-01",
    "Pose(Point(0 1),0)@2001-01-01");
  SAME_TEXT(npoint, npoint_in, "NPoint(1,-0)", "NPoint(1,0)");
  SAME_TEXT(nsegment, nsegment_in, "NSegment(1,-0,0.5)",
    "NSegment(1,0,0.5)");

  /* The constructors of C take the number as it is */
  SAME(temporal, "tfloatinst_make", tfloatinst_make(-0.0, 0),
    tfloatinst_make(0.0, 0));
  SAME(span, "floatspan_make", floatspan_make(-0.0, 1.0, true, true),
    floatspan_make(0.0, 1.0, true, true));
  SAME(set, "float_to_set", float_to_set(-0.0), float_to_set(0.0));
  double negs[2] = {-0.0, 1.0}, poss[2] = {0.0, 1.0};
  SAME(set, "floatset_make", floatset_make(negs, 2), floatset_make(poss, 2));

  /* The binary readers */
  binary_reader();

  /* A ring is closed by either zero */
  GSERIALIZED *ring = geom_in("Polygon((0 0,1 2,2 0,-0 0))", -1);
  check("geom_in", "a ring closed by -0 is closed", ring != NULL);
  free(ring);

  /* The operations that make a -0.0 of other numbers */
  SAME(temporal, "0 by -1", tfloat_op("0@2001-01-01", mul_tfloat_float, -1.0),
    tfloat_in("0@2001-01-01"));
  SAME(temporal, "0 over -2",
    tfloat_op("0@2001-01-01", div_tfloat_float, -2.0),
    tfloat_in("0@2001-01-01"));
  SAME(temporal, "the rounding of a tfloat",
    rounded(tfloat_in("-0.3@2001-01-01")), tfloat_in("0@2001-01-01"));
  SAME(temporal, "the rounding of a tgeompoint",
    rounded(tgeompoint_in("Point(-0.3 1)@2001-01-01")),
    tgeompoint_in("Point(0 1)@2001-01-01"));
  Span *span = floatspan_in("[-0.3, 1]");
  SAME(span, "the rounding of a span", floatspan_round(span, 0),
    floatspan_in("[0, 1]"));
  SAME(span, "the ceiling of a span", floatspan_ceil(span),
    floatspan_in("[0, 1]"));
  free(span);
  STBox *box = stbox_in("STBOX X((-0.3,1),(1,1))");
  SAME(stbox, "the rounding of a box", stbox_round(box, 0),
    stbox_in("STBOX X((0,1),(1,1))"));
  free(box);

  /* The remainder of a whole turn is a zero of the sign of the angle */
  double turn = -2 * M_PI;
  Set *turnset = floatset_make(&turn, 1);
  SAME(set, "the degrees of a set", floatset_degrees(turnset, true),
    floatset_in("{0}"));
  free(turnset);
  Span *turnspan = floatspan_make(turn, 1, true, true);
  Span *turned = floatspan_degrees(turnspan, true);
  check("the degrees of a span", "the lower bound is 0",
    turned && ! signbit(floatspan_lower(turned)));
  free(turned);
  SpanSet *turnspanset = span_to_spanset(turnspan);
  SpanSet *turnedset = floatspanset_degrees(turnspanset, true);
  check("the degrees of a span set", "the lower bound is 0",
    turnedset && ! signbit(floatspanset_lower(turnedset)));
  free(turnedset); free(turnspanset); free(turnspan);

  /* The boxes */
  same_bytes("box3d_make", box3d_make(-0.0, 1, -0.0, 1, -0.0, 1, 0),
    box3d_make(0.0, 1, 0.0, 1, 0.0, 1, 0), sizeof(BOX3D));
  same_bytes("box3d_in", box3d_in("BOX3D(-0 0 0,1 1 1)"),
    box3d_in("BOX3D(0 0 0,1 1 1)"), sizeof(BOX3D));
  box = stbox_in("SRID=4326;STBOX X((0,0),(1,1))");
  STBox *swapped = stbox_transform_pipeline(box,
    "+proj=axisswap +order=-1,2", 4326, true);
  double bound;
  /* The axis is turned over: the bound 0 stays 0 and the bound 1 is -1 */
  check("the transform of a box", "the bound 0 is not -0", swapped &&
    stbox_xmin(swapped, &bound) && (bound != 0.0 || ! signbit(bound)) &&
    stbox_xmax(swapped, &bound) && (bound != 0.0 || ! signbit(bound)));
  free(swapped); free(box);

  /* The geometries and the points of the host */
  rigid_geometry();
  geometry_box();
  point_set();

  /* A number that is not zero keeps its sign and prints it */
  check("prints_negzero", "-0.3 is no zero",
    ! prints_negzero("-0.3@2001-01-01"));
  check("prints_negzero", "-0 is one", prints_negzero("{-0, 1}"));

  meos_finalize();
  printf("negative_zero_test: %d failures\n", failures);
  return failures ? 1 : 0;
}
