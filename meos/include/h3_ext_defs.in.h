#ifndef H3_EXT_DEFS_H
#define H3_EXT_DEFS_H

/* The following functions have the same name as the C symbols of the h3-pg
 * PostgreSQL extension. Both the MEOS library and the MobilityDB extension
 * define them; the extension exports only the functions PostgreSQL calls, so
 * its calls bind to its own definitions with the h3 extension loaded.
 * Input reads, and output prints, the canonical hexadecimal cell literal
 * with an optional "0x" prefix and at most 16 significant digits. Input
 * additionally requires the value to denote a cell, a directed edge or a
 * vertex, the zero sentinel aside, so that no value without a location
 * enters the type. Comparison / ordering / hashing operate on the uint64
 * cell identifier; they carry no geographic meaning but are required for
 * ordering, grouping, and hashing, and so apply to any of the modes. */

extern H3Index h3index_in(const char *str);
extern H3Index bigint_to_h3index(int64 i);
extern char *h3index_out(H3Index cell, size_t *size_out);

/* Validity predicates. An h3index is a mode-tagged 64-bit identifier: the
 * same bit pattern is a cell, a directed edge, or a vertex according to its
 * mode bits, and the three predicates below are the only way to tell which.
 * They are total functions on the uint64 domain — they answer false rather
 * than raising, so they accept any bit pattern, including the invalid
 * sentinel 0. They are what the input function and the per-operation
 * validators are written in terms of. */

extern bool h3_is_valid_cell(H3Index cell);
extern bool h3_is_valid_directed_edge(H3Index edge);
extern bool h3_is_valid_vertex(H3Index vertex);
extern bool h3index_eq(H3Index a, H3Index b);
extern bool h3index_ne(H3Index a, H3Index b);
extern bool h3index_lt(H3Index a, H3Index b);
extern bool h3index_le(H3Index a, H3Index b);
extern bool h3index_gt(H3Index a, H3Index b);
extern bool h3index_ge(H3Index a, H3Index b);
extern int h3index_cmp(H3Index a, H3Index b);
extern uint32 h3index_hash(H3Index cell);
extern uint64 h3index_hash_extended(H3Index cell, uint64 seed);

/* Cell operations. Each returns a heap-allocated `Set *` owned by the
 * caller; NULL on libh3 failure after raising a `meos_error`. */

/** Return all cells within `k` grid steps of `origin` (including
 * `origin` itself at k=0). */
extern Set *h3_grid_disk(H3Index origin, int k);

/** Return all children of `origin` at `resolution`. */
extern Set *h3_cell_to_children(H3Index origin, int resolution);

/** Return the compacted representation of `cells` (finer cells merged
 * up into parents where the full hexagonal set of siblings is present). */
extern Set *h3_compact_cells(const Set *cells);

/** Return the uncompacted representation of `cells` at `resolution`
 * (fails if any input is finer than `resolution`). */
extern Set *h3_uncompact_cells(const Set *cells, int resolution);

/** Return all cells at exactly `k` grid steps from `origin`.
 * Fails near pentagons (libh3's unsafe ring). */
extern Set *h3_grid_ring(H3Index origin, int k);

/** Return the cells on the inclusive path from `start` to `end`.
 * Fails on non-comparable resolutions or paths crossing pentagons. */
extern Set *h3_grid_path_cells(H3Index start, H3Index end);

/** Return all outgoing directed edges of `origin` (up to 6;
 * pentagons have 5). */
extern Set *h3_origin_to_directed_edges(H3Index origin);

/** Return all vertexes of `cell` (up to 6; pentagons have 5). */
extern Set *h3_cell_to_vertexes(H3Index cell);

/** Return the icosahedron face indexes intersected by `cell` as an
 * intset. Each face index is in 0..19. */
extern Set *h3_get_icosahedron_faces(H3Index cell);

#endif /* H3_EXT_DEFS_H */
