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
 * @brief Index support functions for temporal types
 */

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <access/htup_details.h>
#include <catalog/pg_opfamily.h>
#include <catalog/pg_am_d.h>
#include <catalog/pg_statistic.h>
#include <catalog/pg_type_d.h>
#include <commands/defrem.h>
#include <nodes/supportnodes.h>
#include <nodes/nodeFuncs.h>
#include <nodes/makefuncs.h>
#include <optimizer/optimizer.h>
#include <parser/parse_func.h>
#include <utils/lsyscache.h>
#include <utils/selfuncs.h>
#include <utils/syscache.h>
/* MEOS */
#include <meos.h>
#include "temporal/span.h"
#include "temporal/temporal_boxops.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/span_analyze.h"
#include "pg_temporal/temporal_selfuncs.h"

/*****************************************************************************/

/*
* Depending on the function, we will deploy different index enhancement
* strategies. Containment functions can use a more strict index strategy
* than overlapping functions. We store the metadata to drive these choices
* in the IndexableFunctions array.
*/
typedef struct
{
  const char *fn_name;  /* Name of the function */
  uint16_t index;       /* Position of the strategy in the arrays */
  uint8_t nargs;        /* Expected number of function arguments */
  uint8_t expand_arg;   /* Radius argument for "within distance" search */
} IndexableFunction;

enum TEMPORAL_FUNCTION_IDX
{
  /* Ever/always comparison functions */
  EVER_EQ_IDX                    = 1,
  ALWAYS_EQ_IDX                  = 2,
  /* Ever spatial relationships */
  ECONTAINS_IDX                  = 3,
  EDISJOINT_IDX                  = 4,
  EINTERSECTS_IDX                = 5,
  ETOUCHES_IDX                   = 6,
  EDWITHIN_IDX                   = 7,
  /* Always spatial relationships */
  ACONTAINS_IDX                  = 8,
  ADISJOINT_IDX                  = 9,
  AINTERSECTS_IDX                = 10,
  ATOUCHES_IDX                   = 11,
  ADWITHIN_IDX                   = 12,
  /* Covers (appended to keep the existing indexes stable) */
  ECOVERS_IDX                    = 13,
  ACOVERS_IDX                    = 14,
  /* Portable spellings of the bounding-box operators, documented in
   * doc/portable_sql.xml. Each answers the strategy of the operator it spells,
   * so the portable form reaches the same index as the operator */
  OVERLAPS_IDX                   = 15,
  CONTAINS_IDX                   = 16,
  CONTAINED_IDX                  = 17,
  ADJACENT_IDX                   = 18,
  SAME_IDX                       = 19,
  BEFORE_IDX                     = 20,
  OVERBEFORE_IDX                 = 21,
  AFTER_IDX                      = 22,
  OVERAFTER_IDX                  = 23,
  LEFT_IDX                       = 24,
  OVERLEFT_IDX                   = 25,
  RIGHT_IDX                      = 26,
  OVERRIGHT_IDX                  = 27,
  BELOW_IDX                      = 28,
  OVERBELOW_IDX                  = 29,
  ABOVE_IDX                      = 30,
  OVERABOVE_IDX                  = 31,
  FRONT_IDX                      = 32,
  OVERFRONT_IDX                  = 33,
  BACK_IDX                       = 34,
  OVERBACK_IDX                   = 35,
};

/* The predicate that holds when the two operands are exchanged, read from the
 * COMMUTATOR each operator declares. The support function puts the indexed
 * operand on the left, so a call whose indexed operand is on the RIGHT is
 * answered by the commuted predicate: `after(s, v)` is `v` before `s`. A
 * symmetric predicate commutes to itself. An `over` predicate bounds one side
 * of an operand and has NO commutator — `s &< v` is no `v` OP `s` — so it is
 * left at zero and keeps the predicate as a filter rather than rewriting it
 * into a different question */
static const uint16_t CommutedIndex[] =
{
  [EVER_EQ_IDX]                  = EVER_EQ_IDX,
  [ALWAYS_EQ_IDX]                = ALWAYS_EQ_IDX,
  [ECONTAINS_IDX]                = ECONTAINS_IDX,
  [EDISJOINT_IDX]                = EDISJOINT_IDX,
  [EINTERSECTS_IDX]              = EINTERSECTS_IDX,
  [ETOUCHES_IDX]                 = ETOUCHES_IDX,
  [EDWITHIN_IDX]                 = EDWITHIN_IDX,
  [ACONTAINS_IDX]                = ACONTAINS_IDX,
  [ADISJOINT_IDX]                = ADISJOINT_IDX,
  [AINTERSECTS_IDX]              = AINTERSECTS_IDX,
  [ATOUCHES_IDX]                 = ATOUCHES_IDX,
  [ADWITHIN_IDX]                 = ADWITHIN_IDX,
  [ECOVERS_IDX]                  = ECOVERS_IDX,
  [ACOVERS_IDX]                  = ACOVERS_IDX,
  /* Symmetric */
  [OVERLAPS_IDX]                 = OVERLAPS_IDX,
  [SAME_IDX]                     = SAME_IDX,
  [ADJACENT_IDX]                 = ADJACENT_IDX,
  /* Commuting pairs */
  [CONTAINS_IDX]                 = CONTAINED_IDX,
  [CONTAINED_IDX]                = CONTAINS_IDX,
  [BEFORE_IDX]                   = AFTER_IDX,
  [AFTER_IDX]                    = BEFORE_IDX,
  [LEFT_IDX]                     = RIGHT_IDX,
  [RIGHT_IDX]                    = LEFT_IDX,
  [BELOW_IDX]                    = ABOVE_IDX,
  [ABOVE_IDX]                    = BELOW_IDX,
  [FRONT_IDX]                    = BACK_IDX,
  [BACK_IDX]                     = FRONT_IDX,
  /* The `over` predicates declare no COMMUTATOR and stay at zero */
};
/* The time-dimension portable predicates, shared by every class because every
 * temporal bounding box carries a time dimension */
#define TIME_PORTABLE_STRATEGIES \
  [OVERLAPS_IDX]                 = RTOverlapStrategyNumber, \
  [CONTAINS_IDX]                 = RTContainsStrategyNumber, \
  [CONTAINED_IDX]                = RTContainedByStrategyNumber, \
  [ADJACENT_IDX]                 = RTAdjacentStrategyNumber, \
  [SAME_IDX]                     = RTSameStrategyNumber, \
  [BEFORE_IDX]                   = RTBeforeStrategyNumber, \
  [OVERBEFORE_IDX]               = RTOverBeforeStrategyNumber, \
  [AFTER_IDX]                    = RTAfterStrategyNumber, \
  [OVERAFTER_IDX]                = RTOverAfterStrategyNumber

/* The first-axis portable predicates: the value axis of a `tbox` and the X
 * axis of an `stbox` are spelled by the same four operators */
#define AXIS1_PORTABLE_STRATEGIES \
  [LEFT_IDX]                     = RTLeftStrategyNumber, \
  [OVERLEFT_IDX]                 = RTOverLeftStrategyNumber, \
  [RIGHT_IDX]                    = RTRightStrategyNumber, \
  [OVERRIGHT_IDX]                = RTOverRightStrategyNumber

/* A value-domain type IS its own bounding box, so a portable predicate over it
 * answers the operator its own opclass declares, with no conversion. The array
 * carries both axes: a time span answers the before/after family and a number
 * span the left/right one, and the axis a given span does not have simply finds
 * no operator and keeps the predicate as a filter */
static const int16 SpanStrategies[] =
{
  TIME_PORTABLE_STRATEGIES,
  AXIS1_PORTABLE_STRATEGIES,
};

/* The strategies of the ever/always comparisons and relationships under the
 * multi-entry classes of the extension mobilitydb_mest, whose keys are the
 * boxes of the pieces of a value. A predicate that holds where the value meets
 * the other operand at some instant holds where some piece of the value meets
 * its box, so it is answered by the ever overlaps `?&&` of a piece key; an
 * always predicate holds at every instant of a value, which has at least one,
 * and is answered the same way. A disjoint relationship implies no meeting and
 * keeps the predicate as a filter. The overlaps of the box of the whole value,
 * which a piece key cannot answer, is not a member of these classes, so the
 * operator lookup declines the box strategy these predicates take under the
 * other classes. The portable predicates keep the strategy of the box: a
 * position or a containment holds on the box of a value iff it holds on the
 * box of every piece, and the lookup finds the operator where a class holds
 * it */
static const int16 MestStrategies[ACOVERS_IDX + 1] =
{
  [EVER_EQ_IDX]                  = RTEverOverlapStrategyNumber,
  [ALWAYS_EQ_IDX]                = RTEverOverlapStrategyNumber,
  [ECONTAINS_IDX]                = RTEverOverlapStrategyNumber,
  [EINTERSECTS_IDX]              = RTEverOverlapStrategyNumber,
  [ETOUCHES_IDX]                 = RTEverOverlapStrategyNumber,
  [EDWITHIN_IDX]                 = RTEverOverlapStrategyNumber,
  [ACONTAINS_IDX]                = RTEverOverlapStrategyNumber,
  [AINTERSECTS_IDX]              = RTEverOverlapStrategyNumber,
  [ATOUCHES_IDX]                 = RTEverOverlapStrategyNumber,
  [ADWITHIN_IDX]                 = RTEverOverlapStrategyNumber,
  [ECOVERS_IDX]                  = RTEverOverlapStrategyNumber,
  [ACOVERS_IDX]                  = RTEverOverlapStrategyNumber,
};

/* The bounding box of an alpha type is a `tstzspan`, so its portable surface is
 * the time dimension alone */
static const int16 TemporalStrategies[] =
{
  TIME_PORTABLE_STRATEGIES,
};

/* The bounding box of a number is a `tbox`, whose dimensions are the value
 * axis and time */
static const int16 TNumberStrategies[] =
{
  /* Ever/always comparison functions */
  [EVER_EQ_IDX]                  = RTOverlapStrategyNumber,
  [ALWAYS_EQ_IDX]                = RTOverlapStrategyNumber,
  TIME_PORTABLE_STRATEGIES,
  AXIS1_PORTABLE_STRATEGIES,
};

static const int16 TSpatialStrategies[] =
{
  /* Ever/always comparison functions */
  [EVER_EQ_IDX]                  = RTOverlapStrategyNumber,
  [ALWAYS_EQ_IDX]                = RTOverlapStrategyNumber,
  /* Ever spatial relationships */
  [ECONTAINS_IDX]                 = RTOverlapStrategyNumber,
  [EDISJOINT_IDX]                 = RTOverlapStrategyNumber,
  [EINTERSECTS_IDX]               = RTOverlapStrategyNumber,
  [ETOUCHES_IDX]                  = RTOverlapStrategyNumber,
  [EDWITHIN_IDX]                  = RTOverlapStrategyNumber,
  /* Always spatial relationships */
  [ACONTAINS_IDX]                 = RTOverlapStrategyNumber,
  [ADISJOINT_IDX]                 = RTOverlapStrategyNumber,
  [AINTERSECTS_IDX]               = RTOverlapStrategyNumber,
  [ATOUCHES_IDX]                  = RTOverlapStrategyNumber,
  [ADWITHIN_IDX]                  = RTOverlapStrategyNumber,
  /* Covers */
  [ECOVERS_IDX]                   = RTOverlapStrategyNumber,
  [ACOVERS_IDX]                   = RTOverlapStrategyNumber,
  /* The bounding box is an `stbox`, whose dimensions are the three space axes
   * and time. A family whose opclass does not index an axis simply declines
   * the rewrite for it, the operator lookup below finding no member */
  TIME_PORTABLE_STRATEGIES,
  AXIS1_PORTABLE_STRATEGIES,
  [BELOW_IDX]                     = RTBelowStrategyNumber,
  [OVERBELOW_IDX]                 = RTOverBelowStrategyNumber,
  [ABOVE_IDX]                     = RTAboveStrategyNumber,
  [OVERABOVE_IDX]                 = RTOverAboveStrategyNumber,
  [FRONT_IDX]                     = RTFrontStrategyNumber,
  [OVERFRONT_IDX]                 = RTOverFrontStrategyNumber,
  [BACK_IDX]                      = RTBackStrategyNumber,
  [OVERBACK_IDX]                  = RTOverBackStrategyNumber,
};

/*
* Metadata currently scanned from start to back,
* so most common functions first. Could be sorted
* and searched with binary search.
*/
/* The portable spellings of the topological operators. A topological function
 * carries the prefix of the class whose values or boxes it compares
 * (spanOverlaps, tboxContains, stboxSame), so a table lists it under each
 * prefix its family declares */
#define TOPO_PORTABLE_FUNCTIONS(prefix) \
  {prefix "Overlaps", OVERLAPS_IDX, 2, 0}, \
  {prefix "Contains", CONTAINS_IDX, 2, 0}, \
  {prefix "Contained", CONTAINED_IDX, 2, 0}, \
  {prefix "Adjacent", ADJACENT_IDX, 2, 0}, \
  {prefix "Same", SAME_IDX, 2, 0}

/* The portable spellings of the time-dimension position operators. A position
 * function carries the prefix of the class whose values or boxes it compares
 * (spanBefore, tboxBefore, stboxBefore), so a table lists it under each prefix
 * its family declares */
#define TIME_PORTABLE_FUNCTIONS(prefix) \
  {prefix "Before", BEFORE_IDX, 2, 0}, \
  {prefix "Overbefore", OVERBEFORE_IDX, 2, 0}, \
  {prefix "After", AFTER_IDX, 2, 0}, \
  {prefix "Overafter", OVERAFTER_IDX, 2, 0}

/* The portable spellings of the first-axis position operators */
#define AXIS1_PORTABLE_FUNCTIONS(prefix) \
  {prefix "Left", LEFT_IDX, 2, 0}, \
  {prefix "Overleft", OVERLEFT_IDX, 2, 0}, \
  {prefix "Right", RIGHT_IDX, 2, 0}, \
  {prefix "Overright", OVERRIGHT_IDX, 2, 0}

/* The portable spellings of the second- and third-axis position operators,
 * those of a box of three space axes */
#define AXIS23_PORTABLE_FUNCTIONS(prefix) \
  {prefix "Below", BELOW_IDX, 2, 0}, \
  {prefix "Overbelow", OVERBELOW_IDX, 2, 0}, \
  {prefix "Above", ABOVE_IDX, 2, 0}, \
  {prefix "Overabove", OVERABOVE_IDX, 2, 0}, \
  {prefix "Front", FRONT_IDX, 2, 0}, \
  {prefix "Overfront", OVERFRONT_IDX, 2, 0}, \
  {prefix "Back", BACK_IDX, 2, 0}, \
  {prefix "Overback", OVERBACK_IDX, 2, 0}

/* A temporal Boolean, text or JSONB value is bounded by its time span */
static const IndexableFunction TemporalIndexableFunctions[] =
{
  TOPO_PORTABLE_FUNCTIONS("span"),
  TIME_PORTABLE_FUNCTIONS("span"),
  {NULL, 0, 0, 0}
};

/* The value-domain types and the box types are their own bounding box, so
 * this table serves the predicates over sets, spans and span sets and those
 * of the box types over themselves */
static const IndexableFunction SpanIndexableFunctions[] =
{
  TOPO_PORTABLE_FUNCTIONS("set"),
  TOPO_PORTABLE_FUNCTIONS("span"),
  TOPO_PORTABLE_FUNCTIONS("spanset"),
  TOPO_PORTABLE_FUNCTIONS("tbox"),
  TOPO_PORTABLE_FUNCTIONS("stbox"),
  TOPO_PORTABLE_FUNCTIONS("tpcbox"),
  /* A base type that is its own bounding box keeps the bare name */
  {"same", SAME_IDX, 2, 0},
  TIME_PORTABLE_FUNCTIONS("set"),
  TIME_PORTABLE_FUNCTIONS("span"),
  TIME_PORTABLE_FUNCTIONS("spanset"),
  TIME_PORTABLE_FUNCTIONS("tbox"),
  TIME_PORTABLE_FUNCTIONS("stbox"),
  TIME_PORTABLE_FUNCTIONS("tpcbox"),
  AXIS1_PORTABLE_FUNCTIONS("set"),
  AXIS1_PORTABLE_FUNCTIONS("span"),
  AXIS1_PORTABLE_FUNCTIONS("spanset"),
  AXIS1_PORTABLE_FUNCTIONS("tbox"),
  AXIS1_PORTABLE_FUNCTIONS("stbox"),
  AXIS1_PORTABLE_FUNCTIONS("tpcbox"),
  {NULL, 0, 0, 0}
};

static const IndexableFunction TNumberIndexableFunctions[] = {
  /* Ever/always comparison functions */
  {"eEqual", EVER_EQ_IDX, 2, 0},
  {"aEqual", ALWAYS_EQ_IDX, 2, 0},
  TOPO_PORTABLE_FUNCTIONS("tbox"),
  TIME_PORTABLE_FUNCTIONS("tbox"),
  AXIS1_PORTABLE_FUNCTIONS("tbox"),
  {NULL, 0, 0, 0}
};

static const IndexableFunction TSpatialIndexableFunctions[] = {
  /* Ever/always comparison functions */
  {"eEqual", EVER_EQ_IDX, 2, 0},
  {"aEqual", ALWAYS_EQ_IDX, 2, 0},
  /* Ever spatial relationships */
  {"eContains", ECONTAINS_IDX, 2, 0},
  {"eCovers", ECOVERS_IDX, 2, 0},
  {"eDisjoint", EDISJOINT_IDX, 2, 0},
  {"eIntersects", EINTERSECTS_IDX, 2, 0},
  {"eTouches", ETOUCHES_IDX, 2, 0},
  {"eDwithin", EDWITHIN_IDX, 3, 3},
  /* Always spatial relationships */
  {"aContains", ACONTAINS_IDX, 2, 0},
  {"aCovers", ACOVERS_IDX, 2, 0},
  {"aDisjoint", ADISJOINT_IDX, 2, 0},
  {"aIntersects", AINTERSECTS_IDX, 2, 0},
  {"aTouches", ATOUCHES_IDX, 2, 0},
  {"aDwithin", ADWITHIN_IDX, 3, 3},
  /* Portable spellings of the bounding-box operators */
  TOPO_PORTABLE_FUNCTIONS("stbox"),
  TOPO_PORTABLE_FUNCTIONS("tpcbox"),
  TIME_PORTABLE_FUNCTIONS("stbox"),
  TIME_PORTABLE_FUNCTIONS("tpcbox"),
  AXIS1_PORTABLE_FUNCTIONS("stbox"),
  AXIS1_PORTABLE_FUNCTIONS("tpcbox"),
  AXIS23_PORTABLE_FUNCTIONS("stbox"),
  AXIS23_PORTABLE_FUNCTIONS("tpcbox"),
  {NULL, 0, 0, 0}
};

/**
 * @brief Return true if the type belongs to the value domain, whose types are
 * their own bounding box and answer the operators over themselves
 */
static bool
span_sel_type(MeosType type)
{
  return span_basetype(type) || set_spantype(type) || span_type(type) ||
    spanset_type(type);
}

static int16
temporal_get_strategy_by_type(MeosType temptype, uint16_t index)
{
  if (span_sel_type(temptype) || bbox_type(temptype))
    return SpanStrategies[index];
  if (talpha_type(temptype))
    return TemporalStrategies[index];
  if (tnumber_type(temptype))
    return TNumberStrategies[index];
  if (tspatial_type(temptype))
    return TSpatialStrategies[index];
  return InvalidStrategy;
}

/*****************************************************************************
 * Generic functions
 *****************************************************************************/

/**
 * @brief Return true if the function calling the support function is one of
 * those enhanced with index operations
 * @details If so, the metadata for the function is copied into idxfn. If
 * false, how did the support function get added, anyways?
 */
bool
func_needs_index(Oid funcid, const IndexableFunction *idxfns,
  IndexableFunction *result)
{
  assert(idxfns);
  const char *fn_name = get_func_name(funcid);
  do
  {
    /* The catalog stores the name folded to lower case */
    if (pg_strcasecmp(idxfns->fn_name, fn_name) == 0)
    {
      *result = *idxfns;
      return true;
    }
    idxfns++;
  }
  while (idxfns->fn_name);

  return false;
}

/**
 * @brief Return the access method of an operator family
 * @details The index enhancements apply only to the indexes that support
 * range-based searches such as the && operator, that is, to the
 * implementations based on GiST and SP-GiST.
 */
static Oid
opFamilyAmOid(Oid opfamilyoid)
{
  Form_pg_opfamily familyform;
  // char *opfamilyname;
  Oid opfamilyam;
  HeapTuple familytup = SearchSysCache1(OPFAMILYOID, ObjectIdGetDatum(opfamilyoid));
  if (!HeapTupleIsValid(familytup))
    elog(ERROR, "cache lookup failed for operator family %u", opfamilyoid);
  familyform = (Form_pg_opfamily) GETSTRUCT(familytup);
  opfamilyam = familyform->opfmethod;
  // opfamilyname = NameStr(familyform->opfname);
  // elog(NOTICE, "found opfamily %s [%u]", opfamilyname, opfamilyam);
  ReleaseSysCache(familytup);
  return opfamilyam;
}

/**
 * @brief Return true if an access method is one of the multi-entry access
 * methods of the extension mest
 * @details Read by name, beside the method of the family #opFamilyAmOid
 * returns, since the extension assigns their identifiers when it is created
 * and no catalog header names them as it names GIST_AM_OID
 */
static bool
mest_am_oid(Oid amoid)
{
  return amoid == get_am_oid("mgist", true) ||
    amoid == get_am_oid("mspgist", true);
}

/*****************************************************************************/

static FuncExpr *makeBboxExpr(Node *arg, Oid argoid, Oid retoid,
  Oid callingfunc);

/**
 * @brief Return false if the constant radius of a function within a distance
 * makes the expanded box unsound for the search of an index
 * @details A constant radius that is negative is an error of the function,
 * while the expanded box may be empty and keep no row to call it on. One of
 * 2^970 or more, half the distance from the largest double to the next power
 * of two, added to a finite bound may exceed the largest double, which is an
 * error, while the function answers.
 */
static bool
radius_expands_box(const Node *radiusarg)
{
  if (! IsA(radiusarg, Const))
    return true;
  const Const *radius = (const Const *) radiusarg;
  if (radius->constisnull || radius->consttype != FLOAT8OID)
    return true;
  double value = DatumGetFloat8(radius->constvalue);
  return value >= 0.0 && value < ldexp(1.0, 970);
}

/**
 * @brief Return a call of the expand function of an argument
 * @details Applying the "expand for radius search" pattern requires access to
 * the expand function, so the function Oid is looked up using the function
 * name and type number.
 */
static FuncExpr *
makeExpandExpr(Node *arg, Node *radiusarg, Oid argoid, Oid retoid,
  Oid callingfunc)
{
  const bool noError = true;
  List *nspfunc;
  Oid funcoid;

  /* Expand function must be in same namespace as the caller */
  char *nspname = get_namespace_name(get_func_namespace(callingfunc));

  /* Cast the operand to its bounding box, reusing the uniform per-family
   * dispatch of makeBboxExpr. That dispatch already covers every temporal,
   * numeric, and spatial type -- including the scalar base types such as
   * cbuffer and npoint via their `stbox` cast -- so no per-type expand function
   * is needed and new families are handled without touching this file. If the
   * operand is already a bounding box, use it as is. */
  MeosType argtype = oid_meostype(argoid);
  Node *boxarg = bbox_type(argtype) ? arg :
    (Node *) makeBboxExpr(arg, argoid, retoid, callingfunc);

  /* Expand the bounding box in the dimension of its family: an stbox is
   * expanded in space, a tbox in value, a span in time. The box type is the
   * authoritative return type and the radius type comes from the actual
   * argument, so the same code serves every family.
   *
   * WARNING -- this expand-and-overlap rewrite is a sound index PREFILTER only
   * because it is attached exclusively to FIXED-THRESHOLD predicates (the
   * IndexableFunction entries carrying expand_arg: eDwithin/aDwithin) and the
   * planner keeps the exact predicate as a recheck Filter. It must NEVER be
   * wired to a function returning an exact DISTANCE VALUE with no threshold
   * (nearestApproachDistance / minDistance / |=|): a fixed bbox cannot prune an
   * exact nearest-approach -- it would drop the pair whose closest partner
   * lies just outside the box (the documented minDistance bbox-prune dead
   * end). For scalar spatial operands the box is radius-aware
   * (expandspace(stbox(cbuffer),d)), so the prefilter is exact for the
   * threshold. */
  MeosType boxtype = oid_meostype(retoid);
  char *funcname;
  if (boxtype == T_STBOX)
    funcname = "expandspace";
  else if (boxtype == T_TBOX)
    funcname = "expandvalue";
  else
    funcname = "expand";
  const Oid radiusoid = exprType(radiusarg);
  const Oid funcargs[2] = {retoid, radiusoid};
  nspfunc = list_make2(makeString(nspname), makeString(funcname));
  funcoid = LookupFuncName(nspfunc, 2, funcargs, noError);
  if (funcoid == InvalidOid)
    elog(ERROR, "unable to lookup '%s(Oid[%u], Oid[%u])'", funcname,
      retoid, radiusoid);

  return makeFuncExpr(funcoid, retoid, list_make2(boxarg, radiusarg),
    InvalidOid, InvalidOid, COERCE_EXPLICIT_CALL);
}

/**
 * @brief Return a call of the bounding box function of an argument
 * @details Applying the "bounding box search" pattern requires access to the
 * corresponding bbox function, so the function Oid is looked up using the
 * function name and type number.
 */
static FuncExpr *
makeBboxExpr(Node *arg, Oid argoid, Oid retoid, Oid callingfunc)
{
  const Oid funcargs[1] = {argoid};
  const bool noError = true;
  List *nspfunc;
  Oid funcoid;

  /* Expand function must be in same namespace as the caller */
  char *nspname = get_namespace_name(get_func_namespace(callingfunc));
  char *funcname = NULL; /* make compiler quiet */
  /* The conversion is named after the bounding box of the class the argument
   * belongs to, read from the same catalog class predicates that choose the
   * box type of the index expression. The alpha types reach their `tstzspan`
   * through `timeSpan`, there being no scalar `span` of a temporal value */
  MeosType argtype = oid_meostype(argoid);
  if (talpha_type(argtype))
    funcname = "timeSpan";
  else if (tnumber_basetype(argtype) || tnumber_type(argtype))
    funcname = "tbox";
  else if (spatial_basetype(argtype) || tspatial_type(argtype))
    funcname = "stbox";
  else
    elog(ERROR, "Unknown bounding box function for type %d", argoid);
  nspfunc = list_make2(makeString(nspname), makeString(funcname));
  funcoid = LookupFuncName(nspfunc, 1, funcargs, noError);
  if (funcoid == InvalidOid)
    elog(ERROR, "unable to lookup '%s(Oid[%u])'", funcname, argoid);

  return makeFuncExpr(funcoid, retoid, list_make1(arg),
    InvalidOid, InvalidOid, COERCE_EXPLICIT_CALL);
}

/*****************************************************************************/

/**
 * @brief Transform the constant into a bounding box
 */
static MeosType
type_to_bbox(MeosType type)
{
  if (span_basetype(type))
    return basetype_spantype(type);
  if (set_type(type))
    return basetype_spantype(settype_basetype(type));
  if (spanset_type(type))
    return spansettype_spantype(type);
  if (spatial_basetype(type))
    return T_STBOX;
  return type;
}

/**
 * @brief For functions that we want enhanced with spatial index lookups, add
 * this support function to the SQL function definition, for example:
 * @code
 * CREATE OR REPLACE FUNCTION eEqual(tfloat, float)
 *   RETURNS boolean
 *   AS 'MODULE_PATHNAME','ever_eq_temporal_base'
 *   SUPPORT temporal_supportfn
 *   LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
 * @endcode
 * The function must also have an entry above in the IndexableFunctions array
 * so that we know what index search strategy we want to apply.
 */
static Datum
temporal_supportfn(FunctionCallInfo fcinfo, TemporalFamily tempfamily)
{
  Node *rawreq = (Node *) PG_GETARG_POINTER(0);
  Node *ret = NULL;
  Oid leftoid, rightoid, operid;

  assert (tempfamily == SPANTYPE || tempfamily == TEMPORALTYPE ||
    tempfamily == TNUMBERTYPE || tempfamily == TSPATIALTYPE );

  /* Return estimated selectivity */
  if (IsA(rawreq, SupportRequestSelectivity))
  {
    SupportRequestSelectivity *req = (SupportRequestSelectivity *) rawreq;
    /* A value-domain type is not one of the bounding-box classes the temporal
     * estimators are written for, and its own operators declare `span_sel`.
     * The request is declined so the predicate keeps the estimate it has */
    if (tempfamily == SPANTYPE)
      PG_RETURN_POINTER((Node *) NULL);
    leftoid = exprType(linitial(req->args));
    rightoid = exprType(lsecond(req->args));
    MeosType ltype = oid_meostype(leftoid);
    MeosType rtype = oid_meostype(rightoid);
    /* Convert base type to bbox type */
    MeosType ltype1 = type_to_bbox(ltype);
    MeosType rtype1 = type_to_bbox(rtype);
    operid = meosoper_oid(OVERLAPS_OP, ltype1, rtype1);
    if (req->is_join)
      req->selectivity = temporal_joinsel(req->root, operid, req->args,
        req->jointype, req->sjinfo, tempfamily);
    else
      req->selectivity = temporal_sel(req->root, operid, req->args,
        req->varRelid, tempfamily);
    PG_RETURN_POINTER(req);
  }

  /* Add index support */
  if (IsA(rawreq, SupportRequestIndexCondition))
  {
    SupportRequestIndexCondition *req = (SupportRequestIndexCondition *) rawreq;
    bool isfunc = is_funcclause(req->node); /* Function() */
    bool isbinop = isfunc ? false : /* left OP right */
      (is_opclause(req->node) &&
       list_length(((OpExpr *) req->node)->args) == 2);
    if (isfunc || isbinop)
    {
      /* Oid of the calling function or of the function associated to the
       * calling operator */
      Oid funcoid;
      /* Oid of the operator of the index support expression */
      Oid idxoperid;
      /* Oid of the right argument of the index support expression */
      Oid exproid;
      List *args;
      Node *leftarg, *rightarg;

      operid = InvalidOid;
      if (isfunc)
      {
        FuncExpr *funcexpr = (FuncExpr *) req->node;
        funcoid = funcexpr->funcid;
        args = funcexpr->args;
      }
      else
      {
        OpExpr *opexpr = (OpExpr *) req->node;
        operid = opexpr->opno;
        funcoid = opexpr->opfuncid;
        args = opexpr->args;
      }
      int nargs = list_length(args);
      IndexableFunction idxfn = {NULL, 0, 0, 0};
      Oid opfamilyoid = req->opfamily; /* Operator family of the index */
      const IndexableFunction *funcarr = NULL;
      if (tempfamily == SPANTYPE)
        funcarr = SpanIndexableFunctions;
      else if (tempfamily == TEMPORALTYPE)
        funcarr = TemporalIndexableFunctions;
      else if (tempfamily == TNUMBERTYPE)
        funcarr = TNumberIndexableFunctions;
      else if (tempfamily == TSPATIALTYPE)
        funcarr = TSpatialIndexableFunctions;
      else
      {
        /* We should never arrive here */
        elog(WARNING, "Unknown temporal family for support functions: %d",
          tempfamily);
        PG_RETURN_POINTER((Node *) NULL);
      }
      if (! func_needs_index(funcoid, funcarr, &idxfn))
      {
        if (isfunc)
          elog(WARNING, "support function called from unsupported function %d",
            funcoid);
        else
          elog(WARNING, "support function called from unsupported operator %d",
            operid);
      }

      /*
       * Only add an operator condition for the GiST and SP-GiST indexes and
       * for their multi-entry counterparts mgist and mspgist
       */
      Oid opfamilyam = opFamilyAmOid(opfamilyoid);
      bool mest = mest_am_oid(opfamilyam);
      if (opfamilyam != GIST_AM_OID && opfamilyam != SPGIST_AM_OID && ! mest)
        PG_RETURN_POINTER((Node *) NULL);

      /*
       * We can only do something with index matches on the first
       * or second argument.
       */
      if (req->indexarg > 1)
        PG_RETURN_POINTER((Node *) NULL);

      /* Make sure we have enough arguments */
      if (nargs < 2 || nargs < idxfn.expand_arg)
        elog(ERROR, "support function called from function %d with %d arguments",
          funcoid, nargs);

      /*
       * Extract "leftarg" as the arg matching the index and "rightarg" as
       * the other, even if they were in the opposite order in the call.
       * N.B. This only works for symmetric operators like overlaps &&
       */
      if (req->indexarg == 0)
      {
        leftarg = linitial(args);
        rightarg = lsecond(args);
      }
      else
      {
        rightarg = linitial(args);
        leftarg = lsecond(args);
      }
      /*
       * Need the argument types as this support function is only ever bound
       * to functions using those types.
       */
      leftoid = exprType(leftarg);
      rightoid = exprType(rightarg);
      MeosType lefttype = oid_meostype(leftoid);
      MeosType righttype = oid_meostype(rightoid);

      /*
       * Given the index operator family and the arguments and the desired
       * strategy number we can now lookup the operator we want (usually &&).
       */
      uint16_t stratindex = idxfn.index;
      if (req->indexarg == 1)
      {
        stratindex = CommutedIndex[idxfn.index];
        if (stratindex == 0)
          PG_RETURN_POINTER((Node *) NULL);
      }
      int16 strategy = temporal_get_strategy_by_type(lefttype, stratindex);
      /* A multi-entry class answers an ever/always comparison or relationship
       * by the ever overlaps of a piece key (#MestStrategies); a portable
       * predicate keeps the strategy of the box */
      if (mest && strategy != InvalidStrategy && stratindex <= ACOVERS_IDX)
        strategy = MestStrategies[stratindex];
      /* If no strategy was found for the left argument simply return */
      if (strategy == InvalidStrategy)
        PG_RETURN_POINTER((Node *) NULL);

      /* Determine type of right argument of the index support expression,
       * which is the bounding box of the class the operand belongs to: a
       * `tstzspan` for the alpha types, a `tbox` for the numbers and their
       * value domain, and an `stbox` for the spatial ones and their base
       * types. The membership is read from the catalog class predicates, so a
       * family belonging to a class is rewritten by construction and the box
       * named here is the one its opclass declares an operator against.
       * The temporal pointcloud types are absent because their box is a
       * `tpcbox` and no scalar conversion to it exists to build the index
       * expression from; they keep the default of no rewrite */
      /* A base value is its own bounding box beside a value-domain operand
       * alone: beside a temporal number, a number is converted to the `tbox`
       * of the class, the operators of a temporal number taking no number */
      bool rightbox = bbox_type(righttype) || (span_sel_type(righttype) &&
        (! span_basetype(righttype) || span_sel_type(lefttype) ||
         bbox_type(lefttype)));
      exproid = rightoid;
      if (rightbox)
        /* Already a bounding box, and the one the operator is declared
         * against: a time-dimension predicate of a spatial or number family
         * takes a `tstzspan` on its other side, not that family's own box */
        ;
      else if (talpha_type(righttype))
        exproid = meostype_oid(T_TSTZSPAN);
      else if (tnumber_basetype(righttype) || tnumber_type(righttype))
        exproid = meostype_oid(T_TBOX);
      else if (spatial_basetype(righttype) || tspatial_type(righttype))
        exproid = meostype_oid(T_STBOX);
      else
        PG_RETURN_POINTER((Node *) NULL);

      /* A support function offers an index path; an opclass that does not
       * index this strategy — a family whose bounding box carries an axis its
       * opclass leaves out — simply keeps the predicate as a filter */
      idxoperid = get_opfamily_member(opfamilyoid, leftoid, exproid, strategy);
      if (idxoperid == InvalidOid)
        PG_RETURN_POINTER((Node *) NULL);

      /*
       * For DWithin we need to build a more complex return.
       * We want to expand the non-indexed side of the call by the
       * radius and then apply the operator.
       * dwithin(temp1, temp2, radius) yields this, if temp1 is the indexarg:
       * temp1 && expand(temp2, radius)
       */
      if (idxfn.expand_arg)
      {
        Expr *expr;
        Node *radiusarg = (Node *) list_nth(args, idxfn.expand_arg - 1);
        if (! radius_expands_box(radiusarg))
          PG_RETURN_POINTER((Node *) NULL);
        FuncExpr *expandexpr = makeExpandExpr(rightarg, radiusarg, rightoid,
          exproid, funcoid);

        /*
         * The comparison expression has to be a pseudo constant,
         * (not volatile or dependent on the target index table)
         */
        if (!is_pseudo_constant_for_index(req->root, (Node *) expandexpr,
            req->index))
          PG_RETURN_POINTER((Node *) NULL);

        /* OK, we can make an index expression */
        expr = make_opclause(idxoperid, BOOLOID, false, (Expr *) leftarg,
          (Expr *) expandexpr, InvalidOid, InvalidOid);

        ret = (Node *)(list_make1(expr));
      }
      /*
       * For the intersects variants we just need to return an index OpExpr
       * where the original argument on one side may be replaced by a bounding
       * box if it is not already one. For example, if g2 is a geometry then
       * intersects(g1, g2) yields: g1 && stbox(g2)
       */
      else
      {
        Expr *expr;
        FuncExpr *bboxexpr;
        if (rightbox)
          bboxexpr = (FuncExpr *) rightarg;
        else
          bboxexpr = makeBboxExpr(rightarg, rightoid, exproid, funcoid);

        /*
         * The comparison expression has to be a pseudoconstant
         * (not volatile or dependent on the target index's table)
         */
        if (!is_pseudo_constant_for_index(req->root, (Node *) bboxexpr,
            req->index))
          PG_RETURN_POINTER((Node *) NULL);

        expr = make_opclause(idxoperid, BOOLOID, false, (Expr *) leftarg,
          (Expr *) bboxexpr, InvalidOid, InvalidOid);

        ret = (Node *)(list_make1(expr));
      }

      /*
       * Set the lossy field on the SupportRequestIndexCondition parameter
       * to indicate that the index alone is not sufficient to evaluate
       * the condition. The function must also still be applied.
       */
      req->lossy = true;

      PG_RETURN_POINTER(ret);
    }
  }

  PG_RETURN_POINTER(ret);
}

PGDLLEXPORT Datum Span_supportfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_supportfn);
/**
 * @brief Support function for the value-domain types
 */
Datum
Span_supportfn(PG_FUNCTION_ARGS)
{
  return temporal_supportfn(fcinfo, SPANTYPE);
}

PGDLLEXPORT Datum Temporal_supportfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_supportfn);
/**
 * @brief Support function for temporal alpha types
 */
Datum
Temporal_supportfn(PG_FUNCTION_ARGS)
{
  return temporal_supportfn(fcinfo, TEMPORALTYPE);
}

PGDLLEXPORT Datum Tnumber_supportfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_supportfn);
/**
 * @brief Support function for temporal number types
 */
Datum
Tnumber_supportfn(PG_FUNCTION_ARGS)
{
  return temporal_supportfn(fcinfo, TNUMBERTYPE);
}

PGDLLEXPORT Datum Tspatial_supportfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_supportfn);
/**
 * @brief Support function for spatiotemporal types
 */
Datum
Tspatial_supportfn(PG_FUNCTION_ARGS)
{
  return temporal_supportfn(fcinfo, TSPATIALTYPE);
}

/*****************************************************************************
 * Support function of the table function of the occurrences
 *****************************************************************************/

/**
 * @brief Return the mean of the histogram of the lengths of the time spans of
 * an expression, in seconds, or -1 when its statistics hold none
 * @details The lengths are those #span_sel_hist reads for `@>` and `<@`: the
 * histogram the analysis of a span, set or temporal column stores
 */
static double
occurrences_mean_length(PlannerInfo *root, Node *node)
{
  VariableStatData vardata;
  AttStatsSlot lslot;
  double result = -1.0;
  examine_variable(root, node, 0, &vardata);
  memset(&lslot, 0, sizeof(lslot));
  if (HeapTupleIsValid(vardata.statsTuple) &&
      get_attstatsslot(&lslot, vardata.statsTuple,
        STATISTIC_KIND_TIME_LENGTH_HISTOGRAM, InvalidOid,
        ATTSTATSSLOT_VALUES))
  {
    /* A histogram of fewer than two values is the dummy entry the analysis
     * stores when it has no lengths, as #span_sel_hist reads it */
    if (lslot.nvalues >= 2)
    {
      double sum = 0.0;
      for (int i = 0; i < lslot.nvalues; i++)
        sum += DatumGetFloat8(lslot.values[i]);
      result = sum / lslot.nvalues;
    }
    free_attstatsslot(&lslot);
  }
  ReleaseVariableStats(vardata);
  return result;
}

/**
 * @brief Return the mean number of origins of the sets of an expression,
 * from the mean width the analysis of its column stores, or -1 when its
 * statistics hold none
 * @details The width of a set of timestamps grows by a fixed size for each
 * value beyond the first, read from MEOS as the width of a set of two values
 * less that of a set of one, so the mean width less the width of a set of one
 * value, divided by that size, is the mean number of values beyond the first
 */
static double
occurrences_mean_origins(PlannerInfo *root, Node *node)
{
  VariableStatData vardata;
  double result = -1.0;
  examine_variable(root, node, 0, &vardata);
  if (HeapTupleIsValid(vardata.statsTuple))
  {
    int32 width =
      ((Form_pg_statistic) GETSTRUCT(vardata.statsTuple))->stawidth;
    TimestampTz values[2] = {0, 1};
    Set *one = tstzset_make(values, 1);
    Set *two = tstzset_make(values, 2);
    double base = (double) VARSIZE(one);
    double step = (double) VARSIZE(two) - base;
    pfree(one); pfree(two);
    if (width > 0 && step > 0)
      result = Max(1.0, 1.0 + ((double) width - base) / step);
  }
  ReleaseVariableStats(vardata);
  return result;
}

PGDLLEXPORT Datum Temporal_occurrences_supportfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_occurrences_supportfn);
/**
 * @brief Support function of the table function of the occurrences, which
 * gives the planner the number of rows it returns
 * @details With constant arguments the number is exact: the origins whose
 * occurrence meets the period, found by the binary searches of
 * #temporal_occurrence_origins, as the support function of
 * @p generate_series counts its rows from its constant arguments. With the
 * origins read from a column and a constant period, it is estimated from the
 * statistics of the columns: the mean number of origins of a set, times the
 * share of the time span of the set that the period, widened by the mean
 * duration of the template, covers. Otherwise the planner keeps its default.
 */
Datum
Temporal_occurrences_supportfn(PG_FUNCTION_ARGS)
{
  Node *rawreq = (Node *) PG_GETARG_POINTER(0);
  Node *ret = NULL;

  if (IsA(rawreq, SupportRequestRows))
  {
    SupportRequestRows *req = (SupportRequestRows *) rawreq;
    if (is_funcclause(req->node) &&
        list_length(((FuncExpr *) req->node)->args) == 4)
    {
      List *args = ((FuncExpr *) req->node)->args;
      Node *temp = estimate_expression_value(req->root, linitial(args));
      Node *ref = estimate_expression_value(req->root, lsecond(args));
      Node *origins = estimate_expression_value(req->root, lthird(args));
      Node *period = estimate_expression_value(req->root, lfourth(args));
      /* A reference origin that is not finite raises its error when the
       * function runs, never when the planner counts its rows */
      if (IsA(temp, Const) && IsA(ref, Const) && IsA(origins, Const) &&
          IsA(period, Const) && (((Const *) ref)->constisnull ||
          ! TIMESTAMP_NOT_FINITE(
            DatumGetTimestampTz(((Const *) ref)->constvalue))))
      {
        double rows = 0.0;
        if (! ((Const *) temp)->constisnull &&
            ! ((Const *) ref)->constisnull &&
            ! ((Const *) origins)->constisnull &&
            ! ((Const *) period)->constisnull)
        {
          Temporal *t = (Temporal *)
            PG_DETOAST_DATUM(((Const *) temp)->constvalue);
          Set *s = (Set *) PG_DETOAST_DATUM(((Const *) origins)->constvalue);
          Span *sp = DatumGetSpanP(((Const *) period)->constvalue);
          Set *meet = temporal_occurrence_origins(t,
            DatumGetTimestampTz(((Const *) ref)->constvalue), s, sp);
          if (meet)
            rows = (double) meet->count;
        }
        req->rows = rows;
        ret = (Node *) req;
      }
      else if (req->root && IsA(period, Const) &&
          ! ((Const *) period)->constisnull)
      {
        double norigins = occurrences_mean_origins(req->root, origins);
        if (norigins > 0)
        {
          double rows = temporal_occurrences_rows(norigins,
            occurrences_mean_length(req->root, origins),
            occurrences_mean_length(req->root, temp),
            DatumGetSpanP(((Const *) period)->constvalue));
          req->rows = Max(1.0, rows);
          ret = (Node *) req;
        }
      }
    }
  }
  PG_RETURN_POINTER(ret);
}

/*****************************************************************************/
