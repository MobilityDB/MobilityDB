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
 * @brief R-tree GiST index for spatiotemporal values
 */

/* C */
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <access/gist.h>
#include <utils/float.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/stratnum.h"
#include "temporal/bbox_index.h"
#include "temporal/span.h"
#include "temporal/type_util.h"
#include "geo/stbox.h"
#include "geo/stbox_index.h"
/* MobilityDB */
#include "pg_geo/postgis.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/temporal.h"
#include "pg_temporal/tnumber_gist.h"
#include "pg_temporal/index_sortsupport.h"

/*****************************************************************************
 * GiST consistent methods
 *****************************************************************************/

/**
 * @brief Transform a query argument into a box initializing the dimensions
 * that must not be taken into account by the operators to infinity
 */
static bool
tspatial_gist_get_stbox(FunctionCallInfo fcinfo, STBox *result, MeosType type)
{
  if (type == T_TSTZSPAN)
  {
    Span *s = PG_GETARG_SPAN_P(1);
    tstzspan_set_stbox(s, result);
  }
  else if (type == T_TSTZSPANSET)
    tstzspanset_set_stbox(PG_GETARG_SPANSET_P(1), result);
  else if (type == T_STBOX)
  {
    STBox *box = PG_GETARG_STBOX_P(1);
    if (! box)
      return false;
    memcpy(result, box, sizeof(STBox));
  }
  else if (spatial_basetype(type))
  {
    if (PG_ARGISNULL(1))
      return false;
    /* A value of variable length is read detoasted */
    Datum value = (meostype_length(type) == -1) ?
      PointerGetDatum(PG_DETOAST_DATUM(PG_GETARG_DATUM(1))) :
      PG_GETARG_DATUM(1);
    if (! spatial_set_stbox(value, type, result))
      return false;
  }
  else if (spatialset_type(type) && type_bboxtype(type) == T_STBOX)
  {
    if (PG_ARGISNULL(1))
      return false;
    spatialset_set_stbox(PG_GETARG_SET_P(1), result);
  }
  else if (tspatial_type(type))
  {
    if (PG_ARGISNULL(1))
      return false;
    Datum tempdatum = PG_GETARG_DATUM(1);
    Temporal *temp = temporal_slice(tempdatum);
    tspatial_set_stbox(temp, result);
  }
  else
    elog(ERROR, "Unsupported type for indexing: %d", type);
  return true;
}

/*****************************************************************************
 * GiST compress methods
 *****************************************************************************/

PGDLLEXPORT Datum Tspatial_gist_compress(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_gist_compress);
/**
 * @brief GiST compress methods for spatiotemporal values
 */
Datum
Tspatial_gist_compress(PG_FUNCTION_ARGS)
{
  GISTENTRY *entry = (GISTENTRY *) PG_GETARG_POINTER(0);
  if (entry->leafkey)
  {
    GISTENTRY *retval = palloc(sizeof(GISTENTRY));
    STBox *box = palloc(sizeof(STBox));
    Temporal *temp = temporal_slice(entry->key);
    tspatial_set_stbox(temp, box);
    gistentryinit(*retval, PointerGetDatum(box), entry->rel, entry->page,
      entry->offset, false);
    PG_RETURN_STBOX_P(retval);
  }
  PG_RETURN_POINTER(entry);
}

PGDLLEXPORT Datum Spatialset_gist_compress(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_gist_compress);
/**
 * @brief GiST compress method for spatial sets
 * @note Mirrors #Set_gist_compress, keying a spatial set by the box it stores
 * as a number or time set is keyed by its span
 */
Datum
Spatialset_gist_compress(PG_FUNCTION_ARGS)
{
  GISTENTRY *entry = (GISTENTRY *) PG_GETARG_POINTER(0);
  if (entry->leafkey)
  {
    GISTENTRY *retval = palloc(sizeof(GISTENTRY));
    STBox *box = palloc(sizeof(STBox));
    spatialset_set_stbox(DatumGetSetP(entry->key), box);
    gistentryinit(*retval, PointerGetDatum(box), entry->rel, entry->page,
      entry->offset, false);
    PG_RETURN_POINTER(retval);
  }
  PG_RETURN_POINTER(entry);
}

/*****************************************************************************
 * GiST sort support method
 *****************************************************************************/


/**
 * @brief Return the sort key of a spatiotemporal box
 * @details The spatial half is the hash PostGIS sorts a geometry column by and
 * the temporal half is the rank of the period, composed on a Hilbert curve so
 * that neither of them leads the other.
 */
uint64
stbox_sort_hash(const STBox *box)
{
  uint32 space = 0, time = 0;
  if (MEOS_FLAGS_GET_X(box->flags))
  {
    GBOX gbox;
    stbox_set_gbox(box, &gbox);
    /* A geodetic spatiotemporal box keeps longitude and latitude in degrees
     * while a geodetic GBOX keeps coordinates on the unit sphere, as
     * #geo_set_stbox() states. The box is therefore hashed as a planar one,
     * where the normalization PostGIS applies to the SRID it carries is the
     * one that fits the degrees it holds */
    FLAGS_SET_GEODETIC(gbox.flags, false);
    space = (uint32) (gbox_get_sortable_hash(&gbox, box->srid) >> 32);
  }
  if (MEOS_FLAGS_GET_T(box->flags))
    time = sortsupport_rank_span_center(&box->period);
  return sortsupport_hilbert(space, time);
}

/* GENERATED-BOXGIST-BEGIN stbox — tools/codegen/inherited/generate.py from templates/boxgist.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/boxgist.yaml and re-run. */
/*****************************************************************************
 * GiST consistent method
 *****************************************************************************/

PGDLLEXPORT Datum Stbox_gist_consistent(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_gist_consistent);
/**
 * @brief GiST consistent method for spatiotemporal boxes
 */
Datum
Stbox_gist_consistent(PG_FUNCTION_ARGS)
{
  GISTENTRY *entry = (GISTENTRY *) PG_GETARG_POINTER(0);
  StrategyNumber strategy = (StrategyNumber) PG_GETARG_UINT16(2);
  Oid typid = gist_query_type(fcinfo);
  bool *recheck = (bool *) PG_GETARG_POINTER(4);
  STBox *key = DatumGetSTboxP(entry->key), query;
  if (! key)
    PG_RETURN_BOOL(false);

  /* Determine whether the index is lossy depending on the strategy */
  *recheck = stbox_index_recheck(strategy);

  /* Transform the query into a box */
  if (! tspatial_gist_get_stbox(fcinfo, &query, oid_meostype(typid)))
    PG_RETURN_BOOL(false);

  bool result;
  if (MEOS_FLAGS_GET_PARTS(key->flags))
    /* A key over boxes of several structures bounds none of them */
    result = true;
  else if (! index_strategy_is_valid(T_STBOX, strategy, key, &query))
  {
    /* The operator raises its error on the boxes under the key, which the
     * recheck applies it to */
    *recheck = true;
    result = true;
  }
  else if (GIST_LEAF(entry))
    result = stbox_index_leaf_consistent(key, &query, strategy);
  else
    result = stbox_gist_inner_consistent(key, &query, strategy);

  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * GiST union method
 *****************************************************************************/

PGDLLEXPORT Datum Stbox_gist_union(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_gist_union);
/**
 * @brief GiST union method for spatiotemporal boxes
 * @details Return the minimal bounding box that encloses all the entries in
 * entryvec
 */
Datum
Stbox_gist_union(PG_FUNCTION_ARGS)
{
  GistEntryVector *entryvec = (GistEntryVector *) PG_GETARG_POINTER(0);
  GISTENTRY *ent = entryvec->vector;
  STBox *result = stbox_copy(DatumGetSTboxP(ent[0].key));
  for (int i = 1; i < entryvec->n; i++)
    bbox_gist_adjust(T_STBOX, result, DatumGetSTboxP(ent[i].key),
      &stbox_adjust);
  PG_RETURN_STBOX_P(result);
}

/*****************************************************************************
 * GiST penalty method
 *****************************************************************************/

PGDLLEXPORT Datum Stbox_gist_penalty(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_gist_penalty);
/**
 * @brief GiST penalty method for spatiotemporal boxes
 * @note As in the R-tree paper, we use change in area as our penalty metric
 */
Datum
Stbox_gist_penalty(PG_FUNCTION_ARGS)
{
  GISTENTRY *origentry = (GISTENTRY *) PG_GETARG_POINTER(0);
  GISTENTRY *newentry = (GISTENTRY *) PG_GETARG_POINTER(1);
  float *result = (float *) PG_GETARG_POINTER(2);
  void *origbox = DatumGetPointer(origentry->key);
  void *newbox = DatumGetPointer(newentry->key);
  *result = (float) bbox_gist_penalty(T_STBOX, origbox, newbox,
    &stbox_penalty);
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * GiST picksplit method
 *****************************************************************************/

PGDLLEXPORT Datum Stbox_gist_picksplit(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_gist_picksplit);
/**
 * @brief GiST picksplit method for spatiotemporal boxes
 * @details
 * The algorithm finds split of boxes by considering splits along each axis.
 * Each entry is first projected as an interval on the first axis, and
 * different ways to split the intervals into two groups are considered,
 * trying to minimize the overlap of the groups. Then the same is repeated for
 * the other axes, and the overall best split is chosen. The quality of a split
 * is determined by overlap along that axis and some other criteria (see
 * bbox_gist_consider_split).
 *
 * After that, all the entries are divided into three groups:
 *
 * 1. Entries which should be placed to the left group
 * 2. Entries which should be placed to the right group
 * 3. "Common entries" which can be placed to any of groups without affecting
 *    of overlap along selected axis.
 *
 * The common entries are distributed by minimizing penalty.
 *
 * For details see:
 * "A new double sorting-based node splitting algorithm for R-tree", A. Korotkov
 * http://syrcose.ispras.ru/2011/files/SYRCoSE2011_Proceedings.pdf#page=36
 */
Datum
Stbox_gist_picksplit(PG_FUNCTION_ARGS)
{
  return bbox_gist_picksplit(fcinfo, T_STBOX, &stbox_adjust,
    &stbox_penalty);
}

/*****************************************************************************
 * GiST same method
 *****************************************************************************/

PGDLLEXPORT Datum Stbox_gist_same(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_gist_same);
/**
 * @brief GiST same method for spatiotemporal boxes
 * @details Return true only when the boxes are exactly the same. Fuzzy
 * comparisons cannot be used here without breaking index consistency, and an
 * index method answers where the operator @p ~= refuses its arguments, so
 * this is not that operator
 */
Datum
Stbox_gist_same(PG_FUNCTION_ARGS)
{
  STBox *b1 = PG_GETARG_STBOX_P(0);
  STBox *b2 = PG_GETARG_STBOX_P(1);
  bool *result = (bool *) PG_GETARG_POINTER(2);
  if (b1 && b2)
    /* A key over boxes of several structures bounds none of them */
    *result = b1->flags == b2->flags && (MEOS_FLAGS_GET_PARTS(b1->flags) ||
     (b1->srid == b2->srid &&
      FLOAT8_EQ(b1->xmin, b2->xmin) && FLOAT8_EQ(b1->ymin, b2->ymin) &&
      FLOAT8_EQ(b1->zmin, b2->zmin) && FLOAT8_EQ(b1->xmax, b2->xmax) &&
      FLOAT8_EQ(b1->ymax, b2->ymax) && FLOAT8_EQ(b1->zmax, b2->zmax) &&
      /* The period is compared as a span, so that two keys ending on the same
       * instant with a different inclusivity are NOT reported as the same */
      MEOS_FLAGS_GET_T(b1->flags) == MEOS_FLAGS_GET_T(b2->flags) &&
      (! MEOS_FLAGS_GET_T(b1->flags) ||
        span_eq(&b1->period, &b2->period))));
  else
    *result = (! b1 && ! b2);
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * GiST distance method
 *****************************************************************************/

/**
 * @brief Return the distance between the bounding box of an index entry and a
 * query, in the last argument whether the leaf entries must be rechecked
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] boxcolumn True when the index is built over a column of
 *   spatiotemporal boxes, so that a leaf key is the value itself
 */
static Datum
stbox_gist_distance(FunctionCallInfo fcinfo, bool boxcolumn)
{
  GISTENTRY *entry = (GISTENTRY *) PG_GETARG_POINTER(0);
  Oid typid = PG_GETARG_OID(3);
  bool *recheck = (bool *) PG_GETARG_POINTER(4);
  STBox *key = (STBox *) DatumGetPointer(entry->key);
  if (! key)
    PG_RETURN_FLOAT8(DBL_MAX);
  MeosType type = oid_meostype(typid);

  /* A leaf key of a column of boxes is the value itself, so its distance to a
   * query box is the one the operator computes. Every other pairing measures
   * a bounding box against a value and bounds the distance from below, which
   * the recheck of the leaf entries settles */
  if (GIST_LEAF(entry))
    *recheck = ! (boxcolumn && type == T_STBOX);

  /* Transform the query into a box. The distance is unknown when the query is
   * not a box, and the maximum orders those entries after every candidate
   * whose distance is known */
  STBox query;
  if (! tspatial_gist_get_stbox(fcinfo, &query, type))
    PG_RETURN_FLOAT8(DBL_MAX);
  /* A key over boxes of several structures bounds none of them, and is
   * visited before every other one, since it may hold boxes on which the
   * distance raises its error */
  if (MEOS_FLAGS_GET_PARTS(key->flags))
    PG_RETURN_FLOAT8(-get_float8_infinity());
  /* Where the distance raises its error on the boxes under the key, the
   * entry is visited before every other one. A leaf the executor rechecks
   * leaves the error to the operator applied to its row; the exact leaf of a
   * column of boxes is the value itself, which an index-only scan returns
   * without a recheck, so the distance applied to it raises the error */
  if (! index_distance_is_valid(T_STBOX, key, &query))
  {
    if (GIST_LEAF(entry) && ! *recheck)
      PG_RETURN_FLOAT8(index_distance_apply(T_STBOX, key, &query));
    PG_RETURN_FLOAT8(-get_float8_infinity());
  }

  /* An inner entry, and a leaf entry the executor rechecks, carry a bounding
   * box rather than the value, so what they report is a lower bound of the
   * distance the ordering operator computes (#stbox_index_distance). The exact
   * leaf of a column of boxes reports the operator's own answer */
  double distance = (! GIST_LEAF(entry) || *recheck) ?
    stbox_index_distance(key, &query) : nad_stbox_stbox(key, &query, true);
  /* Boxes with no nearest approach, which the operator answers with NULL,
   * order after every distance */
  if (distance < 0.0)
    distance = DBL_MAX;

  PG_RETURN_FLOAT8(distance);
}

PGDLLEXPORT Datum Stbox_gist_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_gist_distance);
/**
 * @brief GiST distance method of a column of spatiotemporal boxes
 */
Datum
Stbox_gist_distance(PG_FUNCTION_ARGS)
{
  return stbox_gist_distance(fcinfo, true);
}

PGDLLEXPORT Datum Tspatial_gist_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_gist_distance);
/**
 * @brief GiST distance method of a column of spatiotemporal values
 */
Datum
Tspatial_gist_distance(PG_FUNCTION_ARGS)
{
  return stbox_gist_distance(fcinfo, false);
}

/*****************************************************************************
 * GiST sort support method
 *****************************************************************************/

/**
 * @brief Convert a box of the spatiotemporal boxes into its abbreviated key
 */
static Datum
Stbox_abbrev_convert(Datum original, SortSupport ssup)
{
  (void) ssup;
  return UInt64GetDatum(stbox_sort_hash(DatumGetSTboxP(original)));
}

/**
 * @brief Compare two boxes of the spatiotemporal boxes for the sorted index build
 */
static int
Stbox_cmp_full(Datum x, Datum y, SortSupport ssup)
{
  const STBox *box1 = DatumGetSTboxP(x);
  const STBox *box2 = DatumGetSTboxP(y);
  uint64 hash1 = stbox_sort_hash(box1);
  uint64 hash2 = stbox_sort_hash(box2);
  (void) ssup;
  if (hash1 > hash2)
    return 1;
  if (hash1 < hash2)
    return -1;
  /* Boxes on the same point of the curve are ordered by their own comparison,
   * so that the sort is deterministic */
  return stbox_cmp(box1, box2);
}

PGDLLEXPORT Datum Stbox_gist_sortsupport(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_gist_sortsupport);
/**
 * @brief GiST sort support method for spatiotemporal boxes
 */
Datum
Stbox_gist_sortsupport(PG_FUNCTION_ARGS)
{
  SortSupport ssup = (SortSupport) PG_GETARG_POINTER(0);
  ssup->comparator = Stbox_cmp_full;
  ssup->ssup_extra = NULL;
  /* An abbreviated key is a whole Datum, so it is only available where a
   * Datum is 64 bits wide */
  if (ssup->abbreviate && sizeof(Datum) == 8)
  {
    ssup->comparator = sortsupport_abbrev_cmp;
    ssup->abbrev_converter = Stbox_abbrev_convert;
    ssup->abbrev_abort = sortsupport_abbrev_abort;
    ssup->abbrev_full_comparator = Stbox_cmp_full;
  }
  PG_RETURN_VOID();
}
/* GENERATED-BOXGIST-END stbox */

/*****************************************************************************/
