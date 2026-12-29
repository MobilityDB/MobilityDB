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
 * @brief Test of the functions that read an instant, a sequence or a sequence
 * set of each temporal type from its text, such as #tintinst_in, #tintseq_in
 * and #tintseqset_in
 * @details Each function reads the text of a value of its subtype. The text of
 * a value of another subtype, a malformed text and a null text give NULL and
 * an error. The functions for an instant and a sequence of a Boolean, a number
 * and a text assert that the text is not null.
 * The network points and the point clouds need a network or a schema to read a
 * value, so only the malformed text is tested for them.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#if CBUFFER
  #include "cbuffer/tcbuffer.h"
#endif
#if H3
  #include <meos_h3.h>
#endif
#if JSON
  #include <meos_json.h>
#endif
#if NPOINT
  #include "npoint/tnpoint.h"
#endif
#if POINTCLOUD
  #include <meos_pointcloud.h>
#endif
#if POSE
  #include "pose/tpose.h"
  #include "pose/tposechain.h"
#endif
#if QUADBIN
  #include <meos_quadbin.h>
#endif
#if S2CELL
  #include <meos_s2cell.h>
#endif
#include "temporal/temporal.h"

static int failures = 0;
static int checks = 0;

/* Test the result of a function on a text, of which @p expected states the
 * subtype, or ANYTEMPSUBTYPE for an error */
static void
check(const char *func, const char *str, void *value, tempSubtype expected)
{
  Temporal *temp = (Temporal *) value;
  bool ok = (expected == ANYTEMPSUBTYPE) ? ! temp && meos_errno() != 0 :
    temp && temp->subtype == expected && meos_errno() == 0;
  checks++;
  if (! ok)
  {
    failures++;
    printf("FAIL %s of %s: %s, errno %d\n", func, str ? str : "a null text",
      temp ? tempsubtype_name(temp->subtype) : "NULL", meos_errno());
  }
  free(temp);
  meos_errno_reset();
  return;
}

#define ERR ANYTEMPSUBTYPE

/* Test the three functions of a type on a text */
#define SUBTYPES(type, interp, str, inst, seq, seqset) \
  do { \
    check(#type "inst_in", str, type##inst_in(str), inst); \
    check(#type "seq_in", str, type##seq_in(str, interp), seq); \
    check(#type "seqset_in", str, type##seqset_in(str), seqset); \
  } while (0)

/* Test the three functions of a type on the text of each subtype, made of the
 * text of a value, and on a malformed text */
#define TYPE(type, interp, value) \
  do { \
    SUBTYPES(type, interp, value "@2001-01-01", TINSTANT, ERR, ERR); \
    SUBTYPES(type, interp, "[" value "@2001-01-01, " value "@2001-01-02]", \
      ERR, TSEQUENCE, ERR); \
    SUBTYPES(type, interp, "{[" value "@2001-01-01, " value "@2001-01-02], [" \
      value "@2001-01-04]}", ERR, ERR, TSEQUENCESET); \
    MALFORMED(type, interp); \
  } while (0)

#define MALFORMED(type, interp) \
  SUBTYPES(type, interp, "malformed", ERR, ERR, ERR)

/* Test the three functions of a type on a null text */
#define NULLTEXT(type, interp) \
  SUBTYPES(type, interp, NULL, ERR, ERR, ERR)

/* Main program */
int main(void)
{
  meos_initialize();
  /* The errors are read with meos_errno() */
  meos_initialize_noexit_error_handler();

  TYPE(tbool, STEP, "true");
  TYPE(tint, STEP, "1");
  TYPE(tbigint, STEP, "1");
  TYPE(tfloat, LINEAR, "1.5");
  TYPE(ttext, STEP, "\"AAA\"");
  check("tboolseqset_in", NULL, tboolseqset_in(NULL), ERR);
  check("tintseqset_in", NULL, tintseqset_in(NULL), ERR);
  check("tbigintseqset_in", NULL, tbigintseqset_in(NULL), ERR);
  check("tfloatseqset_in", NULL, tfloatseqset_in(NULL), ERR);
  check("ttextseqset_in", NULL, ttextseqset_in(NULL), ERR);
  TYPE(tgeompoint, LINEAR, "Point(1 1)");
  NULLTEXT(tgeompoint, LINEAR);
  TYPE(tgeogpoint, LINEAR, "Point(1 1)");
  NULLTEXT(tgeogpoint, LINEAR);
  TYPE(tgeometry, STEP, "Linestring(1 1,2 2)");
  NULLTEXT(tgeometry, STEP);
  TYPE(tgeography, STEP, "Linestring(1 1,2 2)");
  NULLTEXT(tgeography, STEP);
#if CBUFFER
  TYPE(tcbuffer, LINEAR, "Cbuffer(Point(1 1),0.5)");
  NULLTEXT(tcbuffer, LINEAR);
#endif
#if H3
  TYPE(th3index, STEP, "831c02fffffffff");
  NULLTEXT(th3index, STEP);
#endif
#if JSON
  TYPE(tjsonb, STEP, "\"{\\\"a\\\":1}\"");
  /* Without quotes, only tjsonbinst_in reads a JSON object or array */
  SUBTYPES(tjsonb, STEP, "{\"a\": 1}@2001-01-01", TINSTANT, ERR, ERR);
  SUBTYPES(tjsonb, STEP, "[1, 2]@2001-01-01", TINSTANT, ERR, ERR);
  SUBTYPES(tjsonb, STEP, "[{\"a\": 1}@2001-01-01, {\"a\": 2}@2001-01-02]",
    ERR, TSEQUENCE, ERR);
  SUBTYPES(tjsonb, STEP, "{[{\"a\": 1}@2001-01-01], [{\"a\": 2}@2001-01-02]}",
    ERR, ERR, TSEQUENCESET);
  NULLTEXT(tjsonb, STEP);
#endif
#if NPOINT
  MALFORMED(tnpoint, LINEAR);
  NULLTEXT(tnpoint, LINEAR);
#endif
#if POINTCLOUD
  MALFORMED(tpcpoint, LINEAR);
  NULLTEXT(tpcpoint, LINEAR);
  MALFORMED(tpcpatch, STEP);
  NULLTEXT(tpcpatch, STEP);
#endif
#if POSE
  TYPE(tpose, LINEAR, "Pose(Point(1 1),0.5)");
  NULLTEXT(tpose, LINEAR);
  TYPE(tposechain, LINEAR, "PoseChain(Pose(Point(0 0),0))");
  NULLTEXT(tposechain, LINEAR);
#endif
#if QUADBIN
  TYPE(tquadbin, STEP, "480fffffffffffff");
  NULLTEXT(tquadbin, STEP);
#endif
#if S2CELL
  TYPE(ts2cell, STEP, "47a1cbd595522b39");
  NULLTEXT(ts2cell, STEP);
#endif

  printf("%d checks, %d failures\n", checks, failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
