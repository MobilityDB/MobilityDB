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
 * @brief A program that tests that the temporal distance of a point pair is the
 * distance between two points
 * @details The distance between two points is an exact rational of their
 * coordinates under a square root, and the answer is the double nearest it, a
 * tie going to the double whose last bit is even. Neither `hypot` of the
 * coordinate differences nor the root of their rounded squares is that double
 * on every pair: they are formulas with roundings of their own. The squared
 * form also leaves the range of a double long before the distance does, so it
 * answers that points a representable distance apart are INFINITELY far apart,
 * and that points a representable distance apart are in the SAME PLACE.
 *
 * Every expected value below is a constant, never a call to a formula, and
 * each is the one the CGAL judge `cgal_ptdist_round` accepts: it compares the
 * exact squared distance with the exact squares of the midpoints to the two
 * neighbours of the answer.
 *
 * The first part asks only what the integers settle: a 3-4-5 triangle scaled by
 * a power of two has every coordinate and every side exactly representable, and
 * `9 + 16 = 25` holds exactly, so a pair five units apart is five units apart
 * at every one of those scales and the answer carries no rounding at all.
 *
 * The second part carries the two pairs the squared form cannot represent, and
 * neither needs an oracle to check. The points `(0, 0)` and `(1e200, 1e200)`
 * stand `1.414213562373095e+200` apart, a perfectly ordinary double, while
 * `1e200 * 1e200` is infinity; and `(0, 0)` and `(1e-200, 1e-200)` stand
 * `1.414213562373095e-200` apart while `1e-200 * 1e-200` underflows to zero.
 * A kernel that squares answers `inf` and `0` for these.
 *
 * The third part carries the case that needs no overflow and no underflow at
 * all: `1e39` squares to an ordinary double whose root is `1e39` exactly, so
 * every intermediate value is representable, and the distance is nonetheless
 * above `FLT_MAX` -- the float32 maximum, which bounds no double distance. A
 * walk whose running minimum starts there answers that starting value for every
 * pair farther apart than it.
 *
 * The fourth part carries EXACT TIES, which no rounded formula is asked to
 * break: the integers of a Pythagorean triple whose hypotenuse `c` is an odd
 * integer in [2^53, 2^54), so the distance is exactly the midpoint of the two
 * doubles `c - 1` and `c + 1`, and the answer is the even one of them. The
 * first point then moves by a small `eps` either way along the first axis,
 * which leaves the rounded coordinate difference where it is and puts the
 * exact distance just below or just above that midpoint. A hypotenuse of two
 * integers is 1 modulo 4, so its tie rounds DOWN, and three coordinates carry
 * the tie that rounds UP. The fifth part carries three pairs of real AIS
 * vertices, in projected metres, on which `hypot` is not the nearest double.
 * The sixth asks a circular buffer at rest against a point, whose distance is
 * the distance less the radius: at the ties `5 - r` of a 3-4-5 triangle, and
 * where the radius is within a few units in the last place of the distance,
 * so that subtracting it from the rounded distance cancels and leaves an
 * error of percents rather than of a unit in the last place.
 * The seventh asks a point and a circular buffer at rest against one segment,
 * whose nearest point is the foot of the perpendicular: a pair in projected
 * metres, a radius a few units in the last place below the distance, a point
 * within 1e-7 of the segment's line, segments at 2^-500 and 2^500 and one
 * spanning +-1e308, and points whose distance is exactly the midpoint of two
 * doubles.
 * The eighth asks a moving point against a geometry, whose nearest approach
 * is the distance of its path to the geometry: parallel segments one or two
 * units in the last place apart, the points of a multipoint, and a line its
 * path crosses, where the distance is 0, and a moving point inside a square at
 * 1e154 and at 1e-210, whose shoelace products leave the doubles, where the
 * square bounds a region and the distance is 0. The ninth asks a segment whose
 * differences pass the largest double beside a point, in 2D, and beside the
 * end of a segment, in 3D, at a distance below four times the smallest normal
 * double. The last but one asks the nearest
 * approach instant of a point passing a point far from the origin, the
 * differences of whose coordinates span from 2 to twice its magnitude.
 *
 * Each part asks the nearest approach too, which reaches the same per-element
 * distance through the synchronous walk.
 *
 * Exactness is defined for finite coordinates, the only ones a geometry
 * holds: the last part reads geometries with an infinite coordinate, each
 * refused when read, so that no distance kernel receives one.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o distance_point_test distance_point_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>
#include <meos_cbuffer.h>

/* The number of errors raised since the last case */
static int errors = 0;

/**
 * @brief Count an error raised by MEOS instead of exiting
 */
static void
count_error(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

/**
 * @brief Return a temporal point that stays where it is over the period every
 * case shares, so the distance of a pair is the distance of two points
 */
static Temporal *
still(double x, double y)
{
  char buffer[256];
  snprintf(buffer, sizeof(buffer),
    "[POINT(%.17g %.17g)@2001-01-01, POINT(%.17g %.17g)@2001-01-02]",
    x, y, x, y);
  return tgeompoint_in(buffer);
}

/**
 * @brief Return true when a point geometry stands at the given coordinates
 * @details The comparison is of the binary forms, which carry every bit of
 * the coordinates, against a point written with 17 significant digits, which
 * read back a double exactly, as #still writes one. A comparison within a
 * tolerance would take two points 1e-200 apart for one
 */
static bool
point_at(const GSERIALIZED *gs, double x, double y)
{
  size_t size_out;
  char buffer[128];
  snprintf(buffer, sizeof(buffer), "POINT(%.17g %.17g)", x, y);
  GSERIALIZED *expected = geom_in(buffer, -1);
  char *hex1 = geo_as_hexewkb(gs, WKB_XDR, &size_out), *hex2 = geo_as_hexewkb(expected, WKB_XDR, &size_out);
  bool result = hex1 && hex2 && strcmp(hex1, hex2) == 0;
  meos_free(hex1); meos_free(hex2); meos_free(expected);
  return result;
}

/**
 * @brief Assert that every entry answering the distance of a pair of resting
 * points gives the distance between those points: the temporal distance of two
 * temporal points, the temporal distance of one against the other as a
 * geometry, the nearest approach of the two temporal points and of the first
 * against the second as a geometry, which the resting pair makes equal to it,
 * and the shortest line of the first against the second, which runs from the
 * one point to the other
 * @details Built on #still, as every case of this program is
 */
static void
every_entry(double px, double py, double qx, double qy, double expected)
{
  Temporal *p = still(px, py), *q = still(qx, qy);
  assert(p != NULL && q != NULL);

  /* two temporal points */
  Temporal *dist = tdistance_tgeo_tgeo(p, q, true);
  assert(dist != NULL);
  int count;
  double *values = tfloat_values(dist, &count);
  assert(count == 1);
  assert(values[0] == expected);
  meos_free(values);
  meos_free(dist);

  /* a temporal point and the second point as a geometry */
  char buffer[256];
  snprintf(buffer, sizeof(buffer), "POINT(%.17g %.17g)", qx, qy);
  GSERIALIZED *gs = geom_in(buffer, -1);
  assert(gs != NULL);
  Temporal *dist2 = tdistance_tgeo_geo(p, gs, true);
  assert(dist2 != NULL);
  values = tfloat_values(dist2, &count);
  assert(count == 1);
  assert(values[0] == expected);
  meos_free(values);
  meos_free(dist2);

  /* the nearest approach of two temporal points, and of a temporal point and a
   * geometry, which neither operand moving makes the distance itself */
  assert(nad_tgeo_tgeo(p, q, true) == expected);
  assert(nad_tgeo_geo(p, gs, true) == expected);

  /* the shortest line of a resting point to a point runs from the one to the
   * other, however near or far apart they stand */
  GSERIALIZED *line = shortestline_tgeo_geo(p, gs, true);
  assert(line != NULL);
  GSERIALIZED *start = line_point_n(line, 1), *end = line_point_n(line, 2);
  assert(point_at(start, px, py) && point_at(end, qx, qy));
  meos_free(start);
  meos_free(end);
  meos_free(line);

  meos_free(gs);
  meos_free(p);
  meos_free(q);
}

/**
 * @brief Return a temporal point with three coordinates that stays where it is
 * over the period every case shares, as #still does in two
 */
static Temporal *
still3d(double x, double y, double z)
{
  char buffer[320];
  snprintf(buffer, sizeof(buffer),
    "[POINT Z (%.17g %.17g %.17g)@2001-01-01, "
    "POINT Z (%.17g %.17g %.17g)@2001-01-02]", x, y, z, x, y, z);
  return tgeompoint_in(buffer);
}

/**
 * @brief Assert that the entries answering the distance of a pair of resting
 * points with three coordinates give the distance between those points: the
 * temporal distance of two temporal points and of one against the other as a
 * geometry, and the nearest approach of the two temporal points
 * @details The three-coordinate twin of #every_entry
 */
static void
every_entry3d(const double *p3, const double *q3, double expected)
{
  Temporal *p = still3d(p3[0], p3[1], p3[2]);
  Temporal *q = still3d(q3[0], q3[1], q3[2]);
  assert(p != NULL && q != NULL);

  Temporal *dist = tdistance_tgeo_tgeo(p, q, true);
  assert(dist != NULL);
  int count;
  double *values = tfloat_values(dist, &count);
  assert(count == 1);
  assert(values[0] == expected);
  meos_free(values);
  meos_free(dist);

  char buffer[256];
  snprintf(buffer, sizeof(buffer), "POINT Z (%.17g %.17g %.17g)", q3[0],
    q3[1], q3[2]);
  GSERIALIZED *gs = geom_in(buffer, -1);
  assert(gs != NULL);
  Temporal *dist2 = tdistance_tgeo_geo(p, gs, true);
  assert(dist2 != NULL);
  values = tfloat_values(dist2, &count);
  assert(count == 1);
  assert(values[0] == expected);
  meos_free(values);
  meos_free(dist2);

  assert(nad_tgeo_tgeo(p, q, true) == expected);

  meos_free(gs);
  meos_free(p);
  meos_free(q);
}

/**
 * @brief Assert that the nearest approach of a circular buffer resting at a
 * centre to a point is the expected distance less the radius
 */
static void
buffer_entry(double cx, double cy, double r, double px, double py,
  double expected)
{
  char buffer[320];
  snprintf(buffer, sizeof(buffer), "[Cbuffer(Point(%.17g %.17g),%.17g)"
    "@2001-01-01, Cbuffer(Point(%.17g %.17g),%.17g)@2001-01-02]", cx, cy, r,
    cx, cy, r);
  Temporal *temp = tcbuffer_in(buffer);
  snprintf(buffer, sizeof(buffer), "POINT(%.17g %.17g)", px, py);
  GSERIALIZED *gs = geom_in(buffer, -1);
  assert(temp != NULL && gs != NULL);
  assert(nad_tcbuffer_geo(temp, gs) == expected);
  meos_free(gs);
  meos_free(temp);
}

/**
 * @brief Assert that a point moving from `(x, 0)` to `(x, 4)` over a day
 * approaches the point `(-x, 2)` nearest at noon, halfway along its path
 * @details Read as #buffer_entry reads a moving value against a point, on the
 * nearest approach instant: the distances at the ends and at noon differ by
 * 4, which a rounded square cannot tell from `4 x^2` where `x` is far beyond
 * 2^27, so the exact comparison of the squares decides the instant
 */
static void
far_pass_entry(double x)
{
  char path[256], point[128];
  snprintf(path, sizeof(path), "[POINT(%.17g 0)@2001-01-01, "
    "POINT(%.17g 4)@2001-01-02]", x, x);
  snprintf(point, sizeof(point), "POINT(%.17g 2)", -x);
  Temporal *temp = tgeompoint_in(path);
  GSERIALIZED *gs = geom_in(point, -1);
  assert(temp != NULL && gs != NULL);
  TInstant *nai = nai_tgeo_geo(temp, gs, false);
  assert(nai != NULL);
  assert(temporal_start_timestamptz((Temporal *) nai) ==
    timestamptz_in("2001-01-01 12:00:00+00", -1));
  meos_free(nai);
  meos_free(gs);
  meos_free(temp);
}

/**
 * @brief Assert that the temporal distance of a point resting at `(0, gap)` to
 * the segment from `(-1, 0)` to `(1, 0)` is `gap` throughout
 * @details Read as #every_entry reads the temporal distance of a resting point
 * to a point geometry, here to a segment, which the temporal distance of a
 * temporal point with linear interpolation reads edge by edge: the foot of the
 * perpendicular is the origin, so the distance is `gap` exactly, however small
 */
static void
near_edge_entry(double gap)
{
  Temporal *temp = still(0.0, gap);
  GSERIALIZED *gs = geom_in("LINESTRING(-1 0,1 0)", -1);
  assert(temp != NULL && gs != NULL);
  Temporal *dist = tdistance_tgeo_geo(temp, gs, true);
  assert(dist != NULL);
  int count;
  double *values = tfloat_values(dist, &count);
  for (int i = 0; i < count; i++)
  {
    if (values[i] != gap)
    {
      printf("FAIL near_edge_entry(%.17g): distance %.17g\n", gap, values[i]);
      exit(EXIT_FAILURE);
    }
  }
  meos_free(values);
  meos_free(dist);
  meos_free(gs);
  meos_free(temp);
}

/**
 * @brief Assert that the nearest approach of a point, or of a circular buffer
 * of the given radius, resting at a centre to a segment is the expected
 * distance less the radius
 */
static void
segment_entry(double cx, double cy, double r, double ax, double ay, double bx,
  double by, double expected)
{
  char buffer[320];
  if (r == 0.0)
    snprintf(buffer, sizeof(buffer), "[POINT(%.17g %.17g)@2001-01-01, "
      "POINT(%.17g %.17g)@2001-01-02]", cx, cy, cx, cy);
  else
    snprintf(buffer, sizeof(buffer), "[Cbuffer(Point(%.17g %.17g),%.17g)"
      "@2001-01-01, Cbuffer(Point(%.17g %.17g),%.17g)@2001-01-02]", cx, cy, r,
      cx, cy, r);
  Temporal *temp = (r == 0.0) ? tgeompoint_in(buffer) : tcbuffer_in(buffer);
  snprintf(buffer, sizeof(buffer), "LINESTRING(%.17g %.17g, %.17g %.17g)", ax,
    ay, bx, by);
  GSERIALIZED *gs = geom_in(buffer, -1);
  assert(temp != NULL && gs != NULL);
  double d = (r == 0.0) ? nad_tgeo_geo(temp, gs, true) :
    nad_tcbuffer_geo(temp, gs);
  assert(d == expected);
  meos_free(gs);
  meos_free(temp);
}

/* The nearest approach of a moving point to a geometry, which is the distance
 * of its path to the geometry, against the double nearest the exact one; the
 * moving twin of #segment_entry */
static void
moving_entry(const char *trip, const char *wkt, double expected)
{
  Temporal *temp = tgeompoint_in(trip);
  GSERIALIZED *gs = geom_in(wkt, -1);
  assert(temp != NULL && gs != NULL);
  double d = nad_tgeo_geo(temp, gs, true);
  assert(d == expected);
  meos_free(gs);
  meos_free(temp);
}

/* The nearest approach of two moving points over continuous time, against the
 * double nearest the exact one, and whether they are ever and always within a
 * distance; the two-operand twin of #moving_entry */
static void
pair_entry(const char *trip1, const char *trip2, double expected, double d,
  int ever, int always)
{
  Temporal *temp1 = tgeompoint_in(trip1), *temp2 = tgeompoint_in(trip2);
  assert(temp1 != NULL && temp2 != NULL);
  assert(nad_tgeo_tgeo(temp1, temp2, true) == expected);
  assert(edwithin_tgeo_tgeo(temp1, temp2, d, true) == ever);
  assert(adwithin_tgeo_tgeo(temp1, temp2, d, true) == always);
  meos_free(temp1);
  meos_free(temp2);
}

/* The distance of two static geometries, against the double nearest the exact
 * one, asked in both orders; the static twin of #moving_entry */
static void
geometry_entry(const char *wkt1, const char *wkt2, double expected)
{
  GSERIALIZED *gs1 = geom_in(wkt1, -1), *gs2 = geom_in(wkt2, -1);
  assert(gs1 != NULL && gs2 != NULL);
  assert(geom_distance2d(gs1, gs2) == expected);
  assert(geom_distance2d(gs2, gs1) == expected);
  meos_free(gs1);
  meos_free(gs2);
}

/* The 3D distance of two static geometries, against the double nearest the
 * exact one, asked in both orders; the 3D twin of #geometry_entry */
static void
geometry3d_entry(const char *wkt1, const char *wkt2, double expected)
{
  GSERIALIZED *gs1 = geom_in(wkt1, -1), *gs2 = geom_in(wkt2, -1);
  assert(gs1 != NULL && gs2 != NULL);
  assert(geom_distance3d(gs1, gs2) == expected);
  assert(geom_distance3d(gs2, gs1) == expected);
  meos_free(gs1);
  meos_free(gs2);
}

/* The nearest approach of a moving circular buffer of constant radius to a
 * geometry, against the double nearest the exact one; the moving twin of
 * #buffer_entry */
static void
moving_buffer_entry(const char *buffer, const char *wkt, double expected)
{
  Temporal *temp = tcbuffer_in(buffer);
  GSERIALIZED *gs = geom_in(wkt, -1);
  assert(temp != NULL && gs != NULL);
  assert(nad_tcbuffer_geo(temp, gs) == expected);
  meos_free(gs);
  meos_free(temp);
}

/* Main program */
int main(void)
{
  /* Initialize MEOS */
  meos_initialize();
  meos_initialize_timezone("UTC");

  /* The 3-4-5 triangle at every scale its products stay exact over: the
   * distance is five units and carries no rounding */
  int asked = 0;
  for (int exponent = -30; exponent <= 30; exponent++)
  {
    double s = ldexp(1.0, exponent);
    every_entry(0, 0, 3 * s, 4 * s, 5 * s);
    every_entry(3 * s, 4 * s, 0, 0, 5 * s);
    /* Two points in the same place are no distance apart */
    every_entry(3 * s, 4 * s, 3 * s, 4 * s, 0.0);
    asked += 3;
  }

  /* The two pairs whose squares leave the range of a double while their
   * distance does not: the first is finite, where a squared form answers
   * infinity, and the second is not zero, where a squared form answers that
   * the points coincide. The constants are 1.414213562373095e+200 and
   * 1.414213562373095e-200 */
  const double longest = 0x1.d8f9811335b57p+664;
  const double shortest = 0x1.151f68876f410p-664;
  assert(isfinite(longest) && longest > 1.0e200);
  assert(shortest > 0.0 && shortest < 1.0e-199);
  /* the squared form really does lose both */
  assert(! isfinite(sqrt(1e200 * 1e200 + 1e200 * 1e200)));
  assert(sqrt(1e-200 * 1e-200 + 1e-200 * 1e-200) == 0.0);

  every_entry(0, 0, 1e200, 1e200, longest);
  every_entry(0, 0, 1e-200, 1e-200, shortest);
  /* and with one coordinate alone, where the square overflows just as surely */
  every_entry(0, 0, 1e200, 0, 1e200);
  every_entry(0, 0, 1e-200, 0, 1e-200);
  asked += 4;

  /* A multipoint whose farther point comes first, so that once the first is
   * read, a bound on the distance decides whether the nearer one is: the
   * nearest approach and the shortest line reach the nearer point at both ends
   * of the range, where the square of either distance is not a double */
  const double multi[][2] = {{2e-200, 1e-200}, {2e200, 1e200}};
  for (int i = 0; i < 2; i++)
  {
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "MULTIPOINT(%.17g 0, %.17g 0)",
      multi[i][0], multi[i][1]);
    Temporal *p = still(0, 0);
    GSERIALIZED *gs = geom_in(buffer, -1);
    assert(p != NULL && gs != NULL);
    assert(nad_tgeo_geo(p, gs, true) == multi[i][1]);
    GSERIALIZED *line = shortestline_tgeo_geo(p, gs, true);
    assert(line != NULL);
    GSERIALIZED *end = line_point_n(line, 2);
    assert(point_at(end, multi[i][1], 0));
    meos_free(end);
    meos_free(line);
    meos_free(gs);
    meos_free(p);
  }
  asked += 2;

  /* The case that needs NO overflow and no underflow: 1e39 squares to an
   * ordinary double and the root of that square is 1e39 exactly, so every
   * intermediate value is representable -- and the distance is still above
   * FLT_MAX, which is the float32 maximum and no bound on a double distance at
   * all. A walk whose running minimum starts there answers its own starting
   * value for every pair farther apart than that */
  assert(isfinite(1e39 * 1e39));
  assert(sqrt(1e39 * 1e39) == 1e39);
  assert(1e39 > (double) FLT_MAX);
  every_entry(0, 0, 1e39, 0, 1e39);
  /* 1.4142135623730948e+39 */
  every_entry(0, 0, 1e39, 1e39, 0x1.09fbe7fbf5380p+130);
  asked += 2;

  /* EXACT TIES. 6420259854305159^2 + 6420260338747080^2 = 9079618902470041^2,
   * the hypotenuse odd, so the distance is the midpoint of the doubles
   * 9079618902470040 and 9079618902470042 and rounds to the first, whose last
   * bit is even; moved by eps the other way, it rounds up. Each scale by a
   * power of two is exact */
  const double a2 = 6420259854305159.0, b2 = 6420260338747080.0;
  const double down2 = 0x1.020eec1b056ccp+53, up2 = 0x1.020eec1b056cdp+53;
  /* 902950485365053^2 + 8863009057253318^2 + 3702825674676854^2 =
   * 9647754511025943^2, a hypotenuse 3 modulo 4, so the tie rounds UP to
   * 9647754511025944 */
  const double a3[3] = {902950485365053.0, 8863009057253318.0,
    3702825674676854.0};
  const double down3 = 0x1.1234a7241438bp+53, up3 = 0x1.1234a7241438cp+53;
  const int scales[3] = {-600, 0, 600};
  for (int i = 0; i < 3; i++)
  {
    int e = scales[i];
    double eps = ldexp(1.0, e - 20);
    double qx = ldexp(a2, e), qy = ldexp(b2, e);
    every_entry(0, 0, qx, qy, ldexp(down2, e));
    every_entry(eps, 0, qx, qy, ldexp(down2, e));
    every_entry(- eps, 0, qx, qy, ldexp(up2, e));
    const double q3[3] = {ldexp(a3[0], e), ldexp(a3[1], e), ldexp(a3[2], e)};
    const double o3[3] = {0, 0, 0}, pe[3] = {eps, 0, 0}, me[3] = {- eps, 0, 0};
    every_entry3d(o3, q3, ldexp(up3, e));
    every_entry3d(pe, q3, ldexp(down3, e));
    every_entry3d(me, q3, ldexp(up3, e));
    asked += 6;
  }

  /* Real AIS vertices in projected metres on which `hypot` is not the nearest
   * double: 608374.7395221737, 665373.8546375738 and 638693.3597953286 */
  every_entry(407910.75106787268, 5992281.7599931061, 965422.17747977306,
    6235799.3838087982, 0x1.290ed7aa2a67dp+19);
  every_entry(825741.35049306252, 6030501.7351777172, 171449.35708826367,
    6151432.9296712717, 0x1.44e3bb5930e5bp+19);
  every_entry(171453.53092184389, 6151432.617599302, 803556.61574629182,
    6059918.14878665, 0x1.37dcab83717e3p+19);
  asked += 3;

  /* A circular buffer at rest. The point stands exactly 5 from the centre and
   * the radius is j * 2^-51, so 5 - r is the midpoint of two doubles and rounds
   * to the even one */
  buffer_entry(0, 0, ldexp(1.0, -51), 3, 4, 0x1.4000000000000p+2);
  buffer_entry(0, 0, ldexp(3.0, -51), 3, 4, 0x1.3fffffffffffep+2);
  buffer_entry(0, 0, ldexp(5.0, -51), 3, 4, 0x1.3fffffffffffep+2);
  buffer_entry(0, 0, ldexp(7.0, -51), 3, 4, 0x1.3fffffffffffcp+2);
  /* Radii a few units in the last place below the distance, in projected
   * metres: 1.2387501666881207e-12, 8.420064680985333e-13 and
   * 3.8441253815593e-12 */
  buffer_entry(658164.288, 5107229.515, 790.7534945110075, 658704.4783326653,
    5106652.032971209, 0x1.5cad5b4bd131ep-40);
  buffer_entry(403480.345, 5356924.818, 245.95254677553052, 403718.29958717315,
    5356862.606508227, 0x1.da01eba69dad5p-41);
  buffer_entry(350907.494, 5247885.866, 1021.3601095091641, 351595.69282486296,
    5248640.5572287515, 0x1.0e819b4674be7p-38);
  /* A point 2^-440 off the circle of radius 2^100, whose distance to the
   * buffer, about 2^-881 squared over twice the radius, is 2^-981 */
  buffer_entry(0, 0, 0x1p+100, 0x1p+100, 0x1p-440, 0x1p-981);
  /* A centre and a point whose difference, one and a half times the largest
   * double, is beyond it, the radius half of it, the distance to the buffer
   * the largest double */
  buffer_entry(-DBL_MAX / 2, 0, DBL_MAX / 2, DBL_MAX, 0, DBL_MAX);
  asked += 9;

  printf("%d distances answered as the distance between two points, 61 scales, "
    "4 pairs whose squares leave the range of a double, 2 multipoints whose "
    "nearer point a squared bound would skip, 2 beyond FLT_MAX whose every "
    "intermediate value is representable, 18 exact ties in two and three "
    "coordinates, 3 real pairs on which hypot is not the nearest double and 9 "
    "circular buffers at rest\n", asked);

  /* A point and a circular buffer at rest against one segment */
  int segments = 8;
  segment_entry(516962.74227634474, 5107948.610185236, 0, 516931.81200000003,
    5108222.836, 516882.48163457355, 5107913.724103649, 0x1.270a244e55fa5p+6);
  segment_entry(522708.31187730626, 5394638.409778467, 31.30297357509829,
    522836.172, 5394682.178, 522393.30386973545, 5394639.504396664,
    0x1.720bde420e71dp-43);
  segment_entry(444701.4571792798, 5328803.155586255, 0, 444840.779,
    5328781.864, 444558.37996268016, 5328825.0210837815, 0x1.a5ce9ea9cb377p-24);
  segment_entry(-2.4086662620552625e-152, -2.7425309156430855e-151, 0,
    1.4867657329013218e-151, -1.973264725736441e-151, 1.3305241696727391e-152,
    7.838752007775803e-152, 0x1.3cbb240cac384p-501);
  segment_entry(-1.5285551538279573e+150, -2.0949832398599417e+149, 0,
    -1.8044225536862182e+150, 3.656650249579651e+148, -2.5327694085907134e+150,
    -9.107457317795018e+149, 0x1.cd54da28c5143p+496);
  segment_entry(1.9065672791409535e+299, 2.2529152754140272e+297, 0, -1e+308,
    0, 1e+308, 0, 0x1.b8f089ae83eb9p+987);
  /* Exactly the midpoint of two doubles: 5j for an odd j, at two scales */
  segment_entry(-5.866124092063631e+29, 4.399593069047723e+29, 0,
    -2.4338891524382005e+32, -3.2451855365842673e+32, 2.4338891524382005e+32,
    3.2451855365842673e+32, 0x1.2829e07aa8fd4p+99);
  segment_entry(-1.0082578453796613e-07, 7.56193384034746e-08, 0,
    -4.57763671875e-05, -6.103515625e-05, 4.57763671875e-05, 6.103515625e-05,
    0x1.0ea6f398bec6ep-23);
  printf("%d points and circular buffers at rest against a segment answered as "
    "the nearest double\n", segments);

  /* A moving point against parallel segments one or two units in the last
   * place apart, against the points of a multipoint, and across a line its
   * path crosses, where the distance is 0 */
  int moving = 3;
  moving_entry("[POINT(657655.292 5181685.274)@2001-01-01, "
    "POINT(657705.292 5181685.274)@2001-01-02, "
    "POINT(657755.292 5181685.274)@2001-01-03, "
    "POINT(657805.292 5181685.274)@2001-01-04, "
    "POINT(657855.292 5181685.274)@2001-01-05]",
    "MULTILINESTRING((657650.8387083027 5181686.215331687, "
    "657837.1602424956 5181686.215331687), "
    "(657661.8867602018 5181686.215331687, "
    "657932.2051257079 5181686.215331687), "
    "(657675.1708392231 5181686.215331684, "
    "657854.8218127734 5181686.215331684))", 0x1.e1f639f800000p-1);
  moving_entry("[POINT(467291.059 5256659.43686811)@2001-01-01, "
    "POINT(467341.059 5256657.007441363)@2001-01-02, "
    "POINT(467391.059 5256657.95398316)@2001-01-03, "
    "POINT(467441.059 5256656.494698682)@2001-01-04, "
    "POINT(467491.059 5256651.3944048835)@2001-01-05]",
    "MULTIPOINT(467441.059 5256657.135135818, "
    "467441.6994371363 5256656.494698682, "
    "467441.059 5256655.854261545, 467440.4185628637 5256656.494698682)",
    0x1.321ce1b245485p-6);
  moving_entry("[POINT(652154.8599123628 5004032.085512782)@2001-01-01, "
    "POINT(652513.6326831725 5003847.107986104)@2001-01-02]",
    "LINESTRING(652703.8964077407 5003786.774758782, "
    "652322.368562004 5004155.573411469, 652318.1317795934 5003650.016050734, "
    "652060.2892375863 5004251.273621884, 652367.7547813747 5004318.638264828, "
    "652509.4005680797 5004005.870055652, 652703.4259387131 5003687.951227436)",
    0.0);
  printf("%d moving points against a geometry answered as the nearest "
    "double\n", moving);

  /* A moving point inside a square whose shoelace products leave the
   * doubles, above and below, which bounds a region and not its boundary */
  int regions = 2;
  moving_entry("[POINT(0 0)@2001-01-01, POINT(1 0)@2001-01-02]",
    "POLYGON((-1e154 -1e154,1e154 -1e154,1e154 1e154,-1e154 1e154,"
    "-1e154 -1e154))", 0.0);
  moving_entry("[POINT(0 0)@2001-01-01, POINT(1e-211 0)@2001-01-02]",
    "POLYGON((-1e-210 -1e-210,1e-210 -1e-210,1e-210 1e-210,-1e-210 1e-210,"
    "-1e-210 -1e-210))", 0.0);
  printf("%d moving points inside a polygon far from the unit answered as "
    "inside\n", regions);

  /* Ties that only a component far below the largest difference breaks: a
   * third coordinate 2^-866 of the others, the rounding error of a
   * difference below the least subnormal once scaled, the same with a
   * radius, and a point at the midpoint of two doubles from a segment 2^1100
   * times longer than its distance */
  int distant = 4;
  const double far_p3[3] = {0.0, 0.0, 0.0};
  const double far_q3[3] = {0x1.7d37073a0c333p+122, 0x1.fc495ef810444p+122,
    0x1p-744};
  every_entry3d(far_p3, far_q3, 0x1.3daddb5b0a2abp+123);
  every_entry(0x1p-289, 0.0, 0x1.5b1dfd1e46b61p+864, 0x1.ced2a6d308f2cp+864,
    0x1.2143a843e597bp+865);
  buffer_entry(0x1p-289, 0.0, 0x1p+862, 0x1.5b1dfd1e46b61p+864,
    0x1.ced2a6d308f2cp+864, 0x1.0143a843e597bp+865);
  segment_entry(-0x1.25887c8a0c4d2p-161, 0x1.b84cbacf1273bp-162, 0.0,
    -0x1.8p+952, -0x1p+953, 0x1.8p+952, 0x1p+953, 0x1.6eea9bac8f606p-161);
  /* The same with differences near 2^20: the rounding error of the first,
   * 2^-1056, falls below the least subnormal once scaled */
  distant += 2;
  every_entry(-0x1p-1056, 0.0, 0x1.4985cc3a69f83p+20, 0x1.b75d104de2a04p+20,
    0x1.129a2a30ada43p+21);
  buffer_entry(-0x1p-1056, 0.0, 0x1p-31, 0x1.4985cc3a69f83p+20,
    0x1.b75d104de2a04p+20, 0x1.129a2a30ada42p+21);
  printf("%d ties a component far below the largest difference breaks "
    "answered as the nearest double\n", distant);

  /* A tie at the midpoint of two doubles, the points (3j, 4j) * 2^158 apart
   * for an odd j, broken by a first coordinate 2^-999, far below the last
   * bit of the differences, which the differences read as they are keep */
  int unscaled = 1;
  every_entry(0x1p-999, 0.0, 0x1.37ebb720727d5p+158, 0x1.9fe4f42b4351cp+158,
    0x1.03ef189b0a131p+159);
  printf("%d tie broken by a coordinate far below the others answered as the "
    "nearest double\n", unscaled);

  /* Two moving points over continuous time: a point crossing a day against a
   * point at rest 1 from its path, the foot between two microseconds, and two
   * points meeting at a seventh of a day, each asked at a distance either
   * side of its nearest approach */
  int pairs = 4;
  const char *fast = "[POINT(0 0)@2001-01-01, POINT(1000000 0)@2001-01-02]";
  const char *rest = "[POINT(123456.789 1)@2001-01-01, "
    "POINT(123456.789 1)@2001-01-02]";
  pair_entry(fast, rest, 1.0, 1.0, 1, 0);
  pair_entry(fast, rest, 1.0, 0.999999, 0, 0);
  const char *east = "[POINT(0 0)@2001-01-01, POINT(7 0)@2001-01-02]";
  const char *fall = "[POINT(0 1)@2001-01-01, POINT(7 -6)@2001-01-02]";
  pair_entry(east, fall, 0.0, 6.0, 1, 1);
  pair_entry(east, fall, 0.0, 5.999, 1, 0);
  /* Two sequences touching only at an exclusive bound share no time */
  pairs++;
  pair_entry("[POINT(0 0)@2001-01-01, POINT(1 0)@2001-01-02)",
    "[POINT(5 0)@2001-01-02, POINT(6 0)@2001-01-03]", -1.0, 10.0, -1, -1);
  printf("%d pairs of moving points answered over continuous time\n", pairs);

  /* Two static geometries of straight edges: two points beyond the range of a
   * float and far apart in magnitude, a line against a polygon it lies in, a
   * point in a polygon's hole at 2^0 and at 2^500, two segments crossing at
   * 2^-500, and two lines of real AIS positions against a multipoint and a
   * multilinestring */
  int geometries = 9;
  geometry_entry("POINT(0 0)", "POINT(1e39 0)", 1e39);
  geometry_entry("POINT(0 0)", "POINT(1e200 1e200)", 1.414213562373095e+200);
  geometry_entry("POINT(0 0)", "POINT(1e-200 1e-200)", 1.414213562373095e-200);
  geometry_entry("LINESTRING(1 1,2 2)", "POLYGON((0 0,10 0,10 10,0 10,0 0))",
    0.0);
  geometry_entry("POINT(5 5)",
    "POLYGON((0 0,10 0,10 10,0 10,0 0),(4 4,6 4,6 6,4 6,4 4))", 1.0);
  geometry_entry("POINT(1.2445282628062274e+151 2.1381171882275312e+151)",
    "POLYGON((-1.6931743662012546e+150 2.7056831548999972e+150, "
    "3.1040731712760167e+151 2.7056831548999972e+150, "
    "3.1040731712760167e+151 3.543958923386142e+151, "
    "-1.6931743662012546e+150 3.543958923386142e+151, "
    "-1.6931743662012546e+150 2.7056831548999972e+150), "
    "(1.1400388065383313e+151 1.5799245586484565e+151, "
    "1.1400388065383313e+151 2.2346026802276848e+151, "
    "1.7947169281175597e+151 2.2346026802276848e+151, "
    "1.7947169281175597e+151 1.5799245586484565e+151, "
    "1.1400388065383313e+151 1.5799245586484565e+151))",
    9.6485492000153623e+149);
  geometry_entry("LINESTRING(-9.67067781140507e-152 1.536412426577711e-151, "
    "-2.788347170337139e-151 -1.017739775748659e-151)",
    "LINESTRING(-1.913382539786656e-151 -8.762380444905406e-152, "
    "-2.3805884974161698e-151 7.744958453700465e-152)", 0.0);
  geometry_entry("LINESTRING(553784.772 5014170.2423894415, "
    "553834.772 5014177.18323765)",
    "MULTIPOINT(553784.772 5014138.762584851, "
    "553753.2921954093 5014170.2423894415, "
    "553753.2921954093 5014170.2423894415)", 31.479804590344429);
  geometry_entry("LINESTRING(516973.61699999997 5125761.68, "
    "517023.61699999997 5125761.68, 517073.61699999997 5125761.68)",
    "MULTILINESTRING((516959.3024971603 5126202.905882021, "
    "517189.18848376896 5126202.905882021), "
    "(516975.1315332763 5126202.90588202, "
    "516981.1548022016 5126202.90588202))", 441.22588201984763);
  printf("%d pairs of static geometries answered as the nearest double\n",
    geometries);

  /* A moving circular buffer of constant radius: passing a segment one unit
   * in the last place of its height clear of it at 2^0 and at 2^-60, touching
   * it, a sequence set whose second sequence is the nearer, passing a polygon
   * with a hole at 2^500, and a real AIS trip against a multipoint */
  int buffers = 6;
  moving_buffer_entry("[Cbuffer(Point(0.7266902312949124 0.22712147138954955),"
    "0.2271214713895495)@2001-01-01 00:00:00+00, "
    "Cbuffer(Point(2.1009173093824525 0.22712147138954955),"
    "0.2271214713895495)@2001-01-01 00:10:00+00]",
    "LINESTRING(0.6544057840391131 0.0, 2.0286328621266536 0.0)",
    5.5511151231257827e-17);
  moving_buffer_entry("[Cbuffer(Point(6.303033019951502e-19 "
    "1.9699647415892317e-19),1.9699647415892312e-19)@2001-01-01 00:00:00+00, "
    "Cbuffer(Point(1.8222552888358845e-18 1.9699647415892317e-19),"
    "1.9699647415892312e-19)@2001-01-01 00:10:00+00]",
    "LINESTRING(5.67606538193829e-19 0.0, 1.7595585250345637e-18 0.0)",
    4.8148248609680896e-35);
  moving_buffer_entry("[Cbuffer(Point(-0.01527982258779692 0.3393927481655001),"
    "0.3393927481655001)@2001-01-01 00:00:00+00, "
    "Cbuffer(Point(0.896726763373336 0.3393927481655001),"
    "0.3393927481655001)@2001-01-01 00:10:00+00]",
    "LINESTRING(0.7043827299826431 0.0, 1.6163893159437763 0.0)", 0.0);
  moving_buffer_entry("{[Cbuffer(Point(0 9),0.5)@2001-01-01, "
    "Cbuffer(Point(1 9),0.5)@2001-01-02], [Cbuffer(Point(0 2),0.5)@2001-01-03, "
    "Cbuffer(Point(1 2),0.5)@2001-01-04]}", "LINESTRING(-5 0,5 0)", 1.5);
  moving_buffer_entry("[Cbuffer(Point(-1.636695303948071e+151 "
    "2.7765748011346417e+151),2.3407026591806264e+149)@2001-01-01 00:00:00+00, "
    "Cbuffer(Point(-3.273390607896142e+150 2.874776519371526e+151),"
    "2.3407026591806264e+149)@2001-01-01 00:10:00+00]",
    "POLYGON((0.0 0.0, 3.273390607896142e+151 0.0, "
    "3.273390607896142e+151 3.273390607896142e+151, "
    "0.0 3.273390607896142e+151, 0.0 0.0), "
    "(1.3093562431584567e+151 1.3093562431584567e+151, "
    "1.3093562431584567e+151 1.964034364737685e+151, "
    "1.964034364737685e+151 1.964034364737685e+151, "
    "1.964034364737685e+151 1.3093562431584567e+151, "
    "1.3093562431584567e+151 1.3093562431584567e+151))",
    3.0393203419780794e+150);
  moving_buffer_entry("[Cbuffer(Point(557196.104 5026245.457869001),47.0)"
    "@2001-01-01 00:00:00+00, Cbuffer(Point(557246.104 5026242.658582471),"
    "47.0)@2001-01-01 00:10:00+00]",
    "MULTIPOINT(556854.257438268 5026245.457869001, "
    "557196.104 5026587.3044307325, 557196.104 5025903.611307269, "
    "557537.950561732 5026245.457869001)", 244.85998629456884);
  printf("%d moving circular buffers of constant radius answered as the "
    "nearest double\n", buffers);

  /* 3D: two skew segments nearest inside both, at a height of 2 and at 2^0
   * and 2^-500 off any grid, a point above the middle of a segment, two points
   * far apart, and a point moving in 3D past a line */
  int threed = 6;
  geometry3d_entry("LINESTRING Z(-1 0 0,1 0 0)", "LINESTRING Z(0 -1 2,0 1 2)",
    2.0);
  geometry3d_entry("LINESTRING Z(-0.5292459994962462 0.06323248353375807 0.0, "
    "0.5063004071983743 0.05425922393417745 0.05986246556260197)",
    "LINESTRING Z(0.04268869440782394 -0.9688957856061766 0.4701167392280732, "
    "-0.0573981907985764 0.525515361828762 0.47011673922807323)",
    0.4402944762457317);
  geometry3d_entry("LINESTRING Z(-1.616812849097776e-151 1.931712133016675e-152 "
    "0.0, 1.5467155248049707e-151 1.6575847625178678e-152 "
    "1.8287602285593557e-152)",
    "LINESTRING Z(1.3041124485678358e-152 -2.9599149678898258e-151 "
    "1.4361767217577018e-151, -1.7534782026965946e-152 "
    "1.6054159884283372e-151 1.436176721757702e-151)",
    1.3450716061310987e-151);
  geometry3d_entry("POINT Z(0 3 4)", "LINESTRING Z(-1 0 0,1 0 0)", 5.0);
  geometry3d_entry("POINT Z(0 0 0)", "POINT Z(0 0 1e39)", 1e39);
  moving_entry("[POINT Z(-1 0 0)@2001-01-01, POINT Z(1 0 0)@2001-01-02]",
    "LINESTRING Z(0 -1 2,0 1 2)", 2.0);
  printf("%d distances in 3D answered as the nearest double\n", threed);

  /* A segment whose differences pass the largest double beside a point at a
   * distance below four times the smallest normal double, in 2D, and the end
   * of a segment beside such a segment in 3D */
  int below_normal = 2;
  geometry_entry("LINESTRING(1.1803757535815242e+308 3.2047720125160916e-308,"
    "-1.3187090408949148e+308 -1.580656146380418e-308)",
    "POINT(-1.7740015395505862e-307 1.335588e-317)", 0x0.6caad5cfb3252p-1022);
  geometry3d_entry("LINESTRING Z(-1.3030602490239442e+308 0 0,"
    "9.903394292592213e+307 7.068922442867277e-308 0)",
    "LINESTRING Z(-4.454708099646838e-308 -9 4.05998396468883e-308,0 0 0)",
    0x1.ce18ed75a908dp-1022);
  printf("%d distances below four times the smallest normal double answered "
    "as the nearest double\n", below_normal);

  /* A point passing a point far from the origin, whose differences of
   * coordinates span from 2 to twice the magnitude: from 1e60 on, a product
   * of six of them scaled into [1, 2) has bits below 2^-179 */
  const double far_pass[] = {1e17, 1e40, 1e50, 1e60, 1e100, 1e200, 1e300,
    1e307};
  int passes = (int) (sizeof(far_pass) / sizeof(far_pass[0]));
  for (int i = 0; i < passes; i++)
    far_pass_entry(far_pass[i]);
  printf("%d nearest approaches of a point passing a far point at noon\n",
    passes);

  /* A point passing a point along a path whose squared length leaves the
   * doubles below, read as #far_pass_entry reads a passage: the path runs
   * from (0, 0) to (0, len) and the point stands at (1, len / 2), nearest at
   * noon */
  const double short_path[] = {1e-150, 1e-160, 1e-170, 1e-200, 1e-300,
    0x1p-1060};
  int shorts = (int) (sizeof(short_path) / sizeof(short_path[0]));
  for (int i = 0; i < shorts; i++)
  {
    char path[256], point[128];
    snprintf(path, sizeof(path), "[POINT(0 0)@2001-01-01, "
      "POINT(0 %.17g)@2001-01-02]", short_path[i]);
    snprintf(point, sizeof(point), "POINT(1 %.17g)", short_path[i] / 2);
    Temporal *temp = tgeompoint_in(path);
    GSERIALIZED *gs = geom_in(point, -1);
    assert(temp != NULL && gs != NULL);
    TInstant *nai = nai_tgeo_geo(temp, gs, false);
    assert(nai != NULL);
    if (temporal_start_timestamptz((Temporal *) nai) !=
        timestamptz_in("2001-01-01 12:00:00+00", -1))
    {
      printf("FAIL short path %.17g: nearest approach at %lld us\n",
        short_path[i],
        (long long) temporal_start_timestamptz((Temporal *) nai));
      exit(EXIT_FAILURE);
    }
    meos_free(nai); meos_free(gs); meos_free(temp);
  }
  printf("%d nearest approaches of a point passing along a short path at "
    "noon\n", shorts);

  /* A point resting near a segment, at gaps whose squares fall below 1e-12,
   * below the smallest normal double and to zero */
  const double near_edge[] = {1.0, 1e-3, 1e-6, 1e-7, 1e-100, 1e-160, 1e-200,
    0x1p-1074};
  int nears = (int) (sizeof(near_edge) / sizeof(near_edge[0]));
  for (int i = 0; i < nears; i++)
    near_edge_entry(near_edge[i]);
  printf("%d temporal distances of a point resting near a segment\n", nears);

  /* A point resting far from the origin beside a segment far from it, whose
   * squared coordinates leave the doubles */
  {
    Temporal *temp = still(0.0, 3e300);
    GSERIALIZED *gs = geom_in("LINESTRING(-1e300 0,1e300 0)", -1);
    assert(temp != NULL && gs != NULL);
    Temporal *dist = tdistance_tgeo_geo(temp, gs, true);
    assert(dist != NULL);
    int count;
    double *values = tfloat_values(dist, &count);
    for (int i = 0; i < count; i++)
      assert(values[i] == 3e300);
    meos_free(values); meos_free(dist); meos_free(gs); meos_free(temp);
  }
  printf("1 temporal distance of a point resting far from the origin\n");

  /* A point moving from (0, 0) to (2, 0) over three microseconds passes
   * nearest the end (1, 0) of a segment at 1.5 microseconds, an instant the
   * temporal distance dates as the crossings of the temporal types are, at
   * the nearest microsecond, the tie going to the even one */
  {
    Temporal *temp = tgeompoint_in("[POINT(0 0)@2001-01-01 00:00:00, "
      "POINT(2 0)@2001-01-01 00:00:00.000003]");
    GSERIALIZED *gs = geom_in("LINESTRING(1 0,1 -1)", -1);
    assert(temp != NULL && gs != NULL);
    Temporal *dist = tdistance_tgeo_geo(temp, gs, true);
    assert(dist != NULL);
    int count;
    TimestampTz *times = temporal_timestamps(dist, &count);
    assert(count == 3);
    assert(times[1] == timestamptz_in("2001-01-01 00:00:00.000002", -1));
    meos_free(times); meos_free(dist); meos_free(gs); meos_free(temp);
  }
  printf("1 turning instant of a temporal distance dated as a crossing\n");

  /* A coordinate that is infinite lies outside the domain of exact
   * computation, and the geometry holding one is refused when read */
  const char *nonfinite[] = {"LINESTRING Z(0 0 0,1e400 1 1,2 2 2)",
    "LINESTRING Z(1e400 -1e400 1e400,1 1 1,2 2 2)"};
  int controls = (int) (sizeof(nonfinite) / sizeof(nonfinite[0]));
  meos_initialize_error_handler(count_error);
  for (int i = 0; i < controls; i++)
  {
    errors = 0;
    GSERIALIZED *gs = geom_in(nonfinite[i], -1);
    if (gs || errors == 0)
    {
      printf("FAIL %s: expected the infinite coordinate to be refused\n",
        nonfinite[i]);
      return EXIT_FAILURE;
    }
    meos_errno_reset();
  }
  printf("%d geometries holding an infinite coordinate refused when read\n",
    controls);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
