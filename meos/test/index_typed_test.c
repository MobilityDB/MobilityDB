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
 * @brief Test the typed entry points of the in-memory indexes
 * @details A program that tests the entry points of the in-memory RTree and
 * SPTree indexes taking a box of one C type -- `<tree>_insert_<box>`,
 * `<tree>_load_<box>`, `<tree>_search_<box>` and
 * `<tree>_nn_cursor_open_<box>` for the spans, the temporal boxes, the
 * spatiotemporal boxes and the point cloud boxes -- against the generic entry
 * points taking the box untyped, over the R-tree, the quad-tree and the k-d
 * tree.
 *
 * Over the same boxes, an index filled by the typed inserts, one filled by the
 * generic inserts and one built by the typed load answer every search
 * operation with the same identifiers, and the typed and generic
 * nearest-neighbour scans answer the same identifiers at the same distances.
 * Each check also requires the searches to match some boxes, so an index that
 * answers nothing fails it. Then each typed entry point is shown to refuse a
 * box of a type other than the one its index holds: a span of another span
 * type, and a box of another C type.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o index_typed_test index_typed_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include <meos_pointcloud.h>

/* Number of boxes in each index */
#define NUM_BOXES 400

static int failures = 0;

static void
check(const char *name, bool ok)
{
  printf("  %-62s %s\n", name, ok ? "OK" : "FAIL");
  if (! ok)
    failures++;
}

/* Return a pseudo-random integer in [min, max] */
static int
random_int(int min, int max)
{
  return min + rand() % (max - min + 1);
}

/* Compare two identifiers */
static int
cmp_id(const void *a, const void *b)
{
  int64 x = *(const int64 *) a, y = *(const int64 *) b;
  return (x > y) - (x < y);
}

/* Return true if two results hold the same identifiers, in any order */
static bool
same_ids(const MeosArray *r1, const MeosArray *r2, int count)
{
  int64 *a = malloc(sizeof(int64) * (size_t) (count + 1));
  int64 *b = malloc(sizeof(int64) * (size_t) (count + 1));
  bool ok = true;
  for (int i = 0; i < count && ok; i++)
    ok = index_result_id(r1, i, &a[i]) && index_result_id(r2, i, &b[i]);
  if (ok)
  {
    qsort(a, (size_t) count, sizeof(int64), cmp_id);
    qsort(b, (size_t) count, sizeof(int64), cmp_id);
    ok = memcmp(a, b, sizeof(int64) * (size_t) count) == 0;
  }
  free(a); free(b);
  return ok;
}

/*****************************************************************************
 * The boxes, NUM_BOXES of each C type stored contiguously, and their query
 *****************************************************************************/

/* A period of at most `width` seconds starting in the first million seconds */
static Span *
random_period(int width)
{
  TimestampTz lo = (TimestampTz) random_int(0, 1000000) * 1000000;
  return tstzspan_make(lo, lo + (TimestampTz) random_int(1, width) * 1000000,
    true, false);
}

static void
make_floatspans(Span *boxes, Span *query)
{
  for (int i = 0; i < NUM_BOXES; i++)
  {
    double lo = random_int(0, 10000) / 10.0;
    Span *s = floatspan_make(lo, lo + random_int(1, 500) / 10.0, true, true);
    boxes[i] = *s;
    meos_free(s);
  }
  Span *q = floatspan_make(400.0, 600.0, true, true);
  *query = *q;
  meos_free(q);
}

static void
make_tboxes(TBox *boxes, TBox *query)
{
  for (int i = 0; i < NUM_BOXES; i++)
  {
    double lo = random_int(0, 10000) / 10.0;
    Span *v = floatspan_make(lo, lo + random_int(1, 500) / 10.0, true, true);
    Span *p = random_period(50000);
    TBox *b = tbox_make(v, p);
    boxes[i] = *b;
    meos_free(v); meos_free(p); meos_free(b);
  }
  Span *v = floatspan_make(300.0, 700.0, true, true);
  Span *p = tstzspan_make(0, (TimestampTz) 1000000 * 1000000, true, true);
  TBox *q = tbox_make(v, p);
  *query = *q;
  meos_free(v); meos_free(p); meos_free(q);
}

static void
make_stboxes(STBox *boxes, STBox *query)
{
  for (int i = 0; i < NUM_BOXES; i++)
  {
    double x = random_int(-10000, 10000) / 10.0;
    double y = random_int(-10000, 10000) / 10.0;
    Span *p = random_period(50000);
    STBox *b = stbox_make(true, false, false, 0, x,
      x + random_int(1, 500) / 10.0, y, y + random_int(1, 500) / 10.0, 0, 0,
      p);
    boxes[i] = *b;
    meos_free(p); meos_free(b);
  }
  Span *p = tstzspan_make(0, (TimestampTz) 1000000 * 1000000, true, true);
  STBox *q = stbox_make(true, false, false, 0, -400, 400, -400, 400, 0, 0, p);
  *query = *q;
  meos_free(p); meos_free(q);
}

/* The schema of pcid 1, stated by its two coordinate dimensions */
static void
register_tpcbox_schema(void)
{
  PCDimensionSpec dims[2] = {
    { "X", NULL, 1, "int32_t", 1, 0, true },
    { "Y", NULL, 2, "int32_t", 1, 0, true }
  };
  if (! meos_pc_schema_register_dims(1, 0, "none", dims, 2))
  {
    printf("FAILED: the schema of pcid 1 is not registered\n");
    exit(1);
  }
}

static void
make_tpcboxes(TPCBox *boxes, TPCBox *query)
{
  for (int i = 0; i < NUM_BOXES; i++)
  {
    double x = random_int(-10000, 10000) / 10.0;
    double y = random_int(-10000, 10000) / 10.0;
    Span *p = random_period(50000);
    TPCBox *b = tpcbox_make(true, false, false, 1, x,
      x + random_int(1, 500) / 10.0, y, y + random_int(1, 500) / 10.0, 0, 0,
      p);
    boxes[i] = *b;
    meos_free(p); meos_free(b);
  }
  Span *p = tstzspan_make(0, (TimestampTz) 1000000 * 1000000, true, true);
  TPCBox *q = tpcbox_make(true, false, false, 1, -400, 400, -400, 400, 0, 0,
    p);
  *query = *q;
  meos_free(p); meos_free(q);
}

/*****************************************************************************
 * The typed entry points answer as the generic ones, per tree and C type
 *****************************************************************************/

static const IndexSearchOp OPS[] =
  { INDEX_OVERLAPS, INDEX_CONTAINS, INDEX_CONTAINED_BY };
#define NUM_OPS ((int) (sizeof(OPS) / sizeof(OPS[0])))

/*
 * Fill three indexes of one kind over the same boxes -- by the typed inserts,
 * by the generic inserts and by the typed load -- and compare their searches
 * and nearest-neighbour scans
 */
#define TYPED_EQUIVALENCE(TREE, TT, CUR, CBOX, CT)                            \
static void                                                                  \
TREE##_equivalence_##CBOX(const char *what, TT *typed, TT *generic,           \
  TT *loaded, const CT *boxes, const CT *query)                               \
{                                                                            \
  printf("%s, %s:\n", what, #CBOX);                                           \
  int64 *ids = malloc(sizeof(int64) * NUM_BOXES);                             \
  bool ok = true;                                                             \
  for (int i = 0; i < NUM_BOXES; i++)                                         \
  {                                                                          \
    ids[i] = i;                                                               \
    ok = TREE##_insert_##CBOX(typed, &boxes[i], i) && ok;                     \
    ok = TREE##_insert(generic, (void *) &boxes[i], i) && ok;                 \
  }                                                                          \
  ok = TREE##_load_##CBOX(loaded, boxes, ids, NUM_BOXES) && ok;               \
  check("the typed inserts and the typed load accept every box", ok);        \
                                                                             \
  MeosArray *r1 = index_result_create(), *r2 = index_result_create(),        \
    *r3 = index_result_create();                                              \
  bool same = true;                                                           \
  int total = 0;                                                              \
  for (int o = 0; o < NUM_OPS; o++)                                           \
  {                                                                          \
    int n1 = TREE##_search_##CBOX(typed, OPS[o], query, r1);                  \
    int n2 = TREE##_search(generic, OPS[o], query, r2);                       \
    int n3 = TREE##_search_##CBOX(loaded, OPS[o], query, r3);                 \
    same = same && n2 >= 0 && n1 == n2 && n3 == n2 &&                         \
      same_ids(r1, r2, n2) && same_ids(r3, r2, n2);                           \
    total += n2;                                                              \
  }                                                                          \
  check("the typed searches answer the generic search", same);               \
  check("the searches match some boxes", total > 0);                         \
                                                                             \
  CUR *c1 = TREE##_nn_cursor_open_##CBOX(typed, query);                       \
  CUR *c2 = TREE##_nn_cursor_open(generic, query);                            \
  bool nn = c1 != NULL && c2 != NULL;                                         \
  int count = 0;                                                              \
  while (nn)                                                                  \
  {                                                                          \
    int64 id1, id2;                                                           \
    double d1, d2;                                                            \
    bool more1 = TREE##_nn_cursor_next(c1, &id1, &d1);                        \
    bool more2 = TREE##_nn_cursor_next(c2, &id2, &d2);                        \
    if (more1 != more2)                                                       \
      nn = false;                                                             \
    else if (! more1)                                                         \
      break;                                                                  \
    else                                                                      \
    {                                                                        \
      nn = id1 == id2 && d1 == d2;                                            \
      count++;                                                                \
    }                                                                        \
  }                                                                          \
  check("the typed scan answers the generic scan",                           \
    nn && count == NUM_BOXES);                                                \
  TREE##_nn_cursor_close(c1);                                                 \
  TREE##_nn_cursor_close(c2);                                                 \
  meos_array_destroy(r1); meos_array_destroy(r2); meos_array_destroy(r3);    \
  free(ids);                                                                  \
  TREE##_free(typed); TREE##_free(generic); TREE##_free(loaded);              \
  return;                                                                     \
}

TYPED_EQUIVALENCE(rtree, RTree, RTreeNNCursor, span, Span)
TYPED_EQUIVALENCE(rtree, RTree, RTreeNNCursor, tbox, TBox)
TYPED_EQUIVALENCE(rtree, RTree, RTreeNNCursor, stbox, STBox)
TYPED_EQUIVALENCE(rtree, RTree, RTreeNNCursor, tpcbox, TPCBox)
TYPED_EQUIVALENCE(sptree, SPTree, SPNNCursor, span, Span)
TYPED_EQUIVALENCE(sptree, SPTree, SPNNCursor, tbox, TBox)
TYPED_EQUIVALENCE(sptree, SPTree, SPNNCursor, stbox, STBox)
TYPED_EQUIVALENCE(sptree, SPTree, SPNNCursor, tpcbox, TPCBox)

static void
test_equivalence(void)
{
  Span *spans = malloc(sizeof(Span) * NUM_BOXES), qspan;
  TBox *tboxes = malloc(sizeof(TBox) * NUM_BOXES), qtbox;
  STBox *stboxes = malloc(sizeof(STBox) * NUM_BOXES), qstbox;
  TPCBox *tpcboxes = malloc(sizeof(TPCBox) * NUM_BOXES), qtpcbox;
  make_floatspans(spans, &qspan);
  make_tboxes(tboxes, &qtbox);
  make_stboxes(stboxes, &qstbox);
  make_tpcboxes(tpcboxes, &qtpcbox);

  rtree_equivalence_span("R-tree", rtree_create_floatspan(),
    rtree_create_floatspan(), rtree_create_floatspan(), spans, &qspan);
  rtree_equivalence_tbox("R-tree", rtree_create_tbox(), rtree_create_tbox(),
    rtree_create_tbox(), tboxes, &qtbox);
  rtree_equivalence_stbox("R-tree", rtree_create_stbox(), rtree_create_stbox(),
    rtree_create_stbox(), stboxes, &qstbox);
  rtree_equivalence_tpcbox("R-tree", rtree_create_tpcbox(),
    rtree_create_tpcbox(), rtree_create_tpcbox(), tpcboxes, &qtpcbox);

  const SPTreeKind kinds[] = { SPTREE_QUADTREE, SPTREE_KDTREE };
  const char *names[] = { "quad-tree", "k-d tree" };
  for (int k = 0; k < 2; k++)
  {
    sptree_equivalence_span(names[k], sptree_create_floatspan(kinds[k]),
      sptree_create_floatspan(kinds[k]), sptree_create_floatspan(kinds[k]),
      spans, &qspan);
    sptree_equivalence_tbox(names[k], sptree_create_tbox(kinds[k]),
      sptree_create_tbox(kinds[k]), sptree_create_tbox(kinds[k]), tboxes,
      &qtbox);
    sptree_equivalence_stbox(names[k], sptree_create_stbox(kinds[k]),
      sptree_create_stbox(kinds[k]), sptree_create_stbox(kinds[k]), stboxes,
      &qstbox);
    sptree_equivalence_tpcbox(names[k], sptree_create_tpcbox(kinds[k]),
      sptree_create_tpcbox(kinds[k]), sptree_create_tpcbox(kinds[k]),
      tpcboxes, &qtpcbox);
  }
  free(spans); free(tboxes); free(stboxes); free(tpcboxes);
  return;
}

/*****************************************************************************
 * The typed entry points refuse a box of another type than the index holds
 *****************************************************************************/

/* Each typed entry point of one index refuses a box of another type */
#define TYPED_REFUSAL(TREE, TT, CBOX, CT)                                     \
static void                                                                  \
TREE##_refused_##CBOX(const char *what, TT *index, const CT *box,             \
  const CT *boxes)                                                            \
{                                                                            \
  int64 ids[2] = { 0, 1 };                                                    \
  MeosArray *result = index_result_create();                                  \
  char name[128];                                                             \
  meos_errno_reset();                                                         \
  snprintf(name, sizeof(name), "%s: insert refused", what);                   \
  check(name, ! TREE##_insert_##CBOX(index, box, 0) && meos_errno() != 0);    \
  meos_errno_reset();                                                         \
  snprintf(name, sizeof(name), "%s: load refused", what);                     \
  check(name, ! TREE##_load_##CBOX(index, boxes, ids, 2) &&                   \
    meos_errno() != 0);                                                       \
  meos_errno_reset();                                                         \
  snprintf(name, sizeof(name), "%s: search refused", what);                   \
  check(name, TREE##_search_##CBOX(index, INDEX_OVERLAPS, box, result) ==     \
    -1 && meos_errno() != 0);                                                 \
  meos_errno_reset();                                                         \
  snprintf(name, sizeof(name), "%s: scan refused", what);                     \
  check(name, TREE##_nn_cursor_open_##CBOX(index, box) == NULL &&             \
    meos_errno() != 0);                                                       \
  meos_errno_reset();                                                         \
  snprintf(name, sizeof(name), "%s: a null index refused", what);             \
  check(name, ! TREE##_insert_##CBOX(NULL, box, 0) && meos_errno() != 0);     \
  meos_errno_reset();                                                         \
  meos_array_destroy(result);                                                 \
  TREE##_free(index);                                                         \
  return;                                                                     \
}

TYPED_REFUSAL(rtree, RTree, span, Span)
TYPED_REFUSAL(rtree, RTree, tbox, TBox)
TYPED_REFUSAL(rtree, RTree, stbox, STBox)
TYPED_REFUSAL(sptree, SPTree, span, Span)
TYPED_REFUSAL(sptree, SPTree, tbox, TBox)
TYPED_REFUSAL(sptree, SPTree, stbox, STBox)

static void
test_refused(void)
{
  meos_initialize_noexit_error_handler();
  printf("What the typed entry points refuse:\n");

  /* A float span given to an index of integer spans, and an array of spans
   * whose second span is of another span type */
  Span *fspan = floatspan_make(1.0, 2.0, true, true);
  Span *ispan = intspan_make(1, 2, true, true);
  Span mixed[2] = { *ispan, *fspan };
  rtree_refused_span("R-tree of integer spans, a float span",
    rtree_create_intspan(), fspan, mixed);
  sptree_refused_span("quad-tree of integer spans, a float span",
    sptree_create_intspan(SPTREE_QUADTREE), fspan, mixed);

  /* A temporal box given to an index of spatiotemporal boxes */
  TBox *tbox = tbox_in("TBOXFLOAT XT([1, 2],[2001-01-01, 2001-01-02])");
  TBox tboxes[2] = { *tbox, *tbox };
  rtree_refused_tbox("R-tree of spatiotemporal boxes, a temporal box",
    rtree_create_stbox(), tbox, tboxes);
  sptree_refused_tbox("k-d tree of spatiotemporal boxes, a temporal box",
    sptree_create_stbox(SPTREE_KDTREE), tbox, tboxes);

  /* A spatiotemporal box given to an index of point cloud boxes */
  STBox *stbox = stbox_in("STBOX X((0,0),(1,1))");
  STBox stboxes[2] = { *stbox, *stbox };
  rtree_refused_stbox("R-tree of point cloud boxes, a spatiotemporal box",
    rtree_create_tpcbox(), stbox, stboxes);
  sptree_refused_stbox("quad-tree of point cloud boxes, a spatiotemporal box",
    sptree_create_tpcbox(SPTREE_QUADTREE), stbox, stboxes);

  meos_free(fspan); meos_free(ispan); meos_free(tbox); meos_free(stbox);
  return;
}

/*****************************************************************************/

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  srand(1);

  register_tpcbox_schema();
  test_equivalence();
  test_refused();

  meos_finalize();

  if (failures == 0)
    printf("\nAll typed index entry point tests passed.\n");
  else
    printf("\n%d typed index entry point test(s) FAILED.\n", failures);
  return failures == 0 ? 0 : 1;
}
