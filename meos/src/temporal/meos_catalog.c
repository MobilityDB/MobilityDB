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
 * @brief Create a cache of metadata information about MEOS types in global
 * constant arrays
 */

#include "temporal/meos_catalog.h"

/* C */
#include <assert.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <common/hashfn.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/doublen.h"
#include "temporal/temporal.h"
#if CBUFFER
  #include <meos_cbuffer.h>
#endif
#if NPOINT
  #include "npoint/tnpoint.h"
#endif

/*****************************************************************************
 * Global constants
 *****************************************************************************/

/**
 * CANONICAL ORDERING + SYNCHRONIZATION (enforced) — the type-listing arrays and
 * the subclass-predicate `||`-chains in this file MUST be kept in 1-to-1
 * correspondence with the `MeosType` enumeration in `meos_catalog.h`:
 *
 * 1. ORDER: every array/predicate lists its entries in **ascending `MeosType`
 *    enum value** (the order of the enum). A family gated behind `#if <FAMILY>`
 *    sits at its TRUE enum-value position (wrapped in the guard), never
 *    clustered elsewhere. When adding a type, insert it at its enum-value slot
 *    — do NOT append by merge order, do NOT order alphabetically.
 * 2. SYNCHRONIZATION: when a type is added to the enum it MUST also be added to
 *    `MEOS_TYPE_NAMES`, to its set/span/spanset/temp catalog row, and to every
 *    subclass predicate it belongs to (and removed from all of them together).
 *    A type present in the enum but missing from an array/predicate makes
 *    runtime lookups fail ("Unknown base type" / "operator does not exist").
 *    Merges are the usual culprit — they botch the `||`-chains into a duplicate
 *    or dead `return`; keep ONE `return` with each `#if` block stacked and a
 *    LEADING `||` on every guarded term. Re-verify this correspondence after
 *    every merge.
 *
 * Keeping both invariants makes the catalog deterministic, so two PRs adding
 * different types touch different lines and never silently drop a type.
 */

/**
 * @brief Global constant array containing, for each type of the enumeration
 * MeosType defined in file `meos_catalog.h`, its name and its CamelCase name
 * @details The name is the one of the SQL type of MobilityDB. The CamelCase
 * name is the one the bindings give the class of the type, in which each
 * capital starts one word: `TRGeometry` is temporal rigid geometry, `TPCBox`
 * is temporal point cloud box. A type no binding names, such as a PostgreSQL
 * range type, has no CamelCase name.
 */
static const struct
{
  const char *name;   /**< Name of the type */
  const char *camel;  /**< CamelCase name of the type */
} MEOS_TYPE_NAMES[] =
{
  [T_UNKNOWN]         = { "unknown",        NULL },
  [T_BOOL]            = { "bool",           "Bool" },
  [T_DATE]            = { "date",           "Date" },
  [T_DATEMULTIRANGE]  = { "datemultirange", NULL },
  [T_DATERANGE]       = { "daterange",      NULL },
  [T_DATESET]         = { "dateset",        "DateSet" },
  [T_DATESPAN]        = { "datespan",       "DateSpan" },
  [T_DATESPANSET]     = { "datespanset",    "DateSpanSet" },
  [T_DOUBLE2]         = { "double2",        NULL },
  [T_DOUBLE3]         = { "double3",        NULL },
  [T_DOUBLE4]         = { "double4",        NULL },
  [T_FLOAT8]          = { "float8",         "Float" },
  [T_FLOATSET]        = { "floatset",       "FloatSet" },
  [T_FLOATSPAN]       = { "floatspan",      "FloatSpan" },
  [T_FLOATSPANSET]    = { "floatspanset",   "FloatSpanSet" },
  [T_INT4]            = { "int4",           "Int" },
  [T_INT4MULTIRANGE]  = { "int4multirange", NULL },
  [T_INT4RANGE]       = { "int4range",      NULL },
  [T_INTSET]          = { "intset",         "IntSet" },
  [T_INTSPAN]         = { "intspan",        "IntSpan" },
  [T_INTSPANSET]      = { "intspanset",     "IntSpanSet" },
  [T_INT8]            = { "int8",           "BigInt" },
  [T_INT8MULTIRANGE]  = { "int8multirange", NULL },
  [T_INT8RANGE]       = { "int8range",      NULL },
  [T_BIGINTSET]       = { "bigintset",      "BigIntSet" },
  [T_BIGINTSPAN]      = { "bigintspan",     "BigIntSpan" },
  [T_BIGINTSPANSET]   = { "bigintspanset",  "BigIntSpanSet" },
  [T_STBOX]           = { "stbox",          "STBox" },
  [T_TBOOL]           = { "tbool",          "TBool" },
  [T_TBOX]            = { "tbox",           "TBox" },
  [T_TDOUBLE2]        = { "tdouble2",       NULL },
  [T_TDOUBLE3]        = { "tdouble3",       NULL },
  [T_TDOUBLE4]        = { "tdouble4",       NULL },
  [T_TEXT]            = { "text",           "Text" },
  [T_TEXTSET]         = { "textset",        "TextSet" },
  [T_TFLOAT]          = { "tfloat",         "TFloat" },
  [T_TIMESTAMPTZ]     = { "timestamptz",    "TimestampTz" },
  [T_TINT]            = { "tint",           "TInt" },
  [T_TSTZMULTIRANGE]  = { "tstzmultirange", NULL },
  [T_TSTZRANGE]       = { "tstzrange",      NULL },
  [T_TSTZSET]         = { "tstzset",        "TsTzSet" },
  [T_TSTZSPAN]        = { "tstzspan",       "TsTzSpan" },
  [T_TSTZSPANSET]     = { "tstzspanset",    "TsTzSpanSet" },
  [T_TTEXT]           = { "ttext",          "TText" },
  [T_GEOMETRY]        = { "geometry",       "Geometry" },
  [T_GEOMSET]         = { "geomset",        "GeomSet" },
  [T_GEOGRAPHY]       = { "geography",      "Geography" },
  [T_GEOGSET]         = { "geogset",        "GeogSet" },
  [T_TGEOMPOINT]      = { "tgeompoint",     "TGeomPoint" },
  [T_TGEOGPOINT]      = { "tgeogpoint",     "TGeogPoint" },
  [T_NPOINT]          = { "npoint",         "NPoint" },
  [T_NPOINTSET]       = { "npointset",      "NPointSet" },
  [T_NSEGMENT]        = { "nsegment",       "NSegment" },
  [T_TNPOINT]         = { "tnpoint",        "TNPoint" },
  [T_POSE]            = { "pose",           "Pose" },
  [T_POSESET]         = { "poseset",        "PoseSet" },
  [T_TPOSE]           = { "tpose",          "TPose" },
  [T_CBUFFER]         = { "cbuffer",        "CBuffer" },
  [T_CBUFFERSET]      = { "cbufferset",     "CBufferSet" },
  [T_TCBUFFER]        = { "tcbuffer",       "TCBuffer" },
  [T_TGEOMETRY]       = { "tgeometry",      "TGeometry" },
  [T_TGEOGRAPHY]      = { "tgeography",     "TGeography" },
  [T_TRGEOMETRY]      = { "trgeometry",     "TRGeometry" },
  [T_JSONB]           = { "jsonb",          "Jsonb" },
  [T_JSONPATH]        = { "jsonpath",       "JsonPath" },
  [T_JSONBSET]        = { "jsonbset",       "JsonbSet" },
  [T_TJSONB]          = { "tjsonb",         "TJsonb" },
  [T_TBIGINT]         = { "tbigint",        "TBigInt" },
  [T_H3INDEX]         = { "h3index",        "H3Index" },
  [T_H3INDEXSET]      = { "h3indexset",     "H3IndexSet" },
  [T_TH3INDEX]        = { "th3index",       "TH3Index" },
  [T_QUADBIN]         = { "quadbin",        "Quadbin" },
  [T_QUADBINSET]      = { "quadbinset",     "QuadbinSet" },
  [T_TQUADBIN]        = { "tquadbin",       "TQuadbin" },
  [T_S2CELL]          = { "s2cell",         "S2Cell" },
  [T_S2CELLSET]       = { "s2cellset",      "S2CellSet" },
  [T_TS2CELL]         = { "ts2cell",        "TS2Cell" },
  [T_PCPOINT]         = { "pcpoint",        "PCPoint" },
  [T_PCPOINTSET]      = { "pcpointset",     "PCPointSet" },
  [T_TPCPOINT]        = { "tpcpoint",       "TPCPoint" },
  [T_PCPATCH]         = { "pcpatch",        "PCPatch" },
  [T_PCPATCHSET]      = { "pcpatchset",     "PCPatchSet" },
  [T_TPCPATCH]        = { "tpcpatch",       "TPCPatch" },
  [T_TPCBOX]          = { "tpcbox",         "TPCBox" },
  [T_RAQUET]          = { "raquet",         "RaQuet" },
  [T_RASTER]          = { "raster",         "Raster" },
  [T_POSECHAIN]       = { "posechain",      "PoseChain" },
  [T_POSECHAINSET]    = { "posechainset",   "PoseChainSet" },
  [T_TPOSECHAIN]      = { "tposechain",     "TPoseChain" },
};

/**
 * @brief Global constant array containing the operator names corresponding to
 * the enumeration MeosOper defined in file `meos_catalog.h`
 */
static const char *MEOS_OPER_NAMES[] =
{
  [UNKNOWN_OP] = "",
  [EQ_OP] = "=",
  [NE_OP] = "<>",
  [LT_OP] = "<",
  [LE_OP] = "<=",
  [GT_OP] = ">",
  [GE_OP] = ">=",
  [ADJACENT_OP] = "-|-",
  [UNION_OP] = "+",
  [MINUS_OP] = "-",
  [INTERSECT_OP] = "*",
  [OVERLAPS_OP] = "&&",
  [CONTAINS_OP] = "@>",
  [CONTAINED_OP] = "<@",
  [SAME_OP] = "~=",
  [LEFT_OP] = "<<",
  [OVERLEFT_OP] = "&<",
  [RIGHT_OP] = ">>",
  [OVERRIGHT_OP] = "&>",
  [BELOW_OP] = "<<|",
  [OVERBELOW_OP] = "&<|",
  [ABOVE_OP] = "|>>",
  [OVERABOVE_OP] = "|&>",
  [FRONT_OP] = "<</",
  [OVERFRONT_OP] = "&</",
  [BACK_OP] = "/>>",
  [OVERBACK_OP] = "/&>",
  [BEFORE_OP] = "<<#",
  [OVERBEFORE_OP] = "&<#",
  [AFTER_OP] = "#>>",
  [OVERAFTER_OP] = "#&>",
  [EVEREQ_OP] = "?=",
  [EVERNE_OP] = "?<>",
  [EVERLT_OP] = "?<",
  [EVERLE_OP] = "?<=",
  [EVERGT_OP] = "?>",
  [EVERGE_OP] = "?>=",
  [ALWAYSEQ_OP] = "%=",
  [ALWAYSNE_OP] = "%<>",
  [ALWAYSLT_OP] = "%<",
  [ALWAYSLE_OP] = "%<=",
  [ALWAYSGT_OP] = "%>",
  [ALWAYSGE_OP] = "%>=",
#if JSON
  [TEMPCONTAINS_OP] = "#@>",
  [TEMPCONTAINED_OP] = "<@#",
#endif /* JSON */
  [EVEROVERLAPS_OP] = "?&&",
  [ALWAYSOVERLAPS_OP] = "%&&",
};

/**
 * @brief Global constant array containing the types related to each type of
 * the enumeration MeosType
 * @details The enumeration is defined in file `meos_catalog.h` and the array
 * is indexed by the type itself.
 * @note Every field is named after the function that reads it, so that a
 * relation that does not apply to a type keeps the value `T_UNKNOWN` and a
 * type of the wrong kind is rejected as it was by the arrays of pairs that
 * this array replaces. A relation and its inverse are read from the entry of
 * each of the two types, so that every lookup is an access to this array
 */
static const reltype_catalog_struct MEOS_RELTYPE_CATALOG[] =
{
  [T_DATE] = { .basetype_settype = T_DATESET, .basetype_spantype = T_DATESPAN },
  [T_DATESET] = { .type_bboxtype = T_DATESPAN, .settype_basetype = T_DATE },
  [T_DATESPAN] = { .type_bboxtype = T_DATESPAN, .spantype_basetype = T_DATE,
    .spantype_spansettype = T_DATESPANSET },
  [T_DATESPANSET] = { .type_bboxtype = T_DATESPAN,
    .spansettype_spantype = T_DATESPAN },
  [T_FLOAT8] = { .basetype_settype = T_FLOATSET,
    .basetype_spantype = T_FLOATSPAN },
  [T_FLOATSET] = { .type_bboxtype = T_FLOATSPAN, .settype_basetype = T_FLOAT8 },
  [T_FLOATSPAN] = { .type_bboxtype = T_FLOATSPAN, .spantype_basetype = T_FLOAT8,
    .spantype_spansettype = T_FLOATSPANSET },
  [T_FLOATSPANSET] = { .type_bboxtype = T_FLOATSPAN,
    .spansettype_spantype = T_FLOATSPAN },
  [T_INT4] = { .basetype_settype = T_INTSET, .basetype_spantype = T_INTSPAN },
  [T_INTSET] = { .type_bboxtype = T_INTSPAN, .settype_basetype = T_INT4 },
  [T_INTSPAN] = { .type_bboxtype = T_INTSPAN, .spantype_basetype = T_INT4,
    .spantype_spansettype = T_INTSPANSET },
  [T_INTSPANSET] = { .type_bboxtype = T_INTSPAN,
    .spansettype_spantype = T_INTSPAN },
  [T_INT8] = { .basetype_settype = T_BIGINTSET,
    .basetype_spantype = T_BIGINTSPAN },
  [T_BIGINTSET] = { .type_bboxtype = T_BIGINTSPAN, .settype_basetype = T_INT8 },
  [T_BIGINTSPAN] = { .type_bboxtype = T_BIGINTSPAN, .spantype_basetype = T_INT8,
    .spantype_spansettype = T_BIGINTSPANSET },
  [T_BIGINTSPANSET] = { .type_bboxtype = T_BIGINTSPAN,
    .spansettype_spantype = T_BIGINTSPAN },
  [T_TBOOL] = { .type_bboxtype = T_TSTZSPAN, .temptype_basetype = T_BOOL },
  [T_TDOUBLE2] = { .type_bboxtype = T_TSTZSPAN, .temptype_basetype = T_DOUBLE2 },
  [T_TDOUBLE3] = { .type_bboxtype = T_TSTZSPAN, .temptype_basetype = T_DOUBLE3 },
  [T_TDOUBLE4] = { .type_bboxtype = T_TSTZSPAN, .temptype_basetype = T_DOUBLE4 },
  [T_TEXT] = { .basetype_settype = T_TEXTSET },
  [T_TEXTSET] = { .settype_basetype = T_TEXT },
  [T_TFLOAT] = { .type_bboxtype = T_TBOX, .temptype_basetype = T_FLOAT8 },
  [T_TIMESTAMPTZ] = { .basetype_settype = T_TSTZSET,
    .basetype_spantype = T_TSTZSPAN },
  [T_TINT] = { .type_bboxtype = T_TBOX, .temptype_basetype = T_INT4 },
  [T_TSTZSET] = { .type_bboxtype = T_TSTZSPAN,
    .settype_basetype = T_TIMESTAMPTZ },
  [T_TSTZSPAN] = { .type_bboxtype = T_TSTZSPAN,
    .spantype_basetype = T_TIMESTAMPTZ,
    .spantype_spansettype = T_TSTZSPANSET },
  [T_TSTZSPANSET] = { .type_bboxtype = T_TSTZSPAN,
    .spansettype_spantype = T_TSTZSPAN },
  [T_TTEXT] = { .type_bboxtype = T_TSTZSPAN, .temptype_basetype = T_TEXT },
  [T_TBOX] = { .type_bboxtype = T_TBOX },
  [T_STBOX] = { .type_bboxtype = T_STBOX },
  [T_GEOMETRY] = { .basetype_settype = T_GEOMSET },
  [T_GEOMSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_GEOMETRY },
  [T_GEOGRAPHY] = { .basetype_settype = T_GEOGSET },
  [T_GEOGSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_GEOGRAPHY },
  [T_TGEOMPOINT] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_GEOMETRY },
  [T_TGEOGPOINT] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_GEOGRAPHY },
  [T_NPOINT] = { .basetype_settype = T_NPOINTSET },
  [T_NPOINTSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_NPOINT },
  [T_TNPOINT] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_NPOINT },
  [T_POSE] = { .basetype_settype = T_POSESET },
  [T_POSESET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_POSE },
  [T_POSECHAIN] = { .basetype_settype = T_POSECHAINSET },
  [T_POSECHAINSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_POSECHAIN },
  [T_TPOSECHAIN] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_POSECHAIN },
  [T_TPOSE] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_POSE },
  [T_CBUFFER] = { .basetype_settype = T_CBUFFERSET },
  [T_CBUFFERSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_CBUFFER },
  [T_TCBUFFER] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_CBUFFER },
  [T_TGEOMETRY] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_GEOMETRY },
  [T_TGEOGRAPHY] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_GEOGRAPHY },
  [T_TRGEOMETRY] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_POSE },
  [T_JSONB] = { .basetype_settype = T_JSONBSET },
  [T_JSONBSET] = { .settype_basetype = T_JSONB },
  [T_TJSONB] = { .type_bboxtype = T_TSTZSPAN, .temptype_basetype = T_JSONB },
  [T_TBIGINT] = { .type_bboxtype = T_TBOX, .temptype_basetype = T_INT8 },
  [T_H3INDEX] = { .basetype_settype = T_H3INDEXSET },
  [T_H3INDEXSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_H3INDEX },
  [T_TH3INDEX] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_H3INDEX },
  [T_QUADBIN] = { .basetype_settype = T_QUADBINSET },
  [T_QUADBINSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_QUADBIN },
  [T_TQUADBIN] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_QUADBIN },
  [T_S2CELL] = { .basetype_settype = T_S2CELLSET },
  [T_S2CELLSET] = { .type_bboxtype = T_STBOX, .settype_basetype = T_S2CELL },
  [T_TS2CELL] = { .type_bboxtype = T_STBOX, .temptype_basetype = T_S2CELL },
  [T_PCPOINT] = { .basetype_settype = T_PCPOINTSET },
  [T_PCPOINTSET] = { .settype_basetype = T_PCPOINT },
  [T_TPCPOINT] = { .type_bboxtype = T_TPCBOX, .temptype_basetype = T_PCPOINT },
  [T_PCPATCH] = { .basetype_settype = T_PCPATCHSET },
  [T_PCPATCHSET] = { .settype_basetype = T_PCPATCH },
  [T_TPCPATCH] = { .type_bboxtype = T_TPCBOX, .temptype_basetype = T_PCPATCH },
  [T_TPCBOX] = { .type_bboxtype = T_TPCBOX },
};

#define TEMPSUBTYPE_STR_MAXLEN 12

/**
 * @brief Global constant array storing the string representation of the
 * concrete subtypes of temporal types
 */
static const char *MEOS_TEMPSUBTYPE_NAMES[] =
{
  [ANYTEMPSUBTYPE] = "Any subtype",
  [TINSTANT] = "Instant",
  [TSEQUENCE] = "Sequence",
  [TSEQUENCESET] = "SequenceSet"
};

#define INTERP_STR_MAXLEN 8

/**
 * @brief Global constant array containing the interpolation names
 * corresponding to the enumeration interpType defined in file `meos_catalog.h`
 * @note The names are in lowercase since they are used in error messages
 */
static const char * MEOS_INTERPTYPE_NAMES[] =
{
  [INTERP_NONE] = "None",
  [DISCRETE] = "Discrete",
  [STEP] = "Step",
  [LINEAR] = "Linear"
};

/*****************************************************************************/

/*****************************************************************************/

/**
 * @brief Return the string representation of the MEOS type
 */
const char *
meostype_name(MeosType type)
{
  /* Defensive: an out-of-range or unmapped MeosType returns NULL from
   * the designated-initializer array, and propagating that through to
   * meos_error's %s segfaults inside __strlen_avx2. Return a sentinel
   * string instead so the caller's error message survives. */
  const int n = (int) (sizeof(MEOS_TYPE_NAMES) / sizeof(MEOS_TYPE_NAMES[0]));
  if ((int) type < 0 || (int) type >= n || MEOS_TYPE_NAMES[type].name == NULL)
    return "unknown";
  return MEOS_TYPE_NAMES[type].name;
}

/**
 * @brief Return the CamelCase name of the MEOS type, the name that the
 * bindings give its class, or NULL when the type has none
 * @details In a function name, the type is written with this name with only
 * its first letter in uppercase: `toTstzspanset`, `expandBigint`.
 * @param[in] type Type
 * @see #meostype_name
 */
const char *
meostype_camel_name(MeosType type)
{
  const int n = (int) (sizeof(MEOS_TYPE_NAMES) / sizeof(MEOS_TYPE_NAMES[0]));
  if ((int) type < 0 || (int) type >= n)
    return NULL;
  return MEOS_TYPE_NAMES[type].camel;
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_inout
 * @brief Return the name of a temporal subtype: `Any subtype`, `Instant`,
 * `Sequence` or `SequenceSet`
 * @param[in] subtype Temporal subtype
 * @note This is the counterpart of #tempsubtype_from_string(), so a host
 * passes a subtype and reads it back as text, as #temporal_subtype() answers it
 * @errval NULL
 */
const char *
tempsubtype_name(tempSubtype subtype)
{
  const int n = (int) (sizeof(MEOS_TEMPSUBTYPE_NAMES) / sizeof(char *));
  if ((int) subtype < 0 || (int) subtype >= n)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Unknown temporal subtype: %d", (int) subtype);
    return NULL;
  }
  return MEOS_TEMPSUBTYPE_NAMES[subtype];
}

/**
 * @brief Return in the last argument the enum value corresponding to the
 * string representation of the concrete subtype of a temporal type, and
 * whether the string names one
 * @details Leading and trailing spaces are ignored and the name is read
 * without regard to case. An unknown name answers false without raising, so a
 * caller reading a type modifier tries the name as another of its parts
 */
bool
tempsubtype_parse(const char *str, int16 *subtype)
{
  char *tmpstr;
  size_t tmpstartpos, tmpendpos;
  size_t i;

  /* Initialize */
  *subtype = 0;
  /* Locate any leading/trailing spaces */
  tmpstartpos = 0;
  for (i = 0; i < strlen(str); i++)
  {
    if (str[i] != ' ')
    {
      tmpstartpos = i;
      break;
    }
  }
  tmpendpos = strlen(str) - 1;
  for (i = strlen(str) - 1; i != 0; i--)
  {
    if (str[i] != ' ')
    {
      tmpendpos = i;
      break;
    }
  }
  tmpstr = palloc(tmpendpos - tmpstartpos + 2);
  for (i = tmpstartpos; i <= tmpendpos; i++)
    tmpstr[i - tmpstartpos] = str[i];
  /* Add NULL to terminate */
  tmpstr[i - tmpstartpos] = '\0';
  size_t len = strlen(tmpstr);
  /* Now check for the type */
  size_t n = sizeof(MEOS_TEMPSUBTYPE_NAMES) / sizeof(char *);
  for (i = 0; i < n; i++)
  {
    if (len == strnlen(MEOS_TEMPSUBTYPE_NAMES[i], TEMPSUBTYPE_STR_MAXLEN) &&
      ! pg_strncasecmp(tmpstr, MEOS_TEMPSUBTYPE_NAMES[i], TEMPSUBTYPE_STR_MAXLEN))
    {
      *subtype = i;
      pfree(tmpstr);
      return true;
    }
  }
  pfree(tmpstr);
  return false;
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return the temporal subtype corresponding to its name
 * @details The name is read without regard to case and its leading and
 * trailing spaces are ignored, as #tempsubtype_parse() reads it.
 * @param[in] str Subtype name: `Any subtype`, `Instant`, `Sequence` or
 * `SequenceSet`
 * @note This is the parser counterpart of #tempsubtype_name()
 * @errval -1
 */
tempSubtype
tempsubtype_from_string(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, (tempSubtype) -1);

  int16_t subtype;
  if (tempsubtype_parse(str, &subtype))
    return (tempSubtype) subtype;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Unknown temporal subtype: %s", str);
  return (tempSubtype) -1;
}

/**
 * @brief Ensure that the subtype of a temporal value is valid
 * @note The function is used for the dispatch functions for temporal types
 */
bool
temptype_subtype(tempSubtype subtype)
{
  return (subtype == TINSTANT || subtype == TSEQUENCE ||
    subtype == TSEQUENCESET);
}

/**
 * @brief Ensure that the subtype of a temporal value is valid
 * @note The function is used for the the analyze and selectivity functions
 */
bool
temptype_subtype_all(tempSubtype subtype)
{
  return (subtype == ANYTEMPSUBTYPE ||
    subtype == TINSTANT || subtype == TSEQUENCE || subtype == TSEQUENCESET);
}

/*****************************************************************************/

/**
 * @brief Return the string name from a MEOS operator number
 */
const char *
meosoper_name(MeosOper oper)
{
  return MEOS_OPER_NAMES[oper];
}

/**
 * @brief Return the type whose name is a string, the inverse of #meostype_name
 * @details The name is the canonical one #meostype_name answers, which every
 * host gives the type: the SQL type of MobilityDB and the column type of
 * MobilityDuck. A name naming no type answers @p T_UNKNOWN
 * @param[in] name Name of the type
 */
MeosType
meostype_from_string(const char *name)
{
  int n = (int) (sizeof(MEOS_TYPE_NAMES) / sizeof(MEOS_TYPE_NAMES[0]));
  for (int i = 0; i < n; i++)
  {
    if (MEOS_TYPE_NAMES[i].name && strcmp(MEOS_TYPE_NAMES[i].name, name) == 0)
      return (MeosType) i;
  }
  return T_UNKNOWN;
}

/**
 * @brief Return the operator whose name is a string, `UNKNOWN_OP` where MEOS
 * has none of that name
 * @param[in] str Name of the operator
 * @note An operator of a family the build leaves out has no name, so its
 * entry of #MEOS_OPER_NAMES is skipped
 */
MeosOper
meosoper_find(const char *str)
{
  int n = sizeof(MEOS_OPER_NAMES) / sizeof(char *);
  for (int i = UNKNOWN_OP + 1; i < n; i++)
  {
    if (MEOS_OPER_NAMES[i] && strcmp(MEOS_OPER_NAMES[i], str) == 0)
      return i;
  }
  return UNKNOWN_OP;
}

/**
 * @brief Return the operator whose name is a string, the inverse of
 * #meosoper_name
 * @details A name naming no operator is an error, as in #interptype_from_string
 * @param[in] str Name of the operator, such as `&&`
 * @errval UNKNOWN_OP
 */
MeosOper
meosoper_from_string(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, UNKNOWN_OP);

  MeosOper result = meosoper_find(str);
  if (result == UNKNOWN_OP)
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE, "Unknown operator: %s", str);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_inout
 * @brief Return the name of an interpolation: `None`, `Discrete`, `Step` or
 * `Linear`
 * @param[in] interp Interpolation
 * @note This is the counterpart of #interptype_from_string(), so a host
 * passes an interpolation and reads it back as text, as the SQL functions do
 * @errval NULL
 */
const char *
interptype_name(interpType interp)
{
  const int n = (int) (sizeof(MEOS_INTERPTYPE_NAMES) / sizeof(char *));
  if ((int) interp < 0 || (int) interp >= n)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Unknown interpolation type: %d", (int) interp);
    return NULL;
  }
  return MEOS_INTERPTYPE_NAMES[interp];
}

/**
 * @ingroup meos_temporal_inout
 * @brief Return the interpolation corresponding to its name
 * @details The name is read without regard to case, so a host passing the
 * interpolation of a constructor or a conversion as text, as the SQL
 * functions do, reaches the value the C function takes.
 * @param[in] str Interpolation name: `none`, `discrete`, `step` or `linear`
 * @note This is the parser counterpart of #interptype_name()
 * @errval INTERP_NONE
 */
interpType
interptype_from_string(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, INTERP_NONE);

  int n = sizeof(MEOS_INTERPTYPE_NAMES) / sizeof(char *);
  for (int i = 0; i < n; i++)
  {
    if (pg_strncasecmp(str, MEOS_INTERPTYPE_NAMES[i], INTERP_STR_MAXLEN) == 0)
      return i;
  }
  /* Error */
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Unknown interpolation type: %s", str);
  return INTERP_NONE; /* make compiler quiet */
}

/*****************************************************************************
 * Cache functions
 *****************************************************************************/

/**
 * @brief Return the base type from the temporal type
 */
MeosType
temptype_basetype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n &&
      MEOS_RELTYPE_CATALOG[type].temptype_basetype != T_UNKNOWN)
    return MEOS_RELTYPE_CATALOG[type].temptype_basetype;
  /* We only arrive here on error */
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "type %d is not a temporal type", type);
  return T_UNKNOWN;
}

/*****************************************************************************
 * Catalog functions
 *****************************************************************************/

/**
 * @brief Return the bounding box type of a type
 * @details A box type, a span or a temporal, spatiotemporal or point cloud
 * box, is its own bounding box; every other type is bounded by its box: the
 * span its bounds state for a number or time set and for a span set, the
 * spatiotemporal box a spatial set stores, a span for a temporal alphanumeric
 * value, a temporal box for a temporal number, a spatiotemporal box for a
 * temporal spatial value, and a point cloud box for a temporal point cloud
 * value, whose dimensions live in the schema its identifier names. Every host
 * indexes a value by this box, so the GiST and SP-GiST operator classes of
 * MobilityDB and the in-memory RTree and SPTree, which MobilityDuck's indexes
 * are, store the same key. A type with no box, such as a base type, an
 * alphanumeric set or a point cloud set, answers @p T_UNKNOWN.
 */
MeosType
type_bboxtype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n)
    return MEOS_RELTYPE_CATALOG[type].type_bboxtype;
  return T_UNKNOWN;
}

/**
 * @brief Return the base type from a set type
 */
MeosType
settype_basetype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n &&
      MEOS_RELTYPE_CATALOG[type].settype_basetype != T_UNKNOWN)
    return MEOS_RELTYPE_CATALOG[type].settype_basetype;
  /* We only arrive here on error */
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "type %s is not a set type", meostype_name(type));
  return T_UNKNOWN;
}

/**
 * @brief Return the base type from the set type
 */
MeosType
basetype_settype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n &&
      MEOS_RELTYPE_CATALOG[type].basetype_settype != T_UNKNOWN)
    return MEOS_RELTYPE_CATALOG[type].basetype_settype;
  /* We only arrive here on error */
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "type %s is not a set type", meostype_name(type));
  return T_UNKNOWN;
}

/**
 * @brief Return the base type from the span type
 */
MeosType
spantype_basetype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n &&
      MEOS_RELTYPE_CATALOG[type].spantype_basetype != T_UNKNOWN)
    return MEOS_RELTYPE_CATALOG[type].spantype_basetype;
  /* We only arrive here on error */
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "type %s is not a span type", meostype_name(type));
  return T_UNKNOWN;
}

/**
 * @brief Return the span type from the span set type
 */
MeosType
spansettype_spantype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n &&
      MEOS_RELTYPE_CATALOG[type].spansettype_spantype != T_UNKNOWN)
    return MEOS_RELTYPE_CATALOG[type].spansettype_spantype;
  /* We only arrive here on error */
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "type %s is not a span set type", meostype_name(type));
  return T_UNKNOWN;
}

/**
 * @brief Return the span type of a base type
 */
MeosType
basetype_spantype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n &&
      MEOS_RELTYPE_CATALOG[type].basetype_spantype != T_UNKNOWN)
    return MEOS_RELTYPE_CATALOG[type].basetype_spantype;
  /* We only arrive here on error */
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "type %s is not a span type", meostype_name(type));
  return T_UNKNOWN;
}

/**
 * @brief Return the span type from the span set type
 */
MeosType
spantype_spansettype(MeosType type)
{
  size_t n = sizeof(MEOS_RELTYPE_CATALOG) / sizeof(reltype_catalog_struct);
  if ((size_t) type < n &&
      MEOS_RELTYPE_CATALOG[type].spantype_spansettype != T_UNKNOWN)
    return MEOS_RELTYPE_CATALOG[type].spantype_spansettype;
  /* We only arrive here on error */
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "type %s is not a span type", meostype_name(type));
  return T_UNKNOWN;
}

/*****************************************************************************/

/**
 * @brief Return true if the type is a base type of one of the template types,
 * that is, @p Set, @p Span, @p SpanSet, and @p Temporal
 */
bool
meos_basetype(MeosType type)
{
  return (type == T_BOOL || type == T_DATE ||
    /* The doubleX are internal types used for temporal aggregation */
    type == T_DOUBLE2 || type == T_DOUBLE3 || type == T_DOUBLE4 ||
    type == T_FLOAT8 || type == T_INT4 || type == T_INT8 ||
    type == T_TEXT || type == T_TIMESTAMPTZ || type == T_GEOMETRY ||
    type == T_GEOGRAPHY || type == T_NPOINT || type == T_POSE ||
    type == T_POSECHAIN ||
    type == T_CBUFFER || type == T_JSONB || type == T_H3INDEX ||
    type == T_QUADBIN || type == T_S2CELL || type == T_PCPOINT ||
    type == T_PCPATCH);
}

/**
 * @brief Return true if the values of the base type are passed by value
 */
bool
basetype_byvalue(MeosType type)
{
  return (type == T_BOOL || type == T_DATE || type == T_FLOAT8 ||
    type == T_INT4 || type == T_INT8 || type == T_TIMESTAMPTZ ||
    type == T_H3INDEX || type == T_QUADBIN || type == T_S2CELL);
}

/**
 * @brief Return true if the values of the base type are of variable length
 */
bool
basetype_varlength(MeosType type)
{
  return (type == T_TEXT || type == T_GEOMETRY || type == T_GEOGRAPHY ||
    type == T_POSE || type == T_POSECHAIN || type == T_PCPOINT ||
    type == T_PCPATCH);
}

/**
 * @brief Return the length of a MEOS type
 * @errval SHRT_MAX
 */
int16
meostype_length(MeosType type)
{
  if (basetype_byvalue(type))
    return sizeof(Datum);
  /* The varlena base types read most often come before the type families */
  if (type == T_TEXT || type == T_GEOMETRY || type == T_GEOGRAPHY)
    return -1;
  if (span_type(type))
    return sizeof(Span);
  if (set_type(type) || spanset_type(type) || temporal_type(type))
    return -1;
  if (type == T_DOUBLE2)
    return sizeof(double2);
  if (type == T_DOUBLE3)
    return sizeof(double3);
  if (type == T_DOUBLE4)
    return sizeof(double4);
#if CBUFFER
  if (type == T_CBUFFER)
    return -1;
#endif
#if JSON
  /* Both JSON types are varlena: Jsonb carries a varlena header and JsonPath is
   * `int32 vl_len_; uint32 header; char data[]`. */
  if (type == T_JSONB || type == T_JSONPATH)
    return -1;
#endif
#if NPOINT
  if (type == T_NPOINT)
    return sizeof(Npoint);
#endif
#if POSE
  if (type == T_POSE)
    return -1;
  if (type == T_POSECHAIN)
    return -1;
#endif
#if POINTCLOUD
  if (type == T_PCPOINT || type == T_PCPATCH)
    return -1;
#endif
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "Unknown base type: %s", meostype_name(type));
  return SHRT_MAX;
}

/**
 * @brief Return true if the header of the WKB representation of a value of
 * the type carries the type, which #type_header_to_wkb_buf writes, the body
 * of the value not stating it as the body of a set, a span, a span set or a
 * temporal value does
 */
bool
wkb_header_states_type(MeosType type)
{
  return (type == T_TBOX || type == T_STBOX
#if POINTCLOUD
    || type == T_TPCBOX
#endif /* POINTCLOUD */
#if CBUFFER
    || type == T_CBUFFER
#endif /* CBUFFER */
#if H3
    || type == T_H3INDEX
#endif /* H3 */
#if NPOINT
    || type == T_NPOINT || type == T_NSEGMENT
#endif /* NPOINT */
#if POSE
    || type == T_POSE || type == T_POSECHAIN
#endif /* POSE */
#if QUADBIN
    || type == T_QUADBIN
#endif /* QUADBIN */
#if S2CELL
    || type == T_S2CELL
#endif /* S2CELL */
    );
}

/**
 * @brief Return true if the type is an alphanumeric base type
 */
bool
alphanum_basetype(MeosType type)
{
  return (type == T_BOOL || type == T_DATE || type == T_FLOAT8 ||
    type == T_INT4 || type == T_INT8 || type == T_TEXT ||
    type == T_TIMESTAMPTZ || type == T_JSONB || type == T_H3INDEX ||
    type == T_QUADBIN || type == T_S2CELL);
}

/**
 * @brief Ensure that a type is an alphanumeric base type
 */
bool
ensure_alphanum_basetype(MeosType type)
{
  if (alphanum_basetype(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The value must be of an alphanumeric base type");
  return false;
}

/**
 * @brief Return true if the type is an alphanumeric base type
 */
bool
alphanum_temptype(MeosType type)
{
  return (type == T_TBOOL || type == T_TFLOAT || type == T_TINT ||
    type == T_TTEXT || type == T_TJSONB || type == T_TBIGINT);
}

/**
 * @brief Return true if the type is a geo base type
 */
bool
geo_basetype(MeosType type)
{
  return (type == T_GEOMETRY || type == T_GEOGRAPHY);
}

/**
 * @brief Return true if the type is a spatial base type
 */
bool
spatial_basetype(MeosType type)
{
  return (type == T_GEOMETRY || type == T_GEOGRAPHY || type == T_NPOINT ||
    type == T_POSE || type == T_POSECHAIN || type == T_CBUFFER ||
    type == T_H3INDEX ||
    type == T_QUADBIN || type == T_S2CELL
#if POINTCLOUD
    || type == T_PCPOINT || type == T_PCPATCH
#endif
    );
}

/*****************************************************************************/

/**
 * @brief Return true if the type is a time type
 */
bool
time_type(MeosType type)
{
  return (type == T_DATE || type == T_DATESET || type == T_DATESPAN ||
    type == T_DATESPANSET || type == T_TIMESTAMPTZ || type == T_TSTZSET ||
    type == T_TSTZSPAN || type == T_TSTZSPANSET);
}

/*****************************************************************************/

/**
 * @brief Return true if the type is a base type of a set type
 */
bool
set_basetype(MeosType type)
{
  return (type == T_DATE || type == T_FLOAT8 || type == T_INT4 ||
    type == T_INT8 || type == T_TEXT || type == T_TIMESTAMPTZ ||
    type == T_GEOMETRY || type == T_GEOGRAPHY || type == T_NPOINT ||
    type == T_POSE || type == T_POSECHAIN || type == T_CBUFFER ||
    type == T_JSONB ||
    type == T_H3INDEX || type == T_QUADBIN || type == T_S2CELL ||
    type == T_PCPOINT || type == T_PCPATCH);
}

/**
 * @brief Return true if the type is a set type
 */
bool
set_type(MeosType type)
{
  return (type == T_DATESET || type == T_FLOATSET || type == T_INTSET ||
    type == T_BIGINTSET || type == T_TEXTSET || type == T_TSTZSET ||
    type == T_GEOMSET || type == T_GEOGSET || type == T_NPOINTSET ||
    type == T_POSESET || type == T_POSECHAINSET || type == T_CBUFFERSET ||
    type == T_JSONBSET ||
    type == T_H3INDEXSET || type == T_QUADBINSET || type == T_S2CELLSET ||
    type == T_PCPOINTSET || type == T_PCPATCHSET);
}

/**
 * @brief Return true if the type is a number set type
 */
bool
numset_type(MeosType type)
{
  return (
    /* Dates are represented as integers */
    type == T_DATESET || type == T_FLOATSET || type == T_INTSET ||
    type == T_BIGINTSET);
}

#if MEOS
/**
 * @brief Ensure that the type is a number set type
 */
bool
ensure_numset_type(MeosType type)
{
  if (numset_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The set value must be a number or a date set");
  return false;
}
#endif /* MEOS */

/**
 * @brief Return true if the type is a time set type
 */
bool
timeset_type(MeosType type)
{
  return (type == T_DATESET || type == T_TSTZSET);
}

/**
 * @brief Return true if the type is a set type with a span as a bounding box
 */
bool
set_spantype(MeosType type)
{
  return (type == T_DATESET || type == T_FLOATSET || type == T_INTSET ||
    type == T_BIGINTSET || type == T_TSTZSET);
}

/**
 * @brief Ensure that a set value is a set type with a span as a bounding box
 */
bool
ensure_set_spantype(MeosType type)
{
  if (set_spantype(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The set value must be a number or timestamp set");
  return false;
}

/**
 * @brief Return true if the type is a set type
 */
bool
alphanumset_type(MeosType type)
{
  return (type == T_DATESET || type == T_FLOATSET || type == T_INTSET ||
    type == T_BIGINTSET || type == T_TEXTSET || type == T_TSTZSET ||
    type == T_JSONBSET);
}

/**
 * @brief Return true if the type is a geo set type
 */
bool
geoset_type(MeosType type)
{
  return (type == T_GEOMSET || type == T_GEOGSET);
}

/**
 * @brief Ensure that a set value is a geo set
 */
bool
ensure_geoset_type(MeosType type)
{
  if (geoset_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The set value must be a geo set");
  return false;
}

/**
 * @brief Return true if the type is a spatial set type
 * @details A set is spatial when its elements carry an SRID, which is what the
 * operations reading this predicate need: the same-SRID test between two sets
 * and the writing of an SRID into the extended binary form. Carrying a bounding
 * box is a separate property that @p type_bboxtype answers, and a point cloud
 * set has the first without the second.
 */
bool
spatialset_type(MeosType type)
{
  return (type == T_GEOMSET || type == T_GEOGSET || type == T_NPOINTSET ||
    type == T_POSESET || type == T_POSECHAINSET || type == T_CBUFFERSET ||
    type == T_H3INDEXSET ||
    type == T_QUADBINSET || type == T_S2CELLSET
#if POINTCLOUD
    || type == T_PCPOINTSET || type == T_PCPATCHSET
#endif
    );
}

#if MEOS
/**
 * @brief Ensure that a temporal value is a temporal number
 */
bool
ensure_spatialset_type(MeosType type)
{
  if (spatialset_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The set value must be a spatial set");
  return false;
}
#endif /* MEOS */

#if POINTCLOUD
/**
 * @brief Return true if the type is a pgpointcloud base type (pcpoint, pcpatch)
 */
bool
pointcloud_basetype(MeosType type)
{
  return (type == T_PCPOINT || type == T_PCPATCH);
}

/**
 * @brief Return true if the type is a pgpointcloud set type
 * (pcpointset, pcpatchset)
 * @note Unlike @p spatialset_type, pointcloud sets carry no bounding box —
 * dimension-level access requires loading the schema XML keyed by pcid
 * from the pgpointcloud @p pointcloud_formats PG catalog table, which
 * MEOS cannot do — the TPCBox bbox type is the separate structure that
 * carries pointcloud spatial bounds.
 */
bool
pointcloudset_type(MeosType type)
{
  return (type == T_PCPOINTSET || type == T_PCPATCHSET);
}
#endif /* POINTCLOUD */

/*****************************************************************************/

/**
 * @brief Return true if the type is a span base type
 */
bool
span_basetype(MeosType type)
{
  return (type == T_DATE || type == T_FLOAT8 || type == T_INT4 ||
    type == T_INT8 || type == T_TIMESTAMPTZ);
}

/**
 * @brief Return true if the type is a canonical base type of a span type
 */
bool
span_canon_basetype(MeosType type)
{
  return (type == T_DATE || type == T_INT4 || type == T_INT8);
}

/**
 * @brief Return true if the type is a span type
 */
bool
span_type(MeosType type)
{
  return (type == T_DATESPAN || type == T_FLOATSPAN || type == T_INTSPAN ||
    type == T_BIGINTSPAN || type == T_TSTZSPAN);
}

/**
 * @brief Return true if the type has a span type as bounding box
 */
bool
type_span_bbox(MeosType type)
{
  return (set_spantype(type) || span_type(type) || spanset_type(type) ||
    talpha_type(type));
}

/**
 * @brief Return true if the type can be converted to a temporal box
 */
bool
span_tbox_type(MeosType type)
{
  return (type == T_FLOATSPAN || type == T_INTSPAN || type == T_BIGINTSPAN ||
    type == T_TSTZSPAN);
}

/**
 * @brief Return true if the type can be converted to a temporal box
 */
bool
ensure_span_tbox_type(MeosType type)
{
  if (span_tbox_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The span value must be an integer, a float, or a timestamptz span type");
  return false;
}

/**
 * @brief Return true if the type is a number span type
 */
bool
numspan_basetype(MeosType type)
{
  return (
    /* Dates are represented as integers */
    type == T_DATE || type == T_FLOAT8 || type == T_INT4 ||
    type == T_INT8);
}

/**
 * @brief Return true if the type is a number span type
 */
bool
numspan_type(MeosType type)
{
  return (type == T_DATESPAN || type == T_FLOATSPAN || type == T_INTSPAN ||
    type == T_BIGINTSPAN);
}

/**
 * @brief Ensure that a span is a number span type
 */
bool
ensure_numspan_type(MeosType type)
{
  if (numspan_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The span value must be a number span type");
  return false;
}

/**
 * @brief Return true if the type is a time span type
 */
bool
timespan_basetype(MeosType type)
{
  return (type == T_DATE || type == T_TIMESTAMPTZ);
}

/**
 * @brief Return true if the type is a time span type
 */
bool
timespan_type(MeosType type)
{
  return (type == T_DATESPAN || type == T_TSTZSPAN);
}

/*****************************************************************************/

/**
 * @brief Return true if the type is a span set type
 */
bool
spanset_type(MeosType type)
{
  return (type == T_DATESPANSET || type == T_FLOATSPANSET ||
    type == T_INTSPANSET || type == T_BIGINTSPANSET || type == T_TSTZSPANSET);
}

/**
 * @brief Return true if the type is a number span set type
 */
bool
numspanset_type(MeosType type)
{
  return (type == T_DATESPANSET || type == T_FLOATSPANSET ||
    type == T_INTSPANSET || type == T_BIGINTSPANSET);
}

/**
 * @brief Ensure that a span set is a number span set type
 */
bool
ensure_numspanset_type(MeosType type)
{
  if (numspanset_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The value must be a number span set type");
  return false;
}

/**
 * @brief Return true if the type is a time span type
 */
bool
timespanset_type(MeosType type)
{
  return (type == T_DATESPANSET || type == T_TSTZSPANSET);
}

#if MEOS
/**
 * @brief Ensure that a span is a time span type
 */
bool
ensure_timespanset_type(MeosType type)
{
  if (timespanset_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The value must be a time span set type");
  return false;
}
#endif /* MEOS */

/*****************************************************************************/

/**
 * @brief Return true if the type is an @b external temporal type
 * @note Function used in particular in the indexes
 */
bool
temporal_type(MeosType type)
{
  return (type == T_TBOOL ||
    /* The doubleX are internal types used for temporal aggregation */
    type == T_TDOUBLE2 || type == T_TDOUBLE3 || type == T_TDOUBLE4 ||
    type == T_TFLOAT || type == T_TINT || type == T_TTEXT ||
    type == T_TGEOMPOINT || type == T_TGEOGPOINT || type == T_TNPOINT ||
    type == T_TPOSE || type == T_TPOSECHAIN || type == T_TCBUFFER ||
    type == T_TGEOMETRY ||
    type == T_TGEOGRAPHY || type == T_TRGEOMETRY || type == T_TJSONB ||
    type == T_TBIGINT || type == T_TH3INDEX || type == T_TQUADBIN ||
    type == T_TS2CELL || type == T_TPCPOINT || type == T_TPCPATCH);
}

/**
 * @brief Return true if the type is a temporal base type
 */
bool
temporal_basetype(MeosType type)
{
  return (type == T_BOOL ||
    /* The doubleX are internal types used for temporal aggregation */
    type == T_DOUBLE2 || type == T_DOUBLE3 || type == T_DOUBLE4 ||
    type == T_FLOAT8 || type == T_INT4 || type == T_INT8 ||
    type == T_TEXT || type == T_GEOMETRY || type == T_GEOGRAPHY ||
    type == T_NPOINT || type == T_POSE || type == T_POSECHAIN ||
    type == T_CBUFFER ||
    type == T_JSONB || type == T_H3INDEX || type == T_QUADBIN ||
    type == T_S2CELL ||
    type == T_PCPOINT || type == T_PCPATCH);
}

/**
 * @brief Return true if the temporal type supports LINEAR interpolation
 * between samples
 * @note Every MEOS temporal type is continuous in the sense that it has a
 * value at every instant in its domain; this predicate identifies the
 * subset whose values can vary linearly between samples (as opposed to
 * STEP-only types like tbool, tint, ttext, tgeometry, tgeography, th3index).
 */
bool
temptype_supports_linear(MeosType type)
{
  bool result = (type == T_TDOUBLE2 || type == T_TDOUBLE3 || type == T_TDOUBLE4 ||
    type == T_TFLOAT || type == T_TGEOMPOINT || type == T_TGEOGPOINT ||
    type == T_TNPOINT || type == T_TPOSE || type == T_TPOSECHAIN ||
    type == T_TCBUFFER || type == T_TPCPOINT ||
    type == T_TRGEOMETRY);
  return result;
}

/**
 * @brief Return true if the type is a temporal alphanumeric type
 */
bool
talphanum_type(MeosType type)
{
  return (type == T_TBOOL || type == T_TFLOAT || type == T_TINT ||
    type == T_TTEXT || type == T_TJSONB || type == T_TBIGINT);
}

/**
 * @brief Ensure that a type is a temporal alphanumeric type
 */
bool
ensure_talphanum_type(MeosType type)
{
  if (talphanum_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal alphanumeric type");
  return false;
}

/**
 * @brief Return true if the type is a temporal alpha type (i.e., those whose
 * bounding box is a timestamptz span)
 */
bool
talpha_type(MeosType type)
{
  return (type == T_TBOOL || type == T_TDOUBLE2 || type == T_TDOUBLE3 ||
    type == T_TDOUBLE4 || type == T_TTEXT || type == T_TJSONB);
}

#if POINTCLOUD
/**
 * @brief Return true if the type is a temporal pgpointcloud type (tpcpoint,
 * tpcpatch) — its bounding box is a TPCBox
 */
bool
tpointcloud_temptype(MeosType type)
{
  return (type == T_TPCPOINT || type == T_TPCPATCH);
}

/**
 * @brief Ensure that a type is a temporal pgpointcloud type
 */
bool
ensure_tpointcloud_temptype(MeosType type)
{
  if (tpointcloud_temptype(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal pgpointcloud type");
  return false;
}
#endif

/**
 * @brief Return true if the type is a temporal number type
 */
bool
tnumber_type(MeosType type)
{
  return (type == T_TFLOAT || type == T_TINT || type == T_TBIGINT);
}

/**
 * @brief Ensure that a type is a temporal number
 */
bool
ensure_tnumber_type(MeosType type)
{
  if (tnumber_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal number");
  return false;
}

/**
 * @brief Return true if the type is a temporal number base type
 */
bool
tnumber_basetype(MeosType type)
{
  return (type == T_FLOAT8 || type == T_INT4 || type == T_INT8);
}

/**
 * @brief Ensure that a type is a temporal number base type
 */
bool
ensure_tnumber_basetype(MeosType type)
{
  if (tnumber_basetype(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a base value of temporal number");
  return false;
}

/**
 * @brief Return true if the type is a temporal type whose base type carries an
 * order
 * @details The temporal numbers and `ttext`. `tbool` and `tjsonb` are excluded:
 * PostgreSQL orders both so that they can be B-tree indexed, and an index
 * artifact is not a meaning to expose — the minimum of a temporal JSONB value
 * over time answers nothing. The spatial types are excluded for the same
 * reason.
 */
bool
torder_type(MeosType type)
{
  return (type == T_TINT || type == T_TBIGINT || type == T_TFLOAT ||
    type == T_TTEXT);
}

/**
 * @brief Ensure that a type is a temporal type whose base type carries an order
 */
bool
ensure_torder_type(MeosType type)
{
  if (torder_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be of a type whose base type carries an order");
  return false;
}


/**
 * @brief Return true if the type is a span number type
 * @note Function used in particular in the indexes
 */
bool
tnumber_spantype(MeosType type)
{
  return (type == T_FLOATSPAN || type == T_INTSPAN || type == T_BIGINTSPAN);
}

/*****************************************************************************
 * Geo
 *****************************************************************************/

/**
 * @brief Return true if a type is a spatiotemporal type
 * @details A temporal type is spatiotemporal when its values carry an SRID,
 * which is what the operations reading this predicate need: the same-SRID and
 * same-dimensionality tests between two values, and the writing of an SRID
 * into the extended binary form. The bounding box is a separate property that
 * @p type_bboxtype answers — a temporal point cloud is spatiotemporal and
 * bounds itself with a @p TPCBox rather than an @p STBox.
 */
bool
tspatial_type(MeosType type)
{
  return (type == T_TGEOMPOINT || type == T_TGEOGPOINT || type == T_TNPOINT ||
    type == T_TPOSE || type == T_TPOSECHAIN || type == T_TCBUFFER ||
    type == T_TGEOMETRY ||
    type == T_TGEOGRAPHY || type == T_TRGEOMETRY || type == T_TH3INDEX ||
    type == T_TQUADBIN || type == T_TS2CELL
#if POINTCLOUD
    || type == T_TPCPOINT || type == T_TPCPATCH
#endif
    );
}

#if MEOS
/**
 * @brief Ensure that attype is a spatiotemporal type
 */
bool
ensure_tspatial_type(MeosType type)
{
  if (tspatial_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The value must be a spatiotemporal value");
  return false;
}
#endif /* MEOS */

/**
 * @brief Return true if a type is a temporal point type
 */
bool
tpoint_type(MeosType type)
{
  return (type == T_TGEOMPOINT || type == T_TGEOGPOINT);
}

/**
 * @brief Ensure that a type is a temporal point type
 */
bool
ensure_tpoint_type(MeosType type)
{
  if (tpoint_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal point");
  return false;
}

/**
 * @brief Return true if a type is a temporal geo type
 */
bool
tgeo_type(MeosType type)
{
  return (type == T_TGEOMETRY || type == T_TGEOGRAPHY);
}

#if MEOS
/**
 * @brief Ensure that a type is a temporal geo type
 */
bool
ensure_tgeo_type(MeosType type)
{
  if (tgeo_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal geo");
  return false;
}
#endif /* MEOS */

/**
 * @brief Return true if a type is a temporal spatial type whose values cover a
 * region rather than standing at a point
 * @details A point has no extent, so what such a value occupies is the path
 * its point follows; a value of one of these types occupies the region its
 * body covers, which is what a question about the space it takes up has to
 * read
 */
bool
tspatial_body_type(MeosType type)
{
  return (type == T_TGEOMETRY || type == T_TGEOGRAPHY ||
    type == T_TRGEOMETRY || type == T_TCBUFFER
#if POINTCLOUD
    || type == T_TPCPATCH
#endif
    );
}

/**
 * @brief Return true if a type is a temporal type with geometry/geography as
 * base type
 */
bool
tgeo_type_all(MeosType type)
{
  return (type == T_TGEOMPOINT || type == T_TGEOGPOINT ||
    type == T_TGEOMETRY || type == T_TGEOGRAPHY);
}

/**
 * @brief Ensure that a type is a temporal type with geometry/geography as
 * base type
 */
bool
ensure_tgeo_type_all(MeosType type)
{
  if (tgeo_type_all(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal geo");
  return false;
}

/**
 * @brief Return true if a type is a temporal geometry type
 */
bool
tgeometry_type(MeosType type)
{
  return (type == T_TGEOMPOINT || type == T_TGEOMETRY);
}

/**
 * @brief Ensure that a type is a temporal geometry type
 */
bool
ensure_tgeometry_type(MeosType type)
{
  if (tgeometry_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal geometry type");
  return false;
}

/**
 * @brief Return true if a type is a temporal geodetic type
 */
bool
tgeodetic_type(MeosType type)
{
  return (type == T_TGEOGPOINT || type == T_TGEOGRAPHY || type == T_TH3INDEX);
}

#if MEOS
/**
 * @brief Ensure that a type is a temporal geodetic type
 */
bool
ensure_tgeodetic_type(MeosType type)
{
  if (tgeodetic_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal geodetic type");
  return false;
}
#endif /* MEOS */

/**
 * @brief Ensure that a type is a temporal number or a temporal point
 * type
 */
bool
ensure_tnumber_tpoint_type(MeosType type)
{
  if (tnumber_type(type) || tpoint_type(type))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The temporal value must be a temporal number or a temporal point");
  return false;
}

/*****************************************************************************/
