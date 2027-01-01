# Temporal&lt;T&gt; / TSpatial&lt;T&gt; inherited-surface map

> **Purpose.** A single map of the SQL/operator surface that every concrete
> temporal subtype *inherits* from the abstract classes `Temporal<T>` /
> `TNumber<T>` / `TSpatial<T>` / `TGeo<T>`, cross-referenced against **what the
> canonical generator already emits** vs. **what is still hand-maintained**.
>
> The ordering authority is the **doc XML `<sect1>` structure** — the reference
> manual chapters are the contract for *which* behaviours are inherited and in
> *what order*: `temporal_types_p1/p2.xml` / `temporal_spatial_p1/p2.xml` for the
> temporal classes, and `doc/set_span_types.xml` for the value-domain classes
> `Set<T>` / `Span<T>` / `SpanSet<T>` (§9). This document is a working draft to
> revise together; every claim below cites live source. The generated/hand status of
> each section is read from `manifest.d/` (the axis and its entry count), so the table
> and the generator cannot drift apart silently.
>
> **The manifest is split**, one file per axis: `manifest.d/<axis>.yaml` (e.g.
> `manifest.d/accessor_families.yaml`), loaded and merged by `generate.py`'s
> `load_manifest()`. **Three machine checks** keep this map honest: `--coverage`
> (every `.in.sql` under `mobilitydb/sql/` is either GOVERNED or listed in
> `coverage_exceptions.txt`; the exception list is a ratchet that may only shrink, apart from
> the deprecated aliases of the 1.3 names, `048_temporal_deprecated`, `079_tgeo_deprecated`,
> `176_trgeo_deprecated` and `324_tnpoint_deprecated`, listed apart and removed in MobilityDB 1.5).
> ⛔ Governed is wider than NAMED: a `*_families` entry names its path in `file:`,
> while a `subtypes:` entry names none and emit mode DERIVES the path from the
> entry's bin plus the behaviour's offset. `manifest_files()` therefore runs that
> derivation through the same `target_path` the emit loop calls, so the files the
> subtypes track writes count as governed and may not sit on the exception list; a
> `reference: true` subtype is excluded, matching emit mode, which skips it — that
> file stays hand-owned under `--validate`. The GiST and SP-GiST files a box
> type's `opclasses` partners name in `files:` count as governed the same way,
> since emit mode splices each partner's operator classes into them (`043`/`044`
> of the temporal types, `073`/`074` of the temporal geos, `466`/`467` of
> `tjsonb`), the support functions beside those classes staying hand-written.
> Then `--classes` (the manifest's
> `classes:` block matches the live catalog
> class predicates — **18** classes, the temporal ones plus the value-domain `set`,
> `span`, `spanset` and their catalog sub-predicates), and `--gaps` (per behaviour
> axis, which members of its class the rendered SQL does not yet name — a backlog
> report, not a gate; it scores all **21** axes, a value-domain axis against the
> classes its covered types belong to rather than against every set, so a text or
> JSONB set is absent from the distance backlog it can never join).

---

## 1. The OO hierarchy (live `meos/src/temporal/meos_catalog.c`)

The class of a temporal type is decided by the catalog membership predicates —
these are the single source of truth, not naming heuristics.

```
Temporal<T>              temporal_type      = ALL temporal types
  ├── TAlpha<T>          talpha_type        = tbool, ttext, tjsonb, tdouble2/3/4
  │     ├── TBool  ├── TText  └── TJsonb   (tdoubleN = internal)
  ├── TNumber<T>         tnumber_type       = tint, tbigint, tfloat
  │     ├── TInt   ├── TBigint  └── TFloat
  └── TSpatial<T>        tspatial_type      = tgeompoint tgeogpoint tnpoint tpose
        │                                     tposechain tcbuffer tgeometry
        │                                     tgeography trgeometry th3index
        │                                     tquadbin ts2cell tpcpoint
        │                                     tpcpatch (14)
        ├── TGeo<T>      tgeo_type          = tgeometry, tgeography
        │   (all)        tgeo_type_all      = + tgeompoint + tgeogpoint (4)
        │     ├── TGeometry  ├── TGeography
        │     └── TPoint<T>  tpoint_type    = tgeompoint, tgeogpoint
        ├── TCellIndex<T> tcellindex_type    = th3index, tquadbin, ts2cell (3) (tcellindex.c)
        │     │                               all wired via DggsCellOps     (§5a)
        │     ├── TH3Index  ├── TQuadbin  └── TS2Cell
        ├── TPointcloud  tpointcloud_temptype = tpcpoint, tpcpatch  (#if POINTCLOUD)
        │     │                               a TSpatial<T> whose box is a TPCBox
        │     ├── TPcpoint  └── TPcpatch
        └── (TSpatial, no intermediate): tcbuffer, tnpoint, tpose, tposechain,
                                         trgeometry
```

- `tcbuffer`/`tnpoint`/`tpose`/`tposechain`/`trgeometry` inherit `Temporal<T>` +
  `TSpatial<T>` but **not** the `TGeo<T>`/`TPoint<T>`-only surface.
- ⭐ **`torder_type` = tint, tbigint, tfloat, ttext — a CROSS-CUTTING class, not a node of the
  tree above.** It is the whole of `TNumber<T>` plus `TText`, i.e. the temporal types whose base
  type carries an ORDER, and it is what `#<`/`#<=`/`#>`/`#>=`, `minValue`/`maxValue`,
  `atMin`/`atMax`/`minusMin`/`minusMax` and `minInstant`/`maxInstant` are declared for — twelve
  surfaces, the same four members throughout. ⛔ `tbool` and `tjsonb` are OUT although they sit in
  `talpha_type`, and every spatial member is OUT: PostgreSQL orders those so they can be B-tree
  indexed, and an index artifact is not a meaning to expose over time.
- ⭐ **`TSpatial<T>` MEMBERSHIP MEANS THE VALUES CARRY AN SRID — IT OBLIGES NO SRS SURFACE
  AND NO PARTICULAR BOX.** The box is `type_bboxtype` (§10): every member bounds itself with
  an `STBox` except `tpcpoint`/`tpcpatch`, which bound themselves with a `TPCBox`. The SRS
  surface follows from where the reference system LIVES, and the class already spans all
  three cases:

  | where the SRID lives | families | `SRID` | `setSRID` | `transform` |
  |---|---|---|---|---|
  | stored in the value | tgeo, tcbuffer, tpose, tposechain | ✓ | ✓ | ✓ |
  | inherited from a table | tnpoint (`ways`) | ✓ | — | — |
  | inherited from the schema of a pcid | tpcpoint/tpcpatch (`pointcloud_schemas`) | ✓ | — | `transform(·, pcid integer)` |
  | imposed by the specification | th3index, tquadbin, ts2cell | — | — | — |

  ⭐ **The pointcloud table is `pointcloud_schemas`, stated in SQL.** `mobilitydb/sql/pointcloud/399_pointcloud_schemas.in.sql`
  states the schema a `pcid` names as rows of `pointcloud_schemas` (which carries the SRID)
  and `pointcloud_dimensions`, both hand-written and so listed in `coverage_exceptions.txt`,
  both marked `pg_extension_config_dump` so a registered schema survives a dump — the shape
  `mobilitydb/sql/pose/120_geopose_frames.in.sql` already carries. The `pointcloud_formats`
  catalog of pgPointCloud is read after them and stays for data written by other tools.

  ⛔ So an absent `setSRID`/`transform` is the PROPERTY of an inherited or imposed reference
  system, never a parity gap: nothing per value can be set or transformed when the value
  holds its SRID by reference. A point cloud value holds a pcid, so it is moved into the schema
  of another pcid, which states the target SRID: `transform(·, pcid integer)` reprojects into it,
  and no `transform(·, srid integer)` exists for it. `th3index`/`tquadbin`/`ts2cell` declare NONE of the three and are
  members, which is what shows membership carries no obligation.
- **`posechain`** is a base type carrying a nested chain of reference frames.
  Its own surface is `550_posechain.in.sql` and its set type is
  `551_posechainset.in.sql`. The base type file is hand-written but for its
  representations, the `representation_families` entry `posechain_base`, as
  `pose_base`'s are; the set file is generated as `101_poseset.in.sql` is, by
  the `span_families` entries `posechainset_*` (I/O, constructors,
  conversions, transformations, accessors, SRID, `unnest` and `setUnion`) and
  the comparison, hash, set-operation and topological entries `posechainset`.
  `spatial_basetype()` admits it, so the SRID and
  bounding-box dispatchers reach it.
- **`tposechain`** stands on it, so the family deploys the inherited temporal
  surface: `552_tposechain.in.sql` (the type file, I/O, constructors,
  conversions, accessors, transformations and restrictions),
  `554_tposechain_compops.in.sql`, `558_tposechain_topops.in.sql` and
  `559_tposechain_posops.in.sql`. `555_tposechain_spatialfuncs.in.sql` is
  hand-written beside its nine siblings and carries the spatial reference
  system alone — `SRID`, `setSRID`, `transform` and `transformPipeline`, each
  reading the outer link, which is the only link that names a frame.
  `555_tposechain_geopose.in.sql` has no file of its own: the OGC GeoPose
  entries are a `lit:` block of the `representations` axis, as the pose
  family's GeoPose entries are — the Composite Chain pair
  `asGeoPose(tposechain, …)` and `tposechainFromGeoPose`, and the Composite
  Graph writer `asGeoPose(tposechain[], …)`, which encodes a set of chains
  sharing their outermost frame.
  Its distance is the one of the temporal pose its composition gives:
  `560_tposechain_distance.in.sql` is written by the `distance` template, as
  `110_tpose_distance.in.sql` is, and `572_tposechain_gist.in.sql` and
  `573_tposechain_spgist.in.sql` by the `gist` and `spgist` templates, with the classes of `posechainset`. Its ever/always
  spatial relationships are those of the temporal geometry point of its composed
  pose: `562_tposechain_spatialrels.in.sql` is written by the `spatialrels`
  template, as `320_tnpoint_spatialrels.in.sql` is, its ever intersects and
  dwithin being the C wrappers of `tposechain_spatialrels.c` with index support.
- **`TCellIndex<T>`** (`tcellindex_type`, prefix `tcellindex_`) is a real abstract class
  factored via the `DggsCellOps` descriptor (§5a). Its cell families are **discrete**:
  they drop the continuous inherited distance aspect, and relate their cells through the
  temporal boundary a cell converts to (§6).
- **RASTER** (`raquet`, `meos_catalog.h`) is a *base value type* (a raster tile),
  **not temporal** — no `traster` exists, so it has no `Temporal<T>` class. Out of
  this hierarchy until a temporal raster type is defined.

## 2. How inheritance is expressed

**Two orthogonal axes.**

1. **MEOS function PREFIX names the class** — every concrete subtype of that class
   inherits the behaviour via late binding + lifting (see memory
   `temporal-oo-late-binding-architecture`):

   | prefix | class | doc chapter |
   |---|---|---|
   | `temporal_` | `Temporal<T>` | `temporal_types_p1/p2.xml` |
   | `tnumber_`  | `TNumber<T>`  | `temporal_types_*` (number-only ops) |
   | `tspatial_` | `TSpatial<T>` | `temporal_spatial_p1/p2.xml` |
   | `tgeo_`     | `TGeo<T>`     | `temporal_spatial_*` |
   | `tpoint_`   | `TPoint<T>`   | `temporal_spatial_*` |
   | `<type>_`   | that family   | family chapter (e.g. `temporal_circular_buffers.xml`) |

2. **The doc XML `<sect1>` sections are the grouping + ordering authority.** Each
   `<sect1>` is one inherited behaviour group; its order fixes the family SQL-file
   numbering (see memory `north-star-family-file-numbering`). The two abstract
   chapters, in live section order:

   - **`Temporal<T>`** (`temporal_types_p1.xml` → `p2.xml`): Input/Output ·
     Constructors · Conversions · Accessors · Transformations · **Modifications** ·
     **Restrictions** · **Bounding Box Operators** · **Comparisons** {Traditional,
     Ever/Always, Temporal} · Miscellaneous.
   - **`TSpatial<T>` + `TGeo<T>`** (conflated — the prefix tells you which)
     (`temporal_spatial_p1.xml` → `p2.xml`): Input/Output · Conversions ·
     Accessors · Transformations · **Restrictions** · **Spatial Reference System** ·
     **Bounding Box Operations** · **Distance Operations** · **Spatial
     Relationships** {Ever/Always, Spatiotemporal}.

## 3. The canonical generator

**`tools/codegen/inherited/`** (registry: memory `mobilitydb-generators-registry`)
is the one canonical generator for the inherited operator surface. It is wired
into CI (`check-codegen.yml`, `--validate`/`--check`). It has **two output modes**:

- **whole-file SQL** at a fixed 50-bin position (`positions:` in `manifest.d/positions.yaml`):
  emits a complete `NNN_<family>_<behaviour>.in.sql`.
  A family listing `geography:` has, after each statement of a listed name that
  takes a geometry, the same statement over a geography and a temporal geography
  point (`_geography_twins`): the temporal pose and the temporal pose chain.
- **region-in-file** for C: emits the block between
  `GENERATED-BOXOPS-BEGIN/END`, `GENERATED-POSOPS-BEGIN/END`,
  `GENERATED-BOXBOX-BEGIN/END`, `GENERATED-NADOPS-BEGIN/END` and
  `GENERATED-SPATIALRELS-BEGIN/END` markers. A box type's position wrappers
  (`templates/posops.c.tmpl`) carry the operations of the axes it lists in
  `posaxes:` (`manifest.d/boxposops.yaml` gives each operation its axis). A box type
  with a `boxbox:` stanza has the wrappers whose operands are two of its boxes in a
  region of the stanza's `file` (`templates/boxbox.c.tmpl`): the topological
  operations of `manifest.d/boxtopops.yaml`, then the position operations of its
  axes, and per span side of the stanza those of the side and the box in either
  order, the position ones on the side's axes. `tbox` writes the 67 wrappers of
  `tbox.c` (the box with itself, a number span, a timestamptz span and a timestamptz span
  set), `stbox` the 57 of `stbox.c` (the box with itself, a timestamptz span and a
  timestamptz span set) and `tpcbox` the 21 of `tpcbox.c`. The SQL functions and
  operators over them are a region of the stanza's `sqlfile`
  (`templates/boxbox.sql.tmpl`): the 107 of `021_tbox`, the 61 of `051_stbox` and
  the 21 of `410_tpcbox`, a number span side declared over `intspan`,
  `bigintspan` and `floatspan`; a box type with a timestamptz span side adds after
  its topological functions the four of `templates/timedist.sql.tmpl`, its time
  distance to a timestamptz span and span set in both orders, with no operator,
  since `<->` with a temporal operand is the temporal distance. A box type with a `tempsql:` stanza has the SQL of
  its temporal-by-box topological wrappers in a region of the stanza's `file`
  (`templates/tempbox.sql.tmpl`): per temporal type of `temps:`, per operation of
  `boxtopops.yaml` and per group of `groups:`, the functions over the group's
  `[left, right, C suffix, axes]` pairs and then their operators; and the SQL of
  its position wrappers in a region of its `posfile`: per temporal type and per
  pair, the functions of the position operations of `boxposops.yaml` on the
  pair's axes and then their operators; a temporal type the stanza pairs with a
  timestamptz span ends with the four functions of `templates/timedist.sql.tmpl`.
  `tstzspan` writes the 108 statements of
  `tbool` and `ttext` in `033_temporal_topops` and their 80 in
  `034_temporal_posops`, `tbox` the 282 of `tint`, `tbigint` and `tfloat` in
  `033_temporal_topops` and their 288 in `034_temporal_posops`. A box type naming a
  `spanset:` (`tstzspan` names `tstzspanset`) writes beside each pair holding the
  box the pair holding the span set in its place, and its `spansetside:` states
  the C wrappers of the span set side, answered on the span bounding the span
  set (`boxop_temporal_tstzspanset`); the ever and always overlaps of its
  temporal types and their index operator classes take the span set as well. A box bounding
  temporal types whose SQL lives in several files states a list of stanzas:
  `tstzspan` adds the 54 statements of `tjsonb` in `460_tjsonb_topops` and its
  40 in `462_tjsonb_posops`, its `opnames` naming contains and contained `#@>`
  and `<@#`, the operators `meos_catalog.h` gives JSON. `stbox` states two
  stanzas over its time span, its box and the temporal type itself: the 148
  statements of `tgeometry` and `tgeography` in `061_tgeo_topops` and their 208
  in `062_tgeo_posops`, and the 148 of `tgeompoint` and `tgeogpoint` in
  `061_tpoint_topops` and their 208 in `062_tpoint_posops`; a temporal type's
  `axes` keeps of each pair the axes it lists, the geodetic types `[y, t]`. `tpcbox`
  states one over its time span, its box and the temporal type itself: the 148
  statements of `tpcpoint` and `tpcpatch` in `436_tpc_topops` and their 256 in
  `437_tpc_posops`. A box type naming a
  `nadfile:` has its nearest approach distance wrappers
  there (`templates/nadops.c.tmpl`): the base value of its `nadbase:` by the
  temporal value both ways, whose `Datum` kernel answers the sentinel of the base
  type, the directions of its box operators and, for each number type its value
  span lists in `nadtypes:`, the span directions: `tbox` writes the 18 wrappers of
  `tnumber_distance.c` from `NAD_number_tnumber` through `NAD_tnumber_tnumber`.
  A box type listing `nadpairs:` takes `templates/nadpairs.c.tmpl` instead, one
  wrapper per `[left, right, kernel]` pair over the box and its `nadsides:`, the
  kernel taking the sides in the order its name gives them and releasing those
  marked `free`; under `nadearth:` each wrapper reads the optional earth model and
  the procedure of its operator follows it: `stbox` writes the 16 wrappers of
  `tgeo_distance.c` from `NAD_geo_tgeo` through `NAD_tgeo_tgeo_opr`. Each family
  of its `nadfamilies:` is a region of the family's own file over the same box:
  `tcbuffer` writes the 9 wrappers of `tcbuffer_distance.c` from
  `NAD_cbuffer_stbox` through `NAD_tcbuffer_tcbuffer`, `tpose` the 9 of
  `tpose_distance.c` from `NAD_pose_stbox` through `NAD_tpose_tpose`,
  `tposechain` the 9 of `tposechain_distance.c` from `NAD_posechain_stbox`
  through `NAD_tposechain_tposechain`, `tnpoint` the 7 of
  `tnpoint_distance.c` from `NAD_geo_tnpoint` through `NAD_tnpoint_tnpoint`,
  and `trgeometry` the 7 of `trgeo_distance.c` from `NAD_trgeometry_geo`
  through `NAD_trgeometry_trgeometry`.
  `tpcbox` writes the 4 wrappers of `tpc_boxops.c` from `NAD_tpcbox_tpcbox`
  through `NAD_tpointcloud_tpointcloud` over its one side `tpointcloud`.
  A box type or family listing `distfns:` has its other distance functions
  generated in the same file, from `templates/distpairs.c.tmpl`: the temporal
  distance (`Tdistance_*`, `tDistance()`), the nearest approach instant (`NAI_*`,
  `nearestApproachInstant()`) and the shortest line (`Shortestline_*`,
  `shortestLine()`), each a `GENERATED-DISTFNS` region named
  `<region>_<function>` over the pairs that function lists and the sides of
  `nadsides:`, each wrapper answering NULL for a NULL result. A function's entry
  may override side keys (`sides:`); a side the kernel names by another token
  says it in `token:`, a side holding a `Datum` is `byval:`, and under
  `nadearth:` the temporal distance alone is followed by the procedure of its
  operator. Every wrapper of these three templates whose two sides are temporal
  values (35 over the temporal numbers, geometries, circular buffers, network
  points, poses, pose chains, rigid geometries and point clouds) answers NULL
  first where `temporal_slices_share_no_time` reads in their headers that they
  share no time, for operands of one type, geodetic flag, Z flag and SRID, so
  such values are not decompressed; other operands are read in full.
  The in-memory trees of MEOS take their constructors from the `indextrees:`
  axis (`manifest.d/indextrees.yaml`): each tree renders one constructor per
  box type of `boxes` from its template into the region between its
  `GENERATED-INDEXTREES-BEGIN/END` markers,
  `templates/rtree_create.c.tmpl` the 8 `rtree_create_<box>(void)` of
  `temporal_rtree.c` and `templates/sptree_create.c.tmpl` the 8
  `sptree_create_<box>(SPTreeKind)` of `temporal_sptree.c`, over the five span
  types, `tbox`, `stbox` and `tpcbox`, the last under `POINTCLOUD`.
  The typed entry points of each tree -- `<tree>_insert_<box>`,
  `<tree>_load_<box>`, `<tree>_search_<box>` and
  `<tree>_nn_cursor_open_<box>` -- render from
  `templates/indextree_typed.c.tmpl`, one set per C type of box of `ctypes`
  (`span`, `tbox`, `stbox` and `tpcbox`, the last under `POINTCLOUD`), into
  the region between the tree's `GENERATED-INDEXTYPED-BEGIN/END` markers. Each
  refuses a box of a type other than the one its tree holds, a span by the span
  type it carries, and delegates to the generic entry point of the tree, which
  takes the box untyped and is internal.
  The GiST support functions of a box type -- consistent, union, penalty,
  picksplit, same, distance and sort support -- take their bodies from the
  `boxgist:` axis (`manifest.d/boxgist.yaml`): each box renders
  `templates/boxgist.c.tmpl` into the region between its
  `GENERATED-BOXGIST-BEGIN/END` markers in `tnumber_gist.c`, `tspatial_gist.c`
  and `tpcbox_gist.c`. A box states its C type and macros, its consistent and
  temporal distance functions, the function turning a query into a box, its
  key comparison and its distance; a point cloud box begins with a whole
  spatiotemporal box, so it grows, splits, sorts and bounds its distance with
  the spatiotemporal helpers through a cast and compares its pcid beyond them.
  The query function, the compress methods and the sort hash stay beside the
  region, written by hand, since they read the temporal types of the family.
  The SP-GiST support functions of a box type -- config, the quad-tree and k-d
  tree choose, pick-split and inner consistent functions, and the leaf
  consistency function -- take their bodies from the `boxspgist:` axis
  (`manifest.d/boxspgist.yaml`): each box renders `templates/boxspgist.c.tmpl`
  into the region between its `GENERATED-BOXSPGIST-BEGIN/END` markers in
  `tnumber_spgist.c` and `tspatial_spgist.c`. A box states its C types and
  macros, the suffix of its quadrant and node kernels, the function turning a
  query into a box, the recheck its leaf starts from and its distance; its
  position strategies are those of `boxposops.yaml` on the axes `boxtypes.yaml`
  gives it. A point cloud box is indexed by the functions of the
  spatiotemporal boxes. The median centroid of the quad-tree pick-split and the
  compress functions stay beside the region, written by hand, since they read
  the fields of the box and the temporal types of the family.
  The box splitters of a temporal family -- the boxes of the instants or
  segments of a value, those of `n` boxes and those of `n` instants or segments
  each, at the instant, sequence, sequence set and temporal levels -- take
  their bodies from the `boxsplit:` axis (`manifest.d/boxsplit.yaml`): each row
  renders `templates/boxsplit.c.tmpl` into the region between its
  `GENERATED-BOXSPLIT-BEGIN/END` markers in `temporal_boxops.c` (`temporal`,
  `tnumber`), `tgeo_boxops.c`, `trgeo_boxops.c` and `tpc_boxops.c`. A row
  states its box type and the prefixes of its functions, its validation and
  its doxygen groups, and three primitives the template calls: the box of an
  instant, the box of the segments between two instants of a sequence and
  the box of a whole sequence. A row whose boxes read a value of the whole
  temporal value threads it through every function as a context, as the
  reference geometry of a temporal rigid geometry. Every box a splitter
  returns lies within the bounding box of its value, bound inclusivity
  included. The same rows render the merge twins of the public splitters,
  `merge_n` and `merge_each_n`, which hand the boxes of the instants or
  segments to `bbox_merge_n` and `bbox_merge_each_n` with the box type, the
  function growing a box and the size function the row states, and
  `merge_query`, which validates the query box of the subject's own box type
  through the row's `QVALID` call and hands the boxes to `bbox_merge_query`
  with the size of a box for that query, the row's `MQSIZE`; a point cloud
  box merges through those of the spatiotemporal box it begins with.
  Each public splitter and merge has its internal twin `<bare>_intl`, defined
  directly above it, which an index calls: it asserts what the public one
  tests.
  The multi-entry operator classes of the extension `mobilitydb_mest` (the
  access methods `mgist` and `mspgist` of the extension mest) are generated
  for every partner of a box type stating `mestsplits` in `boxtypes.yaml` and
  every subtype stating its own: one class per tree (R-tree, quad-tree, k-d
  tree) and per split, written into `mobilitydb/mest/<family>/`, the file
  cloning the GiST or SP-GiST file of the type (`render_mestopclass`,
  `render_mestfile`, `templates/mestfile.sql.tmpl`, the functions every class
  takes in `templates/mestcommon.sql.tmpl`). A class keys a value by the boxes
  of its pieces, and holds the members of the GiST or SP-GiST class of its
  type that a value answers when every key answers it (`MEST_STRATEGIES`: the
  position operators, contained by, the same box, the nearest approach
  distance, the ever and always overlaps). A class whose box carries flags
  (`MEST_WHOLE_BOXES`: a tbox, an stbox, a tpcbox) also keys the box of the
  whole value, flagged as a structure of its own (`mest_keys_whole`), and
  holds the members that key answers (`MEST_WHOLE_STRATEGIES`: overlaps,
  contains, adjacent, and the same box, which it answers exactly); a class of
  a temporal value keyed by spans keys the pieces alone, which answer the same
  box as contained by. The extraction methods of
  the splits come from `templates/boxmest.c.tmpl` into the
  `GENERATED-BOXMEST-BEGIN/END` regions of the `mestfile` a row of
  `boxsplit.yaml` names, the `{KEYS}` slot naming `mest_keys` or
  `mest_keys_whole` by the box, and the consistent methods, twins of those of
  the type rechecking every leaf, from `templates/mestconsistent.c.tmpl` into
  the `GENERATED-MESTCONSISTENT` region of the multi-entry file of the family
  defining each original; the twin of a box carrying flags keeps the
  template's `TIER` block, where a key answers only the strategies of its own
  tier (`mest_key_answers`), and the twin of a span its `PIECES` block, which
  reads the same span as contained by (`mest_pieces_scankeys`), as the inner
  consistent twins of the SP-GiST classes of a span do
  (`mest_inner_consistent`). The tier of every strategy is stated once in
  `manifest.d/meststrategies.yaml`, from which the generator derives
  `MEST_STRATEGIES`, `MEST_WHOLE_STRATEGIES` and `MEST_VALUE_STRATEGIES` and
  renders `mest_key_answers` and `mest_pieces_strategy`
  (`templates/mesttiers.c.tmpl`, the `GENERATED-MESTTIERS` region of
  `temporal_mest.c`).
  The multi-entry classes of the sets and span sets come from their GiST and
  SP-GiST classes (`MEST_VALUE_FILES`, `render_valuemestfile`), into
  `mobilitydb/mest/temporal/012_spanset_m*.in.sql` and `013_set_m*.in.sql`,
  which load first and so declare the twins of the span the later files take:
  a class per class and per split (`MEST_VALUE_SPLITS`), keyed by the spans of
  the elements or the components of a value and by its extent, flagged
  `MEOS_FLAG_WHOLE` (`Set_mest_*split`, `Spanset_mest_*split`,
  `mest_span_keys_whole`), holding the members of `MEST_VALUE_STRATEGIES` its
  class holds, the distance included, which the manifest states as answered by
  the extent (`values: whole`). An ordered scan reads the key of the extent
  alone and a scan that is not ordered the keys of the pieces alone
  (`mest_span_key_answers`), whose twins answer the contains as the overlaps
  and the equals as contained by (`mest_pieces_strategy`); the distance twin
  (`mest_distance`, the `GIST-DISTANCE` chunk of the template) places a key of
  the pieces at the maximum distance, and the union, penalty, picksplit and
  same methods of mgist and the choose and picksplit methods of mspgist are
  twins of the span methods keeping the keys of the extents and of the pieces
  in subtrees of their own (`mest_structure`, `Span_mgist_union` and its
  siblings in `temporal_mest.c`). `render_valuemesttest` writes their tests,
  `mobilitydb/test/mest/sql/01[23]_<type>_mest_tbl.sql`, the distance rows
  reading the nearest values with and without a qual.
  `render_tpcmesttest` writes the multi-entry test of the temporal point
  clouds, `mobilitydb/test/mest/sql/439_tpc_mest_tbl.sql`: every class of
  `tpcpoint` and `tpcpatch` (`MEST_TPC_FILES`) answering the members of the
  class of the segment split of the R-tree with a right argument of a fixture.
  `render_mestcontroltest` writes the control of these tests,
  `mobilitydb/test/mest/sql/000_mest_control_tbl.sql`: for one type of each kind
  of key (`MEST_CONTROL_TYPES`: tbool, tgeompoint, intspanset), the class of its
  segment split and a control class, the same class whose consistent method is
  that of the single-entry class, which reads a key as the whole value; with the
  template and the comparison of every multi-entry test, the class answers as
  the scan and the control does not, so the comparison is shown to notice a
  class answering wrongly.
  `templates/mestindextest.sql.tmpl` writes the multi-entry test of each index
  test, `mobilitydb/test/mest/sql/<nnn>_<temp>_mest[3d]_tbl.sql`, one column
  per tree and split; an index test states per dimension the tile its
  fixtures take (`mesttiles`).
  The index operator classes of a box type are the regions between its
  `GENERATED-BOXOPCLASS-BEGIN/END` markers, one per class of its `opclasses:`
  stanza in `boxtypes.yaml` (`templates/boxopclass.sql.tmpl`): every strategy of
  `manifest.d/boxstrategies.yaml` the box carries, the box against itself and
  against each partner whose `axes` carry the strategy, then the support
  functions of the class's access method. `tbox` writes `tbox_rtree_ops` in
  `043_temporal_gist` and `tbox_quadtree_ops` and `tbox_kdtree_ops` in
  `044_temporal_spgist`, `stbox` its three in `073_tpoint_gist` and
  `074_tpoint_spgist`, and `tpcbox` its three in `439_tpc_gist` and
  `440_tpc_spgist`, its SP-GiST classes over the functions of `stbox`.
  A family a build can leave out adds its temporal type to the classes of
  `stbox` in its own index file: the `{BOXMEMBERS}` token of the
  `gist` and `spgist` templates writes, by `render_boxmembers`, one
  `ALTER OPERATOR FAMILY` per class of the file's access method, carrying every
  strategy whose axis the subtype's `boxmembers:` lists in `subtypes.yaml`
  (tcbuffer, tnpoint, tpose, tposechain, trgeometry, th3index, tquadbin and
  ts2cell).

**Every whole-file template opens the same way**, so every generated file does:
- its first line is `@LICENSE@`, which `read_template` replaces with the licence banner
  `tools/license/banner.txt`, the single source every generator copies;
- `generated()` places the generated-file note right after that banner;
- the template carries the file's `/** @file @brief */` comment itself, and the
  family enters only through its tokens: `{BRIEF}` (the `brief` of the entry) or
  `{TEMP}`, and `{DETAILS}`, which `details_lines` lays out as the `@details` lines
  from the manifest key `details` (per behaviour on a `subtypes:` entry, per family on
  a `tempspatialrel_families:` entry) and leaves empty when the family states none.

No manifest entry carries a comment block of its own. The three cell index families
state their `details` once, through a YAML anchor on the first of them.

**A `positions:` entry only means a slot is reserved** (`manifest.d/positions.yaml`:
compops, spatialfuncs, topops, posops, distance, aggfuncs, spatialrels,
gist, spgist). **A behaviour is *generated* for a given family only if the family
lists it in its `subtypes:` entry's `files:`** (`manifest.d/subtypes.yaml`) **and a
matching `templates/<behaviour>.sql.tmpl` exists** — or, for `aggfuncs`, if the
family has a whole-file entry on the separate `aggregate_families` axis (§4b), since
no subtype currently routes `aggfuncs` through the `subtypes:` track. Live templates:

| behaviour | template(s) | status |
|---|---|---|
| compops | `compops.sql.tmpl` | **GENERATED** — ONE engine (`render_compops_body` in `generate.py`) for every family: Ever/Always **and** Temporal (`tEqual`/`tNotEqual`/`tLessThan`/`tGreaterThan`/`tLessEqual`/`tGreaterEqual` → `#=`/`#<>`/`#<`/`#>`/`#<=`/`#>=`) comparisons together (see §4) |
| topops | `topops.sql.tmpl` | **GENERATED** |
| posops | `posops.sql.tmpl` | **GENERATED** |
| spatialrels | `spatialrels.c.tmpl` + `spatialrels.sql.tmpl` | **GENERATED** (ever/always) |
| boxops (C) | `boxops.c.tmpl` | **GENERATED** (box-type axis) |
| indextrees (C) | `rtree_create.c.tmpl` + `sptree_create.c.tmpl` + `indextree_typed.c.tmpl` | **GENERATED** (the constructors of the in-memory trees, one per box type, and their typed insert, load, search and nearest-neighbour scan, one set per C type of box) |
| boxgist (C) | `boxgist.c.tmpl` | **GENERATED** (the GiST support functions of `tbox`, `stbox` and `tpcbox`, one set per box type) |
| boxspgist (C) | `boxspgist.c.tmpl` | **GENERATED** (the SP-GiST support functions of `tbox` and `stbox`, one set per box type; `tpcbox` is indexed by those of `stbox`) |
| boxsplit (C) | `boxsplit.c.tmpl` | **GENERATED** (the box splitters of `temporal`, `tnumber`, `tgeo`, `trgeometry` and `tpointcloud` and their merge twins, one set per row) |
| boxmest (C) | `boxmest.c.tmpl` | **GENERATED** (the multi-entry extraction methods of each split of a box splitter row, in its `mestfile`) |
| mestconsistent (C) | `mestconsistent.c.tmpl` | **GENERATED** (the consistent twins of the multi-entry classes, rechecking every leaf, in the multi-entry file of each family) |
| mest classes | `mestfile.sql.tmpl` + `mestcommon.sql.tmpl` | **GENERATED** (the multi-entry classes of the extension `mobilitydb_mest`, one per tree and split) |
| mest tests | `mestindextest.sql.tmpl` | **GENERATED** (one multi-entry test per index test and dimension, a column per tree and split) |
| gist / spgist | `gist/spgist.sql.tmpl` | **GENERATED** (index infra) — the two templates write the family's operator classes through the `{TEMPOPCLASS_RTREE}`, `{TEMPOPCLASS_QUADTREE}` and `{TEMPOPCLASS_KDTREE}` tokens, which `render_tempopclass` fills from `boxstrategies.yaml` with every strategy whose axis the family's `boxmembers:` lists, the Z-axis strategies 32-35 included when it lists `z`, and with its `distwith:` types on the nearest approach distance. `gist.sql.tmpl` also declares the family's own consistent support function, `{TEMP}_gist_consistent`, and, under the flag `knn` that `render` reads from the axes of the class (a `dist` axis in `boxmembers:`), its distance support function `{TEMP}_gist_distance`, each over the implementation the spatiotemporal families share; it carries `FUNCTION 11 stbox_gist_sortsupport(internal)`, so an opclass a family is born with builds its index by sorting the entries rather than inserting them one at a time. Under the additive flag `setindex` the two templates also write the GiST and SP-GiST classes of the family's set of base values, keyed by the `stbox` the set stores and rechecked on the set, in the temporal type's index file, since a set file's end belongs to its whole-file generated regions; `setmetric` adds the `<->` ordering operator where the set has a distance |
| aggfuncs | `aggregates.sql.tmpl` | **GENERATED** — whole-file per family via the separate `aggregate_families` axis (§4b), not the `subtypes:` track |
| spatialfuncs | — | reserved position, **HAND** |
| distance | `distance.sql.tmpl` | **GENERATED** for `tpose` (`110_tpose_distance`) and `tposechain` (`560_tposechain_distance`); the temporal numbers' `036_tnumber_distance` the temporal geometries' `064_tgeo_distance`, the temporal points' `064_tpoint_distance`, the temporal rigid geometries' `164_trgeo_distance`, the temporal circular buffers' `210_tcbuffer_distance`, the temporal network points' `312_tnpoint_distance`, the temporal point clouds' `438_tpc_distance` and the temporal point cloud points' `447_tpcpoint_distance` are generated by the `distance_families` axis (§7); every other family's distance file is hand-written |

⛔ **The Z axis is stated twice: `front_back` declares the operators, `z` in `boxmembers:`
indexes them.** `front_back` is an additive flag (`DEFAULT_FALSE_FLAGS` in `generate.py`)
under which `posops.sql.tmpl` declares the Z operators; the operator classes carry strategies
32-35 when `boxmembers:` lists `z`. The three-dimensional spatial families — `tpose`,
`tposechain`, `trgeometry` — state both, as `tgeometry`/`tgeompoint` carry both in
`boxtypes.yaml`. A family that declares the Z operators without its classes listing
strategies 32-35 keeps those predicates as a FILTER: the operator resolves, the plan never
uses the index, and nothing errors — so the omission is invisible without reading `pg_amop`.

**The ever and always overlaps are the `ever` axis, strategies 36 (`?&&`) and 37 (`%&&`), and no
`boxmembers:` or partner lists it.** `_ever_overlaps_box` in `generate.py` derives it from the
comparison surface: a temporal type whose `compops_families` entry or subtype states `overlaps`
carries both strategies against the box it declares them with, in its own classes
(`render_tempopclass`), in the classes of that box (`render_boxopclass`) and in the members a
family adds to the classes of `stbox` (`render_boxmembers`). The index answers them as `&&` on the
boxes, lossily, and the operator rechecks every row; `index_strategy_op` maps both to
`INDEX_OVERLAPS`. The form of two temporal values has no strategy and stays a filter.

**The operator classes of the temporal geometries, points and point clouds** are the
`GENERATED-TEMPOPCLASS` regions of `073_tgeo_gist`, `074_tgeo_spgist`, `073_tpoint_gist`,
`074_tpoint_spgist`, `439_tpc_gist` and `440_tpc_spgist`, one per class of each partner of
`stbox` and `tpcbox` in `boxtypes.yaml` that states `files:`, written by the same
`render_tempopclass` on the partner's `axes` and `distwith`; the box type's `tempclasses`
states the support functions their classes share.

**The operator classes of the temporal numbers, booleans, texts and JSONB values** are the
`GENERATED-TEMPOPCLASS` regions of `043_temporal_gist`, `044_temporal_spgist` and
`466_tjsonb_gist` and `467_tjsonb_spgist`, written the same way from the partners of `tbox` and `tstzspan`. A
temporal number's classes also take its `valspan` (`intspan`, `bigintspan`, `floatspan`) on
every strategy but the time ones; a type the time span bounds alone carries the topological and
time strategies against the span and itself, and `opnames` gives `tjsonb` its `#@>` and `<@#`,
since `@>` and `<@` state the containment of its JSONB values. No temporal type's index
operator class is written by hand.

**The index tests of the temporal types are generated from the same classes**
(`manifest.d/indextests.yaml`, `render_indextest`, `templates/indextest.sql.tmpl`). The rows of
a test are the members of the R-tree class of its type, read by `_indextest_class` from the
partner of its box as the class itself is written, or from `render_family_tempopclass` over the
`stbox`: each operator with each right argument it declares, the commutated form against a
period or a box through the `comm` of `boxtopops.yaml` and `boxposops.yaml` (renamed back
through the type's `opnames`), the nearest-approach distances where the class orders by one, and
the ever and always overlaps. Under each of the GiST, quad-tree and k-d tree indexes every row
answers what the scan gives, from a plan that probes the index. A type keyed by an `stbox` takes
`templates/indextest_tables.sql.tmpl`, a type keyed by its period
`templates/indextest_tables_span.sql.tmpl`, the same tables without the boxes of space, and a
temporal number keyed by a `tbox` `templates/indextest_tables_tbox.sql.tmpl`, its boxes of values
alone and the spans of its values (`valspan`) in place of those of space; a family
with values in two and three dimensions has one test per dimension
(`<nnn>_<fam>_indexes_tbl` and `<nnn>_<fam>_indexes3d_tbl`), and a family of several types one
test per type at the number of the family (`044_tbool`, `044_ttext`, `044_tint`, `044_tfloat`,
as `074_tgeompoint` and `074_tgeometry`). Generated: tgeompoint, tgeogpoint, tgeometry and
tgeography (2D and 3D), tcbuffer, tpose (2D and 3D), trgeometry (2D and 3D), tnpoint, th3index,
tquadbin, ts2cell, tposechain, tjsonb, tbool, ttext, tint, tbigint and tfloat.
The counts of th3index hold because every build
reads the one H3 release MobilityDB supports (`H3_REQUIRED_VERSION`), on whose vertices the box
of a cell is read. Written by hand: `074_tgeo` and `074_tpoint`, which keep what the generated
tests of the temporal geometries and points do not state (the selectivity of a commuted
operator, an empty geometry, the function forms of the position operators, the comparisons, the
quad-tree node of identical values, the inclusivity of the bounds of a node, the boxes of several
structures, the columns of boxes, the nearest neighbours of a geography and the exclusion
constraints); and `044_temporal`, which keeps the B-tree
comparisons of the base types, the function forms of `ttext` (`overlaps`, `contains`, `before`,
...) and the structure of the trees.

**`topops.sql.tmpl`/`posops.sql.tmpl` serve two independent manifest tracks** that
happen to share a template name: the `topop_families`/`posop_families` axes (§9,
Set<T>/Span<T> topological/position operators) and the `subtypes:` `files:` track
(this table, the per-family Temporal<T>/TSpatial<T> bounding-box operators `&&`,
`@>`, `<@`, `~=`, `-\|-` / `<<`, `>>`, `&<`, `&>`…). The two never share a manifest
entry.

Every `topops.sql.tmpl` section declares its functions and then the operators over
them, in both of its divider-separated blocks: the `tstzspan` block declares two
functions and their two operators, as does its `tstzspanset` block, and the `stbox` block declares three functions —
`op(stbox, {TEMP})`, `op({TEMP}, stbox)`, `op({TEMP}, {TEMP})` — and then their three
operators. A `CREATE OPERATOR` names a `PROCEDURE` that must already exist, so the
functions lead; grouping them keeps one shape for both blocks and matches the
committed temporal geometry and temporal point files. The section ends with the
four functions of `templates/timedist.sql.tmpl`, the time distance of `{TEMP}` to a
timestamptz span and span set in both orders, which have no operator.

**Temporal spatial relationships (`tempspatialrel_families:`)** — a third,
standalone whole-file axis (no `positions:` slot, no `subtypes:` participation) for
the Spatiotemporal predicate surface (`tIntersects`/`tDwithin`/`tContains`/
`tTouches`/`tCovers`/`tDisjoint`). Each family entry sets `impl: native` (rendered
by `templates/tempspatialrels_native.sql.tmpl` — the family owns its own C kernel
per predicate/direction) or `impl: cast` (rendered by `templates/tempspatialrels.sql.tmpl`
— the family converts its operand to `tgeometry`, or to `tgeography` for a cell bounded by
great-circle arcs, and delegates to `tgeo`'s functions, per the cast-only
spatial-uniformization rule). See §5 and §6.

**Native ever/always spatial relationships (`spatialrel_families:` with `impl: native`)**
— a family answering `eContains`..`aDwithin` with C kernels of its own owns its whole
`.in.sql`, rendered by `templates/spatialrels_native.sql.tmpl`: per predicate its ever
cells then its always cells, one per direction, over `E<Rel>`/`A<Rel>_<left>_<right>`, the
operands tokenized to their superclass as the temporal relationships tokenize them. A
predicate overrides the family's `directions`, its `support` (the quantifiers whose cells
carry `SUPPORT tspatial_supportfn`; disjoint carries none, an index cannot prune it) or a
type's `symbol` token; a direction marked `gap` opens a group, `ever_only` has no always
cell, `spheroid` reads the earth model. Native families: `tgeo`, `tpoint`, `cbuffer`,
`rgeo`.

⛔ **`geodetic_target` makes an H3 or S2 cell a temporal geography.** An H3 or S2 cell is a
region of the sphere bounded by great-circle arcs, so its one exact reading is the
`tgeography` its `cellToBoundary` returns; a QUADBIN tile is bounded by meridians and
parallels, so its exact reading stays the planar `tgeometry`. The flag is additive
(`DEFAULT_FALSE_FLAGS`): `th3index` and `ts2cell` set it, and `spatialrels.sql.tmpl` then
states `geography` for the static operand (`{GEO}`) and declares only the ever/always
predicates a temporal geography declares, dropping contains, covers, touches and the static
`aDwithin` forms. `tempspatialrel_families` gives the two families `tDisjoint` and
`tIntersects` between two cells, the spatiotemporal predicates a temporal geography
declares. The X coordinates of the box of such a cell are longitudes, which wrap at the
antimeridian, so `posops.sql.tmpl` declares no `<<`, `&<`, `>>` or `&>` for the two
families, and their `boxmembers:` in `subtypes.yaml` list the `y` axis and no `x` axis.

**`index_support` makes the ever intersects and dwithin of a family C wrappers the index
serves.** `tquadbin`, `th3index`, `ts2cell`, `tnpoint`, `tpose` and `tposechain` set it, and
`spatialrels.sql.tmpl` then declares `eIntersects` and `eDwithin`, with the static operand on
either side and between two temporal values, as C functions carrying `SUPPORT
tspatial_supportfn` (`<family>_spatialrels.c`) in place of SQL bodies converting the operand.
The index filters on the box of the value, which must hold every point the relationship reads:
a QUADBIN tile's planar box holds the tile, and the geodetic box of an H3 or S2 cell holds the
cell, the latitudes its geodesic edges rise to included (`259_th3index_boxops`,
`607_ts2cell_boxops`).

**`spheroid: true` on a direction reads the earth model from a final argument.** A
`tDwithin` direction between temporal geography points, or between a temporal geography
point and a geography, sets `spheroid: true`, and `tempspatialrels_native.sql.tmpl` then
declares a final `spheroid boolean DEFAULT true` after the distance, as `eDwithin` of
temporal geography points declares it. The `tpoint` family states its three geodetic
directions this way, and the `tgeo` family the three `tDwithin` directions of a temporal
geography, with a geography on either side and between two temporal geographies. The `tgeo`
family also declares `tDisjoint` and `tIntersects` between a temporal geography and a
geography, in both orders, beside the direction between two temporal geographies: the
relationships the ellipsoid defines, which a temporal geography, constant between its
instants, answers exactly at each instant.

**Box-type axis (`boxtypes:`)** — the C bounding-box dispatchers are per *box type*,
not per family: `stbox` (tspatial), `tbox` (tnumber, composite value×time),
`tstzspan` (temporal-only), `tpcbox` (pointcloud). One `stbox` impl serves every
`TSpatial<T>` family.

**Spatialrel families (`spatialrel_families:`)** — the ever/always spatial-rel **C**
kernel wiring (region-in-file inside `mobilitydb/src/<fam>/*_spatialrels.c`, not a whole
SQL file): `geo_ea_contains_covers`/`geo_ea_disjoint_intersects`/`geo_ea_touches`/
`geo_ea_dwithin` (**geo**, `tgeo_spatialrels.c`), `cbuffer_ea_contains_covers`/
`cbuffer_ea_disjoint_intersects`/`cbuffer_ea_touches`/`cbuffer_ea_dwithin`
(**cbuffer**, `tcbuffer_spatialrels.c`), `rgeo_ea_contains_covers`/
`rgeo_ea_disjoint_intersects`/`rgeo_ea_touches`/`rgeo_ea_dwithin` (**rgeo**,
`trgeo_spatialrels.c`). An entry marked `temporal` renders the temporal
relationships of the same predicates, one `T<Rel>_<dir>` wrapper per direction over
the MEOS `t<rel>_<dir>` kernel: `geo_t_rels` (**geo**, `tspatial_tempspatialrels.c`),
`cbuffer_t_rels` (**cbuffer**, `tcbuffer_tempspatialrels.c`) and `rgeo_t_dwithin`
(**rgeo**, `trgeo_spatialrels.c`); the `tDwithin` bodies reading their distance
themselves, three of geo and the two base-value ones of cbuffer, stay hand. Because this axis renders C, not
SQL, `--gaps` cannot see it (its `CREATE FUNCTION`-matching regex finds nothing in
C source) and under-reports its coverage — read the manifest itself, not the `--gaps`
number, for this one axis. `pose`'s native C spatial-rel wrapper is still hand
(memory `spatialrel-wrapper-surface-is-inherited-generate-it`); `npoint` needs no
native kernel — its ever/always relationships cast-delegate to the temporal geometry
point, `eIntersects`/`eDwithin` through C wrappers with index support
(`index_support`) and the others in pure SQL (§6, `320_tnpoint_spatialrels`).

`rgeo_t_rels` (**rgeo**, `trgeo_spatialrels.c`) is a further `temporal` entry beside
`rgeo_t_dwithin`: the temporal disjoint and intersects of the temporal rigid geometries, in
the three directions. A temporal rigid geometry therefore answers `tDisjoint`, `tIntersects`
and `tDwithin` natively, and only `tContains`, `tCovers` and `tTouches` convert it to
tgeometry (`172_trgeo_tempspatialrels`).

## 4. `Temporal<T>` chapter — section-by-section

| `<sect1>` | MEOS prefix | generated? | canonical generator / notes |
|---|---|---|---|
| Input and Output | `temporal_` | ✓ **GEN** | **two sub-families**, both full coverage (`--gaps`: `io_families` 20/20, `representation_families` 20/20): (a) **type I/O** `<type>_in`/`_out`/`_recv`/`_send` — `io_type.sql.tmpl` + `io_families`, **14 entries** (temporal, geo, tpoint, cbuffer, npoint, pose, posechain, rgeo, h3, quadbin, s2cell, pointcloud, pointcloud_patch, json). (b) **canonical representations** — `asText`/`asEWKT`/`asBinary`/`asEWKB`/`asHexWKB`/`asMFJSON` + the `From*` constructors — `representations.sql.tmpl` + `representation_families`, **24 entries**: the same 14 temporal families plus the ten base-value entries `npoint_base`, `nsegment_base`, `pose_base`, `posechain_base`, `cbuffer_base`, `raquet_base`, `raster_base`, `quadbin_base`, `s2cell_base`, `tpcbox_base`, whose representations belong to the base type rather than to its temporal type |
| Constructors | `temporal_` | ✓ **GEN** | `constructors.sql.tmpl` + `constructor_families`, **14 entries** all `reference: true` (temporal, cbuffer, geo, h3, json, npoint, pose, posechain, quadbin, rgeo, s2cell, tpcpatch, tpcpoint, tpoint). The pose entry also names `tpose(tgeompoint, tfloat)` in an `fns:` block, the one constructor of the axis a template does not shape. `interp:` is the default interpolation of a family's constructors and `span_interp:` whether its span forms take one: `linear` and true for tpoint, npoint, tpcpoint, pose, posechain and cbuffer; `linear` and false for rgeo; `step` and true for geo; `step` and false for h3, quadbin, s2cell, json and tpcpatch |
| Conversions | `temporal_` | ◐ PARTIAL | `conversions.sql.tmpl` + `conversion_families`, **9 entries** (temporal, cbuffer, h3, json, npoint, pose, quadbin, rgeo, s2cell) — `--gaps`: `conversion_families` 16/20, missing tposechain, tgeography, tpcpoint, tpcpatch. `geo`/`tpoint` have no dedicated entry: their conversion surface is already named as the RETURNS/argument type of other families' declarations (e.g. rgeo's `tgeometry(trgeometry)`) |
| Accessors | `temporal_` | ✓ **GEN** | `accessors.sql.tmpl` multi-base renderer from base `022_temporal.in.sql` — the value/time/generic set for ALL families (§4c); per-family value shape = manifest `types:` tokens. A few interleaved/positional accessors stay hand per family |
| Transformations | `temporal_` | ✓ **GEN** | `transformations.sql.tmpl` + `transformation_families`, **14 entries** all `reference: true` (same family set as Constructors) — the subtype casts `<T>Inst(<T>)`, `<T>Seq(<T>)` and `<T>SeqSet(<T>)` keeping the interpolation of the value and `<T>Seq(<T>, text)` and `<T>SeqSet(<T>, text)` stating it, every one STRICT (`_xform_cast_fns`, and the `fns:` of the temporal family, whose SeqSet takes an interpolation for tfloat alone; `seqset_notext` keeps the one-argument SeqSet alone), shiftTime/scaleTime, setInterp, tprecision, tsample, and the occurrences of a recurring value occurrence/occurrenceOrigins/occurrences, whose return types other than the temporal type sit in `_XFORM_RET`, and whose table function `occurrences` states `SUPPORT temporal_occurrences_supportfn` through `_XFORM_SUPPORT` and the `{SUPPORT}` slot of the template, the hand-declared geo, tpoint and npoint stating it alike (11 families list them after shiftScaleTime; geo, tpoint and npoint, whose shifts are hand-owned sections outside the manifest's anchors, declare them by hand beside their shiftScaleTime). ⛔ `tsample` and `tprecision` are NOT the same surface and the manifest is the record of which family carries which: **`tsample` 10** (temporal, cbuffer, h3, json, npoint, pose, posechain, quadbin, tpcpatch, tpcpoint) against **`tprecision` 7** (temporal, cbuffer, h3, pose, posechain, quadbin, rgeo). `tsample` SELECTS the value holding at a bin boundary, so it applies to every temporal type; `tprecision` SYNTHESIZES one value per bin as a time-weighted average, so it applies only where the value type carries such an average — `ensure_has_twavg_temptype()` in `meos/src/temporal/temporal_analytics.c` is the kernel's own list. A family in the first set and not the second is either a gap to close or an exception to argue; the per-type table sits under §4b |
| Modifications | `temporal_` | ✓ **GEN** | `modifications.sql.tmpl` + `modification_families`, **14 entries** all `reference: true` (same family set) — appendInstant, insert, update, merge |
| Restrictions | `temporal_` | ✓ **GEN** | `restrictions.sql.tmpl` + `restriction_families`, **14 entries** all `reference: true` (same family set) — atValue(s)/minusValue(s), atTime/minusTime, atSpan(set), atTbox |
| **Bounding Box Operators** | `temporal_`/`tnumber_` | ✓ **GEN** | `topops.sql.tmpl` (`&&`,`@>`,`<@`,`~=`,`-\|-`) + `posops.sql.tmpl` (`<<`,`>>`,`&<`,`&>`,`<<#`,`#>>`…), both via the `subtypes:` track (§3), + `boxops.c.tmpl` box types `tstzspan`,`tbox`, whose `tempsql` stanzas write the SQL of `tbool`, `tint`, `tbigint`, `tfloat` and `ttext` through `tempbox.sql.tmpl` |
| Comparisons → Traditional | (btree) | ✓ **GEN** | `comparisons.sql.tmpl` + `comparison_families` (13 temporal-type entries: temporal, geo, tpoint, cbuffer, h3, json, npoint, pointcloud, pointcloud_patch, pose, posechain, quadbin, rgeo) — `=`,`<>`,`<`,`>`,`<=`,`>=` + `cmp` + the `<type>_btree_ops` opclass; `--gaps`: `comparison_families` 20/20, full coverage. The hash tail of the same files (`hash`/`hashExtended` + the `<type>_hash_ops` opclass) is `hash_families` — the same 13 entries. ⛔ Each hash entry's LEADING `lit` is the bare `/****/` divider standing between the B-tree opclass and the hash block, because a region starts at the divider preceding its `begin` anchor: without that divider the hash region reaches back to the comparison banner and the entry has to carry the comparison section too; `--gaps`: `hash_families` 20/20, full coverage |
| Comparisons → **Ever/Always** | `temporal_` | ✓ **GEN** | `compops.sql.tmpl` + one shared `render_compops_body` engine, fed by two manifest tracks: `compops_families` (multi-pair families — temporal's 5 base types on one generic base/temporal C symbol per op, tgeo/tpoint's geometry+geography pair on one generic geo/tgeo C symbol per op) and the `subtypes:` `compops` behaviour (every one-pair family — cbuffer, jsonb, quadbin, h3index, s2cell, npoint, pose, trgeometry, pcpoint, pcpatch). `eEqual`/`aEqual`/`eNotEqual`/`aNotEqual` + `?=`/`%=`/`?<>`/`%<>` (all 3 arg directions); a pair whose temporal type the catalog's `torder_type` holds (temporal's int/bigint/float/text) additionally gets `eLessThan…aGreaterEqual` + `?<…%>=`. Each ever or always operator declares its `COMMUTATOR` (`_compops_ea_commutator`): `?=`, `?<>`, `%=`, `%<>`, `?&&` and `%&&` commute with themselves, an order comparison with its converse (`?<` with `?>`, `%<=` with `%>=`). A `compops_families` entry stating `overlaps: true` (temporal, tgeo, tpoint) additionally gets `eOverlaps`/`aOverlaps` + `?&&`/`%&&` in the 3 directions, with the box of its type in place of the base type, read by `_compops_box` from the partners of `manifest.d/boxtypes.yaml` as the index operator classes read it (`tstzspan` for tbool and ttext, `tbox` for the temporal numbers, `stbox` for the temporal geos; a subtype's box is read the same way, `tstzspan` for tjsonb); the temporal side of a C symbol with a box is `_compops_box_tside`, the narrower of the family's `tempsym` and the box's `tside` (`tnumber_tbox`, `temporal_tstzspan`, `tgeo_stbox`), and two temporal values keep the family's `tempsym`; no operator negates them and they have no temporal form. A `subtypes:` entry states them the same way, `overlaps: true` for the 3 directions (tpose, tcbuffer, tnpoint, tjsonb) or `overlaps: box` for the 2 directions with a box (trgeometry, tpcpoint, tpcpatch, tposechain, tquadbin, th3index, ts2cell), its box being the one the partners of the box axis name (`tpcbox` for tpcpoint and tpcpatch) or else `stbox` when its `boxmembers` carry the topological axis, as `render_family_tempopclass` reads them. A `subtypes:` entry stating `eqset: true` (th3index, tquadbin, ts2cell) additionally gets `eEqual`/`aEqual` + `?=`/`%=` against a set of its base values in the 2 directions with one temporal value, the set taking the place of the base type in the SQL and the C symbol (`Ever_eq_h3indexset_th3index`, `Always_eq_h3indexset_th3index`), read by `_base_set` from the `setfamilies:` table; each operator is its own commutator and states no NEGATOR. A `compops_families` `pairs:` entry names only its `temp` type — `base` is never hand-paired alongside it; `render_compops` derives it from `catalog_temptype_basetype()`, read from meos_catalog.c's own `MEOS_RELTYPE_CATALOG[...].temptype_basetype` field, the same table `temptype_basetype()` reads at runtime for these functions' MEOS entry point. This makes a mismatched pair (`temp: tfloat` naming `base: integer`, which would render `tGreaterThan(tfloat, integer)` while the C entry point still derives float8 from the temp type alone) unrepresentable — the generator raises if a pair still carries a `base:` key |
| Comparisons → Temporal | `temporal_` | ✓ **GEN** | same engine as Ever/Always above — renders `tEqual`/`tNotEqual`/`tLessThan`/`tGreaterThan`/`tLessEqual`/`tGreaterEqual` → `#=`/`#<>`/`#<`/`#>`/`#<=`/`#>=` in the same pass, not a separate template |
| Miscellaneous | `temporal_` | ✗ HAND | |

### 4a. `TNumber<T>` and the talpha types — the base/number reference surface

`TNumber<T>` (**tint / tbigint / tfloat**) and the talpha types **tbool / ttext**
are **not family folders** — their surface lives in `mobilitydb/sql/temporal/`,
the reference the generator templates derive from (the number-side analogue of
`geo/` for TSpatial). They are **not in the generator's `subtypes:` list**: their
files are governed by the `*_families` axes, as the table below states file by
file. The talpha type **tjsonb** has its own folder, `mobilitydb/sql/json/`, and
its `subtypes:` entry emits its comparisons file `458_tjsonb_compops`. TNumber ops
are documented inline in `temporal_types_p1/p2` (no separate number chapter).

| behaviour (file in `sql/temporal/`) | class | generated? | notes |
|---|---|---|---|
| `021_tbox` (TBox type: value × time) | TNumber | ◐ PARTIAL | the number bounding box; its **C dispatchers ARE generated** — `boxops.c.tmpl` box type `tbox` region in `temporal_boxops.c` — and its topological and position operators with a box, a number span or a timestamptz span are the `boxbox.sql.tmpl` region |
| `026_tnumber_mathfuncs` (`+ - * /`, abs, delta, trend, derivative) | TNumber | ✓ **GEN** | `mathfuncs.sql.tmpl` + `mathfunc_families`, **1 entry** (`tnumber`, `reference: true`) — the whole-file TNumber arithmetic surface |
| `036_tnumber_distance` (tDistance, nad) | TNumber | ✓ **GEN** | `distance_families`' `tnumber` entry writes the file's `GENERATED-DISTANCE` region: each `fnops` stanza declares the functions of one procedure over its rows, then the operator over the same rows |
| number Restrictions (atSpan/atSpanset/atTbox) | TNumber | ✓ **GEN** | inside `022_temporal.in.sql`, governed by `restriction_families`' `temporal` entry (§4 table) |
| number Aggregates (extent, tSum, tAvg, tMin/tMax) | TNumber | ✓ **GEN** | `040_temporal_aggfuncs`, governed by `aggregate_families`' `temporal` entry (§4b) |
| `028_tbool_boolops` (`&` `\|` `~`, tAnd/tOr/tNot) | TAlpha (tbool) | ✗ HAND | tbool-specific |
| `029_ttext_textfuncs` (`\|\|`, upper/lower) | TAlpha (ttext) | ✗ HAND | ttext-specific |

⚠️ **`tbigint` and `tjsonb` are full members** of `tnumber_type()` / `talpha_type()` but are **absent from the MEOS-API lattice** (§8) — a curation gap.

**The generic base `Temporal<T>` reference files** (`032_temporal_boxops`
(extraction: spans/tboxes, its split functions a `tiling_families` region), `033_temporal_topops` (topological: spanOverlaps/
spanContains/spanContained/spanSame/spanAdjacent and their tbox forms, the two
`tempsql` regions of box types `tstzspan` and `tbox`), `034_temporal_posops` (their
position regions), `040/042` aggfuncs,
`043/044` gist/spgist, `022/023` type/inout, `025_temporal_tile`, `038/046`
similarity/analytics) are likewise the hand reference; the generator re-emits their
*shape* onto the derived families (§6) and regenerates the **C boxops region** for
box type `tstzspan` inside `temporal_boxops.c`. `030_temporal_compops` is the one
exception in this group: it is fully generated (§3/§4, the `compops_families`
entry), not a hand reference — the derived families' one-pair compops files reach
the same engine independently via their own `subtypes:` entry, not by copying
`030`'s shape.

**Base value-domain types** (`Set` / `Span` / `SpanSet` / `TBox` / `STBox`) are the
finite-subset representations of the value/time domains that the restriction surface
(atValues=Set, atSpan=Span, atTbox=TBox…) consumes. Their operator files
(`001–015`, and `021_tbox` but for its box-by-box region) are hand today; memory
`generate-boxops-campaign-boxtype-axis` flags the repeated per-span-type
`005_span_ops`/`009_spanset_ops` as a future generation target. **§9 maps this
value-domain surface class-by-class** (membership, the Set-vs-Span asymmetry,
doc sections, file map, and the `setfamilies:` manifest axis).

### 4b. Aggregation / Indexing / Analytics chapters (also `Temporal<T>`-inherited)

Two more reference chapters carry inherited surface:

| chapter → `<sect1>` | prefix | generated? | notes |
|---|---|---|---|
| `temporal_types_aggregation.xml` → Aggregation | `temporal_`/`tnumber_` | ✓ **GEN** | `aggregates.sql.tmpl` + `aggregate_families`, **13 entries** all `reference: true`, `whole_file: true` (temporal, cbuffer, geo, json, npoint, pointcloud, pose, posechain, rgeo, tpoint, th3index, quadbin, ts2cell) — tCount/extent/tMin/tMax/tSum/tAvg/merge/appendInstant; `--gaps`: 20/20, full coverage. Every family declares an aggregate under its MobilityDB name alone, the cell index families included; DuckDB, Spark and Flink call the eleven whose name a function also holds `<name>Agg`, the `@altsqlfn` of their transition wrapper |
| `temporal_types_aggregation.xml` → statistics of the values | `temporal_`/`tspatial_`/`geo_` | ✓ **GEN** | the same **13 entries** of `aggregate_families` — the aggregates of the statistics and the functions reading them: `temporalStats` in every family, `tspatialStats` in every spatiotemporal one, `geoStats` in geo |
| → Indexing | (index) | ✓ **GEN** | GiST/SP-GiST via `gist/spgist.sql.tmpl` |
| → Statistics and Selectivity | (selectivity) | ✗ HAND | |
| `temporal_types_analytics.xml` → Simplification / Reduction / Similarity / Extended Kalman Filter / Splitting | `temporal_`/`tgeo_` | ✗ HAND | analytics; no template |
| `temporal_types_analytics.xml` → Multidimensional Tiling | `temporal_`/`tgeo_` | ✓ **GEN** | `tiling.sql.tmpl` + `tiling_families`, **30 entries**: 23 `reference: true` (geo, tpoint, cbuffer, json, json_boxops, npoint, tpcpoint, tpcpatch, tpc_boxops, pose, posechain, rgeo, tgeo_tile, trgeo_tile, tpoint_tile, tpose_tile, tpcpoint_tile, temporal, th3index, th3index_boxops, quadbin, quadbin_boxops, s2cell_boxops) and seven writing the `GENERATED-TILING` split region of a boxops file (temporal_splits, geo_splits, tpoint_splits, pose_splits, rgeo_splits, cbuffer_splits, npoint_splits). The entry names sit at four granularities — family (`geo`, `npoint`), per-FILE tile split (`tgeo_tile`, `tpose_tile`), per-FILE boxops split (`json_boxops`, `tpc_boxops`, `th3index_boxops`, `quadbin_boxops`) and per-FILE split functions (`geo_splits`). Every `splitN<Box>`/`splitEachN<Box>` of a boxops file, with its merge twins `mergeN<Box>`/`mergeEachN<Box>`, is a `splits` stanza: its types, its box kinds (`spans`, `tboxes`, `stboxes`, `tpcboxes`) and, per kind, the C prefix of a type with kernels of its own (`Trgeometry`, `Geo`) |

#### `tprecision` — which types carry a time-weighted average, and why the rest do not

`tprecision` reduces each time bin to ONE synthesized value, the time-weighted
average of the values the bin holds. So the surface follows the VALUE type's
algebra, not the temporal machinery: `ensure_has_twavg_temptype()`
(`meos/src/temporal/temporal_analytics.c`) is the list, and a type outside it has
nothing to answer with. Its siblings summarize by decomposing into parts that do
carry an average and recomposing — a circular buffer into its centre and radius, a
pose into its position and a circular mean of its angle.

| type | summary | status |
|---|---|---|
| tnumber, tgeompoint/tgeogpoint | average / centroid; the average of a temporal integer is a temporal float, one numeric `gen` chunk returning tfloat | carried |
| tcbuffer, tpose, trgeometry | per-parameter summary | carried |
| **tnpoint** | position averages on the route the bin shares | carried; a bin spanning two routes has no network point to answer with and raises, the rule the sequence constructor already states |
| **tposechain** | per-link pose average, the chain keeping its shape | carried; link count is an invariant of the whole value, so link *n* always has a counterpart |
| **th3index, tquadbin, ts2cell** | — | ⛔ **RULED EXCEPTION, not a gap.** A cell identifier is an area and an identity, not a position. The h3 and quadbin design notes state *"Int64 ordering is arbitrary with respect to grid geometry"*, so no arithmetic touches the value. ⛔ S2 reaches the SAME exception by a DIFFERENT route and the distinction is worth keeping: an S2 identifier IS spatially coherent — the descendants of a cell occupy one contiguous interval of the Hilbert curve — yet an average of cell identifiers still names no cell, so the exception holds on what the value MEANS rather than on its ordering. a centroid-of-centres would have to leave cell space and return, and the type constrains neither the resolution (one valid value holds cells of resolution 3 and 10) nor the pentagon and antimeridian cases the notes warn of. `tsample` answers the real need by returning a cell the value actually holds |
| **tgeometry, tgeography** | — | open: `centroid()` runs on both, so a bin reduces to a point, but no `twCentroid` aggregate exists over them and a point-valued result changes what the value depicts |
| **tjsonb** | — | a JSON document has no average |
| **tpcpoint, tpcpatch** | — | open: both carry `tsample` and `centroid(tpcpoint)` exists, so these are candidates of the same shape as `tnpoint` rather than settled exceptions |

### 4c. Canonical accessor set & order — the inherited value/time surface

Order is authoritative from `doc/temporal_types_p1.xml`
`<sect1 xml:id="ttype_accessors">` (one `<sect2>` per group representative; paired
value/time and start/end/N/plural members share the sect). The whole set is
**generated** by `templates/accessors.sql.tmpl` (multi-base renderer) from the base
reference file `mobilitydb/sql/temporal/022_temporal.in.sql`; each family in
`accessor_families` supplies only its per-base-type `types:` tokens.

| # | `<sect2>` (representative) | full group members | shape |
|---|---|---|---|
| 1 | memSize | memSize | generic |
| 2 | tempSubtype | tempSubtype | generic |
| 3 | tempBasetype | tempBasetype | generic |
| 4 | interp | interp | generic |
| 5 | getValue | getValue, getTimestamp | **value** |
| 6 | getValues | getValues, getTime | **value** (getValues → base *set*) |
| 7 | timeSpan | timeSpan | generic (tstzspan) |
| 8 | startValue | startValue, endValue, valueN | **value** |
| 9 | valueAtTimestamp | valueAtTimestamp | **value** |
| 10 | duration | duration | generic (interval) |
| 11 | lowerInc | lowerInc, upperInc | generic |
| 12 | numInstants | numInstants | generic |
| 13 | startInstant | startInstant, endInstant, instantN, instants | generic (returns same `T`) |
| 14 | numTimestamps | numTimestamps | generic |
| 15 | startTimestamp | startTimestamp, endTimestamp, timestampN, timestamps | generic |
| 16 | numSequences | numSequences | generic |
| 17 | startSequence | startSequence, endSequence, sequenceN, sequences | generic (returns same `T`) |
| 18 | segments | segments | generic (returns same `T`) |

**Per-family value shape** is entirely captured by the manifest `types:` tokens
(`accessor_families`, one row per base type) — this is the single place that says how
each family fills the **value** rows:

| token | meaning | example |
|---|---|---|
| `base` | scalar base value (getValue/startValue/endValue/valueN/valueAtTimestamp) | tcbuffer→`cbuffer`, tint→`integer` |
| `baseset` | the `getValues` return — a **set** for most, a **spanset for numbers**, an **array** for tbool | tcbuffer→`cbufferset`, tfloat→`floatspanset`, tbool→`boolean[]` |
| `gvsym` | getValues C symbol when it differs from `Temporal_valueset` (numbers → value spanset, tbool → value array) | `Tnumber_valuespans`, `Tbool_values` |
| `valueset` | the **discrete** `valueSet` return — emitted **only** when `numeric`/`orderable` | tint→`intset` |
| `numeric` / `orderable` | the two **presence classes**, gating the TNumber/orderable-only extras: `valueSet`, `minValue`, `maxValue`, `avgValue`, `minInstant`, `maxInstant`, and the min/max restrictions `atMin`, `atMax`, `minusMin`, `minusMax`. They are not manifest flags — `PRESENCE_CLASSES` maps each to a catalog class and `load_manifest()` reads the membership out of the `classes:` block, so a type joining `torder_type` in `meos_catalog.c` reaches every gated surface at once | `numeric` = `tnumber_type` (tint/tbigint/tfloat); `orderable` = `torder_type` (those + ttext) |
| `valret` / `valsym` | **value-materializing override**: value accessors return this type via that symbol family instead of the base | trgeometry→`geometry` / `Trgeometry` |

⭐ Canonical (user-corrected twice — do NOT re-derive from code frequency):
`getValues` returns the value **SET** for every type, the value **SPANSET** only for
`TNumber` (`gvsym: Tnumber_valuespans`), and for `tbool`, whose values have no set type,
the value **ARRAY** (`gvsym: Tbool_values`); `valueSet` exists **only at `TNumber`/orderable**
to name the plain set vs the spanset. `trgeometry` is the sole family whose value
accessors are overridden (`valret: geometry`, `valsym: Trgeometry`) — it stores a pose
+ appended reference geometry, so getValue/getValues expose the raw pose while
startValue/endValue/valueN/valueAtTimestamp re-apply the pose to materialize a geometry.

Restrictions (`ttype_restrictions`) reuse the same value marshalling: `atValue`/
`minusValue` (scalar `base`) + `atValues`/`minusValues` (`baseset`).

### 4d. Per-family specific (non-inherited) surface

Beyond the generated inherited set, each family adds its OWN functions — hand,
value-shaped, **not** emitted by any inherited template (they live in the family's
`spatialfuncs`/type file). This is the complete per-family delta (live at the `.in.sql`
numbers in §6):

| family | specific functions | notes |
|---|---|---|
| **tcbuffer** (202) | `point`, `radius` | the two components of a circular buffer (center `tgeompoint` + `tfloat`) |
| **tnpoint** (302) | `route`, `routes`, `getPosition`, `positions`, `nsegment` | network-position components (route id + fractional position) |
| **tpose** (102) | `point`, `rotation`, `yaw`, `pitch`, `roll`, `speed`, `angularSpeed` | rigid-pose components (2D: rotation/yaw; 3D quaternion: pitch/roll) |
| **trgeometry** (150) | `point`, `rotation` | its value accessors are NOT specific here — they are the generated `valret`/`valsym` override (§4c) |
| **tpcpoint** (420) | `getX`, `getY`, `getZ` | point-coordinate accessors; the temporal **value** surface (`startValue`… → `Pcpoint`) is value-opaque, generated verbatim (base `pcpoint`/`pcpointset`) |
| **tpcpatch** (430) | (patch geometry accessors) | value-opaque container like tpcpoint (base `pcpatch`/`pcpatchset`) |
| **tgeo** (geo/point) | SRID, trajectory, traversedArea, convexHull, … | the hand reference layout — see §5 |

**Value-opaque ⇒ nothing extra to override**: `tjsonb`, `tpcpoint`, `tpcpatch`,
`tcbuffer`, `tnpoint`, `tpose` all fill the **value** rows with a plain `base`/`baseset`
(the base value is opaque to the accessor), so their inherited value surface is fully
generated; only `trgeometry` overrides it. The families' *specific* functions above are
a separate, small hand surface (components/coordinates), orthogonal to the inherited set.

### 4e. Input/Output generation scope

The Input/Output `<sect1>` is **two token-shaped sub-families**, both fully governed
(`--gaps`: `io_families` 20/20, `representation_families` 20/20); both mirror the
`accessor_families` model (per-type `types:` rows, region-marked blocks in a
reference file, `--validate` byte-for-byte).

**A — Type I/O** (in the type file: `022_temporal`, `102_tpose`, `202_tcbuffer`, …).
Canonical PG functions **every** temporal type must have, plus `CREATE TYPE`:

| function | signature | backing symbol | shape |
|---|---|---|---|
| `<temp>_in` | `(cstring, oid, integer) → <temp>` | `Temporal_in` / **`T<fam>_in`** (spatial ones apply typmod/SRID checks) | per-type name |
| `temporal_out` | `(<temp>) → cstring` | `Temporal_out` / **`Trgeometry_out`** | overloaded name |
| `<temp>_recv` | `(internal, oid, integer) → <temp>` | `Temporal_recv` / **`Trgeometry_recv`** | per-type name |
| `temporal_send` | `(<temp>) → bytea` | `Temporal_send` / **`Trgeometry_send`** | overloaded name |
| `temporal_typmod_in`/`_out`, `temporal_analyze` | shared | generic | **emit once** |
| `CREATE TYPE <temp>` | fixed skeleton | — | per-type |

Pure `{TEMP}`-token, **zero base-value marshalling** → the most mechanical section. Token
model needs per-type symbol overrides: `in_sym` (default `Temporal_in`, override
`T<fam>_in`), `out_sym`/`recv_sym`/`send_sym` (default `Temporal_*`, override
`Trgeometry_*`). See [[temporal-io-symbol-reuse-matrix]] for the full family matrix.

**Two structural shapes** (base ≠ spatial — the type-I/O is NOT uniformly reused):

| aspect | base (`022`, tbool…ttext) | spatial (`202`+, tcbuffer/tnpoint/tpose/tgeo…) |
|---|---|---|
| shell type | none | `CREATE TYPE <t>;` forward decl **first** |
| `typmod_in` | shared `temporal_typmod_in` | **own `<t>_typmod_in`** (`T<fam>_typmod_in`, encodes SRID/Z) |
| `typmod_out` / `analyze` | own `temporal_typmod_out` / `temporal_analyze` (defined here) | shared `tspatial_typmod_out` / `tspatial_analyze` |
| `CREATE TYPE` field order | input/output/**send/receive** | input/output/**receive/send** |

Both shapes are generated: the base shape from `io_families`' `temporal` entry
(`types:` rows substituted straight into `templates/io_type.sql.tmpl`); every
spatial family's entry instead carries its own `blocks:` sequence (the shared
`lit`/`group`/`sig`-`ret`-`sym`/`stmt`/`only`/`over` block-DSL that `comparison_families`,
`topop_families` and others also use) reproducing the shell type + `T<fam>_typmod_in`
+ `tspatial_typmod_out`/`_analyze` + swapped send/receive verbatim — there is no
separate `io_repr.sql.tmpl`; the generic block renderer covers both shapes.

- **Reuse is uniform except two families**: `_out`/`_send`/`_recv` are base-value-agnostic
  → generic for all **except trgeometry** (owns all four `Trgeometry_*` because the
  reference geometry sits at the **beginning** of the text form and the **end** of the
  binary form — `trgeo_parser.c` / `trgeo_inst.c`). `_in` specializes per spatial
  family (`T<fam>_in`).
- ⚠️ **Open question**: `tpcpoint`/`tpcpatch` reuse the **generic** `Temporal_in` while
  sibling spatial families carry `T<fam>_in`. Whether pointcloud needs the SRID/typmod
  checks its siblings apply is unresolved ([[close-gaps-in-meos-c-not-sql-composition]]).

**B — Canonical representations** (in `_inout` files: `023_temporal_inout`,
`053_tgeo_inout`, or inline in family type files). Two shapes gated by a `spatial` flag:

| representation | base (TAlpha/TNumber) | + TSpatial<T> | backing symbol |
|---|---|---|---|
| text | `asText` / `FromText` | `asEWKT` (`SRID=n;` prefix) / `FromEWKT` | `Temporal_as_text` / `Temporal_from_text` · array `Temporalarr_as_text` |
| binary (WKB) | `asBinary` / `FromBinary` | `asEWKB` (embeds SRID) / `FromEWKB` | `Temporal_as_wkb` / `Temporal_from_wkb` |
| hex | `asHexWKB` / `FromHexWKB` | `asHexEWKB` (embeds SRID) / `FromHexEWKB` | `Temporal_as_hexwkb` / `Temporal_from_hexwkb` |
| MF-JSON | `asMFJSON` / `FromMFJSON` | — | `Temporal_as_mfjson` / `Temporal_from_mfjson` |

EWKT/EWKB are **TSpatial<T>-level**, the `E` = carries the SRID, and every
TSpatial<T> family inherits them, those whose SRID is derived rather than set
(`tnpoint` from the `ways` network, `tpcpoint`/`tpcpatch` from the schema of their
`pcid`) included: a family whose temporal types are in the `tspatial` class and that
carries a plain form carries its `E` twin, which `generate.py --validate` enforces
(`repr_missing_e_twins`). A box writes and reads its binary forms as every spatial type
does: `tpcbox_base` carries `asEWKB`, `asHexEWKB`, `FromEWKB` and `FromHexEWKB` beside
the plain WKB that omits the SRID, and no EWKT, its text writing the SRID. Conventions
to reproduce verbatim:
`maxdecimaldigits integer DEFAULT 15` on float/coordinate-bearing types only;
`endian text DEFAULT ''` on `asBinary`/`asHexWKB`; the value argument unnamed on
every representation function, `asMFJSON(<temp>, options integer DEFAULT 0, …)`
included.

Governed by `templates/representations.sql.tmpl` + `representation_families`,
**24 entries** all `reference: true` — the 14 families of `io_families` above
(temporal, cbuffer, geo, h3, json, npoint, pointcloud, pointcloud_patch, pose,
posechain, quadbin, rgeo, s2cell, tpoint) plus the ten base-value entries
`cbuffer_base`, `npoint_base`, `nsegment_base`, `pose_base`, `posechain_base`,
`quadbin_base`, `raquet_base`, `raster_base`, `s2cell_base`, `tpcbox_base`.

⛔ An ENTRY COUNT is a hand-written total that no `--gaps` figure covers, so it is a
different class from the `N/M` coverage ratios beside it: a family joining an axis moves
the count while every ratio stays at full coverage, and a pass reconciling the ratios
against the live report leaves the count untouched. Read a count off the manifest — the
length of the axis list in `manifest.d/` — whenever a family is registered.

### 4f. Type-I/O canonicalization — `Temporal<>` vs `TSpatial<>` irregularities

Canonical references (both regular): base = `022` (tbool…ttext); spatial = `052_tgeo`
(tgeometry/tgeography/tgeompoint/tgeogpoint) — shell `CREATE TYPE <t>;`, `<t>_in`/
`temporal_out`/`<t>_recv`/`temporal_send`, `<t>_typmod_in`, shared `tspatial_typmod_out`
+ `tspatial_analyze`, `send/receive` order. Every *derived* spatial family's `io_families`
entry reproduces its own irregularities verbatim via the shared block-DSL (§4e) rather
than converging on one clean variant — the table below is the map of which
irregularities are genuine (kept) vs. resolved.

| id | irregularity | families | canonical form | class |
|---|---|---|---|---|
| I1 | `CREATE TYPE` field order `receive/send` | cbuffer, npoint, pose, rgeo, tpcpoint, tpcpatch | `send/receive` (base + tgeo) | non-API reorder — **resolved** |
| I2 | redundant `<t>_out`/`<t>_send` SQL renames (symbol = generic `Temporal_out`/`Temporal_send`) | pose, tpcpoint, tpcpatch | `temporal_out`/`temporal_send` (drop the rename) | **resolved** |
| I3 | `temporal_typmod_in`/`_out` **+** `tspatial_analyze` | npoint | **keep** — legitimate hybrid, not an irregularity | no change |
| I4 | `trgeo_typmod_in` SQL name vs `Trgeometry_typmod_in` symbol | rgeo | `trgeometry_typmod_in` (optional naming nit) | API — sign-off |
| I5 | `CREATE TYPE` registers **no `analyze`** though `tpcbox`/`tpc_boxops` give it a spatial bbox | tpcpoint, tpcpatch | add an `analyze` typanalyze for bbox stats | statistics gap — sign-off |

rgeo's `Trgeometry_out`/`_recv`/`_send` are genuine distinct functions (reference geometry
at the start of the text / end of the binary form) — kept, not an irregularity. npoint's
hybrid (I3) is likewise kept: its SRID comes from the `ways` table (`npoint_srid()` →
`get_srid_ways()`, not per-value), so there is no column-SRID typmod, yet the value still
carries a spatial stbox bbox — `temporal_typmod_in/out` + `tspatial_analyze` is correct.
Status: I1 + I2 resolved (`send/receive` order + `temporal_out`/`temporal_send` overloads,
`--validate` green); I3 needs no change; I4 is only an optional naming nit
(`trgeo_typmod_in`→`trgeometry_typmod_in`) — the `recv` arity is NOT an irregularity:
`recv(internal)` and `recv(internal, oid, integer)` are BOTH canonical PG (PG source
`findTypeReceiveFunction`; PG always passes 3 args via `ReceiveFunctionCall`), see
[[pg-receive-function-arity-both-valid]]. I5 (add the missing `analyze` typanalyze;
`tpc_typmod_in/out` are legitimate `pcid` typmod, kept) is a schema gap held for sign-off.
Pattern: per-family typmod semantics (npoint ways-SRID, pointcloud `pcid`) are legitimate —
`typmod_in`/`typmod_out`/`analyze` are independent per-family tokens, never forced uniform.

## 5. `TSpatial<T>` / `TGeo<T>` chapter — section-by-section

| `<sect1>` | MEOS prefix | generated? | canonical generator / notes |
|---|---|---|---|
| Input and Output | `tspatial_` | ✓ **GEN** | asText/asEWKT/asMFJSON + FromXxx constructors — the same `io_families`/`representation_families` axes as §4 (a family's type file carries both its Temporal<T>- and TSpatial<T>-level I/O in one region) |
| Conversions | `tspatial_`/`tgeo_` | ◐ PARTIAL | cross-class casts (e.g. `tgeompoint(tcbuffer)`, `tpose(trgeometry)`) are named inside the same `conversion_families` entries as §4, not a separate axis |
| Accessors | `tspatial_`/`tgeo_`/`tpoint_` | ✗ HAND | SRID, trajectory, traversedArea, convexHull … (in the family's `spatialfuncs` file — no template) |
| Transformations | `tspatial_`/`tgeo_` | ✗ HAND | setSRID, transform (in the family's `spatialfuncs` file — no template); the rigid motions `translate`, `rotate`, `rotateX`, `rotateY`, `rotateZ` over `tcbuffer`, `tpose`, `tposechain` and `trgeometry` (`tcbuffer` without `rotateX`/`rotateY`, a circular buffer being planar), beside `transform` in the same file, and with the rest of the affine family (`affine`, `scale`, `transscale`) over `tgeometry` and `tgeompoint` in `076_tgeo_analytics`/`076_tpoint_analytics`: a translation or a rotation keeps each value what its type states, a scale, a shear or an affine map does not |
| Restrictions | `tspatial_`/`tgeo_` | ✗ HAND | atGeometry/atStbox/minus… (in the family's `spatialfuncs` file — no template) |
| Spatial Reference System | `tspatial_` (`spatialfuncs`) | ✗ HAND | reserved position, no template |
| **Bounding Box Operations** | `tspatial_` | ✓ **GEN** | `topops`+`posops`+`boxops.c.tmpl` box type `stbox`, via the `subtypes:` track (§3) |
| Distance Operations | `tspatial_`/`tgeo_` (`distance`) | ◐ PARTIAL | tDistance/nad/nai/shortestLine — `distance.sql.tmpl` via the `subtypes:` track (§3) writes the files of `tpose` and `tposechain`, the `distance_families` axis (§7) `064_tgeo_distance`, `064_tpoint_distance`, `164_trgeo_distance`, `210_tcbuffer_distance`, `312_tnpoint_distance`, `438_tpc_distance` and `447_tpcpoint_distance`; every other family's is hand-written |
| Spatial Rel. → **Ever/Always** | `tspatial_`/`tgeo_` | ✓ **GEN** (SQL) | the SQL wrapper file is `subtypes:`-track-generated for the cast-delegated families (th3index, tquadbin, ts2cell, tnpoint, tpose, tposechain — `spatialrels.sql.tmpl`) and `spatialrel_families`-generated for the native families tgeo, tpoint, cbuffer and rgeo (`impl: native`, `spatialrels_native.sql.tmpl`) — `--gaps`: `spatialrel_families` 14/14; the underlying C ever/always kernel is separately generated for geo, cbuffer and rgeo via `spatialrel_families` (§3). Not generated: the C wrappers outside the `GENERATED-SPATIALRELS` regions, the array pairs (`*_tgeoarr_tgeoarr`) of geo |
| Spatial Rel. → Spatiotemporal | `tspatial_` (`tempspatialrels`) | ✓ **GEN** | `tempspatialrels.sql.tmpl`/`tempspatialrels_native.sql.tmpl` + `tempspatialrel_families` (§3) — `--gaps`: `tempspatialrel_families` 14/14, full `tspatial`-class coverage. Native impl (own C kernel): cbuffer, tgeo, tpoint, their C wrappers generated for geo, cbuffer and rgeo via the `temporal` entries of `spatialrel_families` (§3) but five `tDwithin` bodies. Cast impl: a family whose values are positions converts to the temporal geometry point its geometry names (tpose, tposechain, tnpoint, tpcpoint), while an area-valued family converts its boundary to tgeometry (tquadbin, trgeometry, tpcpatch) and a geodetic cell family to the tgeography of its boundary, relating two cells by `tDisjoint`/`tIntersects` (th3index, ts2cell) |

Index infra (`gist`/`spgist`) is generated but is not a doc `<sect1>`.

### 5a. `TCellIndex<T>` (DGGS cell-index) — the descriptor-factored intermediate

`TCellIndex<T>` (prefix `tcellindex_`, `meos/src/temporal/tcellindex.c`) sits between
`TSpatial<T>` and the discrete cell types. It is a **first-party abstraction**: each
DGGS supplies **one `DggsCellOps` descriptor** (a table of Datum-convention static-cell
kernels + catalog identity), and the generic `tcellindex_*` entry points lift that
kernel via `tfunc_temporal`. Adding a DGGS (e.g. Google S2) = a descriptor + kernel,
**no new temporal scaffolding, SQL, or binding code** (`tcellindex.h`).

The generic inherited TCellIndex API (declared in the umbrella header
`meos/include/meos_cellindex.h`, implemented in `tcellindex.c`):
`tcellindex_get_resolution` · `is_valid_cell` · `cell_to_parent` · `cell_to_point` ·
`cell_to_boundary` · `cell_area`.

| aspect | state |
|---|---|
| C implementation | **unified once** via `DggsCellOps` — the `TCellIndex` C surface is effectively "generated" (single generic body, per-DGGS descriptor) |
| catalog predicate `tcellindex_type()` | **all three cell families** (`#if H3 → T_TH3INDEX`, `#if QUADBIN → T_TQUADBIN`, `#if S2CELL → T_TS2CELL`, `tcellindex.c`) |
| descriptor registered | `h3_cellops` (`meos/src/h3/th3index_ops.c`), `quadbin_cellops` (`meos/src/quadbin/tquadbin_ops.c`) and `s2_cellops` (`meos/src/s2cell/ts2cell_ops.c`), all dispatched from `dggs_cellops()` |
| SQL wrappers (getResolution/isValidCell/cellToParent/cellToPoint/cellToBoundary/cellArea) | **per-family HAND** in the `spatialfuncs` slot: h3 `255_th3index_spatialfuncs`, quadbin `355_tquadbin_spatialfuncs`, s2cell `605_ts2cell_spatialfuncs`; names are the bare DggsCellOps slot names overloaded by argument type — a second, independent surface from the generic `tcellindex_*` descriptor path above, not sourced from it |
| cell→boundary hook | the key inherited hook: `spatialrels.sql.tmpl` cast-delegates via the bare DggsCellOps slot name, `cellToBoundary($n)::tgeometry` for quadbin and `cellToBoundary($n)`, a `tgeography`, for h3 and s2cell — this IS generated (§6, h3 262 / quadbin 362 / s2cell 612) |

⇒ **Remaining opportunity**: all three DGGS families are wired onto `DggsCellOps`
and `tcellindex_type()`, so the C implementation is unified and the two paths (typed
per-family functions, generic descriptor lift) agree slot-for-slot; the per-family
SQL cell wrappers (`255_th3index_spatialfuncs`, `355_tquadbin_spatialfuncs`,
`605_ts2cell_spatialfuncs`) could now be generated from a single `tcellindex`
template instead of hand-written three times, since the underlying descriptor
surface is identical across the three.

⭐ **THE THREE ARE AT PARITY IN THE SHIPPED SQL AND IN THE MANIFESTS.**
`mobilitydb/sql/s2cell/` holds 600–623, the same fourteen slot files `quadbin` holds
at 350–373, and `generate.py --check` emits the same seven per family — s2cell 604,
608, 609, 612, 614, 622, 623 against quadbin 354, 358, 359, 362, 364, 372, 373. Every
axis that names `tquadbin` names `ts2cell`, and every axis that names `quadbinset`
names `s2cellset`: `accessor`, `comparison`, `constructor`, `conversion`, `hash`, `io`,
`modification`, `representation`, `restriction`, `transformation`, `setop` and `span`,
beside the four S2 already held (`aggregate` 20/20 `611_ts2cell_aggfuncs`, `compops`
20/20, `tempspatialrel` 14/14 `614_ts2cell_tempspatialrels`, `tiling` 20/20
`607_ts2cell_boxops`). `--validate` re-renders all 346 regions byte-for-byte and
`603_ts2cell.in.sql` / `601_s2cellset.in.sql` leave `coverage_exceptions.txt`.

⛔ **TWO OF THE EIGHTEEN ENTRIES ARE NOT A RENAME OF QUADBIN'S, AND `--validate` IS WHAT
SAYS SO.** A mechanical `quadbin`→`s2cell` copy renders text the S2 file does not carry:
its Conversions banner reads *geodetic* where quadbin reads *planar* — an S2 cell is a
region of the sphere and its bbox is a geodetic `stbox` — and its Constructors region
carries a six-line note on the `lowerInc`/`upperInc` spelling that neither `th3index`
nor `tquadbin` states (measured: 1 occurrence in the S2 file, 0 in each sibling). That
note is the `seq` op's `pre:`, the `{op, pre}` form `_ctor_op` already accepts, never a
`lit:` block — a `lit:` cannot cancel the leading newline the next `ops:` group emits.

⛔ `distance_families` 11/16 is missing `s2cellset` AND `h3indexset`, `quadbinset`,
`pcpointset`, `pcpatchset` — a set-type-wide gap, NOT an S2 one; reading
it as one over-counts the cell work.
⛔ `tiling_families` names `th3index` and `quadbin` on their temporal-type file
(253/353) beside their `_boxops` entry, and names S2 through `s2cell_boxops` alone.
The shipped surface does not diverge — all three temporal-type files carry 97
`CREATE FUNCTION` — so this is a governance gap, not a missing function.

## 6. Per-family gap — every inherited `.in.sql` file, generated vs hand

Each cell = the live file number (`mobilitydb/sql/<fam>/`). **Bold** = the
file is emitted by the generator today (in that subtype's `manifest.d/` `files:`);
plain = the file exists but is still hand-maintained.

| family | compops | spatialfuncs | topops | posops | distance | aggfuncs | spatialrels | tempsp.rels | idx / gist·spgist | boxops |
|---|---|---|---|---|---|---|---|---|---|---|
| cbuffer (200) | **204** | 205 | **208** | **209** | 210 | **211** | 212 | **214** | **222**·**223** | 207 |
| npoint (300) | **304** | 306 | **308** | **309** | 312 | **314** | **320** | **322** | **322**·**323** | 307 |
| pose (100) | **104** | 105 | **108** | **109** | **110** | **111** | **112** | **114** | **122**·**123** | 107 |
| posechain (550) | **554** | 555 | **558** | **559** | **560** | **561** | **562** | **564** | **572**·**573** | — |
| rgeo (150) | **154** | 156 | **161** | **162** | 164 | **168** | 170 | **172** | **173**·**174** | 160 |
| h3 (250) | **254** | 255 | **258** | **259** | — | **261** | **262** | **264** | **272**·**273** | **257** |
| quadbin (350) | **354** | 355 | **358** | **359** | — | **361** | **362** | **364** | **372**·**373** | **357** |
| s2cell (600) | **604** | 605 | **608** | **609** | — | **611** | **612** | **614** | **622**·**623** | **607** |

Reading the table:
- **`compops`/`topops`/`posops`/`idx` are generated for every derived family** via the `subtypes:` `files:` track (§3): cbuffer and
  rgeo (`[compops, topops, posops, gist, spgist]`), npoint (`[compops, posops, topops,
  spatialrels, gist, spgist]`), pose (`[compops, topops, posops,
  distance, gist, spgist]`), posechain (`[compops, topops, posops, distance, spatialrels, gist, spgist]`) and h3,
  quadbin, s2cell (`[compops, posops, topops, spatialrels, gist, spgist]` — the three
  cell families declare one and the same list).
- **`aggfuncs` is generated for cbuffer, npoint, pose, posechain, rgeo, h3, quadbin,
  s2cell** via the whole-file `aggregate_families` axis (§4b), not the `subtypes:`
  track (`--gaps`: `aggregate_families` 20/20, full coverage).
- **`tempsp.rels` is generated for cbuffer, npoint, pose, posechain, pointcloud
  (both types), rgeo, h3, quadbin, s2cell** via `tempspatialrel_families` (§3/§5) —
  native for cbuffer, cast-delegated for the other nine (`--gaps`:
  `tempspatialrel_families` 14/14, full coverage).
  ⭐ The cast target follows the value's geometry: an AREA-valued family reaches
  `tgeometry`, a POINT-valued one reaches `tgeompoint`. It is load-bearing rather
  than cosmetic — a `tgeompoint` carries linear interpolation and a `tgeometry`
  cannot, two consecutive geometries sharing neither type nor vertex
  correspondence — so reaching past a point's own target would refuse every linear
  value of the family.
  ⭐ A family declares the matrix of ITS target rather than a fixed six by three:
  `tpose`, `tposechain` and `tnpoint` declare the 13 cells the `tpoint` entry
  declares, since a moving point neither contains nor covers a geometry and two
  moving points do not touch. `tpcpoint` declares that same matrix, and so does
  `tpcpatch`: its target is `tgeometry`, but a patch is a set of points, so it
  neither contains nor covers a geometry and two patches do not touch
  (`point_target`).
  ⛔ A delegating family declares the matrix ITS TARGET declares, and a dimension a
  schema may or may not state is not a property of the type: a point cloud schema
  resolves X/Y/Z/M by NAME (`pc_schema_check_xyzm`), so one declaring X and Y alone
  answers the planar `tContains`/`tCovers`/`tTouches` while one carrying Z meets the
  engine's `The tgeompoint cannot have Z dimension`, exactly as a 3-D `tgeompoint`
  does.
- **`spatialrels` SQL** (the ever/always wrapper *file*) is generated for the
  **cast-delegated families** (h3 262, quadbin 362, s2cell 612, npoint 320,
  pose 112, posechain 562, tpcpoint 443, tpcpatch 449) via the `subtypes:` `spatialrels`
  behaviour — a cell-boundary→`tgeometry` cast for the three cell families, a
  `tnpoint::tgeompoint` / `tpose::tgeompoint` / `tposechain::tpose::tgeompoint` /
  `tpcpoint::tgeompoint` cast for the four point families, a
  `tpcpatch::tgeometry` cast for the patch. ⛔ `native_ever_intersects` is the
  additive flag a family sets when a MEOS kernel of its own answers
  `eIntersects(<temp>, geometry)`: that one cell is emitted over the C wrapper
  `Eintersects_<temp>_geo` in place of the cast. `tpcpatch` walks the points of
  each instant and short-circuits; `tpcpoint` converts the value to its temporal
  geometry point and answers as that type does, over every subtype. cbuffer 212
  and rgeo 170 stay hand — even though their underlying **C** ever/always kernel
  dispatch is generated (next bullet).
  ⛔ A family whose VALUES are positions carries `point_target: true`, the additive
  flag (`DEFAULT_FALSE_FLAGS`) whose `-- @IFNOT point_target` guards leave it the
  matrix its temporal geometry point target declares: `eContains`/`aContains` and
  `eCovers`/`aCovers` take the geometry first only, and `eTouches`/`aTouches` have
  no direction between two values of the family. A cell-index family, whose value
  is a boundary polygon, omits the flag and keeps all three directions.
- **`spatialfuncs`** is generated for no family — no template exists; hand
  everywhere. **`distance`** is generated for pose and posechain by
  `distance.sql.tmpl`, and for rgeo, cbuffer and npoint by the `distance_families` axis.
- **`boxops`** (the box-cast `.in.sql` file holding `spans`/`splitNSpans`/
  `splitEachNSpans`, not the C dispatcher) is generated via the `tiling_families`
  axis (reference-block entries, no dedicated template) for **h3 (257)**,
  **quadbin (357)** and **s2cell (607)** in this table — plus, outside the
  `subtypes:`-track family set
  above, for json/tjsonb (`459`) and pointcloud (`435`, one file covering both
  tpcpoint and tpcpatch). The split functions of cbuffer (207), npoint (307),
  pose (107), rgeo (160), geo (060) and the temporal base (032) are the
  `GENERATED-TILING` regions of their `*_splits` entries; the other functions of
  those files stay hand. The `splitNStboxes`/`splitEachNStboxes` of tpose (108),
  tposechain (558) and tcbuffer (208) are those of `topops.sql.tmpl`.
- **The point cloud index classes** live in the two files of the family:
  `439_tpc_gist` and `440_tpc_spgist` hold the classes of `tpcbox` beside those
  of `tpcpoint` and `tpcpatch`, as `073`/`074` hold the classes of `stbox`
  beside the temporal spatial ones, and `438_tpc_distance` precedes them so a
  class names the ordering operator it registers. The two class files stay hand;
  `438_tpc_distance` is generated by the `distance_families` axis.
  Their `tpcbox` classes are the `GENERATED-BOXOPCLASS` regions of that box type,
  as those of `stbox` in `073`/`074` and of `tbox` in `043`/`044`; the classes of
  the temporal types in the six files stay hand.
- The C ever/always spatial-rel **kernel** (`spatialrel_families` axis, §3) is
  generated in the **geo**, **cbuffer** and **rgeo** files (`tgeo_spatialrels.c`,
  `tcbuffer_spatialrels.c`, `trgeo_spatialrels.c`: contains/covers/disjoint/
  intersects/touches/dwithin), and so is the C temporal one (`tspatial_tempspatialrels.c`,
  `tcbuffer_tempspatialrels.c`, the tDwithin of `trgeo_spatialrels.c`) but five
  tDwithin bodies; pose's native C spatial-rel wrapper is still hand (memory
  `spatialrel-wrapper-surface-is-inherited-generate-it`) — npoint needs no native
  kernel, its ever/always relationships cast-delegate to the temporal geometry
  point, `eIntersects`/`eDwithin` through C wrappers with index support and the
  others in pure SQL (320, previous bullet).
- The **geo/tpoint/tgeo** family SQL surfaces are not in the `subtypes:` list at all
  (geo is the hand-written reference layout the generator derives from) — **except
  `compops`**: `temporal`/`tgeo`/`tpoint` each carry an explicit multi-pair
  `compops_families` entry feeding the same engine as the `subtypes:` track, so
  `030_temporal_compops`/`054_tgeo_compops`/`054_tpoint_compops` are fully
  generated, whole-file, like every `subtypes:` compops file.

## 7. The gap (what remains ungoverned)

**A. Behaviours with a template, still not wired for every family.** Every count
below is what `generate.py --gaps` prints today — read it from the tool rather
than from this paragraph, which is a transcription and can only be as fresh as
its last edit:
- `spatialrel_families` (the C ever/always kernel), **6/14**: only `geo`, `cbuffer`
  and `rgeo` carry one, so every other member of `tspatial_type` reads missing.
  `tnpoint` needs none by design — its ever/always relationships cast-delegate to
  the temporal geometry point at the SQL level instead (§3, §6, the `subtypes:`
  `spatialrels` bullet below) — and the pointcloud temptypes, members of this class since
  `tspatial_type` widened to 14, carry no native kernel either.
- `conversion_families`, **16/20**: `tposechain`, `tgeography`, `tpcpoint`, `tpcpatch`.
  ⛔ `tposechain`'s absence here is NOT a template gap and must not be closed by
  cloning `pose`: the two conversions differ in KIND, `tpose` answering a point
  (`tgeompoint`/`tgeogpoint` over `Tpose_to_tpoint`) where `tposechain` answers
  the COMPOSITION of its links (`tpose` over `Tposechain_to_tpose`). A per-family
  conversion is correctly hand-written.
- `comparison_families` and `hash_families` are both **19/19**. ⭐ What the point
  cloud pair needed was not a template but the LAYOUT its siblings have: the bare
  `/****/` divider between the B-tree opclass and the hash block. A region starts
  at the divider preceding its `begin` anchor, so with the two sections sharing
  one banner the hash entry had to reproduce the comparison section as a literal —
  and that literal then preserved the section's divergences (`Comparison /
  B-tree / hash` for the canonical banner, `boolean`/`integer` for `bool`/`int4`,
  eq-first ordering, a one-line operator head, wider opclass spacing). Adding the
  divider gives each behaviour one owner and no transcription. The cell index sets
  (`h3indexset`, `quadbinset`, `s2cellset`) have no divider there: their hash
  region starts exactly at their first hash function, after the B-tree opclass,
  and renders from `funcs`/`opcls` like every other set.
- `aggregate_families` is **20/20**: `561_tposechain_aggfuncs.in.sql` carries the
  surface its siblings carry, every statement binding a generic transition or final
  function, so the family needs no kernel of its own.
- `tempspatialrel_families` is **14/14**: `448_tpcpatch_tempspatialrels.in.sql`
  closes the axis. Its conversion is the one the family lacked — `pcpatch_to_geom`
  reads a patch as the `MULTIPOINT` of the positions its points occupy, and
  `tpcpatch_to_tgeometry` lifts that over time — so the manifest line rests on a
  MEOS entry rather than on a cast chain that already existed.
- `distance_families`, **11/16** of the value-domain types: `h3indexset`, `quadbinset`,
  `s2cellset`, `pcpointset`, `pcpatchset`.
  A family whose `setDistance` reads an earth model names its operator procedure in its
  manifest entry, `procedure` with one C symbol per direction in `procsyms`: the geo set family
  declares `setDistanceOpr` after each `setDistance` of its geometry and geography pairs, and its
  three `<->` take it, as `tDistanceOpr` backs `<->` in the temporal geo distance files. Every
  other family's `<->` takes `setDistance` itself.
  Beside the set families, the axis's `tnumber` entry governs `036_tnumber_distance`: its
  `fnops` stanzas write the `tDistance` functions of the temporal numbers with their `<->` and
  the `nearestApproachDistance` functions with their `|=|`. Its `tgeo` entry governs
  `064_tgeo_distance`, whose operators stand apart from their functions: a `fns` stanza
  declares the functions of one procedure over its rows, each followed by its `Opr` procedure
  when `opr` is set and given the earth model argument when `spheroid` is, and an `ops` stanza
  declares an operator over its rows, `argsfirst` stating the arguments before the procedure
  as the `|=|` operators do. Its `tpoint` entry governs `064_tpoint_distance` with the same
  stanzas, one row giving its own earth model flag: the box by box `nearestApproachDistance`
  takes the earth model argument among the geometry functions. Its `trgeo` entry governs
  `164_trgeo_distance` with the same stanzas, and its `tcbuffer` entry `210_tcbuffer_distance`,
  whose `<->` operators take the `split` style stating each argument on its own line, as its
  `tnpoint` entry's do in `312_tnpoint_distance`. Its `tpc` entry governs `438_tpc_distance`
  in the `compact` style of both stanzas, the return type on the signature line and an
  operator in two lines, the GiST support function a `lit` block. Its `tpcpoint` entry governs
  `447_tpcpoint_distance`, whose functions delegate to those of `tgeompoint`: a `delegfns`
  stanza declares a SQL body calling the function of the `via` type with the argument of the
  `src` type cast to it, `atinstant` restricting that argument to the timestamp of the instant
  the call answers, and `quote` quotes the commutator of an `ops` stanza.
  The GiST distance support functions of `tpcpoint` and `tpcpatch` are a second `lit`
  block of the `tpc` entry, after the one of `tpcbox`.
- `topop_families` and `posop_families`, both **20/20** of `temporal`, counting the
  declarations the `tempsql` stanzas of the box types render. A file holding TWO
  temporal types is a `tempsql` stanza, its `temps` listing both: the `stbox` entry
  writes `061/062_tgeo_*` (`tgeometry` and `tgeography`) and `061/062_tpoint_*`
  (`tgeompoint` and `tgeogpoint`), a geodetic type listing `axes: [y, t]` since its
  position operators compare latitudes and times, its longitudes wrapping at the
  antimeridian, and the `tpcbox` entry writes
  `436/437_tpc_*` (`tpcpoint` and `tpcpatch`). The `subtypes:` track renders ONE
  `(base, temp)` pair per file, which is the limit recorded for the three families
  that stay on `compops_families`.

- The `subtypes:` `spatialrels` behaviour (the ever/always SQL wrapper *file*, as
  opposed to the C kernel above) covers the cast-delegated families (th3index,
  tquadbin, ts2cell, tnpoint, tpose, tposechain); cbuffer/rgeo's own wrapper files
  (212/170) stay hand even though their C kernel is generated.

⭐ **THE DISCRIMINATOR THAT DECIDES WHETHER A GAP IS MECHANICAL**, and it is one
command: take the behaviour's `begin`/`end` markers from the covered sibling's
manifest entry, cut that section out of BOTH families' `.in.sql`, and compare the
two with the type tokens renamed. Identical ⇒ the surface is already the template's
output and a cloned manifest entry is behaviour-neutral, provable by a regeneration
that moves zero bytes. Different ⇒ the surface is per-family and the entry would
CHANGE it. Six of `tposechain`'s seven candidate behaviours came out identical and
were closed that way; `conversion_families` came out different and is the reason
the bullet above refuses it.

**B. Sections with no template at all** (reserved `positions:` slot, pure hand):
- The geo base-geometry surface (`geo/049_geo_funcs`): functions whose argument
  is a `geometry` rather than a temporal type. It belongs to no `subtypes:`
  track, since the axes project a behaviour across the temporal families and
  this file has one entry per function, and it is named in
  `coverage_exceptions.txt`.
- The jsonb base surface (`json/453_jsonb_jsonfuncs`): the operations of the
  PostgreSQL type `jsonb` under the names of their `jsonbset` and `tjsonb` twins,
  one entry per function over a wrapper of the pgtypes function, as `049_geo_funcs`
  is for `geometry`; it is named in `coverage_exceptions.txt`.
- `distance` (tDistance/nad/nai/shortestLine).
- `spatialfuncs` (SRID / transform / trajectory / atGeometry / atStbox
  scaffolding — the TSpatial<T>-level Accessors/Transformations/Restrictions/SRS
  rows of §5).
- Comparisons → Miscellaneous (§4, `temporal_types_p2.xml` `ttype_miscellaneous`).
- The tbool/ttext-specific `028`/`029` files (§4a).

**C. The per-family SQL surface is generated end to end.** Input/Output,
Constructors, Transformations, Modifications, Restrictions and Accessors (§4c,
`accessors.sql.tmpl` + manifest `types:` tokens — the value-shaped rows via
`base`/`baseset`/`valret`, the rest generically; only interleaved/positional
accessors stay hand) all have a `reference: true` axis at full or near-full
class coverage (§4/§4b). Conversions is the one SQL axis still partial (§4, 15/18).
The MEOS-**C** value surface (`start_value`/`value_at_timestamptz`/`values`/
`at_value`… in `meos/src/<fam>.c`) is not generated at all — that is the next tier
of this program, not a template gap in `tools/codegen/inherited/`: a
`temporal_basetype.c.tmpl` (no such template exists yet), byte-for-byte reference
`meos/src/json/tjsonb.c`, cloneable for the value-opaque families (jsonb/pcpoint/
pcpatch/cbuffer). The remaining hand sections are the subject of the binding
generators (see memory `mobilityduck-tcbuffer-full-implementation-roadmap`).

## 8. Comparison with the MEOS-API generated hierarchy

The MEOS-API catalog derives the ecosystem class hierarchy from a **curated** object
model, `meta/object-model.json` `lattice` (MEOS-API master `660c31d3f`). It declares
**20 classes**: Temporal · TAlpha{TBool,TText,TJsonb} · TNumber{TInt,TBigint,TFloat} ·
TSpatial{TGeo{TPoint{TGeomPoint,TGeogPoint}, TGeometry, TGeography}, TCbuffer, TNpoint,
TPose, TRGeometry}. Diffed against the live MEOS catalog predicates
(`meos_catalog.c` @ MobilityDB `5742d5cba`), these live types/classes are **missing**:

| missing from lattice | live type / predicate | belongs under | category |
|---|---|---|---|
| **TPoseChain** | `tposechain` (`meos_catalog.c`) | TSpatial, aggregating TPose | **in-scope leaf, omitted (defect)** — the pose family IS in `scope.inScopeTypeFamilies` |
| **TH3Index** | `th3index` (`meos_catalog.c`, `tspatial_type`) | TSpatial → TCellIndex | deferred family (not in declared scope) |
| **TQuadbin** | `tquadbin` (`meos_catalog.c`, `tspatial_type`) | TSpatial → TCellIndex | deferred family |
| **TS2Cell** | `ts2cell` (`meos_catalog.c`, `tspatial_type`) | TSpatial → TCellIndex | deferred family |
| **TPcpoint** | `tpcpoint` (`meos_catalog.c`, `tpointcloud_temptype`) | TSpatial → TPointcloud | deferred family (`#if POINTCLOUD`) |
| **TPcpatch** | `tpcpatch` (`meos_catalog.c`, `tpointcloud_temptype`) | TSpatial → TPointcloud | deferred family |
| **TCellIndex** (abstract) | `tcellindex_type()` (`tcellindex.c`, declared `tcellindex.h`) | between TSpatial and cell leaves | missing intermediate |
| **TPointcloud** (abstract) | `tpointcloud_temptype()` (`meos_catalog.c`) | between TSpatial and pointcloud leaves | missing intermediate |

Notes:
- The lattice's `scope.inScopeTypeFamilies` = `[temporal, alpha, number, geo, point,
  cbuffer, npoint, pose, rgeo]` — it does **not** list h3/quadbin/s2cell/pointcloud,
  so those are *declared* deferrals. **TPoseChain** is the one silent omission: the pose
  family is in scope, so the type is a curation defect rather than a deferral, and
  `posechain_*` carries 40 of the catalog's unclassified public functions.
- **TPoseChain is a child of TSpatial that AGGREGATES TPose, not a subclass of it.** No
  `tpose_type()` grouping predicate exists, and `tspatial_type()` (`meos_catalog.c`)
  lists `T_TPOSECHAIN` beside `T_TPOSE` rather than under it. What relates the two is
  composition: `PoseChain` holds `count` links of the width a `Pose` occupies
  (`POSECHAIN_LINK_SIZE`, `posechain.h`), it publishes them as poses through
  `posechain_pose_n()` / `posechain_poses()`, and the relation lifts to the temporal level
  as `tposechain_to_tpose()` (`meos_pose.h`) plus `CREATE CAST (tposechain AS tpose)`
  (`552_tposechain.in.sql`) — the same mechanism that makes TRGeometry an aggregation
  of TPose (`trgeometry_to_tpose`, `meos_rgeo.h`). A conversion function and a cast are
  what a model writes for a part-of relation; a subclass needs neither.
- **TPoint is a BRANCH of TGeo beside TGeometry and TGeography, not their parent.** The
  lattice line above reproduces the model's nesting, which the catalog contradicts:
  `tgeo_type_all()` (`meos_catalog.c`) is the umbrella over all four PostGIS-derived
  types, while `tpoint_type()` holds `{T_TGEOMPOINT, T_TGEOGPOINT}` and
  `tgeo_type()` holds `{T_TGEOMETRY, T_TGEOGRAPHY}` — two DISJOINT subsets. The
  split is interpolation: `temptype_supports_linear()` admits the two point types
  and its own docstring names `tgeometry`, `tgeography` among the "STEP-only types". A
  point type therefore cannot be a subtype of a step-only one.
- The model's own correction **OM-M7 is stale**: it states `tpcpoint`/`tpcpatch`
  are "absent from master MEOS (0 hits)", while live master **has** them
  (`meos_catalog.c` + `tpointcloud_temptype()` predicate). The curated lattice
  lags the live catalog.
- Classification is by **MEOS prefix, longest-match** (`parser/object_model.py`
  `_classify`), so a class absent from the lattice leaves every one of its functions
  unclassified and gives a binding no `ooName` to project. On the catalog at MobilityDB
  `5742d5cba`: **1349 of 4825 functions classified (28.0%)**, and of the 3502
  `api=public` functions **2548 carry no class**. All 180 distinct leading tokens among
  those 2548 are absent from the lattice — none is a lookup failure. They fall in two
  populations: the type-first families this table lists, and **verb-first binary
  operations** the prefix rule cannot reach at all (`ever_*` 131, `always_*` 130,
  `minus_*` 68, `union_*` 56, `contains_*` 49, `contained_*` 46, `intersection_*` 46,
  `distance_*` 41, `teq_*`/`tne_*` 37 each, `adjacent_*`/`left_*`/`right_*`/`overleft_*`/
  `overright_*`/`nad_*` 36 each), whose first token names the OPERATION rather than the
  receiver. Binding those to a class needs a receiver rule for symmetric operands — a
  model decision, not a prefix addition — which is why JMEOS's `ObjectLayerGenerator`
  emits 5 generated classes against the lattice's 20.
- **RASTER** (`raquet`) is a base value type, not temporal — correctly absent from a
  `Temporal<T>` lattice.
- The object model is **curated, not auto-derived** (`"no class is guessed"`), so
  these are additions to make in `meta/object-model.json` — the fix is to add the
  missing leaves/intermediates (and widen `scope`) so every binding derives them.

## 9. Value-domain classes — `Set<T>` / `Span<T>` / `SpanSet<T>`

The finite-subset value-domain types that the temporal restriction/accessor
surface consumes (§4a). Ordering authority: **`doc/set_span_types.xml`**. Catalog,
header and manual citations name the symbol or the section; manifest axes are
cited by their `manifest.d/<axis>.yaml` filename.

### 9.1 Class membership (live `meos/src/temporal/meos_catalog.c`)

| class | members | catalog |
|---|---|---|
| `Set<T>` (**18**) | intset, bigintset, floatset, textset, dateset, tstzset, geomset, geogset, npointset, poseset, posechainset, cbufferset, jsonbset, h3indexset, quadbinset, s2cellset, pcpointset, pcpatchset | `MEOS_RELTYPE_CATALOG` · `set_type()` · `set_basetype()` |
| `Span<T>` (**5**) | intspan, bigintspan, floatspan, datespan, tstzspan | `MEOS_RELTYPE_CATALOG` · `span_type()` |
| `SpanSet<T>` (**5**) | intspanset, bigintspanset, floatspanset, datespanset, tstzspanset | `MEOS_RELTYPE_CATALOG` · `spanset_type()` |

Sub-predicates: `spatialset_type()` = geomset, geogset, npointset, poseset,
posechainset, cbufferset, h3indexset, quadbinset, s2cellset, pcpointset, pcpatchset
(**10**). `numset_type()` · `timeset_type()` · `geoset_type()` ·
`alphanumset_type()` · `pointcloudset_type()` = pcpointset, pcpatchset, which
names the two sets whose dimensions need the schema, not a class outside the
spatial one.

⭐ **`spatialset_type()` NAMES SPATIALITY, AND THE BBOX QUESTION IS ANSWERED
ELSEWHERE.** The two came apart at the pointcloud family: `set_bbox_size()`
(`set.c`) returns `0` for a pointcloud set, while the family publishes
`SRID(pcpoint)`, `SRID(pcpatch)`, `SRID(tpcpoint)` and `SRID(tpcbox)`, and
`SRID(tpcpoint)` binds the GENERIC `Tspatial_srid`. A type carrying an SRID is
spatial, so a site meaning *stores a box* now reads `type_bboxtype(t) == T_STBOX`
and the spatial predicate answers only about spatiality. Three properties were
conflated — carries an SRID, has schema-derivable flags, stores a bbox — and each
has its own predicate now.
⛔ The SRID is what a set's EXTENDED binary form writes, so all four sites deciding
it read one predicate: `set_to_wkb_size`, `set_to_wkb_buf`, `set_flags_to_wkb_buf`
and, on the reading side, `set_flags_from_wkb_state`, which honours the wire's own
SRID bit. A reader re-deriving that decision from a base-type predicate reads the
element count out of the SRID's bytes.

⭐ **THE CELL SETS ARE NOT THE SAME CASE.** `h3indexset`/`quadbinset`/`s2cellset` sit in
`spatialset_type()` and declare no `SRID`/`setSRID`/`transform`, and that is
correct: their specifications IMPOSE the reference system rather than storing one —
H3 is spherical coordinates with the WGS84/EPSG:4326 authalic radius
(https://h3geo.org/docs/core-library/overview/) and a quadbin cell is a Bing Maps
Tile System cell of a map subdivided in the Mercator projection
(https://docs.carto.com/data-and-analysis/analytics-toolbox-for-bigquery/key-concepts/spatial-indexes).
`npoint` is the third form of the same exception: the `Npoint` struct
(`meos_npoint.h`) declares `rid` and `pos` and no `srid`, the SRID being
inherited from the `ways` network table.

### 9.1b `SpatialSet<T>` — the subclass surface, derived from `Spatial<T>`

`SpatialSet<T>` = `spatialset_type()` (**11** members: `geomset` `geogset`
`npointset` `poseset` `posechainset` `cbufferset` `h3indexset` `quadbinset`
`s2cellset` `pcpointset` `pcpatchset`, `meos_catalog.c`). Its surface is the set-lift
of what a spatial BASE type carries BECAUSE it is spatial — the operations left
after removing what every value type has (comparisons, `hash`, the set operations,
ever/always, `asText`/`asBinary`/`asHexWKB`). Counted from the `CREATE FUNCTION`
declarations under `mobilitydb/sql/`:

| operation | why it is spatial | sets carrying it |
|---|---|---|
| `SRID` `setSRID` `transform` `transformPipeline` | identity of the reference system | 5/11 — absent from `npointset`, `h3indexset`, `quadbinset`, `s2cellset`, `pcpointset`, `pcpatchset`, whose types IMPOSE or INHERIT the system (§9.1) |
| `stbox` | the spatial bounding extent | 6/11 — absent from `h3indexset`, `quadbinset`, `s2cellset`, `pcpointset`, `pcpatchset` |
| `asEWKT` `asEWKB` `asHexEWKB`, `FromEWKT` `FromEWKB` `FromHexEWKB` | the SRID-CARRYING representations | 11/11 — a spatial set carries the E twin of every plain form it lists, and `generate.py --validate` refuses a set I/O family that does not (`set_missing_e_twins`), as it does for a `TSpatial<T>` family |
| `round` | rounding of COORDINATES | 6/11 — the same five; a cell id carries no coordinates to round |
| `distance` | ⭐ the OVERRIDE, below | 5/11 — absent from `posechainset`, `h3indexset`, `quadbinset`, `s2cellset`, `pcpointset`, `pcpatchset` |

⭐ **`distance` IS AN OVERRIDE, NOT AN ADDITION, AND IT IS THE ONE PLACE THE
SUBCLASS REDEFINES A SUPERCLASS BEHAVIOUR.** `Set<T>` answers the distance of the
extent that BOUNDS it — `distance_set_value()` builds the set's span and measures to
that, so a value falling in a gap between elements answers `0`. A spatial set has no
span, so `distance_spatialset_value()` / `distance_spatialset_spatialset()`
(`meos/src/geo/tspatial.c`) measure to the set's STBox instead, and
`distance_set_value()` selects on `spatialset_type()`. The CONTRACT is unchanged:
this is the same rule PR #2117 settles for a span set, whose adjacency and distance
answer for its bounding span because *the holes between its spans are not boundaries
of it* — `distance_spanset_value()` is literally `distance_span_value(&ss->span, …)`.
⛔ A nearest-ELEMENT distance would CONTRADICT that ruling; it belongs to a
separate, differently-named operation, never to a redefinition of `setDistance`.

⛔ **THE ONE CELL NO PROPERTY EXPLAINS:** `stbox(h3index)`, `stbox(quadbin)` and
`stbox(s2cell)` are declared while `stbox(h3indexset)`, `stbox(quadbinset)` and
`stbox(s2cellset)` are not, though all three sets are named by `spatialset_type()`
and so already store an STBox. A bounding box needs no agreement on a datum, so
unlike the SRID rows this is a lift gap, and it is the same gap in all three.

### 9.2 WHY the 17-vs-5 asymmetry

- **Every base type has a set type** because a temporal value is a *function*
  from time to the base domain and `getValues` returns its RANGE as a set
  (§4c row 6) — a family cannot have a temporal type without its base set type.
  `posechainset` is what `tposechain` needs to answer `getValues`, and it
  deploys the whole inherited set surface ahead of it.
- **`Span<T>` needs a total order AND a meaningful contiguous interval** on the
  base domain, so it exists only for `span_basetype()` = date, float,
  int, bigint, timestamptz — numbers + time. `span_canon_basetype()` =
  date, int, bigint marks the **discrete** bases whose spans canonicalize with
  +1 (upper bound normalized to exclusive).
- **Order alone is NOT enough**: text is ordered — textset deploys the full
  `<< >> &< &>` position surface in `mobilitydb/sql/temporal/002_set_ops.in.sql`
  — but there is no textspan (`span_basetype()` excludes `T_TEXT`): a
  contiguous interval of texts is not meaningful. The same boundary shows in
  indexing: `013_set_indexes.in.sql` lifts each set through its bounding span,
  so its GiST/SP-GiST opclasses exist exactly for the five span-basetype sets
  (the file contains no textset occurrence), and its GIN opclasses exist only
  for intset, bigintset and dateset — the `span_canon_basetype()` discretes.
  A spatial set is indexed by the `stbox` it stores instead, its classes written
  in the index file of its temporal type under the `setindex` key of §3.

### 9.3 `doc/set_span_types.xml` — section-by-section

Per class: ✓ GEN = the section's SQL is generator-governed (a `reference: true`
manifest entry re-renders it byte-for-byte under `--validate`; the `axis`
column names the `manifest.d/` key) · ✗ HAND = hand-maintained.

| `<sect1>` (doc line) | `Set<T>` | `Span<T>` | `SpanSet<T>` | axis |
|---|---|---|---|---|
| Input and Output | ✓ GEN | ✓ GEN | ✓ GEN | `span_families` (003/007 entries; sets: `set_io` + the per-family `*set_io` entries) |
| Constructors | ✓ GEN | ✓ GEN | ✓ GEN | `span_families` (sets: `set_constructors` + `*set_constructors`; h3/quadbin/pointcloud fold their singleton conversion + cast into this section; `--gaps`: `span_families` 28/28, full coverage) |
| Conversions | ✓ GEN | ✓ GEN | ✓ GEN | `span_families` (sets: `set_conversions` + `*set_conversions`; h3/quadbin/s2cell/pointcloud have no separate Conversions section — see Constructors) |
| Accessors | ✓ GEN | ✓ GEN | ✓ GEN | `span_families` (sets: `set_accessors` + `*set_accessors`; the pointcloud entries also carry the trailing `unnest`) |
| Transformations | ✓ GEN | ✓ GEN | ✓ GEN | `span_families` (sets: `set_transformations` + the per-family `*set_transformations`/`*set_unnest` entries; jsonbset's empty Transformations banner stays hand) |
| Spatial Reference System | ✓ GEN (geoset/poseset/posechainset/cbufferset — the only set files with an SRS section; npointset/h3indexset/quadbinset/s2cellset/pcpointset/pcpatchset have no SRID functions) | — | — | `span_families` (`*set_srs` entries) |
| Set Operations | ✓ GEN | ✓ GEN | ✓ GEN | `manifest.d/setop_families.yaml` · `span_families` (005/009); `--gaps`: `setop_families` 18/18, full coverage |
| BBox Ops · Topological | ✓ GEN | ✓ GEN | ✓ GEN | `manifest.d/topop_families.yaml` · `span_families` (005/009) |
| BBox Ops · Position | ✓ GEN (ordered sets only) | ✓ GEN | ✓ GEN | `manifest.d/posop_families.yaml` · `span_families` (005/009) |
| BBox Ops · Splitting | ✓ GEN (`spans`/`splitNSpans`/`splitEachNSpans` live in `003_span.in.sql`) | ✓ GEN | ✓ GEN | `span_families` (003/007 entries) |
| Distance | ✓ GEN (metric sets only) — `--gaps` 11/16, missing `h3indexset`, `quadbinset`, `s2cellset`, `pcpointset`, `pcpatchset`; the denominator is `numset` ∪ `timeset` ∪ `spatialset`, and the spatial families answer through the `SpatialSet<T>` override of §9.1b | ✓ GEN | ✓ GEN | `manifest.d/distance_families.yaml` · `span_families` (005/009) |
| Comparisons | ✓ GEN | ✓ GEN | ✓ GEN | `manifest.d/comparison_families.yaml` (`set` family entries) + `manifest.d/hash_families.yaml` · `span_families` (003/007) |
| Aggregations | ✓ GEN — the `extent` aggregates over sets in `015_span_aggfuncs.in.sql`, `setUnion` in `001_set.in.sql`, and the per-family `setUnion` regions | ✓ GEN, with `spanStats` and the functions reading the statistics in `016_span_stats.in.sql` | ✓ GEN | `span_families` (015 and 016 entries + `set_aggregations` + the per-family `*set_setunion` entries) |
| Indexing | ✓ GEN (span-basetype sets only, §9.2) | ✓ GEN | ✓ GEN | `span_families` (011/012/013 entries) |

The `Set<T>` backlog is CLOSED: every section of `001_set.in.sql` and of the
8 per-family set files (§9.5) is generator-governed by a `reference: true`
`span_families` entry (region-in-file entries carry an exact `end:` anchor).
The only ungoverned residue is jsonbset's empty `Transformations` banner
(nothing to render).

### 9.4 The template-class principle

`Span`/`SpanSet`/`TBox` are each **ONE C struct parameterized by a basetype
field**, not per-instantiation structs: `Span` (`meos/include/meos.h`,
its `spantype`/`basetype` fields), `SpanSet`, `TBox` = two `Span`s, and
`Set` likewise. One implementation dispatches on
the basetype for every instantiation, so **generation must happen at the
TEMPLATE level**: one `span<T>` template covers intspan/bigintspan/floatspan/
datespan/tstzspan and every future instantiation. Generating per instantiation
is the anti-pattern (see memory
`span-spanset-tbox-are-template-classes-generate-at-template-level`).

The `span_families` axis realizes this: each template file is ONE manifest
entry whose `insts:` table maps the five instantiations to their tokens, and
every stanza is written once against the tokens (§9.7) — a sixth
instantiation would be one more `insts:` row, not another SQL file.

### 9.5 Per-family file map (`mobilitydb/sql/`)

The template-class reference layer lives in `temporal/`; ✓ marks files whose
whole body is generator-governed by a `span_families` entry:

| class | type | ops | indexes | aggfuncs |
|---|---|---|---|---|
| `Set<T>` | `001_set` | `002_set_ops` (regions ✓ via the set axes) | `013_set_gist`·`013_set_spgist` ✓ | shares `015` ✓ |
| `Span<T>` | `003_span` ✓ | `005_span_ops` ✓ | `011_span_gist`·`011_span_spgist` ✓ | `015_span_aggfuncs` ✓ · `016_span_stats` ✓ |
| `SpanSet<T>` | `007_spanset` ✓ | `009_spanset_ops` ✓ | `012_spanset_gist`·`012_spanset_spgist` ✓ | shares `015` ✓ |

plus the 10 per-family set files that instantiate `Set<T>` for the plug-in base
types: `geo/050_geoset` · `pose/101_poseset` · `cbuffer/201_cbufferset` ·
`h3/251_h3indexset` · `npoint/301_npointset` · `quadbin/351_quadbinset` ·
`pointcloud/400_pcset` · `json/450_jsonbset` · `posechain/551_posechainset` ·
`s2cell/601_s2cellset` (the jsonb-specific path/element
operators live separately in `json/451_jsonbset_jsonfuncs`). Their comparison /
hash / set-operation / topological / position / distance regions are governed
by the per-surface set axes; their I/O, constructor, conversion, accessor,
transformation, SRS and setUnion sections are governed by the region-in-file
`span_families` entries of §9.3.

### 9.6 What the `setfamilies:` manifest axis encodes

The `setfamilies:` axis (`manifest.d/setfamilies.yaml`) carries one row per set type
with the classification tokens of `Set<T>`. It is the descriptive table whose
flags the per-surface set axes implement as deployment gates.

| token | meaning |
|---|---|
| `ordered` | the base has a SEMANTIC total order (int, bigint, float, text, date, timestamptz) — **this flag is what decides whether position operators are emitted at all**; the 10 unordered bases get none |
| `posops_spelling` | `value` = `<< >> &< &>` (numbers + text) · `time` = `<<# #>> &<# #&>` (date + timestamptz); omitted when not ordered |
| `metric` | `<->` / `setDistance` is deployed (all ordered bases except text, plus geomset/geogset/npointset/poseset/posechainset/cbufferset) — the gate of `manifest.d/distance_families.yaml` |
| `spatial` | the set STORES A BOUNDING BOX and carries the SRS section (§9.3). ⛔ NOT `spatialset_type()`, which answers whether the elements carry an SRID: pcpointset/pcpatchset are spatial sets that store no box, so they are `false` here |

### 9.7 What the `span_families:` axis encodes

One entry per template file (`003_span`, `005_span_ops`, `007_spanset`,
`009_spanset_ops`, `011_span_gist`, `011_span_spgist`, `012_spanset_gist`,
`012_spanset_spgist`, `015_span_aggfuncs`, `016_span_stats`, `013_set_gist`, `013_set_spgist`), rendered by `render_spanfile()`
(`generate.py`) over the entry's `blocks:`; the region is the whole file body
from `begin:` to EOF.

| key | meaning |
|---|---|
| `insts:` | the per-instantiation token rows: `{v}` base value type, `{sp}` span, `{ss}` spanset, `{vs}` value set, `{rg}`/`{mr}` the PostgreSQL range/multirange counterparts — absent for float, which has no canonical range type |
| `order:` | default emission order `[int, bigint, float, date, tstz]`; a block may override it (several WKB stanzas order tstz before date) or restrict to a subset (`only:` / a block-level `order:` such as the discrete-only GIN opclasses) |
| `sig`/`ret`/`sym` | one CREATE FUNCTION per instantiation from the shared four-line skeleton (`templates/comparisons.sql.tmpl`) |
| `stmt` | one arbitrary CREATE statement per instantiation (operators, opclasses, type shells, casts, aggregates) |
| `group` | a type-outer stanza: a list of templates emitted together per instantiation — the shape of the I/O, cast and operator sections, where a type's whole cluster precedes the next type's (`sep:` declares the cluster separator) |
| `lit` | verbatim text: banners, one-off statements, and encoded irregularities (e.g. the one-space AS indentation of `hash(intspan)`/`hash(bigintspan)` in `003_span.in.sql`) |

`span`/`spanset` are the MEOS counterparts of PostgreSQL `range`/`multirange`
(the `{rg}`/`{mr}` tokens carry the cast targets): the API inherits from
PostgreSQL's range/multirange and orthogonalizes it across the MEOS base
types. Recorded
consequence: `span_sel`/`span_joinsel` are the `rangesel` counterpart and
belong to the value-domain types (the RESTRICT/JOIN estimators of the set and
span operators, e.g. `003_span.in.sql` and the `001_set.in.sql` comparison
operators), while the `scalar*sel` estimators belong to BASE types (e.g.
`cbuffer/200_cbuffer.in.sql`).

## 10. Selectivity — which estimator a generated operator declares

### 10.1 The rule: the bounding-box class of the temporal type

Each of the three temporal classes carries a different bounding box, and the box
is what the RESTRICT/JOIN estimators read. The estimator pair therefore follows
the **class of the temporal operand's own box**, never the class of the other
operand and never the class of the dimensions the two share:

| class | catalog predicate | bounding box | RESTRICT / JOIN |
|---|---|---|---|
| `Temporal<T>` (talpha) | `talpha_type` | `Span` (tstzspan) | `temporal_sel` / `temporal_joinsel` |
| `TNumber<T>` | `tnumber_type` | `TBox` (value span + tstzspan) | `tnumber_sel` / `tnumber_joinsel` |
| `TSpatial<T>` | `tspatial_type` | `STBox` (X/Y/Z + tstzspan + SRID) | `tspatial_sel` / `tspatial_joinsel` |
| `TPointcloud<T>` | `tpointcloud_temptype` | `TPCBox` (STBox prefix + `pcid`) | `tspatial_sel` / `tspatial_joinsel` |
| `Set<T>`/`Span<T>`/`SpanSet<T>` | §9.1 | the value domain itself | `span_sel` / `span_joinsel` |
| base types | — | — | `scalar*sel` / `eqsel` / `neqsel` |

A mixed-class operator does **not** change the estimator. `tgeometry && tstzspan`
declares `tspatial_sel`, `tint && tstzspan` declares `tnumber_sel`, and both are
correct, because the dispatcher converts the constant to the class's own box and
then **multiplies only over the dimensions the box actually carries**
(`temporal_sel()` in `mobilitydb/src/temporal/temporal_selfuncs.c`):

```c
selec = 1.0;
if (MEOS_FLAGS_GET_X(box.flags))   selec *= geo_sel(&vardata, &box, oper);
if (MEOS_FLAGS_GET_T(box.flags))   selec *= temporal_sel_tstzspan(&vardata, &period, oper);
```

A `tstzspan` constant yields a box with `T` and no `X`, so the spatial factor is
skipped and the estimate reduces to exactly what `temporal_sel` would compute.
`tnumber_sel` behaves the same way through `tnumber_const_to_span_tstzspan`,
which returns a value span and/or a time span and passes whichever exist. This is
the selectivity counterpart of the rule that a bounding-box operator compares only
the dimensions present in both operands.

`TPCBox` adds no fourth estimator pair: its leading fields are byte-identical to
`STBox` under a `static_assert` (`meos/include/meos_pointcloud.h`), so the
pointcloud types reuse the spatial pair through the cast. What `TPCBox` adds over
`STBox` is `pcid`, a schema identifier and not a dimension.

### 10.2 The type-pair gate derives from the catalog class predicates

Before any statistics are consulted, `temporal_oper_sel_family`
(`mobilitydb/src/temporal/temporal_selfuncs.c`, called once for RESTRICT and once
for JOIN) asks a per-family predicate whether the operator's two argument types
belong to the family. A miss returns `DEFAULT_TEMP_SEL`
(`mobilitydb/pg_include/pg_temporal/temporal_selfuncs.h`), a flat `0.0001`
independent of the query and of the column, so the gate decides whether the
declared estimator is reached at all.

Each gate is one membership predicate applied to both operands, and the
membership is **the catalog predicate of §10.1**, never a second list:

| gate | admits |
|---|---|
| `temporal_sel_type` | `time_sel_type` ∪ `talpha_type` |
| `tnumber_sel_type` | `time_sel_type` ∪ `tnumber_basetype` ∪ `numset_type` ∪ `numspan_type` ∪ `T_TBOX` ∪ `tnumber_type` |
| `tspatial_sel_type` | `time_sel_type` ∪ `spatial_basetype` ∪ `pointcloud_basetype` ∪ `T_STBOX` ∪ `T_TPCBOX` ∪ `tspatial_type` ∪ `tpointcloud_temptype` |

where `time_sel_type` is `timespan_basetype` ∪ `timeset_type` ∪ `timespan_type` ∪
`timespanset_type`, the time dimension every temporal bounding box carries.

⛔ **A family added to `tspatial_type` (or to any class predicate of §10.1) is
admitted here by construction. Re-enumerating the members in this file is the
defect this shape exists to prevent** — a hand list silently stops at the members
that existed when it was written, and the symptom is not an error but a plan built
on a constant. The statistics are unaffected and give no warning: every
`tspatial_type` family declares the same `analyze = tspatial_analyze`, so a
`tgeometry` column carries `pg_statistic` slots identical to a `tgeompoint` one
(kinds 102/103/10/11, same-length ND histograms) whether or not the gate reads
them. One box, one analyze function and one estimator pair serve all ten spatial
families; the gate must follow the same catalog.

### 10.3 Where each declaration gets its estimator

Every one of the 2219 `CREATE OPERATOR` declarations of `mobilitydb/sql/` names the
estimator pair of its own temporal operand's class, `=` and `<>` excepted — those
keep PostgreSQL's `eqsel`/`neqsel`, as `temporal_sel` and `temporal_joinsel` state
in their own headers. The declaration is generator-derived wherever the surface is
generated:

| surface | how the pair is chosen |
|---|---|
| `topops` / `posops` (`subtypes:` families) | the `{SEL}` token of `templates/{topops,posops}.sql.tmpl`, resolved by `subtype_selectivity()` |
| `compops` (`subtypes:` families) | `_compops_spec_from_subtype()`, which also picks the Eq support function |
| `compops` (`compops_families:` entries) | each pair's `rest`/`join` keys |
| box-by-box operators (`boxbox` stanzas of `boxtypes.yaml`) | each stanza's `sel` key: `tnumber` for `tbox`, `tspatial` for `stbox` and `tpcbox` |
| temporal-by-box topological and position operators (`tempsql` stanzas of `boxtypes.yaml`) | each stanza's `sel` key: `temporal` for `tstzspan`, `tnumber` for `tbox` |
| B-tree comparisons | the `lit` blocks of `comparison_families:` / `hash_families:` |
| the `coverage_exceptions.txt` files | written out, since no template governs them yet |

`subtype_selectivity()` reads the catalog class predicates, so a family added to
`tspatial_type` renders `tspatial_sel`/`tspatial_joinsel` with no manifest key to
keep in step. The Eq support function follows the same class: `tspatial_supportfn`
for a spatial family, `tnumber_supportfn` for a number one, and none for an alpha
one — there is no `temporal_supportfn` to name, and the alpha reference `ttext`
declares none.

The `analyze` clause a type declares follows the same class, in its
`io_families:` entry: every family whose bounding box is an `STBox` — the ten
`tspatial_type` members and the two pointcloud ones — names `tspatial_analyze`,
and the alpha families name `temporal_analyze`. `temporal_bbox_size()`
(`meos/src/temporal/temporal_boxops.c`) is the authority on which box a family
stores, returning `sizeof(STBox)` for every `tspatial_type`; a family that stores
an `STBox` and analyses it as a `tstzspan` collects no X statistics at all, and
its spatial factor then rests on the default however its operators are declared.

One divergence remains open:

- **`pcpoint` and `pcpatch` are not admitted by `tspatial_sel_type`.** They are
  `pointcloud_basetype`, not `spatial_basetype`, and `spatial_set_stbox()` — whose
  assertion defines the base types the estimator can convert — does not cover
  them: bounding a bare `pcpoint` needs its `PCSCHEMA`, which is reached through
  the `pcid`. The ever-comparison operators pairing them with `tpcpoint`/`tpcpatch`
  therefore reach `DEFAULT_TEMP_SEL` even though they name the right family.

### 10.4 The token that carries it

`topops.sql.tmpl` and `posops.sql.tmpl` spell the estimator once, as `{SEL}_sel`
and `{SEL}_joinsel`, so a family's whole topological and position surface inherits
one decision instead of repeating it on each of its 81 operator declarations. The
token resolves through `subtype_selectivity()` to the catalog class the family
belongs to, which is why the `tstzspan`-operand and `stbox`-operand variants of the
same predicate now agree: both name the class of the temporal operand, per §10.1,
where the template previously spelled `temporal_sel` on the first and
`tspatial_sel` on the second.

### 10.5 The support function the same token carries

The `SUPPORT` clause of a predicate follows the same class as its estimator, and
`topops.sql.tmpl` and `posops.sql.tmpl` spell it once as `{SEL}_supportfn`
beside `{SEL}_sel`. The three entry points are named for their class —
`temporal_supportfn`, `tnumber_supportfn`, `tspatial_supportfn` — over one
shared `temporal_supportfn(fcinfo, tempfamily)`, the shape `temporal_selfuncs.c`
uses for its estimators.

What the support function buys is the index: it rewrites a predicate into the
bounding-box operator an opclass answers, so the portable spellings of those
operators — `stboxOverlaps` for `&&`, `stboxContains` for `@>`, `stboxBefore`
for `<<#` over a spatiotemporal value, the table in `doc/portable_sql.xml` —
reach the same index as the operator, rather than being kept as a filter over a
sequential scan. `temporal_supportfn.c` recognizes a topological or position
predicate by its name, so each of its tables lists the class prefixes its
family declares.

Three facts bound which declarations carry the clause:

- **A predicate is rewritten under the commuted spelling when its indexed
  operand is on the right**, the support function putting that operand on the
  left. The commuting pairs are the ones the operators declare as `COMMUTATOR`:
  under each class prefix, `Contains`/`Contained` and the positions
  `Before`/`After`, `Left`/`Right`, `Below`/`Above` and `Front`/`Back`
  (`stboxContains`/`stboxContained`, `stboxBefore`/`stboxAfter`), with
  `Overlaps`, `Same` and `Adjacent` commuting to themselves. ⛔ The eight `over` predicates declare **no** commutator —
  `s &< v` bounds one side and is no `v` OP `s` — so they keep the predicate as
  a filter in that operand order instead of rewriting it into a different
  question.
- **A family whose opclass does not index a strategy keeps the predicate as a
  filter**, the operator lookup finding no member. The Z-axis strategies reach
  the opclass of a three-dimensional family through `z` in its `boxmembers:` key of §6,
  so `tpose` and `trgeometry` answer their Z predicates from the index.
- **An operator the bounding box cannot bound stays a filter by design.** A
  `tjsonb` value answers JSONB containment `@>` and `<@` after jsonb itself,
  from its values, while its bounding box holds the time frame alone and
  answers neither, so no operator class lists that pair. It is the only such
  pair: `tools/scripts/check_opclass_members.py` reports that every other
  bounding-box operator a type declares is a member of the classes of that
  type. A span set answers its adjacency to a value, to a span and to a span
  set alike from its bounding span, which is the key its classes store, so all
  three are members, as they are for a span whose key is the value itself.
- **The temporal pointcloud types carry the clause on their topological and
  comparison predicates**, `tspatial_supportfn`, whose table lists the
  `tpcbox` topological names beside the `stbox` ones (`tpcboxOverlaps`); their
  position predicates carry none.

### 10.6 The value domain is its own bounding box

A set, span, span set or bounding-box type needs no conversion to be indexed: it
IS the value the opclass stores. Its portable predicates therefore carry a
fourth entry point, `span_supportfn`, over the same shared
`temporal_supportfn(fcinfo, tempfamily)` under the `SPANTYPE` family, and the
box-building step is skipped — the operand is passed through as-is.

`SpanStrategies[]` carries **both** axes, because one array serves types whose
single dimension is spelled differently: a time span answers the
`spanBefore`/`spanAfter` family and a number span the `spanLeft`/`spanRight` one. The axis a
given span does not have simply finds no operator for its strategy and keeps the
predicate as a filter, so no per-type table is needed.

The gate is `span_sel_type() || bbox_type()`. ⛔ The `bbox_type` half is not
redundant: `tbox` and `stbox` have GiST opclasses of their own, so a predicate
written over a bare box is indexable in exactly the same as-is way. Note the
consequence of the operand being passed through unchanged — for a `tstzspan`
the `bbox_type` and `span_sel_type` halves would both accept it, which is why
`bbox_type` is tested second.

The generator attaches the clause through `_with_span_support()`, wired into
`_spanfile_fns`, `_spanfile_group`, `_topop_fns` and `_posop_fns`. ⛔ It is
deliberately **not** wired into `comparisons.sql.tmpl`: that template is shared
by ten other surfaces, and the equality predicates it renders are not the
portable spellings of a bounding-box operator.

⛔ `span_supportfn(internal)` must be declared **before** the first file that
uses it in bundle order — the SQL files concatenate in sorted filename order, so
the declaration lives at the head of `002_set_ops.in.sql`, above the generated
region rather than inside it. A `CREATE EXTENSION` is the only thing that
catches a misplacement; the build never parses the bundle.


## 11. `@csqlfn` under a `meos_internal_*` group is the NORM, not a defect

The catalog's `api` field derives from the `@ingroup` doxygen tag alone: a
`meos_internal_*` group, or no group at all, reads internal; any other `meos_*`
group reads public. `@csqlfn` answers a DIFFERENT question — which PostgreSQL
wrapper calls this C function — so the two tags are orthogonal and a function
carrying both is ordinary. Measured at master `853d1b66e4` over `meos/src/**/*.c`:

| | count |
|---|---|
| doxygen blocks carrying `@csqlfn` | 3008 |
| of those, under a `meos_internal_*` group | **293** distinct names |
| ⤷ also declared in `meos_internal*.h` | 214 — group and header AGREE |
| ⤷ declared in no umbrella header | 71 — group and header AGREE |
| ⤷ declared in a PUBLIC umbrella header | **8 — group and header DISAGREE** |

⛔ **A `@csqlfn` ON AN INTERNAL FUNCTION IS NOT EVIDENCE OF A MISCLASSIFICATION,
and re-grouping one to "publish" it BREAKS THE BUILD OF EVERY CONSUMER.** 285 of the
293 are internal by BOTH signals: the C function is an internal entry point and the
PG wrapper named by `@csqlfn` is the public face. `temporal_mem_size` is the type
case — `@ingroup meos_internal_temporal_accessor` + `@csqlfn #Temporal_mem_size()`,
declared in `meos_internal.h` and NOWHERE in `meos.h`, while `memSize` answers
in SQL for every temporal type. Re-tagging it public would emit, from every
catalog-driven binding, a call to a symbol declared only in a private header — the
`trgeometry_merge` failure exactly. ⇒ If a binding needs the operation, the fix is a
PUBLIC MEOS entry point, never a re-tag of the internal one.

⭐ **THE ONLY DEFECT THIS CENSUS FINDS IS THE 3 WHERE THE TWO SIGNALS DISAGREE**, and
the shape of each says the GROUP is right and the HEADER is wrong — every one carries
an internal calling convention that no public entry point would expose:

| function | public header | why the internal group is the correct signal |
|---|---|---|
| `acontains_tgeo_tgeo` | `meos_geo.h` | returns `int` 1/0/-1, the three-valued internal convention |
| `atouches_tcbuffer_tcbuffer` | `meos_cbuffer.h` | same three-valued `int` |
| `tnumber_avg_value` | `meos.h` | returns a bare `double` |

⇒ The alignment is to move those 3 declarations to `meos_internal*.h`, NOT to
re-group them. ⛔ That is an API-surface change — a consumer including the public
umbrella today can call them — so it is a user decision, not a sweep. The catalog
already answers `internal` for all 8, so no rule-following binding emits them.

---

### Legend
✓ **GEN** = a template plus a `reference: true` manifest axis governs the surface, so
`--validate` re-renders it byte-for-byte · ◐ **PARTIAL** = the axis exists but covers only
some families; the row names the ones that are not wired · ✗ HAND = hand-maintained
`.in.sql` (no template / reserved position only). All MobilityDB catalog line numbers
are live at MobilityDB `c85c0e1d6`; MEOS-API line numbers (§8) are live at MEOS-API
`65ced3016`.
