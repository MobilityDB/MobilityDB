#!/usr/bin/env python3
#
# This MobilityDB code is provided under The PostgreSQL License.
# Copyright (c) 2016-2026, Université libre de Bruxelles and MobilityDB
# contributors
#
# MobilityDB includes portions of PostGIS version 3 source code released
# under the GNU General Public License (GPLv2 or later).
# Copyright (c) 2001-2026, PostGIS contributors
#
# Permission to use, copy, modify, and distribute this software and its
# documentation for any purpose, without fee, and without a written
# agreement is hereby granted, provided that the above copyright notice and
# this paragraph and the following two paragraphs appear in all copies.
#
# IN NO EVENT SHALL UNIVERSITE LIBRE DE BRUXELLES BE LIABLE TO ANY PARTY FOR
# DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES, INCLUDING
# LOST PROFITS, ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION,
# EVEN IF UNIVERSITE LIBRE DE BRUXELLES HAS BEEN ADVISED OF THE POSSIBILITY
# OF SUCH DAMAGE.
#
# UNIVERSITE LIBRE DE BRUXELLES SPECIFICALLY DISCLAIMS ANY WARRANTIES,
# INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY
# AND FITNESS FOR A PARTICULAR PURPOSE. THE SOFTWARE PROVIDED HEREUNDER IS ON
# AN "AS IS" BASIS, AND UNIVERSITE LIBRE DE BRUXELLES HAS NO OBLIGATIONS TO
# PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
#

"""Inherited-behaviour SQL generator for Temporal<T> subclasses."""
# Emits the SQL surface that every TNumber<T> / TSpatial<T> subtype INHERITS via
# late binding + lifting (compops, topops, posops, spatialrels, ...). These files
# are pure wiring to the generic Tspatial_* / Temporal_* wrappers and are identical
# across families modulo the type tokens, so they are generated from one template
# per behaviour rather than hand-maintained per family (see memory
# temporal-oo-late-binding-architecture + meos-api-codegen-regularity).
#
#   python tools/codegen/inherited/generate.py            # emit new (non-reference) types
#   python tools/codegen/inherited/generate.py --check     # dry-run, list target paths
#   python tools/codegen/inherited/generate.py --validate   # self-regen reference == committed
from __future__ import annotations
import argparse
import functools
import pathlib
import re
import sys
import textwrap

try:
    import yaml  # pyyaml
except ImportError:
    sys.exit("pyyaml is required: pip install pyyaml")

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
MANIFEST_DIR = HERE / "manifest.d"
TEMPLATES = HERE / "templates"

# The licence banner, copied from tools/license/banner.txt
LICENSE_BANNER = (ROOT / "tools" / "license" / "banner.txt").read_text()


def read_template(name: str) -> str:
    """Return a template, its @LICENSE@ line replaced by the licence banner."""
    return (TEMPLATES / name).read_text().replace("@LICENSE@\n",
                                                  LICENSE_BANNER)


# The two presence classes the gated surfaces select on are CATALOG classes, not
# generator vocabulary: `numeric` is tnumber_type (valueSet, avgValue, the value
# spans and the number tiling) and `orderable` is torder_type (minValue, maxValue,
# minInstant, maxInstant, atMin/atMax, minusMin/minusMax and the ordered lifted
# comparisons). Membership is READ from the classes: block, which --classes holds
# against the predicate body in meos_catalog.c, so a type joining torder_type in
# MEOS reaches every gated surface at once instead of through a flag repeated on
# every manifest entry.
PRESENCE_CLASSES = {"numeric": "tnumber", "orderable": "torder"}

# {presence flag -> the temporal types its catalog class holds}, filled by
# load_manifest() before any family renders.
CLASS_MEMBERS: dict = {flag: set() for flag in PRESENCE_CLASSES}


@functools.lru_cache(maxsize=None)
def load_manifest() -> dict:
    """Return the manifest assembled from the per-axis files

    Each file under manifest.d/ holds one top-level axis, so that a session
    working on an axis edits a file no other axis shares.  The files are read
    once per run, as #_selectivity_of_temptype reads its source, the C parser
    of libyaml reading them where PyYAML has it, and every caller shares the
    manifest, which none modifies.
    """
    manifest: dict = {}
    loader = getattr(yaml, "CSafeLoader", yaml.SafeLoader)
    for path in sorted(MANIFEST_DIR.glob("*.yaml")):
        axis = yaml.load(path.read_text(), Loader=loader)
        if not axis:
            continue
        for key, value in axis.items():
            if key in manifest:
                sys.exit(f"manifest key '{key}' is defined twice, "
                         f"the second time in {path.name}")
            manifest[key] = value
    classes = manifest.get("classes") or {}
    for flag, name in PRESENCE_CLASSES.items():
        spec = classes.get(name)
        if not spec:
            sys.exit(f"the presence class '{flag}' names the catalog class "
                     f"'{name}', which the manifest classes: block does not hold")
        CLASS_MEMBERS[flag] = set(spec.get("members") or [])
    return manifest


def in_class(temp: str, flag: str) -> bool:
    """Whether a temporal type belongs to the catalog class a presence flag names."""
    return temp in CLASS_MEMBERS[flag]


def presence_pools(types: list) -> dict:
    """The pools a `gen` chunk's `presence` selects from: every type of the family,
    and the two the catalog's tnumber_type and torder_type classes hold."""
    pools = {"all": types}
    for flag in PRESENCE_CLASSES:
        pools[flag] = [t for t in types if in_class(t["temp"], flag)]
    return pools

BANNER = (
    "/* GENERATED by tools/codegen/inherited/generate.py from "
    "templates/{tmpl} — DO NOT EDIT BY HAND;\n"
    " * edit the template + tools/codegen/inherited/manifest.d and re-run. */\n")


def details_lines(text: str | None) -> str:
    """Return the @details lines of a file comment for the prose of a family's
    `details` manifest key, one paragraph per blank-line-separated block, laid
    out to 80 columns; empty when the family states none"""
    if not text:
        return ""
    out = []
    for n, para in enumerate(text.split("\n\n")):
        first = " * @details " if n == 0 else " * "
        if n:
            out.append(" *")
        out += textwrap.wrap(" ".join(para.split()), width=80,
          initial_indent=first, subsequent_indent=" * ",
          break_long_words=False, break_on_hyphens=False)
    return "\n".join(out) + "\n"


def generated(text: str, tmpl: str) -> str:
    """Return a rendered whole file with the generated-file note placed after
    its licence banner, so that the banner opens the file"""
    assert text.startswith(LICENSE_BANNER), tmpl
    return (LICENSE_BANNER + "\n" + BANNER.format(tmpl=tmpl)
            + text[len(LICENSE_BANNER):])


# Additive @IF flags: a block that only a minority of families carry defaults OFF,
# so a family opts IN explicitly rather than opting out. front_back guards the Z
# (front/back) position operators, which only the 3-D-capable spatial families
# (tpose, trgeometry, and the tgeo reference) have; every other family omits them.
# `point_target`: the family's values are POSITIONS, so the cast target of its
# spatial relationships is a temporal geometry point and it declares the matrix
# that target declares — a moving point neither contains nor covers a geometry,
# and two moving points do not touch. A cell-index family, whose value is a
# boundary polygon, omits the flag and keeps all three directions.
# `native_ever_intersects`: the family answers `eIntersects(<temp>, geometry)`
# from a kernel that reads the value directly — a point cloud patch walks the
# points of each instant and short-circuits on the first hit — so that one cell
# is emitted as a C wrapper over `Eintersects_<temp>_geo` while every other cell
# converts and delegates.
# `geodetic_target`: the family's value is a region of the sphere bounded by
# great-circle arcs (an H3 or S2 cell), so its one exact reading is a
# `tgeography`, the cast target of its spatial relationships. Its static operand
# is a `geography` ({GEO}), its boundary is not flattened into a planar
# `tgeometry`, and it declares the matrix a temporal geography declares, as
# `point_target` does for a temporal geometry point.
# `setindex`: the set of the family's base values is indexed by the stbox it
# stores, its classes emitted beside those of the temporal type in the family's
# index file; `setmetric`: that set has a distance, so its classes serve `<->`.
DEFAULT_FALSE_FLAGS = {"front_back", "index_support", "point_target",
                       "native_ever_intersects", "geodetic_target", "setindex",
                       "setmetric"}


def apply_conditionals(text: str, sub: dict) -> str:
    """Strip ``-- @IF <flag>`` / ``-- @ENDIF`` blocks whose flag is false (and
    ``-- @IFNOT <flag>`` blocks whose flag is true — the two forms let one flag
    select between a pair of mutually exclusive blocks)."""
    # A subtractive flag defaults to true (the reference keeps the block; an
    # exception strips it, e.g. a cell-index sets scalar_stbox_cast: false). An
    # additive flag (DEFAULT_FALSE_FLAGS) defaults to false: the reference omits
    # the block and a carrying family opts in (e.g. tpose sets front_back: true).
    # Blocks nest: a level is emitted only when it AND every enclosing level are
    # kept, so an outer flag can drop a whole preamble whose inner flags still
    # give partially-suppressing families their finer control (e.g. box_extraction
    # wraps the scalar_stbox_cast / stboxes sub-blocks).
    out, stack = [], []  # stack[-1] = effective skip (this level or any ancestor)
    for line in text.splitlines(keepends=True):
        s = line.strip()
        if s.startswith("-- @IF "):
            flag = s[len("-- @IF "):].strip()
            this_skip = not sub.get(flag, flag not in DEFAULT_FALSE_FLAGS)
            stack.append(this_skip or (stack[-1] if stack else False))
            continue
        if s.startswith("-- @IFNOT "):
            flag = s[len("-- @IFNOT "):].strip()
            this_skip = sub.get(flag, flag not in DEFAULT_FALSE_FLAGS)
            stack.append(this_skip or (stack[-1] if stack else False))
            continue
        if s.startswith("-- @ENDIF"):
            if stack:
                stack.pop()
            continue
        if not (stack and stack[-1]):
            out.append(line)
    return "".join(out)


# The RESTRICT/JOIN estimators of an operator follow the bounding-box class of
# its TEMPORAL operand — a `tstzspan` for the alpha types, a `tbox` for the
# numbers, an `stbox` for the spatial and pointcloud ones — and never the class
# of the other operand, because the estimator multiplies only over the
# dimensions the box it builds actually carries (INHERITANCE_MAP.md section 10).
# The membership is read from the catalog class predicates so a family added to
# a class inherits its estimator pair with no manifest key to keep in step.
_SELECTIVITY_CLASSES = (
    ("tspatial", ("tspatial_type", "tpointcloud_temptype")),
    ("tnumber", ("tnumber_type",)),
    ("temporal", ("talpha_type",)),
)


@functools.lru_cache(maxsize=None)
def _selectivity_of_temptype() -> dict:
    """temp SQL type name -> the estimator family prefix its operators declare."""
    names = catalog_type_names()
    out = {}
    for family, predicates in _SELECTIVITY_CLASSES:
        for predicate in predicates:
            for temp in parse_class_members(predicate, names):
                out.setdefault(temp, family)
    return out


def subtype_selectivity(sub: dict) -> str:
    """The estimator family prefix of a `subtypes:` entry's temporal type."""
    temp = sub["temp"]
    family = _selectivity_of_temptype().get(temp)
    if family is None:
        raise SystemExit(f"{temp} belongs to no selectivity class: it is absent "
                         f"from talpha_type(), tnumber_type(), tspatial_type() "
                         f"and tpointcloud_temptype()")
    return family


# A family whose value can be geodetic (`geography:` in its manifest entry) answers
# the listed functions and operators with a geography as it does with a geometry:
# each CREATE statement taking a geometry is followed by its geography twin, which
# reaches the same C symbol, and which converts to the temporal geography point
# where the original converts to the temporal geometry point.
_GEOG_STATEMENT = re.compile(r"^CREATE (FUNCTION|OPERATOR) (\S+?)(\(| \().*?;\n",
                             re.M | re.S)


def _geography_twins(body: str, names) -> str:
    """Insert after each statement of `names` taking a geometry its geography twin."""
    if not names:
        return body

    def twin(m):
        text = m.group(0)
        head = text.split(")", 1)[0] if m.group(1) == "FUNCTION" else text
        if m.group(2) not in names or not re.search(r"\bgeometry\b", head):
            return text
        return text + re.sub(r"\bgeometry\b", "geography",
                             text.replace("tgeompoint", "tgeogpoint"))
    return _GEOG_STATEMENT.sub(twin, body)


# The members a family adds to the index operator classes of the spatiotemporal
# box: a column of boxes is indexed for the queries of the family's temporal type
# on every strategy of manifest.d/boxstrategies.yaml whose axis the subtype's
# `boxmembers` lists. The family states them in its own index file, as an
# ALTER OPERATOR FAMILY of each class the file's access method carries, since a
# build may leave the family out while the classes of the box are always there.
BOXMEMBER_CLASSES = {
    "gist": [("stbox_rtree_ops", "gist")],
    "spgist": [("stbox_quadtree_ops", "spgist"), ("stbox_kdtree_ops", "spgist")],
}


def render_boxmembers(behaviour: str, sub: dict) -> str:
    """The members the subtype `sub` adds in its `behaviour` file to the index
    operator classes of the spatiotemporal box, as the comment of
    #BOXMEMBER_CLASSES states them, written as #render_boxopclass writes the
    members of a class it declares; nothing when it lists no `boxmembers`."""
    axes = set(sub.get("boxmembers") or [])
    if not axes:
        return ""
    temp = sub["temp"]
    strategies = load_manifest().get("boxstrategies", [])
    out = []
    for name, am in BOXMEMBER_CLASSES[behaviour]:
        members = []
        for s in strategies:
            if s["axis"] == "ever":
                # The box written first in the ever and always overlaps of the
                # family's type (#_ever_overlaps_box)
                if _ever_overlaps_box(temp) == "stbox":
                    members += [f"  -- {s['desc']}",
                                f"  OPERATOR  {s['num']}    {s['sqlop']} (stbox, {temp}),"]
                continue
            if s["axis"] not in axes:
                continue
            order = (" FOR ORDER BY pg_catalog.float_ops"
                     if s["axis"] == "dist" else "")
            members += [f"  -- {s['desc']}",
                        f"  OPERATOR  {s['num']}    {s['sqlop']} (stbox, {temp}){order},"]
        members[-1] = members[-1][:-1] + ";"
        out.append(f"ALTER OPERATOR FAMILY {name} USING {am} ADD\n"
                   + "\n".join(members) + "\n")
    return ("/* A column of spatiotemporal boxes is indexed for the queries of a "
            f"{temp} */\n\n" + "\n".join(out) + "\n")


def render_family_tempopclass(kind: str, sub: dict) -> str:
    """The `kind` index operator class of the subtype `sub` over the
    spatiotemporal box, written by #render_tempopclass on the axes its
    `boxmembers` lists, its nearest approach distance also taking its
    `distwith` types."""
    mf = load_manifest()
    bt = next(b for b in mf.get("boxtypes", []) if b["box"] == "stbox")
    return render_tempopclass(sub["temp"], bt, sub.get("boxmembers") or [],
                              sub.get("distwith") or [], kind,
                              mf.get("boxstrategies", []))


def _indextest_rows(temp: str, box: str, cls: str, mf: dict, stem: str,
                    prefix: str, hasz: bool, hasdist: bool = True,
                    hasever: bool = True, opnames: dict = None,
                    valspan: str = None, distround: bool = False) -> list:
    """The rows of the index test of `temp` over the tables `tbl_<stem>_*` of
    one dimension, as (label, query, cast), each label opening with `prefix`:
    each member of its class `cls` against a period, a box, the box of space
    alone the operators on time accept, or a value, the members of the z axis
    only where the values have Z; then each of those against a period or a box
    written the other way, through the commutator its box operation states
    (boxtopops.yaml, boxposops.yaml); then the nearest approach distances where
    the values of the dimension have one. The ever and always overlaps, which
    read the time of a box together with its space, take no box of space
    alone, and none where the values of the dimension have no restriction to
    a box (`hasever` false). The axes of the strategies are read as
    #render_tempopclass reads them to choose the members of a class"""
    comm = {o["sqlop"]: o["comm"] for o in (mf.get("boxtopops", [])
                                           + mf.get("boxposops", [])) if o.get("comm")}
    axis = {str(s["num"]): s["axis"] for s in mf.get("boxstrategies", [])}
    # A type keyed by its period reads its box from the table of periods
    table = {"tstzspan": ("span", "t"), "tstzspanset": ("spanset", "ss"),
             temp: ("val", "temp")}
    if box != "tstzspan":
        table[box] = ("box", "b")
    # A temporal number reads the span of its values from the table of spans
    if valspan:
        table[valspan] = ("vspan", "v")
    rows, rev, dist = [], [], []
    members = re.findall(rf"OPERATOR +(\d+) +(\S+) \({temp}, (\w+)\)( FOR ORDER BY)?",
                         cls)
    for num, op, arg, order in members:
        if order and not hasdist:
            continue
        if order:
            tbl, col = table.get(arg, ("geo", "g"))
            # A distance is written to 9 significant digits and at most 6
            # decimals where `distround` asks it, so the output reads the same
            # under the libm of every platform
            dtext = ("round(s.d::numeric, least(6, 8 - floor(log(greatest(s.d, 1)"
                     "::numeric))::int))::text") if distround else "s.d::text"
            dist.append((f"{prefix}|=| {arg}",
                         f"SELECT string_agg({dtext}, ',' ORDER BY s.d) FROM "
                         f"tbl_{stem}_{tbl} t2, LATERAL (SELECT t1.temp |=| t2.{col} AS d "
                         f"FROM tbl_{stem}_idx t1 ORDER BY t1.temp |=| t2.{col} LIMIT 3) s "
                         f"WHERE t2.knn", ""))
            continue
        if (axis.get(num) == "z" and not hasz) or \
           (axis.get(num) == "ever" and not hasever):
            continue
        tbl, col = table[arg]
        for label, t in ((f"{prefix}{op} {arg}", tbl),) + (
                ((f"{prefix}{op} {arg} x", "xbox"),)
                if arg == box and box in ("stbox", "tbox")
                and axis.get(num) not in ("t", "ever")
                else ()):
            rows.append((label, f"SELECT COUNT(*) FROM tbl_{stem}_idx t1, tbl_{stem}_{t} "
                                f"t2 WHERE t1.temp {op} t2.{col}", "::text"))
        # The commutator of an operator the type renames (`opnames`), read
        # under the name of its strategy and renamed back
        canon = {v: k for k, v in (opnames or {}).items()}.get(op, op)
        if arg in ("tstzspan", box) and canon in comm:
            rop = (opnames or {}).get(comm[canon], comm[canon])
            rev.append((f"{prefix}{arg} {rop} {temp}",
                        f"SELECT COUNT(*) FROM tbl_{stem}_{tbl} t2, tbl_{stem}_idx t1 "
                        f"WHERE t2.{col} {rop} t1.temp", "::text"))
    return rows + rev + dist


def _indextest_tables(stem: str, dim: dict, srid, boxkw: str = "STBOX",
                      box: str = "stbox", valspan: str = None,
                      base: str = None) -> str:
    """The tables of one dimension of an index test over the fixtures
    `tbl_<stem>_*`, templates/indextest_tables.sql.tmpl with the coordinates
    of the boxes of that dimension, the keyword `boxkw` of their literals and
    the fixtures `dim` states, a template filled per dimension as
    #render_tempopclass fills the class per axis; a type keyed by its period
    alone takes templates/indextest_tables_span.sql.tmpl, the same tables
    without the boxes of space, and a temporal number keyed by a tbox
    templates/indextest_tables_tbox.sql.tmpl, its boxes of values alone and
    the spans `valspan` of its values in place of those of space, the value
    it expands a box by written in its `base` type, since a box takes a value of
    its own type alone. A fixture
    stating `big: none` has no table of many values, its instants keeping
    their keys"""
    axes = ("x", "y", "z") if dim.get("z") else ("x", "y")
    mid = [f"({a}min(b) + {a}max(b)) / 2" for a in axes]
    o = dim["offset"]
    fx = dim.get("fixture") or {}
    big = None if fx.get("big") == "none" else \
        (fx.get("big") or "tbl_{T}_big").replace("{T}", stem)
    fixture = "\n".join(
        (["WITH base(k, temp) AS (", f"  SELECT k, temp FROM {big}", "  UNION ALL",
          f"  SELECT k + {o}, temp FROM tbl_{stem}_inst", "  UNION ALL"] if big else
         ["WITH base(k, temp) AS (", f"  SELECT k, temp FROM tbl_{stem}_inst",
          "  UNION ALL"]) + [
        f"  SELECT k + {o + 100}, temp FROM tbl_{stem}_discseq", "  UNION ALL",
        f"  SELECT k + {o + 200}, temp FROM tbl_{stem}_contseq", "  UNION ALL",
        f"  SELECT k + {o + 300}, temp FROM tbl_{stem}_seqset )",
        f"SELECT k + n * {o + 400} AS k, shiftTime(temp, n * interval '1 week') AS temp",
        f"FROM base, generate_series(0, {dim['copies']}) AS n;"])
    text = read_template({"stbox": "indextest_tables.sql.tmpl",
                          "tbox": "indextest_tables_tbox.sql.tmpl"}.get(
                              box, "indextest_tables_span.sql.tmpl"))
    text = text.replace("{VSPAN}", valspan or "").replace(
        "{D}", f"1::{base}" if box == "tbox" else "1")
    for k, v in (("{FIXTURE}", fixture), ("{SRCFILTER}", dim["srcfilter"]),
                 ("{XT}", "ZT" if dim.get("z") else "XT"),
                 ("{X}", "Z" if dim.get("z") else "X"),
                 ("{P}", ",".join("%s" for _ in axes)),
                 ("{MIDE}", ", ".join(f"{m} + 0.000001" for m in mid)),
                 ("{MID}", ", ".join(mid)),
                 ("{AROUND}", ", ".join([f"{a}min(b) - 0.1" for a in axes]
                                        + [f"{a}max(b) + 0.1" for a in axes])),
                 ("{MEETS}", ", ".join(["xmax(b)"] + [f"{a}min(b)" for a in axes[1:]]
                                       + ["xmax(b) + 0.1"]
                                       + [f"{a}max(b)" for a in axes[1:]])),
                 ("{MINMAX}", ", ".join([f"{a}min(b)" for a in axes]
                                        + [f"{a}max(b)" for a in axes])),
                 ("{CORNER}", ", ".join(f"{a}min(b)" for a in axes)),
                 ("{BOXKW}", boxkw), ("{T}", stem), ("{SRID}", str(srid))):
        text = text.replace(k, v)
    return text


def indextest_files(test: dict) -> list:
    """The files of the index test of an entry of manifest.d/indextests.yaml,
    one per dimension of its values as the tests of tgeompoint are, the second
    named `<nnn>_<fam>_indexes3d_tbl.sql` beside `<nnn>_<fam>_indexes_tbl.sql`
    as `060_tpoint_topops3d_tbl.sql` is beside `060_tpoint_topops_tbl.sql`"""
    files = [test["file"]]
    for d in (test.get("dims") or [])[1:]:
        files.append(test["file"].replace("_tbl.sql", f"{d['suffix']}_tbl.sql"))
    return files


def _indextest_class(sub: dict, kind: str):
    """The `kind` index operator class of the type of `sub` and the box it is
    keyed by: the class #render_tempopclass writes for a partner of a box in
    manifest.d/boxtypes.yaml, as the files of the classes are written, else
    the class #render_family_tempopclass writes over the spatiotemporal box"""
    mf = load_manifest()
    for bt in mf.get("boxtypes", []):
        for part in (bt.get("opclasses") or {}).get("partners") or []:
            if part["type"] == sub["temp"]:
                return (render_tempopclass(part["type"], bt, part["axes"],
                                           part.get("distwith") or [], kind,
                                           mf.get("boxstrategies", []),
                                           part.get("valspan"), part.get("opnames")),
                        bt["box"], part.get("opnames") or {}, part.get("valspan"))
    return render_family_tempopclass(kind, sub), "stbox", {}, None


def render_indextest(test: dict, sub: dict, which: int = 0) -> str:
    """The index test of the subtype `sub` over the values of the dimension
    `which` of its entry `test` of manifest.d/indextests.yaml,
    templates/indextest.sql.tmpl filled with the rows #_indextest_rows takes
    from the class #_indextest_class reads and the data of the entry, the
    first file also holding the table whose values are all equal where the
    entry states one, and the file of the last dimension with a distance over
    the spatiotemporal box the queries of a column of its boxes from the
    members of the box family #render_boxmembers adds, as #render writes a
    file of a subtype"""
    mf = load_manifest()
    temp, q = sub["temp"], "'"
    cls, box, opnames, valspan = _indextest_class(sub, "rtree")
    # The dimensions of the values, each with its own tables and file; one
    # dimension takes the fixtures of the type
    alldims = test.get("dims") or [{"suffix": "", "offset": test["offset"],
                                    "copies": test["copies"],
                                    "srcfilter": test["srcfilter"]}]
    cd = [i for i, d in enumerate(alldims) if d.get("dist", True)][-1]
    withsame = which == 0 and bool(test.get("same") or test.get("sameexpr"))
    # A column of boxes is queried by the members the subtype adds to the box
    # family, so a subtype adding none has no such queries
    withcol = which == cd and box == "stbox" and bool(sub.get("boxmembers"))
    dims = [alldims[which]]
    # Whether the class has a distance, which a cell's has not
    classdist = "|=|" in cls
    stems = [temp + d["suffix"] for d in dims]
    rows = []
    for d, stem in zip(dims, stems):
        rows += _indextest_rows(temp, box, cls, mf, stem,
                                f"{d['suffix']} " if len(dims) > 1 else "",
                                bool(d.get("z")), d.get("dist", True) and classdist,
                                d.get("ever", True), opnames, valspan)
    # A cell bounded by great-circle arcs, and a value of a geography, has a
    # geodetic box
    boxkw = "GEODSTBOX" if sub.get("geodetic_target") or \
        test.get("base") == "geography" else "STBOX"
    tables = "\n".join(_indextest_tables(stem, d, test.get("srid"), boxkw, box, valspan,
                                          test.get("base"))
                       for d, stem in zip(dims, stems))
    out = []
    for idx, using in (("rtree", "gist(temp)"), ("quadtree", "spgist(temp)"),
                       ("kdtree", f"spgist(temp {temp}_kdtree_ops)")):
        b = ["-" * 79, ""]
        b += [f"CREATE INDEX tbl_{stem}_idx_{idx} ON tbl_{stem}_idx USING {using};"
              for stem in stems]
        b += ["SET enable_seqscan = off;", "SET enable_hashjoin = off;",
              "SET enable_mergejoin = off;", "SET enable_sort = off;"]
        for label, query, cast in rows:
            b += [f"UPDATE test_{temp}_idx SET {idx}_idx = ({query}){cast},",
                  f"  {idx}_probe = pg_temp.test_probes_index("
                  f"'{query.replace(q, q * 2)}')",
                  f"WHERE op = '{label}';"]
        b += ["RESET enable_seqscan;", "RESET enable_hashjoin;", "RESET enable_mergejoin;",
              "RESET enable_sort;"]
        b += [f"DROP INDEX tbl_{stem}_idx_{idx};" for stem in stems] + [""]
        out.append("\n".join(b))
    blocks = "\n".join(out)[:-1]
    # What the test states, the dimensions named where the values have two
    dimname = {"2d": " in two dimensions", "3d": " in three dimensions"}.get(
        dims[0]["suffix"], "")
    header = (f"The R-tree GiST, quad-tree and k-d tree SP-GiST indexes of a {temp}"
              f"{dimname}, keyed by the {box} of the value. Under each index every "
              "operator of the class, with each right argument it declares, answers "
              "the rows a sequential scan gives, from a plan that probes the index"
              + (", and the search for the nearest values answers the distances a "
                 "sort gives." if dims[0].get("dist", True) and classdist else
                 ". The distance takes a value in two dimensions alone."
                 if classdist else "."))
    header = textwrap.fill(header, width=83, initial_indent="-- ",
                           subsequent_indent="-- ")
    counts = "\n".join(f"SELECT COUNT(*) FROM tbl_{stem}_idx;" for stem in stems)
    drops = "\n".join(f"DROP TABLE tbl_{stem}_{t};" for stem in stems
                      for t in {"stbox": ("geo", "span", "spanset", "xbox", "box"),
                                "tbox": ("span", "spanset", "vspan", "xbox", "box")}.get(
                                    box, ("span", "spanset")) + ("val", "src", "idx"))
    sameq = (test.get("sameq") or "").replace("{TEMP}", temp)
    scan, index = ((" AS rows_scan", " AS rows_index") if test.get("labels")
                   else ("", ""))
    same = "" if not withsame else "\n".join([
        "-- Every row carries the same value, so a split of the quad-tree finds keys that",
        "-- are all equal",
        f"CREATE TEMP TABLE tbl_{temp}_allthesame AS",
        "SELECT k, " + (test.get("sameexpr")
                        or f"{temp}({sub['base']} '{test['same']}', t)") + " AS temp",
        "FROM tbl_tstzspan_big;",
        f"CREATE INDEX tbl_{temp}_allthesame_quadtree ON tbl_{temp}_allthesame "
        "USING spgist(temp);",
        f"SELECT COUNT(*){scan} FROM tbl_{temp}_allthesame WHERE temp && {sameq};",
        "SET enable_seqscan = off;",
        f"SELECT pg_temp.test_probes_index('SELECT COUNT(*) FROM tbl_{temp}_allthesame "
        f"WHERE temp && {sameq.replace(q, q * 2)}') AS probe;",
        f"SELECT COUNT(*){index} FROM tbl_{temp}_allthesame WHERE temp && {sameq};",
        "RESET enable_seqscan;",
        f"DROP TABLE tbl_{temp}_allthesame;"])
    # The column of boxes, queried by the members of the box family over the
    # type in their order, its nearest approach distance last
    fmembers = re.findall(rf"OPERATOR +(\d+) +(\S+) \({box}, {temp}\)( FOR ORDER BY)?",
                          render_boxmembers("gist", sub)) if withcol else []
    axis = {str(s["num"]): s["axis"] for s in mf.get("boxstrategies", [])}
    # The values of the column are those of this file's dimension, the last
    # one with a distance since its queries end with the nearest boxes; the z
    # axis only where they have Z
    colstem = stems[0]
    ops = [m for m in fmembers if axis.get(m[0]) != "ever"
           and (axis.get(m[0]) != "z" or dims[0].get("z"))]
    s = f"{box}_{temp}"
    ans, ind = [], []
    for i, (num, op, order) in enumerate([m for m in ops if not m[2]], 1):
        ans.append(f"    SELECT {i}, (SELECT count(*) FROM tbl_{s} WHERE b {op} q) "
                   f"FROM tbl_{temp}_q")
        ind.append(f"    ({i}, 'SELECT count(*) FROM tbl_{s} WHERE b {op} "
                   f"(SELECT q FROM tbl_{temp}_q LIMIT 1)'),")
    n = len(ans) + 1
    # The nearest boxes where the box family orders by a distance to the type
    if any(m[2] for m in ops):
        ans.append(f"    SELECT {n}, (SELECT sum(k) FROM (SELECT k FROM tbl_{s}\n"
                   f"      ORDER BY b |=| q, k LIMIT 5) s) FROM tbl_{temp}_q) t(o, c);")
        ind.append(f"    ({n}, 'SELECT k FROM tbl_{s} ORDER BY b |=| "
                   f"(SELECT q FROM tbl_{temp}_q LIMIT 1) LIMIT 5')) t(o, query);")
    elif ans:
        ans[-1] += ") t(o, c);"
        ind[-1] = ind[-1][:-1] + ") t(o, query);"
    listed = [m[1] for m in ops if not m[2]] + [m[1] for m in ops if m[2]]
    col = "\n".join([
        "-" * 79,
        f"-- A column of {box} values indexed by GiST, quad-tree and k-d tree answers the",
        f"-- queries of a {temp} as the scan does: {', '.join(listed)}",
        "-" * 79, "",
        f"CREATE TEMP TABLE tbl_{s} AS",
        f"SELECT k, temp::{box} AS b FROM tbl_{colstem} WHERE temp IS NOT NULL;",
        f"CREATE TEMP TABLE tbl_{temp}_q AS",
        f"SELECT temp AS q FROM tbl_{colstem} WHERE temp IS NOT NULL ORDER BY k LIMIT 3;",
        f"CREATE FUNCTION pg_temp.{s}_answers() RETURNS text AS $$",
        "  SELECT string_agg(coalesce(c::text, 'null'), ',' ORDER BY o) FROM (",
        "\n    UNION ALL\n".join(ans),
        "$$ LANGUAGE SQL;",
        f"CREATE FUNCTION pg_temp.{s}_probes_index(query text)",
        "RETURNS boolean LANGUAGE plpgsql AS $$", "DECLARE", "  line text;", "BEGIN",
        "  FOR line IN EXECUTE 'EXPLAIN (COSTS OFF) ' || query LOOP",
        "    IF line LIKE '%Index Cond%' OR line LIKE '%Order By%' THEN",
        "      RETURN true;", "    END IF;", "  END LOOP;", "  RETURN false;", "END;",
        "$$;",
        f"CREATE FUNCTION pg_temp.{s}_indexed() RETURNS text AS $$",
        f"  SELECT string_agg(CASE WHEN pg_temp.{s}_probes_index(query) THEN 't' "
        "ELSE 'f' END, '' ORDER BY o)",
        "  FROM (VALUES", "\n".join(ind), "$$ LANGUAGE SQL;",
        f"CREATE TEMP TABLE tbl_{s}_seq AS SELECT pg_temp.{s}_answers() AS a;",
        f"SELECT a FROM tbl_{s}_seq;", "SET enable_seqscan = off;",
        f"CREATE INDEX tbl_{s}_gist_idx ON tbl_{s} USING gist(b);",
        f"SELECT pg_temp.{s}_indexed(), pg_temp.{s}_answers() = a", f"FROM tbl_{s}_seq;",
        f"DROP INDEX tbl_{s}_gist_idx;",
        f"CREATE INDEX tbl_{s}_quad_idx ON tbl_{s} USING spgist(b);",
        f"SELECT pg_temp.{s}_indexed(), pg_temp.{s}_answers() = a", f"FROM tbl_{s}_seq;",
        f"DROP INDEX tbl_{s}_quad_idx;",
        f"CREATE INDEX tbl_{s}_kd_idx ON tbl_{s}", f"  USING spgist(b {box}_kdtree_ops);",
        f"SELECT pg_temp.{s}_indexed(), pg_temp.{s}_answers() = a", f"FROM tbl_{s}_seq;",
        "RESET enable_seqscan;",
        f"DROP TABLE tbl_{s}, tbl_{temp}_q, tbl_{s}_seq;",
        f"DROP FUNCTION pg_temp.{s}_indexed(), pg_temp.{s}_answers(), "
        f"pg_temp.{s}_probes_index(text);", ""])
    noidx = next(qr for label, qr, c in rows if label.endswith(f" {box}"))
    text = read_template("indextest.sql.tmpl")
    # The tables of the setup scripts the queries of the family index, copied
    # into the session, since every test reads them and an index on them would
    # change the plans of the other tests
    extra = (test.get("extra") or "") if which == 0 else ""
    shadows = sorted(set(re.findall(r"CREATE INDEX \w+ ON (tbl_\w+)", extra)))
    shadowtext = ("".join(
        ["-- This test creates its indexes on copies of the tables of the setup scripts,\n",
         "-- which hide those tables in its session: every test reads them, and an\n",
         "-- index on them would change the plans of the other tests.\n"]
        + [f"CREATE TEMP TABLE {t} AS TABLE {t};\nANALYZE {t};\n" for t in shadows]
        + ["\n"]) if shadows else "")
    for k, v in (("{HEADER}", header), ("{SHADOWS}", shadowtext), ("{TABLES}", tables),
                 ("{COUNTS}", counts),
                 ("{DROPS}", drops),
                 ("{ROWS}", "\n".join(f"INSERT INTO test_{temp}_idx(op, no_idx) VALUES "
                                      f"('{label}', ({qr}){c});" for label, qr, c in rows)),
                 ("{NOIDXQUERY}", noidx.replace(q, q * 2)), ("{BLOCKS}", blocks),
                 ("{EXTRA}", (test.get("extra") or "") if which == 0 else ""),
                 ("{ALLTHESAME}", same if withsame else ""),
                 ("{STBOXCOL}", col if withcol else ""), ("{TEMP}", temp),
                 ("{BASE}", sub["base"]),
                 ("{SRID}", str(test.get("srid", "")))):
        text = text.replace(k, v)
    return text


def mest_classes_of(temp: str):
    """The box type, the splits and the extraction stem of the multi-entry
    classes of the temporal type `temp`, as #main gathers the partners of a box
    type stating `mestsplits` and the subtype families over the spatiotemporal
    box stating theirs, or None where the type has no such class"""
    mf = load_manifest()
    for bt in mf.get("boxtypes", []):
        oc = bt.get("opclasses") or {}
        if not oc.get("mestsplits") or _ever_overlaps_box(temp) != bt["box"]:
            continue
        for part in oc.get("partners") or []:
            if part["type"] == temp:
                return (bt, part.get("mestsplits") or oc["mestsplits"],
                        part.get("meststem") or oc["meststem"],
                        part.get("opnames") or {})
        if bt["box"] == "stbox":
            for sub in mf.get("subtypes", []):
                if sub["temp"] == temp and sub.get("mestsplits"):
                    return (bt, sub["mestsplits"],
                            sub.get("meststem") or oc["meststem"], {})
    return None


def mest_indextest_file(path: str) -> str:
    """The multi-entry index test of the index test `path`:
    `mobilitydb/test/<fam>/sql/nnn_<temp>_indexes<d>_tbl.sql` becomes
    `mobilitydb/test/mest/sql/nnn_<temp>_mest<d>_tbl.sql`, run where the access
    methods of mest are installed"""
    name = path.rsplit("/", 1)[1].replace("_indexes", "_mest", 1)
    return "mobilitydb/test/mest/sql/" + name


# The fixture table of a type of the sets and span sets, or of their base or
# span type, `tbl_<name>(k, <column>)`, its column named by the base type
_VALUE_FIXTURES = (("bigint", "b"), ("int", "i"), ("float", "f"), ("date", "d"),
                   ("tstz", "t"), ("timestamptz", "t"))
_VALUE_BASES = {"integer": "int", "bigint": "bigint", "float": "float",
                "date": "date", "timestamptz": "timestamptz"}


def _value_fixture(typ: str) -> tuple:
    """The fixture table of the type `typ` and its column"""
    name = _VALUE_BASES.get(typ, typ)
    col = next(c for pfx, c in _VALUE_FIXTURES if name.startswith(pfx))
    return f"tbl_{name}", col


# The control of the multi-entry tests: for one type of each kind of key, the
# class of its segment split and a control class, the same class with the
# consistent method of the single-entry class, which reads a key as if it were
# the whole value and so answers some operators wrongly. The test, written
# with the template and the comparison of every multi-entry test, passes only
# if the comparison notices the control (MEST_CONTROL_TEST)
MEST_CONTROL_TYPES = (
    ("tbool", "mobilitydb/mest/temporal/043_temporal_mgist.in.sql", "temp"),
    ("tgeompoint", "mobilitydb/mest/geo/073_tpoint_mgist.in.sql", "temp"),
    ("intspanset", "mobilitydb/mest/temporal/012_spanset_mgist.in.sql", "i"))
MEST_CONTROL_TEST = "mobilitydb/test/mest/sql/000_mest_control_tbl.sql"
# The fixture of a right argument of a control row, `tbl_<name>(k, <column>)`,
# and the strategies its values cannot take, those of the z axis, the fixture of
# a temporal point having two dimensions
_CONTROL_FIXTURES = {"tbool": ("tbool", "temp"), "tgeompoint": ("tgeompoint", "temp"),
                     "tstzspan": ("tstzspan", "t"), "stbox": ("stbox", "b"),
                     "intspanset": ("intspanset", "i"), "intspan": ("intspan", "i"),
                     "integer": ("int", "i")}
_CONTROL_SKIPPED = {32, 33, 34, 35}


def render_mestcontroltest() -> str:
    """The control of the multi-entry tests, templates/mestindextest.sql.tmpl
    filled once per type of #MEST_CONTROL_TYPES: the class of the segment
    split of the R-tree, as the generated file of the type writes it, and its
    control, the same class whose consistent method is that of the single-
    entry class, each answering every member of the class with a right
    argument of a fixture, the distance left out, a column each; the rows of
    the control differing from the scan are the expected output"""
    q = "'"
    parts = []
    for typ, path, col in MEST_CONTROL_TYPES:
        text = (ROOT / path).read_text()
        cls = re.search(rf"CREATE OPERATOR CLASS {typ}_mrtree_segsplit_ops\n.*?;\n",
                        text, re.S).group(0)
        control = (cls.replace(f"{typ}_mrtree_segsplit_ops",
                               f"{typ}_mrtree_control_ops", 1)
                   .replace("_mgist_consistent(", "_gist_consistent(", 1))
        rows = []
        for st, op, right in re.findall(
                rf"^  OPERATOR +(\d+) +(\S+) \({typ}, (\w+)\),?$", cls, re.M):
            if right not in _CONTROL_FIXTURES or int(st) in _CONTROL_SKIPPED:
                continue
            rtbl, rcol = _CONTROL_FIXTURES[right]
            rows.append((f"{op} {right}",
                         f"SELECT COUNT(*) FROM tbl_{typ}_idx t1, tbl_{rtbl} t2 "
                         f"WHERE t1.{col} {op} t2.{rcol}"))
        cols = [("rtree_seg", f"{typ}_mrtree_segsplit_ops"),
                ("control", f"{typ}_mrtree_control_ops")]
        blocks = []
        for c, opclass in cols:
            b = ["-" * 79, "",
                 f"CREATE INDEX tbl_{typ}_idx_{c} ON tbl_{typ}_idx",
                 f"  USING mgist({col} {opclass});",
                 "SET enable_seqscan = off;", "SET enable_hashjoin = off;",
                 "SET enable_mergejoin = off;", "SET enable_sort = off;"]
            for label, query in rows:
                b += [f"UPDATE test_{typ}_mest SET {c}_idx = ({query})::text,",
                      f"  {c}_probe = pg_temp.test_probes_index("
                      f"'{query.replace(q, q * 2)}')",
                      f"WHERE op = '{label}';"]
            b += ["RESET enable_seqscan;", "RESET enable_hashjoin;",
                  "RESET enable_mergejoin;", "RESET enable_sort;",
                  f"DROP INDEX tbl_{typ}_idx_{c};", ""]
            blocks.append("\n".join(b))
        header = textwrap.fill(
            f"The control of the multi-entry tests for a {typ}: the class of the "
            "segment split of the R-tree and its control, the same class whose "
            "consistent method is that of the single-entry class, which reads a "
            "key as the whole value. The rows printed are those where an index "
            "differs from the sequential scan: none of the class, and some of "
            "the control, which the comparison of every multi-entry test notices.",
            width=83, initial_indent="-- ", subsequent_indent="-- ")
        tables = (f"DROP TABLE IF EXISTS tbl_{typ}_idx;\n"
                  f"CREATE TEMP TABLE tbl_{typ}_idx AS TABLE tbl_{typ};\n"
                  f"ANALYZE tbl_{typ}_idx;\n\n" + control)
        part = read_template("mestindextest.sql.tmpl")
        for k, v in (("{HEADER}", header), ("{TABLES}", tables),
                     ("{COLUMNS}", ",\n".join(f"  {c}_idx text, {c}_probe boolean"
                                              for c, _ in cols)),
                     ("{ROWS}", "\n".join(f"INSERT INTO test_{typ}_mest(op, no_idx) "
                                          f"VALUES ('{label}', ({qr})::text);"
                                          for label, qr in rows)),
                     ("{BLOCKS}", "\n".join(blocks)[:-1]),
                     ("{COUNTS}", f"SELECT COUNT(*) FROM tbl_{typ}_idx;"),
                     ("{DIFFER}", " OR\n  ".join(f"no_idx IS DISTINCT FROM {c}_idx OR "
                                                 f"NOT {c}_probe" for c, _ in cols)),
                     ("{DROPS}", f"DROP TABLE tbl_{typ}_idx;\n"
                                 f"DROP OPERATOR FAMILY {typ}_mrtree_control_ops "
                                 "USING mgist;"),
                     ("{TEMP}", typ)):
            part = part.replace(k, v)
        parts.append(part)
    return "\n".join(parts)


# The multi-entry test of the temporal point clouds, every class of the GiST
# and SP-GiST files of the point clouds, its rows those of the class of the
# segment split of the R-tree with a right argument of a fixture
MEST_TPC_TYPES = ("tpcpoint", "tpcpatch")
MEST_TPC_FILES = ("mobilitydb/mest/pointcloud/439_tpc_mgist.in.sql",
                  "mobilitydb/mest/pointcloud/440_tpc_mspgist.in.sql")
MEST_TPC_TEST = "mobilitydb/test/mest/sql/439_tpc_mest_tbl.sql"
_TPC_FIXTURES = {"tpcpoint": ("tpcpoint", "temp"), "tpcpatch": ("tpcpatch", "temp"),
                 "tpcbox": ("tpcbox", "b"), "tstzspan": ("tstzspan", "t")}


def render_tpcmesttest() -> str:
    """The multi-entry test of the temporal point clouds,
    templates/mestindextest.sql.tmpl filled once per type of #MEST_TPC_TYPES as
    #render_mestindextest fills it: every member of the class of the segment
    split of the R-tree with a right argument of #_TPC_FIXTURES, the distance
    left out, answered by the scan and under the index of every class of
    #MEST_TPC_FILES, a column each"""
    q = "'"
    texts = [(ROOT / f).read_text() for f in MEST_TPC_FILES]
    parts = []
    for typ in MEST_TPC_TYPES:
        seg = re.search(rf"CREATE OPERATOR CLASS {typ}_mrtree_segsplit_ops\n.*?;\n",
                        texts[0], re.S).group(0)
        rows = []
        for st, op, right in re.findall(
                rf"^  OPERATOR +(\d+) +(\S+) \({typ}, (\w+)\),?$", seg, re.M):
            if right not in _TPC_FIXTURES:
                continue
            rtbl, rcol = _TPC_FIXTURES[right]
            rows.append((f"{op} {right}",
                         f"SELECT COUNT(*) FROM tbl_{typ}_idx t1, tbl_{rtbl} t2 "
                         f"WHERE t1.temp {op} t2.{rcol}"))
        cols = []
        for text, am in zip(texts, ("mgist", "mspgist")):
            for kind, split in re.findall(
                    rf"CREATE OPERATOR CLASS {typ}_m(rtree|quadtree|kdtree)_(\w+?)split_ops",
                    text):
                cols.append((f"{kind}_{split}", f"{typ}_m{kind}_{split}split_ops", am))
        blocks = []
        for c, opclass, am in cols:
            b = ["-" * 79, "",
                 f"CREATE INDEX tbl_{typ}_idx_{c} ON tbl_{typ}_idx",
                 f"  USING {am}(temp {opclass});",
                 "SET enable_seqscan = off;", "SET enable_hashjoin = off;",
                 "SET enable_mergejoin = off;", "SET enable_sort = off;"]
            for label, query in rows:
                b += [f"UPDATE test_{typ}_mest SET {c}_idx = ({query})::text,",
                      f"  {c}_probe = pg_temp.test_probes_index("
                      f"'{query.replace(q, q * 2)}')",
                      f"WHERE op = '{label}';"]
            b += ["RESET enable_seqscan;", "RESET enable_hashjoin;",
                  "RESET enable_mergejoin;", "RESET enable_sort;",
                  f"DROP INDEX tbl_{typ}_idx_{c};", ""]
            blocks.append("\n".join(b))
        header = textwrap.fill(
            f"The multi-entry R-tree mgist, quad-tree and k-d tree mspgist indexes "
            f"of a {typ}, keyed by the boxes of its pieces and of the whole value, "
            "one per split. Under each index every operator the class holds, with "
            "each right argument of a fixture, answers the rows a sequential scan "
            "gives, from a plan that probes the index.",
            width=83, initial_indent="-- ", subsequent_indent="-- ")
        tables = (f"DROP TABLE IF EXISTS tbl_{typ}_idx;\n"
                  f"CREATE TEMP TABLE tbl_{typ}_idx AS TABLE tbl_{typ};\n"
                  f"ANALYZE tbl_{typ}_idx;\n")
        part = read_template("mestindextest.sql.tmpl")
        for k, v in (("{HEADER}", header), ("{TABLES}", tables),
                     ("{COLUMNS}", ",\n".join(f"  {c}_idx text, {c}_probe boolean"
                                              for c, _, _ in cols)),
                     ("{ROWS}", "\n".join(f"INSERT INTO test_{typ}_mest(op, no_idx) "
                                          f"VALUES ('{label}', ({qr})::text);"
                                          for label, qr in rows)),
                     ("{BLOCKS}", "\n".join(blocks)[:-1]),
                     ("{COUNTS}", f"SELECT COUNT(*) FROM tbl_{typ}_idx;"),
                     ("{DIFFER}", " OR\n  ".join(f"no_idx IS DISTINCT FROM {c}_idx OR "
                                                 f"NOT {c}_probe" for c, _, _ in cols)),
                     ("{DROPS}", f"DROP TABLE tbl_{typ}_idx;"), ("{TEMP}", typ)):
            part = part.replace(k, v)
        parts.append(part)
    return "\n".join(parts)


def valuemest_test_files() -> list:
    """The multi-entry tests of the sets and span sets, as (type, the GiST class
    of the type, the test file)"""
    out = []
    for path in MEST_VALUE_FILES:
        if not path.endswith("_gist.in.sql"):
            continue
        nnn = path.rsplit("/", 1)[1].split("_", 1)[0]
        for base, typ in re.findall(
                r"(CREATE OPERATOR CLASS (\w+?)_rtree_ops\n.*?;\n)",
                (ROOT / path).read_text(), re.S):
            out.append((typ, base,
                        f"mobilitydb/test/mest/sql/{nnn}_{typ}_mest_tbl.sql"))
    return out


def render_valuemesttest(typ: str, base: str) -> str:
    """The multi-entry index test of the set or span set `typ` whose GiST class
    is `base`, templates/mestindextest.sql.tmpl filled as #render_mestindextest
    fills it: every member of #MEST_VALUE_STRATEGIES the class holds, with each
    right argument it declares, answered by the scan and under the index of
    each tree and split of #render_valuemestfile, a column each: the number of
    pairs of the fixture of `typ` and of the right argument it holds on"""
    tbl, col = _value_fixture(typ)
    q = "'"
    rows = []
    members = re.findall(rf"^  OPERATOR +(\d+) +(\S+) \({typ}, (\w+)\)( FOR ORDER BY)?",
                         base, re.M)
    left = next((op for st, op, right, _ in members
                 if st == "1" and right == typ), None)
    for st, op, right, order in members:
        if int(st) not in MEST_VALUE_STRATEGIES:
            continue
        rtbl, rcol = _value_fixture(right)
        label = f"{op} {right}"
        if not order:
            rows.append((label, f"SELECT COUNT(*) FROM {tbl}_idx t1, {rtbl} t2 "
                                f"WHERE t1.{col} {op} t2.{rcol}"))
            continue
        # A distance reads the three values nearest to each of five values of
        # the fixture of its right argument, as the distances they lie at;
        # where the right argument is the type, also those strictly left of
        # it, a scan ordered under a qual. A distance of floats is written to
        # 6 decimals, so the output reads the same under the libm of every
        # platform
        dist = f"t1.{col} {op} t2.{rcol}"
        dtext = (f"round(({dist})::numeric, 6)::text" if typ.startswith("float")
                 else f"({dist})::text")
        for qlabel, qual in (("", ""),) + (
                ((f"{left} ", f"WHERE t1.{col} {left} t2.{rcol} "),)
                if left and right == typ else ()):
            rows.append((f"{qlabel}{label}",
                         f"SELECT string_agg(s.d, ';' ORDER BY t2.k) FROM "
                         f"(SELECT * FROM {rtbl} WHERE {rcol} IS NOT NULL "
                         f"ORDER BY k LIMIT 5) t2, LATERAL (SELECT string_agg("
                         f"{dtext}, ',' ORDER BY "
                         f"t1.{col} {op} t2.{rcol}) AS d FROM (SELECT t1.{col} "
                         f"FROM {tbl}_idx t1 {qual}ORDER BY t1.{col} {op} "
                         f"t2.{rcol} LIMIT 3) t1) s"))
    cols = [(kind, split) for kind in TEMPOPCLASS_KINDS for split in MEST_VALUE_SPLITS]
    blocks = []
    for kind, split in cols:
        am = "mgist" if TEMPOPCLASS_KINDS[kind] == "gist" else "mspgist"
        c = f"{kind}_{split}"
        b = ["-" * 79, "",
             f"CREATE INDEX {tbl}_idx_{c} ON {tbl}_idx",
             f"  USING {am}({col} {typ}_m{kind}_{split}split_ops);",
             "SET enable_seqscan = off;", "SET enable_hashjoin = off;",
             "SET enable_mergejoin = off;", "SET enable_sort = off;"]
        for label, query in rows:
            b += [f"UPDATE test_{typ}_mest SET {c}_idx = ({query})::text,",
                  f"  {c}_probe = pg_temp.test_probes_index("
                  f"'{query.replace(q, q * 2)}')",
                  f"WHERE op = '{label}';"]
        b += ["RESET enable_seqscan;", "RESET enable_hashjoin;",
              "RESET enable_mergejoin;", "RESET enable_sort;",
              f"DROP INDEX {tbl}_idx_{c};", ""]
        blocks.append("\n".join(b))
    header = textwrap.fill(
        f"The multi-entry R-tree mgist, quad-tree and k-d tree mspgist indexes of a "
        f"{typ}, keyed by the spans of its "
        f"{'components' if 'spanset' in typ else 'elements'}, one per split "
        f"({', '.join(MEST_VALUE_SPLITS)}). Under each index every operator the "
        "class holds, with each right argument it declares, answers the rows a "
        "sequential scan gives, from a plan that probes the index.",
        width=83, initial_indent="-- ", subsequent_indent="-- ")
    tables = (f"DROP TABLE IF EXISTS {tbl}_idx;\n"
              f"CREATE TEMP TABLE {tbl}_idx AS TABLE {tbl};\n"
              f"ANALYZE {tbl}_idx;\n")
    text = read_template("mestindextest.sql.tmpl")
    for k, v in (("{HEADER}", header), ("{TABLES}", tables),
                 ("{COLUMNS}", ",\n".join(f"  {k}_{s}_idx text, {k}_{s}_probe boolean"
                                          for k, s in cols)),
                 ("{ROWS}", "\n".join(f"INSERT INTO test_{typ}_mest(op, no_idx) VALUES "
                                      f"('{label}', ({qr})::text);"
                                      for label, qr in rows)),
                 ("{BLOCKS}", "\n".join(blocks)[:-1]),
                 ("{COUNTS}", f"SELECT COUNT(*) FROM {tbl}_idx;"),
                 ("{DIFFER}", " OR\n  ".join(f"no_idx IS DISTINCT FROM {k}_{s}_idx OR "
                                             f"NOT {k}_{s}_probe" for k, s in cols)),
                 ("{DROPS}", f"DROP TABLE {tbl}_idx;"), ("{TEMP}", typ)):
        text = text.replace(k, v)
    return text


def render_mestindextest(test: dict, sub: dict, which: int = 0) -> str | None:
    """The multi-entry index test of the subtype `sub` over the values of the
    dimension `which` of its entry `test` of manifest.d/indextests.yaml,
    templates/mestindextest.sql.tmpl filled as #render_indextest fills its
    template: the rows #_indextest_rows takes from the multi-entry class
    #render_mestopclass writes, answered by the scan and under the index of
    each tree and split, a column each, with the tables #_indextest_tables
    writes. None where the type has no multi-entry class or the dimension has
    no ever and always overlaps"""
    mc = mest_classes_of(sub["temp"])
    if not mc:
        return None
    bt, splits, stem, opnames = mc
    mf = load_manifest()
    temp, q, box = sub["temp"], "'", bt["box"]
    valspan = next((p.get("valspan") for p in
                    (bt.get("opclasses") or {}).get("partners") or []
                    if p["type"] == temp), None)
    cls = render_mestopclass(temp, bt, "rtree", splits[0],
                             mf.get("boxstrategies", []), opnames, stem)
    alldims = test.get("dims") or [{"suffix": "", "offset": test["offset"],
                                    "copies": test["copies"],
                                    "srcfilter": test["srcfilter"]}]
    d = alldims[which]
    if not d.get("ever", True):
        return None
    tstem = temp + d["suffix"]
    rows = _indextest_rows(temp, box, cls, mf, tstem, "", bool(d.get("z")),
                           d.get("dist", True) and "|=|" in cls, True, opnames,
                           valspan, distround=True)
    if not rows:
        return None
    boxkw = "GEODSTBOX" if sub.get("geodetic_target") or \
        test.get("base") == "geography" else "STBOX"
    tables = _indextest_tables(tstem, d, test.get("srid"), boxkw, box, valspan,
                               test.get("base"))
    # A test states, per dimension, the options of the tile split fitting its
    # fixtures, or false to leave the split out (manifest.d/indextests.yaml)
    mesttile = (test.get("mesttiles") or {}).get(d["suffix"])
    splits = [s for s in splits if not (s == "tile" and mesttile is False)]
    cols = [(kind, split) for kind in TEMPOPCLASS_KINDS for split in splits]
    out = []
    for kind, split in cols:
        am = "mgist" if TEMPOPCLASS_KINDS[kind] == "gist" else "mspgist"
        c = f"{kind}_{split}"
        opts = f"({mesttile})" if split == "tile" and isinstance(mesttile, str) \
            else ""
        b = ["-" * 79, "",
             f"CREATE INDEX tbl_{tstem}_idx_{c} ON tbl_{tstem}_idx",
             f"  USING {am}(temp {temp}_m{kind}_{split}split_ops{opts});",
             "SET enable_seqscan = off;", "SET enable_hashjoin = off;",
             "SET enable_mergejoin = off;", "SET enable_sort = off;"]
        for label, query, cast in rows:
            b += [f"UPDATE test_{temp}_mest SET {c}_idx = ({query}){cast},",
                  f"  {c}_probe = pg_temp.test_probes_index("
                  f"'{query.replace(q, q * 2)}')",
                  f"WHERE op = '{label}';"]
        b += ["RESET enable_seqscan;", "RESET enable_hashjoin;",
              "RESET enable_mergejoin;", "RESET enable_sort;",
              f"DROP INDEX tbl_{tstem}_idx_{c};", ""]
        out.append("\n".join(b))
    dimname = {"2d": " in two dimensions", "3d": " in three dimensions"}.get(
        d["suffix"], "")
    header = (f"The multi-entry R-tree mgist, quad-tree and k-d tree mspgist indexes "
              f"of a {temp}{dimname}, keyed by the {box}es of the pieces of the "
              f"value, one per split ({', '.join(splits)}). Under each index the ever "
              "and always overlaps, with each right argument they declare, answer the "
              "rows a sequential scan gives, from a plan that probes the index.")
    header = textwrap.fill(header, width=83, initial_indent="-- ",
                           subsequent_indent="-- ")
    drops = "\n".join(f"DROP TABLE tbl_{tstem}_{t};"
                      for t in {"stbox": ("geo", "span", "spanset", "xbox", "box"),
                                "tbox": ("span", "spanset", "vspan", "xbox", "box")}.get(
                                    box, ("span", "spanset")) + ("val", "src", "idx"))
    text = read_template("mestindextest.sql.tmpl")
    for k, v in (("{HEADER}", header), ("{TABLES}", tables),
                 ("{COLUMNS}", ",\n".join(f"  {k}_{s}_idx text, {k}_{s}_probe boolean"
                                          for k, s in cols)),
                 ("{ROWS}", "\n".join(f"INSERT INTO test_{temp}_mest(op, no_idx) VALUES "
                                      f"('{label}', ({qr}){c});"
                                      for label, qr, c in rows)),
                 ("{BLOCKS}", "\n".join(out)[:-1]),
                 ("{COUNTS}", f"SELECT COUNT(*) FROM tbl_{tstem}_idx;"),
                 ("{DIFFER}", " OR\n  ".join(f"no_idx IS DISTINCT FROM {k}_{s}_idx OR "
                                             f"NOT {k}_{s}_probe" for k, s in cols)),
                 ("{DROPS}", drops), ("{TEMP}", temp)):
        text = text.replace(k, v)
    return text


def render(behaviour: str, sub: dict) -> str:
    if behaviour == "compops":
        # compops is not a flat {TOKEN}-substitution template like the other
        # subtypes behaviours: it is the shared, DATA-driven engine defined below
        # (render_compops_body), fed a one-pair spec built from this subtype's own
        # base/temp/basesym/brief fields — the same engine the multi-pair
        # `compops_families:` entries (temporal, tgeo, tpoint) use.
        return generated(render_compops_body(
            _compops_spec_from_subtype(sub)), "compops.sql.tmpl")
    # `knn`: the class of the family has a nearest approach distance, so its
    # GiST file declares the `{TEMP}_gist_distance` support function that
    # FUNCTION 8 of the class names; it is read from the axes the class is
    # rendered on (#render_tempopclass), never stated by hand.
    tmpl = apply_conditionals(read_template(f"{behaviour}.sql.tmpl"),
                              {**sub, "knn": "dist" in (sub.get("boxmembers") or [])})
    # The topological section of a subtype ends with the time distance of its
    # temporal type to a timestamptz span and span set, as the temporal-by-box
    # SQL of #render_tempbox_sql ends each temporal type with it
    if behaviour == "topops":
        rule = "/*****************************************************************************/\n"
        assert tmpl.endswith(rule)
        tmpl = (tmpl[:-len(rule)] + read_template("timedist.sql.tmpl")
                .replace("{OTHER}", "{TEMP}").replace("{CSIDE}", "temporal")
                + "\n" + rule)
    # `cellToBoundary` is a slot of the DggsCellOps descriptor, so it is one bare
    # polymorphic name overloaded by argument type across every cell-index family.
    boundary = "cellToBoundary"
    # Capitalized base = the C-symbol stem for the scalar base::stbox cast
    # (Cbuffer_to_stbox, Pose_to_stbox, Npoint_to_stbox — all base.capitalize()).
    # Families whose C symbol does not follow that rule override it via `cbase`.
    cbase = sub.get("cbase", sub["base"].capitalize())
    # Symbol stem of the base-value comparison C wrappers (Ever_eq_<basesym>_<temp>).
    # It equals the SQL base type for every family EXCEPT trgeometry, whose base
    # comparison is against a `geometry` (SQL type) but whose wrapper stem is `geo`.
    basesym = sub.get("basesym", sub["base"])
    # The spatial-relationship delegation converts each operand to tgeometry. A
    # cell index converts via its boundary function (`{BOUNDARY}(@N@)::tgeometry`),
    # a temporal pose via the tgeompoint cast chain (`@N@::tgeompoint::tgeometry`).
    # `convert` is the per-operand conversion with `@N@` for the operand position.
    convert = sub.get("convert", "@extschema@.{BOUNDARY}(@N@)::@extschema@.tgeometry")
    cv1 = convert.replace("{BOUNDARY}", boundary).replace("@N@", "$1")
    cv2 = convert.replace("{BOUNDARY}", boundary).replace("@N@", "$2")
    # The template carries the file comment; a family states the @details of a
    # behaviour's file under `details`, its {TEMP}/{BOUNDARY} placeholders
    # resolved before the prose is laid out.
    details = (sub.get("details") or {}).get(behaviour)
    if details:
        details = details.replace("{TEMP}", sub["temp"]).replace("{BOUNDARY}", boundary)
    body = (tmpl.replace("{DETAILS}\n", details_lines(details))
                .replace("{BOXMEMBERS}", render_boxmembers(behaviour, sub)
                         if behaviour in BOXMEMBER_CLASSES else ""))
    for kind in TEMPOPCLASS_KINDS:
        token = "{TEMPOPCLASS_" + kind.upper() + "}"
        if token in body:
            body = body.replace(token, render_family_tempopclass(kind, sub))
    body = (body.replace("{TEMP}", sub["temp"])
                .replace("{SET}", sub.get("set", sub["base"] + "set"))
                .replace("{BASESYM}", basesym)
                .replace("{BASE}", sub["base"])
                .replace("{CBASE}", cbase)
                .replace("{BRIEF}", sub["brief"])
                .replace("{CV1}", cv1)
                .replace("{CV2}", cv2)
                .replace("{SEL}", subtype_selectivity(sub))
                .replace("{GEO}", "geography" if sub.get("geodetic_target") else "geometry")
                .replace("{BOUNDARY}", boundary))
    return generated(_geography_twins(body, sub.get("geography")),
                     f"{behaviour}.sql.tmpl")


# --- C boxops (box-type axis) --------------------------------------------
# The bounding-box topological operator wrappers are generated per BOX TYPE
# (stbox/tbox/tstzspan/tpcbox) into the region between these markers, which live
# inside a hand-written .c file that also holds non-generated helpers (trajectory
# tiling, NAD, ...). Only the marked region is owned by the generator.
def _boxops_markers(box: str):
    """BEGIN/END markers keyed by box type, so one file can host several
    generated regions (temporal_boxops.c holds both tstzspan and tbox)."""
    begin = (f"/* GENERATED-BOXOPS-BEGIN {box} — tools/codegen/inherited/generate.py "
             "from templates/boxops.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxtypes.yaml and re-run. */\n")
    return begin, f"/* GENERATED-BOXOPS-END {box} */\n"
# The template defines one implementation per OP (overlaps/contains/contained/
# same/adjacent) as three "direction kinds", reused across every box type:
#   0 = box-first    Boxop_{BOX}_{TSIDE}   dispatch {DISPBOX}  (INVERT)
#   1 = tside-first  Boxop_{TSIDE}_{BOX}   dispatch {DISPBOX}  (INVERT_NO)
#   2 = tside-tside  Boxop_{TSIDE}_{TSIDE} dispatch {DISPTT}
# A box type is a LIST of directions. A plain box (stbox/tpcbox/tstzspan) has the
# three template directions. A composite box (tbox) whose value dimension is a
# span<T> prepends a `valspan` sub-block — its 2 box-directions (numspan_tnumber,
# tnumber_numspan) dispatch on span primitives — before its own 3 box-directions.
# This is the single generation mechanism for {tstzspan, stbox, tpcbox, tbox, …}.


def _boxops_blocks():
    """boxops.c.tmpl split on blank lines: [header], 3 dispatchers (kinds 0/1/2),
    then per op [banner, wrap0, wrap1, wrap2], [trailer]. Roundtrips exactly."""
    blocks = read_template("boxops.c.tmpl").split("\n\n")
    header, trailer = blocks[0], blocks[-1]
    dispatch = blocks[1:4]
    ops = [(blocks[4 + i * 4], blocks[5 + i * 4:8 + i * 4]) for i in range(5)]
    return header, dispatch, ops, trailer


def _boxops_directions(bt: dict) -> list:
    """Ordered directions for a box type: an optional value-span sub-block (kinds
    0,1 on span primitives) followed by the box's own 3 directions (kinds 0,1,2)."""
    dirs = []
    vs = bt.get("valspan")
    if vs:
        dirs += [{**vs, "kind": k} for k in (0, 1)]
    # a span box's span set (`spansetside`), read through its bounding span
    ss = bt.get("spansetside")
    if ss:
        dirs += [{**ss, "kind": k} for k in (0, 1)]
    dirs += [{**bt, "kind": k} for k in (0, 1, 2)]
    return dirs


def _boxops_sub(fragment: str, d: dict, bt: dict, op: str = "") -> str:
    """Substitute the per-direction tokens into one template block. {PRIM} is the
    box name for a self-contained box (overlaps_stbox_stbox) but differs for a
    span<T> instance (overlaps_span_span for tstzspan/numspan) — defaults to box.
    {SQLFN} names the SQL functions the wrapper backs through #_possqlfn, which
    names those of a position wrapper (spanOverlaps, tboxOverlaps, stboxOverlaps,
    tpcboxOverlaps for a time-span direction)."""
    vals = {
        "SQLFN": _possqlfn({"op": op}, d, bt) if op else "",
        "BOX": d["box"], "BOXC": d["boxc"], "GETARG": d["getarg"],
        # the C type of the operand, when it is not the type the kernel takes (a
        # span set read through its bounding span), and its release when it is
        # of variable length
        "ARGC": d.get("argc", d["boxc"]),
        "FREEBOX0": "\n  PG_FREE_IF_COPY(box, 0);" if d.get("argc") else "",
        "FREEBOX1": "\n  PG_FREE_IF_COPY(box, 1);" if d.get("argc") else "",
        "PRIM": d.get("prim", d["box"]),
        "DISPBOX": d.get("dispbox", ""), "DISPTT": d.get("disptt", bt.get("disptt", "")),
        "BOXDESC": d.get("boxdesc", bt["boxdesc"]),
        "BOXDESCPL": d.get("boxdescpl", bt["boxdescpl"]),
        "TSIDE": bt["tside"], "VALDESC": bt["valdesc"], "INGROUP": bt["ingroup"],
    }
    for k, v in vals.items():
        fragment = fragment.replace("{" + k + "}", v)
    return fragment


def render_boxops(bt: dict) -> str:
    header, dispatch, ops, trailer = _boxops_blocks()
    dirs = _boxops_directions(bt)
    out = [header]
    out += [_boxops_sub(dispatch[d["kind"]], d, bt) for d in dirs]
    for banner, wraps in ops:
        out.append(banner)
        op = re.search(r"^ \* (\w+)$", banner, re.M).group(1).capitalize()
        out += [_boxops_sub(wraps[d["kind"]], d, bt, op) for d in dirs]
    out.append(trailer)
    return "\n\n".join(out)


def splice_boxops(filetext: str, box: str, rendered: str) -> str:
    """Replace the text strictly between the box's BEGIN/END markers with `rendered`."""
    begin, end = _boxops_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def extract_boxops(filetext: str, box: str) -> str:
    """Return the current text between the box's BEGIN/END markers (for --validate)."""
    begin, end = _boxops_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[b:e]


# --- C posops (box-type axis) --------------------------------------------
# The bounding-box position operator wrappers (<<, &<, ..., #&>) are generated per
# BOX TYPE into the region between these markers, over the three directions of the
# boxops region and through its Boxop_* dispatchers. A box type carries the
# operations of the axes it lists in `posaxes` (manifest.d/boxposops.yaml gives each
# operation its axis), so a box without Z has no front/back wrappers. The region
# lives in `posfile`, the box type's boxops file unless it names another.
def _posops_c_markers(box: str):
    """BEGIN/END markers of a box type's position wrappers."""
    begin = (f"/* GENERATED-POSOPS-BEGIN {box} — tools/codegen/inherited/generate.py "
             "from templates/posops.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxtypes.yaml and re-run. */\n")
    return begin, f"/* GENERATED-POSOPS-END {box} */\n"


def _posops_c_blocks():
    """posops.c.tmpl split on blank lines: [header], then per direction kind 0/1/2 a
    [banner, wrapper] pair, then [trailer]. Roundtrips exactly.
    # BINDING-HEADER-PARSE-OK: reads the generator's own posops.c.tmpl template, as
    # _boxops_blocks reads boxops.c.tmpl; this is the inherited generator emitting
    # MobilityDB C regions, not a catalog-consuming binding."""
    blocks = read_template("posops.c.tmpl").split("\n\n")
    return blocks[0], [(blocks[1 + 2 * k], blocks[2 + 2 * k]) for k in range(3)], blocks[-1]


def _wrap_doc(text: str, width: int = 80) -> str:
    """Rewrap every doc-comment prose line longer than `width` at a word boundary, the
    continuation opening with ' * ' as the hand-written blocks do. A tag line other
    than @brief (an @sqlfn naming several SQL functions) stays whole, as the tag
    readers take it as one line."""
    out = []
    for line in text.split("\n"):
        while len(line) > width and line.startswith(" * ") and \
                (line.startswith(" * @brief") or not line.startswith(" * @")):
            cut = line.rfind(" ", 3, width + 1)
            if cut <= 3:
                break
            out.append(line[:cut])
            line = " * " + line[cut + 1:]
        out.append(line)
    return "\n".join(out)


def posfile(bt: dict) -> str:
    """The file holding a box type's position wrappers."""
    return bt.get("posfile", bt["file"])


def _posops_directions(bt: dict) -> list:
    """Ordered directions of a box type's position wrappers, as _boxops_directions
    orders its topological ones: the value-span sub-block (kinds 0 and 1) when it
    lists axes of its own, then the box's three directions (kinds 0, 1 and 2)."""
    dirs = []
    vs = bt.get("valspan")
    if vs and vs.get("posaxes"):
        dirs += [{**vs, "kind": k} for k in (0, 1)]
    # a span box's span set (`spansetside`), read through its bounding span
    ss = bt.get("spansetside")
    if ss and ss.get("posaxes"):
        dirs += [{**ss, "kind": k} for k in (0, 1)]
    dirs += [{**bt, "kind": k} for k in (0, 1, 2)]
    return dirs


def _poskernel(o: dict, d: dict, ops: list) -> str:
    """The operation whose kernel a wrapper calls: its own, or, on an axis the
    direction's `posprimaxes` maps (a span names its one dimension x, so tstzspan maps
    t to x), the operation in the same place on the mapped axis (before -> left)."""
    target = d.get("posprimaxes", {}).get(o["axis"])
    if not target:
        return o["op"]
    own = [p["op"] for p in ops if p["axis"] == o["axis"]]
    return [p["op"] for p in ops if p["axis"] == target][own.index(o["op"])]


def _possqlfn(o: dict, d: dict, bt: dict) -> str:
    """The @sqlfn of a wrapper: <class><Op>() of the box type's SQL class, or, for a
    direction with a box operand, of each class its `possqlclasses` lists, the SQL
    functions over that box the wrapper backs."""
    classes = (d.get("possqlclasses") if d["kind"] != 2 else None) or \
        [bt.get("sqlclass", bt["box"])]
    return ", ".join(f"{c}{o['op']}()" for c in classes)


def render_posops_c(bt: dict, ops: list) -> str:
    """The position wrappers of a box type: per direction, its banner and one wrapper
    per operation of the axes the direction lists."""
    header, kinds, trailer = _posops_c_blocks()

    def sub(fragment: str, vals: dict) -> str:
        for k, v in vals.items():
            fragment = fragment.replace("{" + k + "}", v)
        return fragment

    out = [header]
    for d in _posops_directions(bt):
        banner, wrapper = kinds[d["kind"]]
        vals = {"BOX": d["box"], "TSIDE": bt["tside"], "PRIM": d.get("prim", d["box"]),
                "BOXDESC": d.get("boxdesc", bt["boxdesc"]), "VALDESC": bt["valdesc"],
                "POSGROUP": bt["posgroup"]}
        out.append(sub(banner, vals))
        out += [_wrap_doc(sub(wrapper, {**vals, "OP": o["op"],
                                         "OPLC": _poskernel(o, d, ops).lower(),
                                         "REL": o["rel"], "SQLOP": o["sqlop"],
                                         "SQLFN": _possqlfn(o, d, bt)}))
                for o in ops if o["axis"] in d["posaxes"]]
    out.append(trailer)
    return "\n\n".join(out)


def splice_posops_c(filetext: str, box: str, rendered: str) -> str:
    """Replace the text strictly between the box's position markers with `rendered`."""
    begin, end = _posops_c_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def extract_posops_c(filetext: str, box: str) -> str:
    """Return the current text between the box's position markers (for --validate)."""
    begin, end = _posops_c_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[b:e]


def _posops_c_block(text: str, name: str):
    """(start, stop) of wrapper `name` in `text`: from its PGDLLEXPORT declaration,
    which must occur once, through the closing brace of its definition."""
    decl = f"PGDLLEXPORT Datum {name}(PG_FUNCTION_ARGS);\n"
    if text.count(decl) != 1:
        return None
    start = text.index(decl)
    body = text.index(f"\n{name}(PG_FUNCTION_ARGS)\n{{\n", start)
    return start, text.index("\n}\n", body) + 3


def _posops_c_unbriefed(block: str) -> str:
    """A wrapper block without its @brief lines, the one part the region words anew."""
    out, brief = [], False
    for line in block.split("\n"):
        if line.startswith(" * @"):
            brief = line.startswith(" * @brief")
        elif not line.startswith(" * "):
            brief = False
        if not brief:
            out.append(line)
    return "\n".join(out)


def _posops_c_filler(line: str) -> bool:
    """A line allowed between hand-written wrappers: blank, a row of asterisks, or a
    one-line banner comment, never a marker of a generated region (two box types
    sharing one file, as tstzspan and tbox do, meet at such a marker)."""
    if "GENERATED-" in line:
        return False
    return (not line.strip() or re.fullmatch(r"/\*+/", line) is not None
            or (line.startswith("/* ") and line.endswith(" */")))


def _bootstrap_posops_c_spelled(filetext: str, bt: dict, rendered: str) -> str:
    """The spelled-out form of bootstrap_posops_c: each wrapper the region renders
    appears once in the file and equals its rendered block but for the @brief
    wording; the wrappers and the blank lines and banners around and between them are
    removed as one span.
    # BINDING-HEADER-PARSE-OK: edits the MobilityDB C file the region lives in, as
    # splice_boxops does; no header is parsed and no binding consumes this."""
    box = bt["box"]
    names = re.findall(r"^PG_FUNCTION_INFO_V1\((\w+)\);", rendered, re.M)
    spans = []
    for name in names:
        hand = _posops_c_block(filetext, name)
        if hand is None:
            raise SystemExit(f"bootstrap posops {box}: {posfile(bt)} does not hold "
                             f"exactly one {name}")
        gen = _posops_c_block(rendered, name)
        if _posops_c_unbriefed(filetext[hand[0]:hand[1]]) != \
                _posops_c_unbriefed(rendered[gen[0]:gen[1]]):
            raise SystemExit(f"bootstrap posops {box}: {name} in {posfile(bt)} differs "
                             "from its rendered block beyond the @brief")
        spans.append(hand)
    spans.sort()
    for (_s, stop), (nxt, _e) in zip(spans, spans[1:]):
        if not all(_posops_c_filler(l) for l in filetext[stop:nxt].split("\n")):
            raise SystemExit(f"bootstrap posops {box}: {posfile(bt)} holds more than "
                             "blank lines and banners between its position wrappers")
    head = filetext[:spans[0][0]].split("\n")[:-1]
    lead = 0
    while lead < len(head) and _posops_c_filler(head[-1 - lead]):
        lead += 1
    while lead and not head[-lead].strip():
        lead -= 1
    start = len("\n".join(head[:len(head) - lead])) + 1 if lead else spans[0][0]
    tail = filetext[spans[-1][1]:].split("\n")
    trail = 0
    while trail < len(tail) - 1 and _posops_c_filler(tail[trail]):
        trail += 1
    while trail and not tail[trail - 1].strip():
        trail -= 1
    stop = spans[-1][1] + len("\n".join(tail[:trail])) + (1 if trail else 0)
    begin, end = _posops_c_markers(box)
    rest = filetext[stop:].lstrip("\n")
    return filetext[:start] + begin + rendered + end + ("\n" + rest if rest else "")


def bootstrap_posops_c(filetext: str, bt: dict, rendered: str) -> str:
    """Create the GENERATED-POSOPS region of a box type whose position wrappers are
    still hand-written, and remove the hand-written form so the region is their single
    source. The form is either the wrappers spelled out one by one
    (_bootstrap_posops_c_spelled) or a token-pasting macro: a `#define` whose body
    declares `<name>##_<box>_<tside>`, the invocations naming each operation and its
    kernel, and the `#undef`, removed as one span with the comments between them. The
    operations the macro invokes must be exactly those the region renders, each on
    its <op>_<prim>_<prim> kernel, so nothing hand-written is dropped unrendered.
    Idempotent afterward: the markers exist, so the splice path takes over.
    # BINDING-HEADER-PARSE-OK: edits the MobilityDB C file the region lives in, as
    # splice_boxops does; no header is parsed and no binding consumes this."""
    box, tside = bt["box"], bt["tside"]
    prim = bt.get("prim", box)
    first = re.search(r"^PG_FUNCTION_INFO_V1\((\w+)\);", rendered, re.M).group(1)
    if f"PGDLLEXPORT Datum {first}(PG_FUNCTION_ARGS);\n" in filetext:
        return _bootstrap_posops_c_spelled(filetext, bt, rendered)
    start = macro = None
    for dm in re.finditer(r"^#define (\w+)\(", filetext, re.M):
        k = dm.start()
        while True:
            nl = filetext.index("\n", k)
            if not filetext[k:nl].rstrip().endswith("\\"):
                break
            k = nl + 1
        if f"##_{box}_{tside}(PG_FUNCTION_ARGS)" in filetext[dm.start():nl]:
            start, macro = dm.start(), dm.group(1)
            break
    if macro is None:
        raise SystemExit(f"bootstrap posops {box}: no hand-written position wrappers "
                         f"found in {posfile(bt)}")
    undef = f"#undef {macro}\n"
    stop = filetext.index(undef, start) + len(undef)
    invoked = re.findall(rf"^{macro}\((\w+),\s*(\w+)\)$", filetext[start:stop], re.M)
    rendered_ops = re.findall(rf"^PG_FUNCTION_INFO_V1\((\w+)_{box}_{tside}\);",
                              rendered, re.M)
    if sorted(op for op, _k in invoked) != sorted(rendered_ops) or \
            any(k != f"{op.lower()}_{prim}_{prim}" for op, k in invoked):
        raise SystemExit(f"bootstrap posops {box}: the macro {macro} invokes "
                         f"{invoked}, the region renders {rendered_ops}")
    begin, end = _posops_c_markers(box)
    return (filetext[:start] + begin + rendered + end + "\n"
            + filetext[stop:].lstrip("\n"))


# --- C box-by-box operators (box-type axis) -------------------------------
# The topological and position operator wrappers whose operands are two boxes of a
# box type, or a box and a span side its `boxbox` stanza lists (a number span by a
# temporal box), are generated into the region between these markers in the box's
# own file, each calling the kernel of its operation and operand pair. The
# topological operations are those of manifest.d/boxtopops.yaml, the position ones
# those of manifest.d/boxposops.yaml on the axes of the box (`posaxes`) or of the
# side (its own `posaxes`), as #render_posops_c selects them.
def _boxbox_c_markers(box: str):
    """BEGIN/END markers of a box type's box-by-box wrappers, as #_posops_c_markers
    marks its position wrappers."""
    begin = (f"/* GENERATED-BOXBOX-BEGIN {box} — tools/codegen/inherited/generate.py "
             "from templates/boxbox.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxtypes.yaml and re-run. */\n")
    return begin, f"/* GENERATED-BOXBOX-END {box} */\n"


def _boxbox_groups(bt: dict) -> list:
    """The operand pairs of a box type's box-by-box wrappers, grouped as the wrappers
    of an operation follow each other, as #_posops_directions orders the directions
    of the position wrappers: [(left, right)] for the box with itself, then per span
    side of its `boxbox` stanza [(side, box), (box, side)], and with each group the
    axes of its position operations."""
    box = {"box": bt["box"], "c": bt["boxc"], "getarg": bt["getarg"]}
    groups = [([({**box, "var": "box1", "desc": f"the first {bt['boxdesc']}"},
                 {**box, "var": "box2", "desc": "the second one"})],
               bt.get("posaxes", []))]
    one = {**box, "var": "box", "desc": f"a {bt['boxdesc']}"}
    for side in bt["boxbox"].get("sides", []):
        groups.append(([(side, one), (one, side)], side["posaxes"]))
    return groups


def _boxbox_brief(o: dict, left: dict, right: dict, bt: dict) -> str:
    """What a wrapper's brief states after "Return true if": the relation of its
    operation, a symmetric one stated of two boxes of the type together."""
    if not o.get("sym"):
        return f"{left['desc']} {o['rel']} {right['desc']}"
    if left["box"] == right["box"]:
        return f"two {bt['boxdescpl']} {o['rel']}"
    return f"{left['desc']} and {right['desc']} {o['rel']}"


def render_boxbox_c(bt: dict, topops: list, posops: list) -> str:
    """The box-by-box wrappers of a box type: the topological banner and one wrapper
    per topological operation and operand pair, then the position banner and one per
    position operation on the axes the pair shares, its first operand the box when
    both are boxes, else the span side."""
    topo_banner, pos_banner, wrapper, trailer = \
        read_template("boxbox.c.tmpl").split("\n\n")
    group = bt["boxbox"]["group"]
    sqlclass = bt.get("sqlclass", bt["box"])

    def wrap(o: dict, left: dict, right: dict, kind: str) -> str:
        vals = {"OP": o["op"], "OPLC": o["op"].lower(), "LEFT": left["box"],
                "RIGHT": right["box"], "GROUP": f"{group}_{kind}",
                "BRIEF": _boxbox_brief(o, left, right, bt), "SQLOP": o["sqlop"],
                "SQLFN": f"{sqlclass}{o['op']}()", "LC": left["c"], "LV": left["var"],
                "LGETARG": left["getarg"], "RC": right["c"], "RV": right["var"],
                "RGETARG": right["getarg"]}
        out = wrapper
        for k, v in vals.items():
            out = out.replace("{" + k + "}", v)
        return _wrap_doc(out)

    groups = _boxbox_groups(bt)
    out = [topo_banner]
    out += [wrap(o, l, r, "topo") for pairs, _ in groups for o in topops
            for l, r in pairs]
    out.append(pos_banner)
    out += [wrap(o, l, r, "pos") for pairs, axes in groups for o in posops
            if o["axis"] in axes for l, r in pairs]
    out.append(trailer)
    return "\n\n".join(out)


def splice_boxbox_c(filetext: str, box: str, rendered: str) -> str:
    """Replace the text strictly between the box's box-by-box markers with
    `rendered`, as #splice_posops_c replaces its region."""
    begin, end = _boxbox_c_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# The SQL of the box-by-box wrappers: the functions and operators over them, in a
# region of the stanza's `sqlfile`. A function over two boxes carries the stanza's
# `support` function, one with a span side none; an operator states the commutator
# of its operation (boxtopops.yaml, boxposops.yaml) and the stanza's `sel`
# selectivity (RESTRICT = <sel>_sel, JOIN = <sel>_joinsel). A span side declares its
# functions over each SQL type of its `sqltypes` (intspan, bigintspan, floatspan for
# the number span), its own name when it lists none.
def _boxbox_sql_markers(box: str):
    """BEGIN/END markers of a box type's box-by-box SQL, as #_topops_markers marks
    the topological operators of a set family."""
    begin = (f"-- GENERATED-BOXBOX-BEGIN {box} — "
             "tools/codegen/inherited/generate.py from templates/boxbox.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/boxtypes.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-BOXBOX-END {box}\n"


def render_boxbox_sql(bt: dict, topops: list, posops: list) -> str:
    """The box-by-box SQL of a box type, over the operand pairs of #_boxbox_groups:
    per group and per SQL type of its span side, the functions of the topological
    operations and then their operators; then likewise the position operations on
    the group's axes, under the position banner."""
    topo_banner, pos_banner, fn_t, op_t = \
        read_template("boxbox.sql.tmpl").rstrip("\n").split("\n\n")
    stanza = bt["boxbox"]
    sqlclass = bt.get("sqlclass", bt["box"])
    sel = (f",\n  RESTRICT = {stanza['sel']}_sel, JOIN = {stanza['sel']}_joinsel"
           if stanza.get("sel") else "")

    def sub(t: str, vals: dict) -> str:
        for k, v in vals.items():
            t = t.replace("{" + k + "}", v)
        return t

    def block(ops: list, pairs: list) -> str:
        side = next((t for l, r in pairs for t in (l, r) if t["box"] != bt["box"]),
                    None)
        fns, opers = [], []
        for typ in (side.get("sqltypes") or [side["box"]]) if side else [None]:
            for o in ops:
                for l, r in pairs:
                    vals = {"FN": f"{sqlclass}{o['op']}",
                            "LEFT": bt["box"] if l["box"] == bt["box"] else typ,
                            "RIGHT": bt["box"] if r["box"] == bt["box"] else typ,
                            "SYM": f"{o['op']}_{l['box']}_{r['box']}",
                            "SUPPORT": (f"\n  SUPPORT {stanza['support']}"
                                        if not side and stanza.get("support") else ""),
                            "SQLOP": o["sqlop"],
                            "COMMUTATOR": (f",\n  COMMUTATOR = {o['comm']}"
                                           if o.get("comm") else ""),
                            "SEL": sel}
                    fns.append(sub(fn_t, vals))
                    opers.append(sub(op_t, vals))
        return "\n".join(fns) + "\n\n" + "\n".join(opers)

    groups = _boxbox_groups(bt)
    out = [topo_banner] + [block(topops, pairs) for pairs, _ in groups]
    # A box type with a timestamptz span side has the time distance to it and
    # to a span set, without an operator, as a temporal type paired with a
    # timestamptz span has it in #render_tempbox_sql
    if any(t["box"] == "tstzspan" for pairs, _ in groups for l, r in pairs
           for t in (l, r)):
        out.append(read_template("timedist.sql.tmpl").rstrip("\n")
                   .replace("{OTHER}", bt["box"]).replace("{CSIDE}", bt["box"]))
    out += [pos_banner] + [block([o for o in posops if o["axis"] in axes], pairs)
                           for pairs, axes in groups]
    return "\n\n".join(out) + "\n"


def splice_boxbox_sql(filetext: str, box: str, rendered: str) -> str:
    """Replace the text strictly between the box's box-by-box SQL markers with
    `rendered`, as #splice_boxbox_c replaces its C region."""
    begin, end = _boxbox_sql_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# The index operator classes of a box type: per class of its `opclasses` stanza,
# every strategy of boxstrategies.yaml the box carries, in strategy order, stating
# the box against itself and against each partner whose `axes` carry the
# strategy's axis, then the support functions of its access method. The box
# carries the topological operators, the nearest approach distance and the
# position operators of its `posaxes`. A GiST class takes the functions of its
# `fn` box; an SP-GiST one the configuration and leaf functions of its `fn` box
# and the choose, picksplit and inner consistent functions of its `kind` of tree,
# then its `compress` function when the box is indexed as another one.
def _boxopclass_markers(name: str):
    """BEGIN/END markers of an index operator class of a box type, as
    #_boxbox_sql_markers marks its box-by-box SQL."""
    begin = (f"-- GENERATED-BOXOPCLASS-BEGIN {name} — "
             "tools/codegen/inherited/generate.py from templates/boxopclass.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/boxtypes.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-BOXOPCLASS-END {name}\n"


def render_boxopclass(bt: dict, cls: dict, strategies: list) -> str:
    """The index operator class `cls` of the box type `bt`, as the comment of
    #_boxopclass_markers states it."""
    box = bt["box"]
    own = {"topo", "dist", *bt.get("posaxes", [])}
    partners = [(box, own)] + [(p["type"], set(p["axes"]))
                               for p in bt["opclasses"].get("partners") or []]
    members = []
    for s in strategies:
        if s["axis"] == "ever":
            # The box written first in the ever and always overlaps of each
            # partner declaring them with this box (#_ever_overlaps_box)
            typs = [typ for typ, _ in partners[1:] if _ever_overlaps_box(typ) == box]
            if typs:
                members.append(f"  -- {s['desc']}")
                members += [f"  OPERATOR  {s['num']}    {s['sqlop']} ({box}, {typ}),"
                            for typ in typs]
            continue
        if s["axis"] not in own:
            continue
        order = " FOR ORDER BY pg_catalog.float_ops" if s["axis"] == "dist" else ""
        members.append(f"  -- {s['desc']}")
        members += [f"  OPERATOR  {s['num']}    {s['sqlop']} ({box}, {typ}){order},"
                    for typ, axes in partners if s["axis"] in axes]
    fn = cls["fn"]
    if cls["am"] == "gist":
        funcs = [(1, f"{fn}_gist_consistent(internal, {box}, smallint, oid, internal)"),
                 (2, f"{fn}_gist_union(internal, internal)"),
                 (5, f"{fn}_gist_penalty(internal, internal, internal)"),
                 (6, f"{fn}_gist_picksplit(internal, internal)"),
                 (7, f"{fn}_gist_same({box}, {box}, internal)"),
                 (8, f"{fn}_gist_distance(internal, {box}, smallint, oid, internal)"),
                 (11, f"{fn}_gist_sortsupport(internal)")]
    else:
        kind = cls["kind"]
        funcs = [(1, f"{fn}_spgist_config(internal, internal)"),
                 (2, f"{fn}_{kind}_choose(internal, internal)"),
                 (3, f"{fn}_{kind}_picksplit(internal, internal)"),
                 (4, f"{fn}_{kind}_inner_consistent(internal, internal)"),
                 (5, f"{fn}_spgist_leaf_consistent(internal, internal)")]
        if cls.get("compress"):
            funcs.append((6, f"{cls['compress']}(internal)"))
    vals = {"NAME": cls["name"], "BOX": box, "AM": cls["am"],
            "DEFAULT": "DEFAULT " if cls.get("default") else "",
            "STORAGE": f"\n  STORAGE {box}," if cls.get("storage") else "",
            "MEMBERS": "\n".join(members),
            "FUNCTIONS": ",\n".join(f"  FUNCTION {n:2d}  {f}" for n, f in funcs)}
    text = read_template("boxopclass.sql.tmpl")
    for k, v in vals.items():
        text = text.replace("{" + k + "}", v)
    return text


def splice_boxopclass(filetext: str, name: str, rendered: str) -> str:
    """Replace the text strictly between the class's markers with `rendered`, as
    #splice_boxbox_sql replaces its region."""
    begin, end = _boxopclass_markers(name)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# The index operator classes of a temporal type over its box: per tree kind, every
# strategy of boxstrategies.yaml whose axis the type carries, in strategy order,
# stating the type against the time span on the topological and time strategies,
# against its box and against itself, and on the nearest approach distance against
# its `distwith` types, then the support functions. The `tempclasses` stanza of
# the box type states those functions: the GiST consistent function of the
# temporal type (`own`) or of the box, the GiST and SP-GiST compress functions,
# and whether the GiST distance function is registered for each operand pair.
TEMPOPCLASS_KINDS = {"rtree": "gist", "quadtree": "spgist", "kdtree": "spgist"}


def _tempopclass_markers(name: str):
    """BEGIN/END markers of an index operator class of a temporal type, as
    #_boxopclass_markers marks one of a box type."""
    begin = (f"-- GENERATED-TEMPOPCLASS-BEGIN {name} — "
             "tools/codegen/inherited/generate.py;\n"
             "-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or "
             "manifest.d/subtypes.yaml and re-run.\n")
    return begin, f"-- GENERATED-TEMPOPCLASS-END {name}\n"


def render_tempopclass(temp: str, bt: dict, axes, distwith, kind: str,
                       strategies: list, valspan: str = None,
                       opnames: dict = None) -> str:
    """The `kind` index operator class of the temporal type `temp` over the box
    type `bt`, as the comment of #TEMPOPCLASS_KINDS states it, written as
    #render_boxopclass writes a class of the box; `valspan` is the span of the
    type's values, `opnames` the operators it declares in place of a strategy's."""
    box = bt["box"]
    tc = (bt.get("opclasses") or {}).get("tempclasses") or {}
    gfn = tc.get("gistfn", box)
    sfn = tc.get("spgistfn", "stbox")
    gcompress = tc.get("gistcompress", "tspatial_gist_compress")
    if gcompress == "own":
        gcompress = f"{temp}_gist_compress"
    am = TEMPOPCLASS_KINDS[kind]
    axes = set(axes)
    members = []
    for s in strategies:
        if s["axis"] == "ever":
            # The ever and always overlaps, against the box the type declares
            # them with (#_ever_overlaps_box)
            if _ever_overlaps_box(temp) == box:
                op = (opnames or {}).get(s["sqlop"], s["sqlop"])
                members += [f"  -- {s['desc']}",
                            f"  OPERATOR  {s['num']}    {op} ({temp}, {box}),"]
                ss = _box_spanset(box)
                if ss:
                    members.append(f"  OPERATOR  {s['num']}    {op} ({temp}, {ss}),")
            continue
        if s["axis"] not in axes:
            continue
        order = " FOR ORDER BY pg_catalog.float_ops" if s["axis"] == "dist" else ""
        rights = ((["tstzspan"] if s["axis"] in ("topo", "t") and box != "tstzspan"
                   else []) + ([valspan] if valspan and s["axis"] != "t" else [])
                  + [box, temp])
        # the span set of the timestamptz span after it, the query the consistent
        # functions read through the span bounding it (#_box_spanset)
        if s["axis"] in ("topo", "t"):
            i = rights.index("tstzspan") if "tstzspan" in rights else None
            if i is not None:
                rights.insert(i + 1, _box_spanset("tstzspan"))
        if s["axis"] == "dist":
            rights += list(distwith or [])
        op = (opnames or {}).get(s["sqlop"], s["sqlop"])
        members.append(f"  -- {s['desc']}")
        members += [f"  OPERATOR  {s['num']}    {op} ({temp}, {r}){order},"
                    for r in rights]
    if am == "gist":
        cons = (f"{temp}_gist_consistent(internal, {temp}, smallint, oid, internal)"
                if tc.get("gistconsistent", "own") == "own" else
                f"{box}_gist_consistent(internal, {box}, smallint, oid, internal)")
        funcs = [f"  FUNCTION  1 {cons}",
                 f"  FUNCTION  2 {gfn}_gist_union(internal, internal)",
                 f"  FUNCTION  3 {gcompress}(internal)",
                 f"  FUNCTION  5 {gfn}_gist_penalty(internal, internal, internal)",
                 f"  FUNCTION  6 {gfn}_gist_picksplit(internal, internal)",
                 f"  FUNCTION  7 {gfn}_gist_same({box}, {box}, internal)"]
        if "dist" in axes:
            dist = f"{temp}_gist_distance(internal, {temp}, smallint, oid, internal)"
            if tc.get("distpairs"):
                funcs += [f"  FUNCTION  8 ({temp}, {r})\n    {dist}"
                          for r in (box, temp)]
            else:
                funcs.append(f"  FUNCTION  8 {dist}")
        funcs.append(f"  FUNCTION 11 {gfn}_gist_sortsupport(internal)")
        head = (f"CREATE OPERATOR CLASS {temp}_{kind}_ops\n"
                f"  DEFAULT FOR TYPE {temp} USING gist AS\n  STORAGE {box},\n")
    else:
        funcs = [f"  FUNCTION  1 {tc.get('spgistconfig', sfn)}_spgist_config"
                 "(internal, internal)",
                 f"  FUNCTION  2 {sfn}_{kind}_choose(internal, internal)",
                 f"  FUNCTION  3 {sfn}_{kind}_picksplit(internal, internal)",
                 f"  FUNCTION  4 {sfn}_{kind}_inner_consistent(internal, internal)",
                 f"  FUNCTION  5 {sfn}_spgist_leaf_consistent(internal, internal)",
                 f"  FUNCTION  6 {tc.get('spgistcompress', 'tspatial_spgist_compress')}"
                 "(internal)"]
        default = "DEFAULT " if kind == "quadtree" else ""
        head = (f"CREATE OPERATOR CLASS {temp}_{kind}_ops\n"
                f"  {default}FOR TYPE {temp} USING spgist AS\n")
    return (head + "\n".join(members) + "\n  -- functions\n"
            + ",\n".join(funcs) + ";\n")


# The multi-entry operator classes of a temporal type, one per tree and per
# split its box type states in `opclasses.mestsplits`, written into the file of
# the extension mobilitydb_mest that clones the type's GiST or SP-GiST file
# (#mest_path). A class holds the predicates on the value alone, the ever and
# always overlaps: its keys are the boxes of the pieces of a value, which an
# operator answered on the bounding box of the whole value cannot be found by.
# The consistent and tree functions are those of the type's GiST or SP-GiST
# class, which recheck these predicates at every key; the compression keeps a
# key as it is, and the options and the extraction are those of the split.
# A class holds the members of the GiST or SP-GiST class of its type that a
# value answers when every box of its pieces answers it (#MEST_STRATEGIES).
MEST_AM = {"gist": "mgist", "spgist": "mspgist"}
# The tier of every strategy a multi-entry class holds, stated once in
# manifest.d/meststrategies.yaml: the strategies every class of a temporal
# type holds, answered by the keys of its pieces (MEST_STRATEGIES); those a
# class whose box carries flags answers from the key of the box of the whole
# value (MEST_WHOLE_STRATEGIES, #mest_keys_whole, #mest_key_answers); and those
# a class of a set or a span set holds (MEST_VALUE_STRATEGIES). A key of a
# piece answers a strategy as the one its entry names (#mest_pieces_strategy)
MEST_TIERS = load_manifest().get("meststrategies") or []
MEST_STRATEGIES = {e["num"] for e in MEST_TIERS
                   if e.get("boxes") == "pieces" or "spans" in e}
MEST_WHOLE_STRATEGIES = {e["num"] for e in MEST_TIERS if e.get("boxes") == "whole"}
MEST_WHOLE_BOXES = ("tbox", "stbox", "tpcbox")
# The names of the strategies the C of the multi-entry classes reads, those of
# access/stratnum.h of PostgreSQL and of meos/include/temporal/meos_catalog.h
MEST_STRATEGY_NAMES = {3: "RTOverlapStrategyNumber", 6: "RTSameStrategyNumber",
                       7: "RTContainsStrategyNumber",
                       8: "RTContainedByStrategyNumber",
                       17: "RTAdjacentStrategyNumber", 18: "RTEqualStrategyNumber"}
MEST_OPTIONS = {"equi": "mest_count_options", "seg": "mest_count_options",
                "merge": "mest_count_options", "adapt": "mest_count_options",
                "tile": "mest_tile_options", "bin": "mest_bin_options"}


# The multi-entry classes of the sets and span sets, keyed by the spans of the
# elements or the components of a value as its splits group them. The overlaps,
# the contains, the contained by and the equals of a set or a span set read its
# elements or its components, so some key of a value answering them passes the
# test of the overlaps (overlaps, contains) or of contained by (contained by,
# equals) against the span of the query; a position operator and the adjacency
# read the first or the last of them. The distance of a set or a span set is
# that of its bounding span, which a key of an element or a component
# overstates, so a value is also keyed by its bounding span, marked
# MEOS_FLAG_WHOLE: an ordered scan reads that key alone, which answers every
# strategy as the single-entry class does and the distance exactly, and a scan
# that is not ordered reads the keys of the pieces alone
# (#mest_span_key_answers, #mest_distance). The classes are those of the GiST
# and SP-GiST files of
# MEST_VALUE_FILES, each split of #MEST_VALUE_SPLITS taking the extraction
# method of the set or the span set (Set_mest_*split, Spanset_mest_*split)
MEST_VALUE_STRATEGIES = {e["num"] for e in MEST_TIERS if "values" in e}
MEST_VALUE_FILES = ("mobilitydb/sql/temporal/012_spanset_gist.in.sql",
                    "mobilitydb/sql/temporal/012_spanset_spgist.in.sql",
                    "mobilitydb/sql/temporal/013_set_gist.in.sql",
                    "mobilitydb/sql/temporal/013_set_spgist.in.sql")
MEST_VALUE_SPLITS = ("equi", "seg", "merge", "adapt")


def render_valuemestfile(path: str, declared: set) -> str:
    """The multi-entry classes of the sets or the span sets of the GiST or
    SP-GiST file `path`, a class per class of the file and per split of
    #MEST_VALUE_SPLITS, as #render_mestfile writes those of a box type: the
    members of #MEST_VALUE_STRATEGIES the class holds, its consistent methods
    the twins of those of the class (#mest_consistent, #mest_inner_consistent),
    its compress method that of every multi-entry class and its extraction
    method that of the set or the span set; `declared` holds the functions the
    files before declare"""
    text = (ROOT / path).read_text()
    stem = "spanset" if "_spanset_" in path else "set"
    am = "gist" if path.endswith("_gist.in.sql") else "spgist"
    out, classes = [], []
    for base, typ, kind in re.findall(
            r"(CREATE OPERATOR CLASS (\w+?)_(rtree|quadtree|kdtree)_ops\n.*?;\n)",
            text, re.S):
        funcs = {int(n): f for n, f in
                 re.findall(r"^  FUNCTION +(\d+) +(.*?)[,;]?$", base, re.M)}
        members = _mest_members(base, held=MEST_VALUE_STRATEGIES)
        storage = re.search(r"^  STORAGE (\w+),", base, re.M)
        for split in MEST_VALUE_SPLITS:
            options = MEST_OPTIONS[split] + "(internal)"
            extract = f"{stem}_mest_{split}split(internal, internal, internal)"
            default = "DEFAULT " if split == "equi" and kind in ("rtree", "quadtree") \
                else ""
            if am == "gist":
                fl = [f"  FUNCTION  1 {mest_consistent(funcs[1])}",
                      f"  FUNCTION  2 {mest_structure(funcs[2])}",
                      "  FUNCTION  3 mest_gist_compress(internal)",
                      f"  FUNCTION  5 {mest_structure(funcs[5])}",
                      f"  FUNCTION  6 {mest_structure(funcs[6])}",
                      f"  FUNCTION  7 {mest_structure(funcs[7])}"]
                if 8 in funcs:
                    fl.append(f"  FUNCTION  8 {mest_distance(funcs[8])}")
                fl += [f"  FUNCTION 10 {options}", f"  FUNCTION 13 {extract}"]
                head = (f"CREATE OPERATOR CLASS {typ}_m{kind}_{split}split_ops\n"
                        f"  {default}FOR TYPE {typ} USING mgist AS\n"
                        f"  STORAGE {storage.group(1)},\n")
            else:
                inner = funcs[4].replace(f"_{kind}_inner_consistent(",
                                         f"_m{kind}_inner_consistent(", 1)
                fl = [f"  FUNCTION  1 {funcs[1]}",
                      f"  FUNCTION  2 {mest_structure(funcs[2])}",
                      f"  FUNCTION  3 {mest_structure(funcs[3])}",
                      f"  FUNCTION  4 {inner}",
                      f"  FUNCTION  5 {mest_consistent(funcs[5])}",
                      "  FUNCTION  6 mest_spgist_compress(internal)",
                      f"  FUNCTION  7 {options}",
                      f"  FUNCTION  8 {extract}"]
                head = (f"CREATE OPERATOR CLASS {typ}_m{kind}_{split}split_ops\n"
                        f"  {default}FOR TYPE {typ} USING mspgist AS\n")
            classes.append(head + "\n".join(members) + "\n  -- functions\n"
                           + ",\n".join(fl) + ";\n")
    for split in MEST_VALUE_SPLITS:
        if (stem, split) in declared:
            continue
        declared.add((stem, split))
        cstem = stem.capitalize()
        out.append(f"CREATE FUNCTION {stem}_mest_{split}split"
                   "(internal, internal, internal)\n  RETURNS internal\n"
                   f"  AS 'MODULE_PATHNAME', '{cstem}_mest_{split}split'\n"
                   "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;\n")
    # The methods keeping the keys of the extents and of the pieces apart
    # (#mest_structure), returning what the method they stand for returns
    for twin, args in re.findall(rf"FUNCTION +\d+ ({_MEST_STRUCTURE_TWINS})"
                                 r"\(([^)]*)\)", "\n".join(classes)):
        if ("structure", twin, args) in declared:
            continue
        declared.add(("structure", twin, args))
        orig = re.sub(r"^span_m", "span_", twin)
        rettype = re.search(rf"CREATE FUNCTION {orig}\({re.escape(args)}\)\n"
                            r"  RETURNS (\w+)", _span_index_sql()).group(1)
        out.append(f"CREATE FUNCTION {twin}({args})\n  RETURNS {rettype}\n"
                   f"  AS 'MODULE_PATHNAME', '{twin[0].upper()}{twin[1:]}'\n"
                   "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;\n")
    for twin, args, orig in mest_twins_of("\n".join(classes)):
        if ("consistent", twin, args) in declared:
            continue
        declared.add(("consistent", twin, args))
        rettype = ("void" if twin.endswith("_inner_consistent") else
                   "float8" if twin.endswith("_mgist_distance") else "boolean")
        out.append(f"CREATE FUNCTION {twin}({args})\n  RETURNS {rettype}\n"
                   f"  AS 'MODULE_PATHNAME', "
                   f"'{mest_twin_symbol(sql_c_symbol(orig))}'\n"
                   "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;\n")
    return "\n".join(out + classes)


def mest_pieces_map() -> dict:
    """The strategy a key of a piece answers each strategy as, where another
    (manifest.d/meststrategies.yaml, `spans` and `values`), one strategy for
    both kinds of class"""
    out = {}
    for e in MEST_TIERS:
        for kind in ("spans", "values"):
            to = e.get(kind)
            if to is None or to in ("self", "whole"):
                continue
            if out.get(e["num"], to) != to:
                sys.exit(f"meststrategies: strategy {e['num']} is answered as "
                         f"{out[e['num']]} and as {to}")
            out[e["num"]] = to
    return out


def _mest_strategy_list(nums) -> str:
    """The C test of a strategy against the strategies `nums`"""
    return " ||\n    ".join(f"strategy == {MEST_STRATEGY_NAMES[n]}"
                             for n in sorted(nums))


def render_mesttiers() -> str:
    """The C of the tiers of the multi-entry classes, templates/mesttiers.c.tmpl
    filled from manifest.d/meststrategies.yaml: the strategies the key of the
    box of the whole value answers (#mest_key_answers) and the strategy a key
    of a piece answers each strategy as (#mest_pieces_strategy)"""
    groups = {}
    for frm, to in sorted(mest_pieces_map().items()):
        groups.setdefault(to, []).append(frm)
    pieces = "".join(f"  if ({_mest_strategy_list(frm)})\n"
                     f"    return {MEST_STRATEGY_NAMES[to]};\n"
                     for to, frm in sorted(groups.items()))
    return (read_template("mesttiers.c.tmpl")
            .replace("{WHOLE}", _mest_strategy_list(MEST_WHOLE_STRATEGIES))
            .replace("{PIECES}", pieces))


def _mesttiers_markers():
    """BEGIN/END markers of the tiers of the multi-entry classes, as
    #_mestconsistent_markers marks the consistent twins"""
    begin = ("/* GENERATED-MESTTIERS-BEGIN — tools/codegen/inherited/generate.py "
             "from templates/mesttiers.c.tmpl;\n * DO NOT EDIT BY HAND; edit the "
             "template + manifest.d/meststrategies.yaml and re-run. */\n")
    return begin, "/* GENERATED-MESTTIERS-END */\n"


def splice_mesttiers(filetext: str, rendered: str) -> str:
    """Replace the text strictly between the markers of the tiers"""
    begin, end = _mesttiers_markers()
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def mest_path(path: str) -> str:
    """The file of the extension mobilitydb_mest cloning the GiST or SP-GiST
    file `path` of the extension: `mobilitydb/sql/<fam>/nnn_<x>_gist.in.sql`
    becomes `mobilitydb/mest/<fam>/nnn_<x>_mgist.in.sql`"""
    head, name = path.rsplit("/", 1)
    name = re.sub(r"_(gist|spgist)\.in\.sql$", r"_m\1.in.sql", name)
    return head.replace("mobilitydb/sql/", "mobilitydb/mest/", 1) + "/" + name


def render_mestopclass(temp: str, bt: dict, kind: str, split: str,
                       strategies: list, opnames: dict = None,
                       stem: str = None) -> str:
    """The multi-entry operator class `<temp>_m<kind>_<split>split_ops` of the
    temporal type `temp` over the box type `bt`, as the comment of #MEST_AM
    states it, written as #render_tempopclass writes the class of the tree; its
    extraction method is the one of `stem`, by default the box type's"""
    box = bt["box"]
    oc = bt.get("opclasses") or {}
    tc = oc.get("tempclasses") or {}
    gfn = tc.get("gistfn", box)
    sfn = tc.get("spgistfn", "stbox")
    am = TEMPOPCLASS_KINDS[kind]
    base = _tempopclass_text(temp, kind)
    members = _mest_members(base, box in MEST_WHOLE_BOXES)
    options = ((oc.get("mestoptions") or {}).get(split) or MEST_OPTIONS[split]) \
        + "(internal)"
    extract = (f"{(stem or oc['meststem']).lower()}_mest_{split}split"
               "(internal, internal, internal)")
    default = "DEFAULT " if split == "equi" and kind in ("rtree", "quadtree") else ""
    if am == "gist":
        cons = (f"{temp}_gist_consistent(internal, {temp}, smallint, oid, internal)"
                if tc.get("gistconsistent", "own") == "own" else
                f"{box}_gist_consistent(internal, {box}, smallint, oid, internal)")
        funcs = [f"  FUNCTION  1 {mest_consistent(cons)}",
                 f"  FUNCTION  2 {gfn}_gist_union(internal, internal)",
                 "  FUNCTION  3 mest_gist_compress(internal)",
                 f"  FUNCTION  5 {gfn}_gist_penalty(internal, internal, internal)",
                 f"  FUNCTION  6 {gfn}_gist_picksplit(internal, internal)",
                 f"  FUNCTION  7 {gfn}_gist_same({box}, {box}, internal)"]
        # The distance of the nearest approach, where the class holds it, as
        # the GiST class of the type states it
        if any("FOR ORDER BY" in m for m in members):
            funcs += [f.rstrip(",") for f in
                      re.findall(r"^  FUNCTION  8 [^\n]*(?:\n    [^\n]*)?", base,
                                 re.M)]
        funcs += [f"  FUNCTION 10 {options}",
                  f"  FUNCTION 13 {extract}"]
        head = (f"CREATE OPERATOR CLASS {temp}_m{kind}_{split}split_ops\n"
                f"  {default}FOR TYPE {temp} USING mgist AS\n  STORAGE {box},\n")
    else:
        funcs = [f"  FUNCTION  1 {tc.get('spgistconfig', sfn)}_spgist_config"
                 "(internal, internal)",
                 f"  FUNCTION  2 {sfn}_{kind}_choose(internal, internal)",
                 f"  FUNCTION  3 {sfn}_{kind}_picksplit(internal, internal)",
                 f"  FUNCTION  4 {mest_inner_consistent(sfn, kind, box)}",
                 f"  FUNCTION  5 {mest_consistent(sfn + '_spgist_leaf_consistent(internal, internal)')}",
                 "  FUNCTION  6 mest_spgist_compress(internal)",
                 f"  FUNCTION  7 {options}",
                 f"  FUNCTION  8 {extract}"]
        head = (f"CREATE OPERATOR CLASS {temp}_m{kind}_{split}split_ops\n"
                f"  {default}FOR TYPE {temp} USING mspgist AS\n")
    return (head + "\n".join(members) + "\n  -- functions\n"
            + ",\n".join(funcs) + ";\n")



def _tempopclass_text(temp: str, kind: str) -> str:
    """The `kind` index operator class of the temporal type `temp`, as
    #main writes it: the class #render_tempopclass writes for a partner of a
    box type, else the one #render_family_tempopclass writes for a subtype"""
    mf = load_manifest()
    for bt in mf.get("boxtypes", []):
        for part in (bt.get("opclasses") or {}).get("partners") or []:
            if part["type"] == temp and part.get("axes") is not None:
                return render_tempopclass(temp, bt, part["axes"],
                                          part.get("distwith") or [], kind,
                                          mf.get("boxstrategies", []),
                                          part.get("valspan"), part.get("opnames"))
    sub = next(s for s in mf.get("subtypes", []) if s["temp"] == temp)
    return render_family_tempopclass(kind, sub)


def _mest_members(base: str, whole: bool = False, held: set = None) -> list:
    """The members of the class `base` a multi-entry class holds, the
    strategies of #MEST_STRATEGIES, each under the comment it has there, and
    those of #MEST_WHOLE_STRATEGIES where the class keys the box of the whole
    value beside the boxes of its pieces (`whole`), or the strategies `held`"""
    if held is None:
        held = MEST_STRATEGIES | (MEST_WHOLE_STRATEGIES if whole else set())
    body = base.split("\n  -- functions\n")[0].split("\n")
    out, comment = [], None
    for line in body:
        if line.startswith("  -- "):
            comment = line
            continue
        m = re.match(r"  OPERATOR +(\d+) ", line)
        if m and int(m.group(1)) in held:
            if comment:
                out.append(comment)
                comment = None
            out.append(line)
    return out


_SQL_C_SYMBOLS = {}


def sql_c_symbol(name: str) -> str:
    """The C symbol the SQL function `name` of the extension is declared with,
    `AS 'MODULE_PATHNAME', '<Symbol>'` in mobilitydb/sql"""
    if not _SQL_C_SYMBOLS:
        pat = re.compile(r"CREATE FUNCTION (\w+)\([^)]*\)[^;]*?"
                         r"AS 'MODULE_PATHNAME', '(\w+)'", re.S)
        for f in sorted((ROOT / "mobilitydb/sql").rglob("*.in.sql")):
            for fn, sym in pat.findall(f.read_text()):
                _SQL_C_SYMBOLS.setdefault(fn, sym)
    return _SQL_C_SYMBOLS[name]


def mest_twin_symbol(symbol: str) -> str:
    """The C symbol of the multi-entry twin of the consistent method `symbol`,
    as #mest_consistent and #mest_inner_consistent name its SQL function"""
    return re.sub(r"_(quadtree|kdtree)_inner_consistent", r"_m\1_inner_consistent",
                  symbol.replace("_gist_consistent", "_mgist_consistent", 1)
                  .replace("_gist_distance", "_mgist_distance", 1)
                  .replace("_spgist_leaf_consistent", "_mspgist_leaf_consistent",
                           1), count=1)


def mest_twins_of(text: str) -> list:
    """The consistent twins the multi-entry classes of `text` call, as
    (twin SQL name, its arguments, original SQL name)"""
    out = []
    for twin, args in re.findall(
            r"FUNCTION +[1458] (\w+_m(?:(?:gist|spgist_leaf|quadtree_inner|kdtree_inner)"
            r"_consistent|gist_distance))\(([^)]*)\)", text):
        orig = re.sub(r"_m(quadtree|kdtree)_inner_consistent", r"_\1_inner_consistent",
                      twin.replace("_mgist_consistent", "_gist_consistent", 1)
                      .replace("_mgist_distance", "_gist_distance", 1)
                      .replace("_mspgist_leaf_consistent", "_spgist_leaf_consistent",
                               1), count=1)
        if (twin, args, orig) not in out:
            out.append((twin, args, orig))
    return out


def render_mestconsistent(symbols: list) -> str:
    """The C bodies of the consistent twins of the GiST and SP-GiST methods
    `symbols`, from templates/mestconsistent.c.tmpl, whose first chunk is a
    GiST twin, whose chunk after `/* SPGIST */` an SP-GiST leaf one and whose
    chunk after `/* SPGIST-INNER */` an SP-GiST inner one"""
    gist, rest = read_template("mestconsistent.c.tmpl").split("/* GIST-DISTANCE */\n")
    distance, rest = rest.split("/* SPGIST */\n")
    spgist, inner = rest.split("/* SPGIST-INNER */\n")
    out = []
    for sym in symbols:
        chunk = (spgist if "_spgist_leaf_consistent" in sym else
                 inner if "_inner_consistent" in sym else
                 distance if "_gist_distance" in sym else gist)
        # A key carrying flags (an stbox, which a tpcbox begins with, or a tbox)
        # answers by its tier, the TIER block of the template; a span carries
        # no flags and keys the pieces alone, so its twin answers the same span
        # from the keys of the pieces, as contained by, the PIECES block
        keytype = ("STBox" if sym.startswith(("Stbox_", "Tpcbox_")) else
                   "TBox" if sym.startswith(("Tnumber_", "Tbox_")) else None)
        keep, drop = ("TIER", "PIECES") if keytype else ("PIECES", "TIER")
        chunk = re.sub(rf"/\* {keep}-(BEGIN|END) \*/\n", "", chunk)
        chunk = re.sub(rf"/\* {drop}-BEGIN \*/\n.*?/\* {drop}-END \*/\n", "", chunk,
                       flags=re.S)
        if keytype:
            chunk = chunk.replace("{KEYTYPE}", keytype)
        out.append(chunk.replace("{SYM}", sym)
                   .replace("{TWIN}", mest_twin_symbol(sym)).strip("\n") + "\n")
    return "\n" + "\n".join(out) + "\n"


def _mestconsistent_markers(fam: str):
    """BEGIN/END markers of the consistent twins of a family file, as
    #_boxmest_markers marks its extract methods"""
    begin = (f"/* GENERATED-MESTCONSISTENT-BEGIN {fam} — tools/codegen/inherited/"
             "generate.py from templates/mestconsistent.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxtypes.yaml and re-run. */\n")
    return begin, f"/* GENERATED-MESTCONSISTENT-END {fam} */\n"


def splice_mestconsistent(filetext: str, fam: str, rendered: str) -> str:
    """Replace the text strictly between the markers of a family file with
    `rendered`, as #splice_boxmest does, a file without them gaining them at
    its end"""
    begin, end = _mestconsistent_markers(fam)
    if begin not in filetext:
        return filetext.rstrip("\n") + "\n\n" + begin + rendered + end
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def mest_consistent(signature: str) -> str:
    """The consistent method of a multi-entry class standing for the GiST or
    SP-GiST one of `signature`: its twin, which rechecks every leaf, a key
    covering a part of a value (#render_mestconsistent)"""
    return (signature.replace("_gist_consistent(", "_mgist_consistent(", 1)
            .replace("_spgist_leaf_consistent(", "_mspgist_leaf_consistent(", 1))


# The span methods a multi-entry class of a set or a span set takes in the
# twin keeping the keys of the extents of the values and those of their pieces
# in subtrees of their own (temporal_mest.c, Span_mgist_union and siblings)
_MEST_STRUCTURE_TWINS = (r"span_m(?:gist_(?:union|penalty|picksplit|same)|"
                         r"(?:quadtree|kdtree)_(?:choose|picksplit))")


def mest_structure(signature: str) -> str:
    """The span method of a multi-entry class of a set or a span set standing
    for that of `signature`: its twin keeping the keys of the extents of the
    values and those of their pieces apart, or the method itself"""
    return re.sub(r"^span_(gist_(?:union|penalty|picksplit|same)|"
                  r"(?:quadtree|kdtree)_(?:choose|picksplit))\(", r"span_m\1(",
                  signature, count=1)


def _span_index_sql() -> str:
    """The SQL files declaring the GiST and SP-GiST methods of the spans"""
    return "".join((ROOT / f).read_text() for f in
                   ("mobilitydb/sql/temporal/011_span_gist.in.sql",
                    "mobilitydb/sql/temporal/011_span_spgist.in.sql"))


def mest_distance(signature: str) -> str:
    """The GiST distance method of a multi-entry class of a set or a span set
    standing for that of `signature`: its twin, which reads the distance of a
    value from the key of its extent alone (#render_mestconsistent)"""
    return signature.replace("_gist_distance(", "_mgist_distance(", 1)


def mest_inner_consistent(sfn: str, kind: str, box: str) -> str:
    """The SP-GiST inner consistent method of a multi-entry class of the tree
    `kind` over the box type `box`: that of the SP-GiST class of `sfn`, whose
    nodes a key carrying flags reaches as a key of the class does, or, for a key
    of a span, its twin choosing the nodes of the same span as of contained by
    (#render_mestconsistent)"""
    sig = f"{sfn}_{kind}_inner_consistent(internal, internal)"
    return sig if box in MEST_WHOLE_BOXES else sig.replace(
        f"_{kind}_inner_consistent(", f"_m{kind}_inner_consistent(", 1)


def render_mestfile(bt: dict, am: str, partners: list, strategies: list,
                    declared: set) -> str:
    """The part of a file of the extension mobilitydb_mest holding the
    multi-entry classes of the access method `am` (gist or spgist) of the
    partners of the box type `bt` written in one GiST or SP-GiST file, a class
    per partner, tree and split as #render_tempopclass renders the class of a
    tree. A partner takes the splits and the extraction methods of the box
    type, or the `mestsplits` and `meststem` it states; each extraction method
    is declared before the first class taking it, `declared` holding those the
    files before declare. Empty where no partner has a class. Several box types
    share a file, as they share its GiST or SP-GiST file, after the header #main
    writes once"""
    oc = bt.get("opclasses") or {}
    out = []
    for part in partners:
        if _ever_overlaps_box(part["type"]) != bt["box"]:
            continue
        stem = part.get("meststem") or oc["meststem"]
        splits = part.get("mestsplits") or oc["mestsplits"]
        classes = []
        for kind, kam in TEMPOPCLASS_KINDS.items():
            if kam != am:
                continue
            for split in splits:
                classes.append(render_mestopclass(part["type"], bt, kind, split,
                                                  strategies, part.get("opnames"),
                                                  stem))
        if not classes:
            continue
        for split in splits:
            if (stem, split) in declared:
                continue
            declared.add((stem, split))
            out.append(f"CREATE FUNCTION {stem.lower()}_mest_{split}split"
                       "(internal, internal, internal)\n  RETURNS internal\n"
                       f"  AS 'MODULE_PATHNAME', '{stem}_mest_{split}split'\n"
                       "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;\n")
        # The consistent twins, each declared once (#mest_consistent)
        for twin, args, orig in mest_twins_of("\n".join(classes)):
            if ("consistent", twin, args) in declared:
                continue
            declared.add(("consistent", twin, args))
            rettype = "void" if twin.endswith("_inner_consistent") else "boolean"
            out.append(f"CREATE FUNCTION {twin}({args})\n  RETURNS {rettype}\n"
                       f"  AS 'MODULE_PATHNAME', "
                       f"'{mest_twin_symbol(sql_c_symbol(orig))}'\n"
                       "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;\n")
        out += classes
    return "\n".join(out)


def splice_tempopclass(filetext: str, name: str, rendered: str) -> str:
    """Replace the text strictly between the class's markers with `rendered`, as
    #splice_boxopclass replaces its region."""
    begin, end = _tempopclass_markers(name)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# The SQL of the temporal-by-box wrappers of a box type: per temporal type of its
# `tempsql` stanza, the functions of each topological operation over the operand
# pairs of a group and then their operators, in a region of the stanza's `file`,
# and the functions of each pair over the position operations of its axes and then
# their operators, in a region of its `posfile`. A group lists its pairs as
# [left, right, C suffix, axes], `{T}` naming the temporal type and `{SPAN}` the
# span of its base type; the wrappers of #render_boxops and #render_posops_c answer
# them. Every function carries the stanza's `support` function and every operator
# its `sel` selectivity and the commutator of its operation (boxtopops.yaml,
# boxposops.yaml).
def _tempbox_sql_markers(box: str):
    """BEGIN/END markers of a box type's temporal-by-box SQL, as
    #_boxbox_sql_markers marks its box-by-box SQL."""
    begin = (f"-- GENERATED-TEMPBOX-BEGIN {box} — "
             "tools/codegen/inherited/generate.py from templates/tempbox.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/boxtypes.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-TEMPBOX-END {box}\n"


def tempsql_stanzas(bt: dict) -> list:
    """The `tempsql` stanzas of a box type: the one it states, or each of the list
    it states when the box bounds temporal types whose SQL lives in several files,
    as the timestamptz span bounds the alphanumeric types and the JSONB one."""
    stanzas = bt.get("tempsql") or []
    return stanzas if isinstance(stanzas, list) else [stanzas]


def _with_spanset_pairs(groups: list) -> list:
    """The pair groups of a `tempsql` stanza, each pair with a span box that
    states a `spanset:` (#_box_spanset) followed by the same pair over the span
    set, whose C suffix names it (`tstzspanset_temporal` after
    `tstzspan_temporal`): the span set answers through the span bounding it."""
    out = []
    for group in groups:
        pairs = []
        for pair in group:
            pairs.append(pair)
            for side in (0, 1):
                ss = _box_spanset(pair[side])
                if ss:
                    twin = list(pair)
                    twin[side] = ss
                    twin[2] = pair[2].replace(pair[side], ss, 1)
                    pairs.append(twin)
        out.append(pairs)
    return out


def render_tempbox_sql(bt: dict, stanza: dict, ops: list, pos: bool = False) -> str:
    """The temporal-by-box SQL of a box type, as #render_boxbox_sql writes its
    box-by-box SQL: per temporal type its banner, then its blocks separated by a
    divider, each block the functions and then their operators. A topological block
    is an operation of boxtopops.yaml over the pairs of a group; a position block is
    a pair, over the operations of boxposops.yaml on the axes the pair lists after
    its C suffix, as #_boxbox_groups pairs each group with its axes. The stanza's
    `opnames` renames an operator symbol, in the operator and in the commutator
    naming it; a temporal type's `axes` keeps of each pair the axes it lists, as
    a geodetic type compares the time of its box alone."""
    banner, divider, fn_t, topo_t, pos_t = \
        read_template("tempbox.sql.tmpl").rstrip("\n").split("\n\n")
    opnames = stanza.get("opnames", {})
    sqlclass = bt.get("sqlclass", bt["box"])

    def sub(t: str, vals: dict) -> str:
        for k, v in vals.items():
            t = t.replace("{" + k + "}", v)
        return t

    def block(names: dict, items: list) -> str:
        fns, opers = [], []
        for o, (left, right, csuffix) in items:
            vals = {"FN": f"{sqlclass}{o['op']}",
                    "LEFT": names.get(left, left), "RIGHT": names.get(right, right),
                    "SYM": f"{o['op']}_{csuffix}", "SUPPORT": stanza["support"],
                    "SQLOP": opnames.get(o["sqlop"], o["sqlop"]),
                    "COMMUTATOR": (f",\n  COMMUTATOR = "
                                   f"{opnames.get(o['comm'], o['comm'])}"
                                   if o.get("comm") else ""),
                    "SEL": stanza["sel"]}
            fns.append(sub(fn_t, vals))
            opers.append(sub(pos_t if pos else topo_t, vals))
        return "\n".join(fns) + "\n\n" + "\n".join(opers)

    groups = _with_spanset_pairs(stanza["groups"])
    sections = []
    for temp in stanza["temps"]:
        names = {"{T}": temp["temp"], "{SPAN}": temp.get("span", "")}
        if pos:
            axes = temp.get("axes")
            blocks = [block(names, [(o, pair[:3]) for o in ops
                                    if o["axis"] in pair[3]
                                    and (axes is None or o["axis"] in axes)])
                      for group in groups for pair in group]
        else:
            blocks = [block(names, [(o, pair[:3]) for pair in group])
                      for o in ops for group in groups]
            # A temporal type the stanza pairs with a timestamptz span has the
            # time distance to it and to a span set, without an operator: <->
            # with a temporal operand is the temporal distance (tDistance)
            if any(pair[0] == "tstzspan" and pair[1] == "{T}"
                   for group in groups for pair in group):
                blocks.append(read_template("timedist.sql.tmpl").rstrip("\n")
                              .replace("{OTHER}", temp["temp"])
                              .replace("{CSIDE}", "temporal"))
        sections.append(sub(banner, {"DESC": temp["desc"]}) + "\n\n" +
                        f"\n\n{divider}\n\n".join(blocks))
    return "\n\n".join(sections) + "\n"


def splice_tempbox_sql(filetext: str, box: str, rendered: str) -> str:
    """Replace the text strictly between the box's temporal-by-box SQL markers with
    `rendered`, as #splice_boxbox_sql replaces its region."""
    begin, end = _tempbox_sql_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# --- C nadops (box-type axis) --------------------------------------------
# The nearest approach distance wrappers of a box type are generated into the
# region between these markers in `nadfile`: the base value by the temporal value
# and the temporal value by the base value (`nadbase`, a Datum kernel answering the
# sentinel of the base type), then the directions of its boxops region: box by
# box, box first, temporal first, then the value-span sub-block of a
# composite box (span by box and box by span, then temporal by span and span by
# temporal, one wrapper per number type `nadtypes` lists, after the helper giving
# their SQL answer), and last temporal by temporal. A box type listing `nadpairs`
# instead takes templates/nadpairs.c.tmpl: one wrapper per (left, right, kernel)
# pair, each reading the earth model and followed by the procedure of its operator.
def _nadops_c_markers(box: str, tmpl: str = "nadops.c.tmpl"):
    """BEGIN/END markers of a box type's nearest approach distance wrappers, as
    #_posops_c_markers marks its position wrappers, naming the template they come
    from; the region of another distance function of the family (`distfns`) is a
    GENERATED-DISTFNS one."""
    kind = "DISTFNS" if tmpl == "distpairs.c.tmpl" else "NADOPS"
    begin = (f"/* GENERATED-{kind}-BEGIN {box} — tools/codegen/inherited/generate.py "
             f"from templates/{tmpl}; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxtypes.yaml and re-run. */\n")
    return begin, f"/* GENERATED-{kind}-END {box} */\n"


def _nadtmpl(bt: dict) -> str:
    """The template of a box type's nearest approach distance wrappers"""
    if bt.get("distfn"):
        return "distpairs.c.tmpl"
    return "nadpairs.c.tmpl" if bt.get("nadpairs") else "nadops.c.tmpl"


# The distance functions of a family beside its nearest approach distance, each
# a region of templates/distpairs.c.tmpl over the pairs its `distfns` entry lists,
# with the sides of its `nadsides`: the C prefix of the wrapper, the noun of its
# brief, its SQL function and operator, the type of the kernel's result and the
# macro returning it, and whether the earth model gives it an operator procedure.
_DISTFNS = {
    "tdistance": {"FN": "Tdistance", "WHAT": "temporal distance", "SQLFN": "tDistance",
                  "SQLOP": " * @sqlop @p <->\n", "RTYPE": "Temporal",
                  "RETURN": "PG_RETURN_TEMPORAL_P", "opr": True},
    "nai": {"FN": "NAI", "WHAT": "nearest approach instant",
            "SQLFN": "nearestApproachInstant", "SQLOP": "", "RTYPE": "TInstant",
            "RETURN": "PG_RETURN_TINSTANT_P", "opr": False},
    "shortestline": {"FN": "Shortestline",
                     "WHAT": "line connecting the nearest approach point",
                     "SQLFN": "shortestLine", "SQLOP": "", "RTYPE": "GSERIALIZED",
                     "RETURN": "PG_RETURN_GSERIALIZED_P", "opr": False},
}


def _article(noun: str) -> str:
    """A noun phrase with its indefinite article"""
    return ("an " if noun[0] in "aeiou" else "a ") + noun


def render_nadops_c(bt: dict) -> str:
    """The nearest approach distance wrappers of a box type, the nadops.c.tmpl
    blocks split on blank lines as #_posops_c_blocks splits its template: base by
    temporal, temporal by base, box by box, the helper telling whether a temporal
    value and a box share time, box first, temporal first, the span result
    helper, span by box, box by span, temporal by span, span by temporal,
    temporal by temporal."""
    blocks = read_template("nadops.c.tmpl").rstrip("\n").split("\n\n")
    base, blocks = blocks[:2], blocks[2:]
    vs = bt["valspan"]
    vals = {"BOX": bt["box"], "BOXC": bt["boxc"], "GETARG": bt["getarg"],
            "BOXTYPE": bt["boxtype"], "TSIDE": bt["tside"], "VSBOX": vs["box"],
            "BOXDESC": bt["boxdesc"], "BOXDESCPL": bt["boxdescpl"],
            "VALDESC": bt["valdesc"], "NADGROUP": bt["nadgroup"],
            "BASE": bt["nadbase"]["side"], "BASEDESC": bt["nadbase"]["desc"]}

    def sub(fragment: str, extra: dict = None) -> str:
        for k, v in {**vals, **(extra or {})}.items():
            fragment = fragment.replace("{" + k + "}", v)
        return _wrap_doc(fragment)

    types = [{"SPAN": t["span"], "TNUM": t["temp"],
              "ASPANDESC": _article(t["spandesc"]),
              "ATNUMDESC": _article(t["tempdesc"])} for t in vs["nadtypes"]]
    out = [sub(b) for b in base + blocks[0:5]]
    out += [sub(b, t) for t in types for b in blocks[5:7]]
    out += [sub(b, t) for t in types for b in blocks[7:9]]
    out.append(sub(blocks[9]))
    return "\n\n".join(out) + "\n"


def render_nadpairs_c(bt: dict) -> str:
    """The nearest approach distance wrappers of a region listing `nadpairs`, the
    nadpairs.c.tmpl wrapper over each (left, right, kernel) pair, followed by the
    procedure of its operator when the region takes the earth model (`nadearth`),
    as #render_nadops_c renders its directions; a `sep` row writes a row of
    asterisks. A side is the box type itself or one of the region's `nadsides`;
    the kernel takes the sides in the order its name gives them, two sides of one
    variable are numbered, and a side marked `free` is released after the call.
    A region of another distance function (`distfn`) takes templates/distpairs.c.tmpl
    and the parts of its #_DISTFNS entry, its operator procedure only where that
    entry has one; a side marked `byval` holds its value as a Datum."""
    spec = _DISTFNS[bt["distfn"]] if bt.get("distfn") else {}
    blocks = read_template(_nadtmpl(bt)).rstrip("\n").split("\n\n")
    if not bt.get("nadearth") or (spec and not spec["opr"]):
        blocks = blocks[:1]
    box = bt["box"]
    sides = {box: {"c": bt["boxc"], "var": "box", "getarg": bt["getarg"],
                   "desc": bt["boxdesc"], "descpl": bt["boxdescpl"]},
             **bt["nadsides"]}
    earth = ("  bool spheroid = true;\n  if (PG_NARGS() > 2)\n"
             "    spheroid = PG_GETARG_BOOL(2);\n") if bt.get("nadearth") else ""
    out = []
    for row in bt["nadpairs"]:
        if row == "sep":
            out.append("/" + "*" * 77 + "/")
            continue
        left, right, kernel = row
        names = [sides[left]["var"], sides[right]["var"]]
        if names[0] == names[1]:
            names = [f"{names[0]}1", f"{names[0]}2"]
        if left == right:
            between = f"two {sides[left]['descpl']}"
        else:
            between = (f"{_article(sides[left]['desc'])} and "
                       f"{_article(sides[right]['desc'])}")
        decls = "\n".join(
            f"  {sides[s]['c']} {'' if sides[s].get('byval') else '*'}{v} = "
            f"{sides[s]['getarg']}({i});"
            for i, (s, v) in enumerate(zip((left, right), names)))
        # Two temporal values sharing no time have no answer, which their
        # headers tell without decompressing them
        # (temporal_slices_share_no_time); values the kernel would refuse are
        # read in full and refused by it
        if all(sides[s]["getarg"] == "PG_GETARG_TEMPORAL_P"
               for s in (left, right)):
            decls = ("  if (temporal_slices_share_no_time(PG_GETARG_DATUM(0),\n"
                     "      PG_GETARG_DATUM(1)))\n"
                     "    PG_RETURN_NULL();\n" + decls)
        if left == right:
            kargs = names
        else:
            # A side the kernel names by another token (`token`) is found by it
            byside = {sides[s].get("token", s): v for s, v in zip((left, right), names)}
            kargs = [byside[k] for k in kernel.split("_") if k in byside]
        if bt.get("nadearth"):
            kargs = kargs + ["spheroid"]
        frees = "".join(f"  PG_FREE_IF_COPY({v}, {i});\n"
                        for i, (s, v) in enumerate(zip((left, right), names))
                        if sides[s].get("free"))
        vals = {"A": left, "B": right, "NADGROUP": bt["nadgroup"],
                "BETWEEN": between, "DECLS": decls, "EARTH": earth,
                "KERNEL": kernel, "KARGS": ", ".join(kargs),
                "FREES": frees,
                **{k: v for k, v in spec.items() if k != "opr"}}
        for b in blocks:
            for k, v in vals.items():
                b = b.replace("{" + k + "}", v)
            out.append(_wrap_doc(b))
    return "\n\n".join(out) + "\n"


def splice_nadops_c(filetext: str, box: str, rendered: str,
                    tmpl: str = "nadops.c.tmpl") -> str:
    """Replace the text strictly between the box's NAD markers with `rendered`."""
    begin, end = _nadops_c_markers(box, tmpl)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def extract_nadops_c(filetext: str, box: str, tmpl: str = "nadops.c.tmpl") -> str:
    """Return the current text between the box's NAD markers (for --validate)."""
    begin, end = _nadops_c_markers(box, tmpl)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[b:e]


def bootstrap_nadops_c(filetext: str, bt: dict, rendered: str) -> str:
    """Wrap the hand-written wrappers, from the base by temporal one through the
    temporal by temporal one (#_posops_c_block slices each), in the box's NAD
    markers, refusing unless they read as the region renders them."""
    box, tside, base = bt["box"], bt["tside"], bt["nadbase"]["side"]
    first = _posops_c_block(filetext, f"NAD_{base}_{tside}")
    last = _posops_c_block(filetext, f"NAD_{tside}_{tside}")
    if not first or not last:
        raise SystemExit(f"bootstrap nadops {box}: {bt['nadfile']} does not hold "
                         f"NAD_{base}_{tside} and NAD_{tside}_{tside} once each")
    start, stop = first[0], last[1]
    if filetext[start:stop] != rendered:
        raise SystemExit(f"bootstrap nadops {box}: the wrappers of {bt['nadfile']} "
                         "differ from the region the template renders")
    begin, end = _nadops_c_markers(box)
    return filetext[:start] + begin + rendered + end + filetext[stop:]


def bootstrap_nadpairs_c(filetext: str, bt: dict, rendered: str) -> str:
    """Wrap the hand-written wrappers of a region listing `nadpairs`, from the
    first pair's wrapper through the last pair's (its operator procedure under
    `nadearth`), which #_posops_c_block slices, in the region's NAD markers,
    refusing unless they read as #render_nadpairs_c renders them, as
    #bootstrap_nadops_c refuses."""
    region = bt["region"]
    spec = _DISTFNS[bt["distfn"]] if bt.get("distfn") else {"FN": "NAD", "opr": True}
    fn = spec["FN"]
    pairs = [r for r in bt["nadpairs"] if r != "sep"]
    (a0, b0, _), (a1, b1, _) = pairs[0], pairs[-1]
    lastname = f"{fn}_{a1}_{b1}" + ("_opr" if bt.get("nadearth") and spec["opr"] else "")
    first = _posops_c_block(filetext, f"{fn}_{a0}_{b0}")
    last = _posops_c_block(filetext, lastname)
    if not first or not last:
        raise SystemExit(f"bootstrap nadops {region}: {bt['nadfile']} does not hold "
                         f"{fn}_{a0}_{b0} and {lastname} once each")
    start, stop = first[0], last[1]
    if filetext[start:stop] != rendered:
        raise SystemExit(f"bootstrap nadops {region}: the wrappers of {bt['nadfile']} "
                         "differ from the region the template renders")
    begin, end = _nadops_c_markers(region, _nadtmpl(bt))
    return filetext[:start] + begin + rendered + end + filetext[stop:]


def nadregions(mf: dict) -> list:
    """The regions of nearest approach distance wrappers: each box type naming a
    `nadfile`, then each family its entry lists in `nadfamilies`, which takes the
    box's own keys and names its region after the family"""
    out = []

    def with_distfns(region: dict):
        """A region, then one per distance function its `distfns` lists, named
        <region>_<function> and listing that function's pairs in place of the
        nearest approach distance ones, which #render_nadpairs_c renders"""
        out.append(region)
        for fn, entry in (region.get("distfns") or {}).items():
            # An entry is its pairs, or its pairs and the side keys it overrides
            rows = entry if isinstance(entry, list) else entry["pairs"]
            over = {} if isinstance(entry, list) else entry.get("sides", {})
            sides = {**region.get("nadsides", {})}
            for side, keys in over.items():
                sides[side] = {**sides.get(side, {}), **keys}
            out.append({**region, "region": f"{region['region']}_{fn}",
                        "nadpairs": rows, "distfn": fn, "nadsides": sides})

    for bt in mf.get("boxtypes", []):
        if bt.get("nadfile"):
            with_distfns({**bt, "region": bt["box"]})
        for fam in bt.get("nadfamilies", []):
            with_distfns({**{k: bt[k] for k in
                             ("box", "boxc", "getarg", "boxdesc", "boxdescpl")},
                          **fam, "region": fam["family"]})
    return out


# --- C spatialrels (predicate axis) --------------------------------------
# The ever/always PG wrapper surface (E<Rel>/A<Rel>_<dir> + @sqlfn) is generated
# per FAMILY into the region between the GENERATED-SPATIALRELS markers of a
# hand-written .c file (mirroring boxops). Each predicate contributes a section
# banner + one wrapper block per (direction, quantifier); every block just
# dispatches to the hand-written MEOS ea_<rel>_<dir> kernel with EVER/ALWAYS, so
# the whole surface is 100% mechanical from (predicate, quantifier, direction) —
# which makes a missing overload or a wrong-direction/quantifier tag impossible.
def _spatialrels_markers(family: str):
    begin = (f"/* GENERATED-SPATIALRELS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/spatialrels.c.tmpl;\n"
             " * DO NOT EDIT BY HAND; edit the template + manifest.d/spatialrel_families.yaml "
             "and re-run. */\n")
    return begin, f"/* GENERATED-SPATIALRELS-END {family} */\n"


# The three ever/always directions in file order and the generic PG dispatcher
# each maps to. Each direction emits an EVER then ALWAYS wrapper; the @brief noun
# phrase is per-predicate (transitive "X contains Y" vs symmetric "X and Y are
# disjoint"), so it comes from the manifest `briefs` map, not a shared subj/obj.
# A predicate may restrict itself to a subset of directions (`directions:`), swap
# the dispatcher (`disp:`, e.g. dwithin's EA_dwithin_* which carries a distance),
# and pin one MEOS kernel across both arg orders (`meos_fixed:`, dwithin's
# ea_dwithin_tgeo_geo) — every other predicate uses the defaults below.
_SR_ORDER = ["geo_tgeo", "tgeo_geo", "tgeo_tgeo"]
_SR_DISP = {
    "geo_tgeo":  "EA_spatialrel_geo_tspatial",
    "tgeo_geo":  "EA_spatialrel_tspatial_geo",
    "tgeo_tgeo": "EA_spatialrel_tspatial_tspatial",
}


def _wrap_brief(text: str, width: int = 80) -> str:
    """Greedy word-wrap a @brief string to the 80-column house style. The first
    line carries the ` * @brief ` prefix, continuation lines ` * `; returns the
    text to substitute for {BRIEF} (continuation lines already prefixed)."""
    first, cont = " * @brief ", " * "
    lines, cur, prefix = [], "", first
    for w in text.split(" "):
        cand = w if not cur else cur + " " + w
        if len(prefix) + len(cand) <= width:
            cur = cand
        else:
            lines.append(cur)
            cur, prefix = w, cont
    lines.append(cur)
    return lines[0] + "".join("\n" + cont + l for l in lines[1:])


def render_spatialrels(fam: dict) -> str:
    """Render the ever/always PG wrapper region for one family: per predicate a
    banner + wrapper blocks (one per direction x ever/always), or one per
    direction for a temporal family. Roundtrips exactly."""
    banner_t, block_t = read_template("spatialrels.c.tmpl").split("\n\n")
    block_t = block_t.rstrip("\n")
    # A family whose type is not tgeo (e.g. tcbuffer) overrides the geo defaults:
    # its own @ingroup (mobilitydb_<fam>_rel_ever), its own direction order (the
    # cbuffer 5-direction shape adds the base-value directions), and its own
    # dispatcher map. contains/covers/... inherit these; a predicate may still
    # subset the directions or swap one dispatcher.
    ingroup = fam.get("ingroup", "mobilitydb_geo_rel_ever")
    order = fam.get("order", _SR_ORDER)
    disp_map = fam.get("disp", _SR_DISP)
    # A temporal family (`temporal: true`) renders the temporal relationships of
    # the same predicates: one T<Rel>_<dir> wrapper per direction, answering a
    # temporal boolean through the family dispatcher over the MEOS
    # t<rel>_<dir> kernel, which takes no quantifier
    temporal = fam.get("temporal", False)
    out = []
    for pred in fam["predicates"]:
        out.append(banner_t.replace("{BANNER}", pred["banner"]))
        disp_over = pred.get("disp", {})
        meos_fixed = pred.get("meos_fixed")
        # A direction listed in `flags` calls a dispatcher choosing its kernel
        # itself, which takes the quantifier and that flag (the geo touches,
        # whose dispatcher picks the point or the geometry kernel)
        flags = pred.get("flags", {})
        for direc in pred.get("directions", order):
            disp = disp_over[direc] if direc in disp_over else disp_map[direc]
            if temporal:
                meos = meos_fixed or f"t{pred['rel']}_{direc}"
                ret = f"  return {disp}(fcinfo, &{meos});"
                if len(ret) > 80:
                    ret = f"  return {disp}(fcinfo,\n    &{meos});"
                sub = {
                    "FN": f"T{pred['rel']}_{direc}",
                    "BRIEF": _wrap_brief("Return a temporal boolean that states "
                                         "whether " + pred["briefs"][direc]),
                    "SQLFN": f"t{pred['Rel']}",
                    "RETURN": ret,
                    "INGROUP": ingroup,
                }
                frag = block_t
                for k, v in sub.items():
                    frag = frag.replace("{" + k + "}", v)
                out.append(frag)
                continue
            meos = meos_fixed or f"ea_{pred['rel']}_{direc}"
            for ea, word, low in (("E", "ever", "e"), ("A", "always", "a")):
                brief = _wrap_brief(
                    "Return true if " + pred["briefs"][direc].replace("{word}", word))
                # The return statement wraps to the 80-column house style when the
                # dispatcher + kernel names are long (the cbuffer base-value
                # directions); the geo directions stay on one line unchanged.
                eaq = "EVER" if ea == "E" else "ALWAYS"
                if direc in flags:
                    ret = f"  return {disp}(fcinfo, {eaq}, {flags[direc]});"
                else:
                    ret = f"  return {disp}(fcinfo, &{meos}, {eaq});"
                if len(ret) > 80:
                    ret = f"  return {disp}(fcinfo, &{meos},\n    {eaq});"
                sub = {
                    "FN": f"{ea}{pred['rel']}_{direc}",
                    "BRIEF": brief,
                    "SQLFN": f"{low}{pred['Rel']}",
                    "RETURN": ret,
                    "INGROUP": ingroup,
                }
                frag = block_t
                for k, v in sub.items():
                    frag = frag.replace("{" + k + "}", v)
                out.append(frag)
    # Trailing newline so the region ends "}\n" before the END marker line
    # (mirrors the boxops convention where the region content ends with "\n").
    return "\n\n".join(out) + "\n"


def splice_spatialrels(filetext: str, family: str, rendered: str) -> str:
    begin, end = _spatialrels_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def extract_spatialrels(filetext: str, family: str) -> str:
    begin, end = _spatialrels_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[b:e]


# --- dwithin (SQL spatialrels PG wrappers, distinct shape) ---------------
# dwithin does not fit the shared spatialrels dispatch: each direction has a
# static helper EA_dwithin_<dir>(fcinfo, ever) that reads the two operands and
# the distance and calls the e/a MEOS kernel directly (no &meos dispatcher arg),
# with two thin public wrappers on top. The static helper uses its own template;
# the public wrappers reuse the shared spatialrels block (only {RETURN} differs).
_DW_GET = {
    "GSERIALIZED *": "PG_GETARG_GSERIALIZED_P",
    "Temporal *":    "PG_GETARG_TEMPORAL_P",
    "Cbuffer *":     "PG_GETARG_CBUFFER_P",
}


def _dwithin_wrappers(block_t, ingroup, direc, noun, ret_fn):
    """The two (ever/always) public wrappers for one dwithin direction. `ret_fn`
    maps the EVER/ALWAYS token to the wrapper's return statement (a call to either
    a local static dispatcher or a shared family-wide one)."""
    out = []
    for ea, word in (("E", "ever"), ("A", "always")):
        eaq = "EVER" if ea == "E" else "ALWAYS"
        out.append(
            block_t.replace("{FN}", f"{ea}dwithin_{direc}")
                   .replace("{INGROUP}", ingroup)
                   .replace("{BRIEF}", _wrap_brief(
                        f"Return true if {noun} are {word} within a distance"))
                   .replace("{SQLFN}", f"{'e' if ea == 'E' else 'a'}Dwithin")
                   .replace("{RETURN}", ret_fn(eaq)))
    return out


def render_dwithin(fam: dict) -> str:
    """Render the ever/always dwithin region. Each direction is either `local`
    (its own static dispatcher reading the operands and calling the kernel, plus
    two public wrappers — the cbuffer shape) or `shape: shared` (it reuses a
    family-wide EA_dwithin_* dispatcher with a fixed kernel and emits only the two
    wrappers — the geo/tgeo mixed directions of rgeo). A local dispatcher calls
    its kernel either as a single `ea_` function taking `ever` as its last
    argument (`ever_arg: true`, rgeo) or as an `ever ? e... : a...` ternary over
    separate kernels (cbuffer)."""
    banner_t, block_t = read_template("spatialrels.c.tmpl").split("\n\n")
    block_t = block_t.rstrip("\n")
    disp_t = read_template("dwithin_dispatcher.c.tmpl").rstrip("\n")
    ingroup = fam.get("ingroup", "mobilitydb_geo_rel_ever")
    out = [banner_t.replace("{BANNER}", fam["banner"])]
    for direc in fam["order"]:
        d = fam["directions"][direc]
        if d.get("shape") == "shared":
            out += _dwithin_wrappers(
                block_t, ingroup, direc, d["noun"],
                lambda eaq: f"  return {d['disp']}(fcinfo, &{d['kernel']}, {eaq});")
            continue
        args = sorted(d["args"], key=lambda a: a["pos"])
        decls = "\n".join(
            f"  {a['type']}{a['var']} = {_DW_GET[a['type']]}({a['pos']});" for a in args)
        frees = "\n".join(
            f"  PG_FREE_IF_COPY({a['var']}, {a['pos']});" for a in args)
        if d.get("ever_arg"):
            result = f"  int result = ea_dwithin_{d['kernel']}({d['kargs']});"
        else:
            result = (f"  int result = ever ? edwithin_{d['kernel']}({d['kargs']}) :\n"
                      f"    adwithin_{d['kernel']}({d['kargs']});")
        # A geography direction reads its earth model from argument `spheroid`
        # when the SQL signature states it, the spheroid otherwise, as
        # `area(stbox, spheroid)` does; the guarded local is what the MEOS-API
        # catalog reads as the default of a signature omitting the argument.
        sph = d.get("spheroid")
        spheroid = "" if sph is None else (
            f"  bool spheroid = true;\n  if (PG_NARGS() > {sph})\n"
            f"    spheroid = PG_GETARG_BOOL({sph});\n")
        out.append(
            disp_t.replace("{BRIEF}", _wrap_brief(
                        f"Return true if {d['noun']} are ever/always within a distance"))
                  .replace("{DIR}", direc)
                  .replace("{DECLS}", decls)
                  .replace("{SPHEROID}", spheroid)
                  .replace("{RESULT}", result)
                  .replace("{FREES}", frees))
        out += _dwithin_wrappers(
            block_t, ingroup, direc, d["noun"],
            lambda eaq: f"  return EA_dwithin_{direc}(fcinfo, {eaq});")
    return "\n\n".join(out) + "\n"


# --- temporal spatial relationships (SQL, whole-file; native + cast) -----
# Every Temporal<T>'s tXxx(base?, base?) -> tbool surface is one (predicate x
# direction) matrix rendered into the shared file-comment + {BODY} shape. `impl`
# (default `native`) picks how each cell's CREATE FUNCTION body is built:
#  - native (cbuffer, tgeo, tpoint) - the family has its own C kernel per
#    (predicate, direction), declared `AS 'MODULE_PATHNAME', '<Symbol>'`.
#    `geometry`/`geography` tokenize to `geo`, and every temporal geo/point
#    flavour (tgeometry/tgeography as well as tgeompoint/tgeogpoint, which
#    temporalize the same tgeo_* kernel) tokenizes to `tgeo`, in the C symbol
#    T<rel>_<left>_<right>; a direction may also carry `strict: false` (a
#    non-strict wrapper, still `LANGUAGE C IMMUTABLE PARALLEL SAFE` minus the
#    STRICT keyword) and/or a `comment` line emitted immediately above it (an
#    alias note, e.g. "Alias for temporal not equals, that is, tgeo_tne or
#    #<>").
#  - cast (the cell indexes, pose, rgeo) - the family has no relationship
#    kernel of its own. Per the cast-only spatial-uniformization rule (geo is
#    the one place the relationship logic lives; nothing else re-implements
#    it — memory north-star-spatial-cast-only-no-duplication), it converts
#    each of its own operands to tgeometry via `convert` (`@N@` marks the
#    operand position) and re-delegates to tgeometry's SQL-callable
#    @extschema@.<Pred>; a `geometry` operand always passes through raw (it
#    IS the delegation target, never converted).
# Both impls share the (predicate, direction) matrix: a predicate normally
# reuses the family-wide `directions` list, but a family whose matrix is not
# uniform (tgeo/tpoint) gives that predicate its own `directions` override
# (`name`+`directions` instead of a bare predicate name). Only the per-cell
# body differs; both open each predicate with its banner.
#
# templates/tempspatialrels_native.sql.tmpl (native) and
# templates/tempspatialrels.sql.tmpl (cast) are byte-identical file-comment + {BODY}
# wrappers; both exist only so a generated file's banner truthfully names the
# template it was rendered from.
_NATIVE_TSR_FN = (
    "CREATE FUNCTION {PRED}({LEFT}, {RIGHT}{DIST})\n"
    "  RETURNS tbool\n"
    "  AS 'MODULE_PATHNAME', '{SYMBOL}'\n"
    "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;")

_CAST_TSR_FN = (
    "CREATE FUNCTION {PRED}({LEFT}, {RIGHT}{DIST})\n"
    "  RETURNS tbool\n"
    "  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE\n"
    "  AS $$ SELECT @extschema@.{PRED}({ARGS}) $$;")

# The C symbol names the operation at the SUPERCLASS level: `geo` covers
# geometry/geography, and `tgeo` covers every temporal geo/point flavour
# (tgeometry/tgeography as well as tgeompoint/tgeogpoint, which temporalize the
# same tgeo_* kernel); every other type is its own token. The SQL signature
# still carries the concrete argument type.
_NATIVE_TSR_SUPERCLASS = {
    "geometry": "geo", "geography": "geo",
    "tgeometry": "tgeo", "tgeography": "tgeo",
    "tgeompoint": "tgeo", "tgeogpoint": "tgeo",
}


def _native_tsr_token(t: str) -> str:
    """The C-symbol superclass token for a concrete argument type."""
    return _NATIVE_TSR_SUPERCLASS.get(t, t)


def _tsr_cast_operand(t: str, pos: int, convert: str) -> str:
    """One cast-family operand's SQL expression: `geometry` (the delegation
    target) passes through raw; the family's own type converts via
    `convert` (`@N@` -> the operand's `$`-position)."""
    if t == "geometry":
        return f"${pos}"
    return convert.replace("@N@", f"${pos}")


# A cast family whose values are POINTS reaches the geometry engine as a
# `tgeompoint`, which is the cast target the value's geometry names: a
# `tgeompoint` carries linear interpolation, a `tgeometry` cannot (two
# consecutive geometries need not even share a type, so there is nothing to
# interpolate along). Such a family also declares the matrix ITS target
# declares — a moving point neither contains nor covers a geometry, and two
# moving points do not touch — so its `predicates` list the same cells the
# `tpoint` entry lists.
def _tsr_cast_body(pred: str, d: dict, fam: dict) -> str:
    """One cast-family CREATE FUNCTION: both operands converted (or passed
    through raw) and re-delegated to the target's same-named predicate. When
    BOTH operands need conversion (the own-type x own-type direction), the
    call wraps onto a second line indented to the column of the CREATE
    FUNCTION signature's argument list, matching the historical hand-tuned
    alignment every cast family's committed SQL already carries."""
    convert = fam["convert"]
    l = _tsr_cast_operand(d["l"], 1, convert)
    r = _tsr_cast_operand(d["r"], 2, convert)
    dist_sig = ", dist float" if pred == "tDwithin" else ""
    dist_arg = ", $3" if pred == "tDwithin" else ""
    if d["l"] != "geometry" and d["r"] != "geometry":
        indent = " " * (len("CREATE FUNCTION ") + len(pred) + 1)
        args = f"{l},\n{indent}{r}{dist_arg}"
    else:
        args = f"{l}, {r}{dist_arg}"
    return _CAST_TSR_FN.format(PRED=pred, LEFT=d["l"], RIGHT=d["r"], DIST=dist_sig, ARGS=args)


def render_tempspatialrels(fam: dict) -> str:
    """Render one family's whole tempspatialrels SQL file: per predicate one
    CREATE FUNCTION per direction, native (`AS 'MODULE_PATHNAME', ...`) or
    cast-and-delegate (`AS $$ SELECT @extschema@... $$`) per `fam['impl']`
    (default 'native') — see the module comment above."""
    impl = fam.get("impl", "native")
    tmpl_name = "tempspatialrels.sql.tmpl" if impl == "cast" else "tempspatialrels_native.sql.tmpl"
    tmpl = read_template(tmpl_name)
    banner = ("/*****************************************************************************\n"
              " * {PRED}\n"
              " *****************************************************************************/")
    units = []
    for pred in fam["predicates"]:
        if isinstance(pred, dict):
            name = pred["name"]
            directions = pred["directions"] if "directions" in pred \
                else fam["directions"]
            # A predicate can override the impl of its family, for a
            # relationship that the family computes itself
            pimpl = pred.get("impl", impl)
        else:
            name, directions, pimpl = pred, fam["directions"], impl
        if pimpl == "cast":
            units.append(banner.replace("{PRED}", name) + "\n\n" +
                         "\n".join(_tsr_cast_body(name, d, fam) for d in directions))
            continue
        dist = ", dist float" if name == "tDwithin" else ""
        stem = "T" + name[1:].lower()                      # tContains -> Tcontains
        lines = []
        for d in directions:
            if d.get("comment"):
                lines.append(f"-- {d['comment']}")
            # A geodetic direction reads its earth model from argument
            # `spheroid`, as eDwithin of temporal geography points does
            ddist = dist + (",\n    spheroid boolean DEFAULT true"
                            if d.get("spheroid") else "")
            lines.append(_NATIVE_TSR_FN.format(
                PRED=name, LEFT=d["l"], RIGHT=d["r"], DIST=ddist,
                SYMBOL=f"{stem}_{_native_tsr_token(d['l'])}_{_native_tsr_token(d['r'])}"))
        units.append(banner.replace("{PRED}", name) + "\n\n" + "\n".join(lines))
    body = "\n\n".join(units)
    # The template carries the file comment: the family's `brief` and, when it
    # states one, its `details`.
    return generated(tmpl.replace("{BRIEF}", fam["brief"])
                         .replace("{DETAILS}\n", details_lines(fam.get("details")))
                         .replace("{BODY}", _geography_twins(body, fam.get("geography"))),
                     tmpl_name)


# --- Ever/always spatial relationships (SQL, whole-file, native) -----------
# A family implementing the ever and always relationships as C kernels of its own
# (cbuffer, tgeo, tpoint, rgeo) declares each (predicate, direction) cell twice,
# the ever then the always one, over the C symbol E<rel>_<left>_<right> or
# A<rel>_<left>_<right>, the operands tokenized to their superclass as the
# temporal relationships tokenize them (`symbol`, of the family or of one
# predicate, maps a type to another token).
# A predicate reuses the family-wide `directions` unless it lists its own; a
# direction marked `gap` opens a group of its own after a blank line, one marked
# `ever_only` has no always cell, and one marked `spheroid` reads the earth model.
# `support` names the quantifiers whose cells carry the support function of the
# index, by default both and per predicate overridable; `note` is a comment
# ahead of the always cells. A family casting to its target instead takes the
# cast template, through `files: [spatialrels]` of subtypes.yaml.
_NATIVE_SR_FN = (
    "CREATE FUNCTION {PRED}({LEFT}, {RIGHT}{DIST})\n"
    "  RETURNS boolean\n"
    "  AS 'MODULE_PATHNAME', '{SYMBOL}'\n"
    "{SUPPORT}"
    "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;")


def render_native_spatialrels(fam: dict) -> str:
    """Render one family's whole ever/always spatialrels SQL file, as
    #render_tempspatialrels renders its native temporal twin: per predicate its
    banner, the ever cell of each direction, a separator, then the always cells
    (see the comment above)."""
    tmpl_name = "spatialrels_native.sql.tmpl"
    tmpl = read_template(tmpl_name)
    rule = "/" + "*" * 77 + "/"
    symtok = {**_NATIVE_TSR_SUPERCLASS, **(fam.get("symbol") or {})}
    units = []
    for pred in fam["predicates"]:
        if isinstance(pred, dict):
            name = pred["name"]
            directions = pred.get("directions", fam["directions"])
            support = pred.get("support", fam.get("support", ["e", "a"]))
            note = pred.get("note")
            tokens = {**symtok, **(pred.get("symbol") or {})}
        else:
            name, directions = pred, fam["directions"]
            support, note = fam.get("support", ["e", "a"]), None
            tokens = symtok
        dist = ", dist float" if name == "Dwithin" else ""

        def cells(q: str) -> str:
            """The cells of one quantifier, as #_NATIVE_TSR_FN lays out a cell"""
            out, gap = [], False
            for d in directions:
                # A group opens at its first cell this quantifier has
                gap = gap or bool(d.get("gap"))
                if q == "a" and d.get("ever_only"):
                    continue
                ddist = dist + (", spheroid boolean DEFAULT true"
                                if d.get("spheroid") else "")
                sym = (f"{q.upper()}{name.lower()}_{tokens.get(d['l'], d['l'])}_"
                       f"{tokens.get(d['r'], d['r'])}")
                fn = _NATIVE_SR_FN.format(
                    PRED=f"{q}{name}", LEFT=d["l"], RIGHT=d["r"], DIST=ddist,
                    SYMBOL=sym,
                    SUPPORT="  SUPPORT tspatial_supportfn\n" if q in support else "")
                out.append(("\n" if gap and out else "") + fn)
                gap = False
            return "\n".join(out)

        banner = f"{rule[:-1]}\n * e{name}, a{name}\n {rule[1:]}"
        always = "".join(f"-- {l}\n" for l in note.split("\n")) + "\n" if note else ""
        units.append(f"{banner}\n\n{cells('e')}\n\n{rule}\n\n{always}{cells('a')}")
    body = "\n\n".join(units) + f"\n\n{rule}"
    return generated(tmpl.replace("{BRIEF}", fam["brief"])
                         .replace("{DETAILS}\n", details_lines(fam.get("details")))
                         .replace("{BODY}", body), tmpl_name)


# --- SQL accessors (per-family, region-in-file) --------------------------
# The Temporal<T> accessor surface (tempSubtype..segments) is declared INLINE in
# each family's type file (052_tgeo, 202_tcbuffer, ...), not a separate numbered
# file. It follows ONE canonical order for every temporal type — the order of the
# "Accessors" <sect1> in doc/temporal_types_p1.xml — so a single generic template
# (templates/accessors.sql.tmpl) emits the whole block; the only per-family
# variation is the tokens {TEMP} (the temporal type), {BASE} (its base value type)
# and {BASESET} (the base value-collection type). The generator emits the region
# between the GENERATED-ACCESSORS markers in `file`. `reference: true` = the
# committed region must self-regenerate byte-for-byte.
def _accessors_markers(family: str):
    begin = (f"-- GENERATED-ACCESSORS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/accessors.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/accessor_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-ACCESSORS-END {family}\n"


def render_accessors(fam: dict) -> str:
    """Render the accessor region for one family from its per-base-type `types`
    table. ONE renderer serves every family: a spatial subtype is a single-element
    `types` (one function per accessor, and — carrying no numeric/orderable flag —
    none of the gated TNumber accessors), the base Temporal<T> is all five base
    types. An old {temp/base/baseset} family is normalized to a one-element table,
    so this reproduces the merged subtype regions byte-for-byte. Groups are emitted
    accessor-outer / type-inner and separated by one blank line; the gated accessors
    slot in at their canonical positions for the types that carry them.

    Every accessor_families entry uses this `types` table — geo/tpoint used to carry
    an explicit `blocks` sequence (getValues folded into a differently-named/
    positioned valueSet, valueAtTimestamp relocated under Restriction Functions,
    timeSpan hoisted out as an early cast target) rendered by a since-retired
    render_accessor_blocks(); normalizing that content onto the canonical order
    (rename to getValues, timeSpan/valueAtTimestamp back at their template
    positions, a VALNRET override for tpoint's pre-existing valueN signature) let
    it join this templated path like every sibling family."""
    types = fam.get("types") or [{"temp": fam["temp"],
                                  "base": fam.get("base", ""),
                                  "baseset": fam.get("baseset", "")}]
    pools = presence_pools(types)
    groups = []
    for comment, fns, name in _accessor_blocks(read_template("accessors.sql.tmpl")):
        groups.append(_render_group(comment, fns, types))
        for gname in _GATED_AFTER.get(name, []):
            groups.append(_render_group("", _GATED[gname], pools[_GATED_PRESENCE[gname]]))
    return "\n" + "\n\n".join(g for g in groups if g) + "\n"


# --- SQL accessors: base Temporal<T> multi-base-type mode ----------------
# The base type file (022_temporal) declares the SAME accessor surface, but for
# EVERY base type (tbool/tint/tbigint/tfloat/ttext) in one region, grouped
# accessor-outer / type-inner (all types' getValue, then all types' getTimestamp,
# ...). It also carries the TNumber/orderable-only accessors that the spatial
# subtypes lack: valueSet (the discrete value set, numeric only), minValue/maxValue
# (orderable), avgValue (numeric) and minInstant/maxInstant (orderable). These are
# emitted from the same canonical order as the shared template, with the gated
# accessors slotted at their canonical positions (valueSet with the value-collection
# group after getValues; the value/instant reductions after valueN, before
# valueAtTimestamp — doc/temporal_alpha.xml `talpha_accessors`). A `temporal` family
# in the manifest carries `types:` (a per-base-type token table) instead of the
# single {TEMP}/{BASE}/{BASESET}, which selects this multi-type renderer.
#
# The gated fragments are NOT in the shared subtype template (the spatial families
# have none of them), so they live here as literal blocks with their own tokens:
# {VSET} = the discrete value-set type (intset/bigintset/floatset). getValue/
# startValue/endValue/valueN/valueAtTimestamp/minValue/maxValue all return {BASE};
# avgValue returns float; minInstant/maxInstant return {TEMP}.
_GATED = {
    "valueSet": ("CREATE FUNCTION valueSet({TEMP})\n"
                 "  RETURNS {VSET}\n"
                 "  AS 'MODULE_PATHNAME', 'Temporal_valueset'\n"
                 "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;"),
    "minValue": ("CREATE FUNCTION minValue({TEMP})\n"
                 "  RETURNS {BASE}\n"
                 "  AS 'MODULE_PATHNAME', 'Temporal_min_value'\n"
                 "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;"),
    "maxValue": ("CREATE FUNCTION maxValue({TEMP})\n"
                 "  RETURNS {BASE}\n"
                 "  AS 'MODULE_PATHNAME', 'Temporal_max_value'\n"
                 "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;"),
    "avgValue": ("CREATE FUNCTION avgValue({TEMP})\n"
                 "  RETURNS float\n"
                 "  AS 'MODULE_PATHNAME', 'Tnumber_avg_value'\n"
                 "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;"),
    "minInstant": ("CREATE FUNCTION minInstant({TEMP})\n"
                   "  RETURNS {TEMP}\n"
                   "  AS 'MODULE_PATHNAME', 'Temporal_min_instant'\n"
                   "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;"),
    "maxInstant": ("CREATE FUNCTION maxInstant({TEMP})\n"
                   "  RETURNS {TEMP}\n"
                   "  AS 'MODULE_PATHNAME', 'Temporal_max_instant'\n"
                   "  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;"),
}
# Which base types carry each gated accessor: `numeric` = tint/tbigint/tfloat
# (a type entry sets numeric: true), `orderable` = those + ttext (orderable: true).
_GATED_PRESENCE = {
    "valueSet": "numeric", "avgValue": "numeric",
    "minValue": "orderable", "maxValue": "orderable",
    "minInstant": "orderable", "maxInstant": "orderable",
}
# Gated accessors inserted AFTER the named common accessor's group, in order.
_GATED_AFTER = {
    "getValues": ["valueSet"],
    "valueN": ["minValue", "maxValue", "avgValue", "minInstant", "maxInstant"],
}


def _accessor_blocks(template_text: str):
    """Split the shared template into ordered groups. Each group is
    (lead_comment, fn_text, first_fn_name): the leading ``-- ...`` comment lines
    (emitted once per group) and the CREATE FUNCTION body/bodies (one, or the
    tempSubtype+tempBasetype pair) that repeat per base type."""
    groups = []
    for blk in template_text.strip("\n").split("\n\n"):
        lines = blk.split("\n")
        comment = "\n".join(l for l in lines if l.startswith("--"))
        fns = "\n".join(l for l in lines if not l.startswith("--"))
        name = next((l.split("(")[0].removeprefix("CREATE FUNCTION ").strip()
                     for l in lines if l.startswith("CREATE FUNCTION")), "")
        groups.append((comment, fns, name))
    return groups


def _sub_type(text: str, t: dict) -> str:
    """Substitute one base type's tokens into a group/fragment body. {VSET} first
    (it is only present in valueSet), then {BASESET}, then {BASE}, then {TEMP}.
    {GVSYM} is the getValues C symbol: Temporal_valueset by default, but the value
    domain of a number is a spanset, so a numeric type overrides it (Tnumber_valuespans).
    {VALRET}/{VALSYM} are the return type and C-symbol stem of the materialized-value
    accessors (startValue/endValue/valueN/valueAtTimestamp): {BASE} via Temporal_* by
    default, but a family whose value is materialized from a companion payload overrides
    them (trgeometry re-applies the pose to its reference geometry -> geometry via
    Trgeometry_*), while getValue keeps the raw stored {BASE}. {VALNRET} is valueN's own
    return type, {VALRET} by default; tgeompoint/tgeogpoint's valueN pre-dates the
    geometry(Point)/geography(Point) typmod startValue/endValue/valueAtTimestamp carry,
    so it overrides down to the bare base type to reproduce that pre-existing signature."""
    return (text.replace("{VSET}", t.get("valueset", ""))
                .replace("{GVSYM}", t.get("gvsym", "Temporal_valueset"))
                .replace("{VALRET}", t.get("valret", t["base"]))
                .replace("{VALNRET}", t.get("valnret", t.get("valret", t["base"])))
                .replace("{VALSYM}", t.get("valsym", "Temporal"))
                .replace("{BASESET}", t.get("baseset", ""))
                .replace("{BASE}", t["base"])
                .replace("{TEMP}", t["temp"]))


def _render_group(comment: str, fns: str, types: list) -> str:
    """One canonical accessor group emitted for each applicable base type, the
    lead comment printed once (house style: no blank line between the per-type
    functions within a group)."""
    if not types:
        return ""
    body = "\n".join(_sub_type(fns, t) for t in types)
    return (comment + "\n" + body) if comment else body


def splice_accessors(filetext: str, family: str, rendered: str) -> str:
    begin, end = _accessors_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def extract_accessors(filetext: str, fam) -> str:
    """The committed hand accessor block. Marker-aware, mirroring
    extract_restrictions: if the GENERATED-ACCESSORS region exists, slice between
    its markers (every `types`-mode family, once bootstrapped); otherwise — a
    `blocks`-mode family, still a bare hand-written section — slice from the `/*`
    opening the family's `begin` banner anchor down to, exclusive, the `/*` opening
    the `end` anchor, with NO file mutation (`fam` may still be passed as a bare
    family-name string by a `types`-mode-only caller, since the marker branch never
    needs the dict)."""
    family = fam if isinstance(fam, str) else fam["family"]
    begin, end = _accessors_markers(family)
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


# --- SQL Input/Output: type-I/O sub-family -------------------------------------
# The canonical PG text/binary I/O every temporal type must have (in/out/recv/send +
# the shared typmod/analyze + CREATE TYPE). Pure {TEMP}-token, no base-value
# marshalling. In io_type.sql.tmpl the blocks are separated by a blank line: a block
# that mentions {TEMP} repeats once per base type (no blank line between the per-type
# copies, house style); a block that does not (typmod/analyze) is emitted once.
# Per-type overrides carry the family variation ([[temporal-io-symbol-reuse-matrix]]):
# {IN_SYM} (default Temporal_in; spatial families override T<fam>_in for typmod/SRID
# checks), {OUT_SYM}/{RECV_SYM}/{SEND_SYM} (default Temporal_*; trgeometry overrides
# Trgeometry_* — its reference geometry sits at the start of the text form / end of the
# binary form), and {OUT_NAME}/{SEND_NAME} the referenced SQL fn name (default
# temporal_out/temporal_send; pose/rgeo override tpose_out/trgeometry_out).
def _io_markers(family: str, tmpl: str = "io_type.sql.tmpl"):
    begin = (f"-- GENERATED-IO-BEGIN {family} — "
             f"tools/codegen/inherited/generate.py from templates/{tmpl};\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/io_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-IO-END {family}\n"


def _io_fam_markers(fam: dict):
    """A family's io markers: the base op-major template family cites
    io_type.sql.tmpl; a spatial blocks family renders its CREATE FUNCTIONs from
    the shared four-line skeleton, so its markers cite comparisons.sql.tmpl."""
    return _io_markers(fam["family"],
                       "comparisons.sql.tmpl" if "blocks" in fam else "io_type.sql.tmpl")


def _io_sub(text: str, t: dict) -> str:
    return (text.replace("{IN_SYM}", t.get("in_sym", "Temporal_in"))
                .replace("{OUT_NAME}", t.get("out_name", "temporal_out"))
                .replace("{OUT_SYM}", t.get("out_sym", "Temporal_out"))
                .replace("{RECV_SYM}", t.get("recv_sym", "Temporal_recv"))
                .replace("{SEND_NAME}", t.get("send_name", "temporal_send"))
                .replace("{SEND_SYM}", t.get("send_sym", "Temporal_send"))
                .replace("{TEMP}", t["temp"]))


def render_io_type(fam: dict) -> str:
    """Render the type-I/O region for one family. A spatial `blocks` family renders
    through the generic blocks engine (lit / stmt / fns / group over its `insts`
    token table — the vocabulary the set-file I/O entries established), reproducing
    the type-major hand layout byte-for-byte. The base family renders the op-major
    io_type.sql.tmpl: a template block mentioning {TEMP} repeats per type; a block
    without it (typmod/analyze) is emitted once. Matches the committed region
    byte-for-byte in both shapes."""
    if "blocks" in fam:
        return render_spanfile(fam)
    types = fam.get("types") or [{"temp": fam["temp"]}]
    blocks = []
    for blk in read_template("io_type.sql.tmpl").strip("\n").split("\n\n"):
        if "{TEMP}" in blk:
            blocks.append("\n".join(_io_sub(blk, t) for t in types))
        else:
            blocks.append(blk)
    return "\n" + "\n\n".join(blocks) + "\n"


def splice_io_type(filetext: str, fam: dict, rendered: str) -> str:
    begin, end = _io_fam_markers(fam)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def extract_io_type(filetext: str, fam: dict) -> str:
    """Return the committed type-I/O region. Marker-aware: slice between the
    GENERATED-IO markers once they exist; before the bootstrap inserts them, a
    spatial blocks family slices by its exact `begin`/`end` text anchors (the
    `CREATE TYPE <t>;` shell opening the region and the first text of the next
    surface), mirroring extract_spanfile."""
    begin, end = _io_fam_markers(fam)
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    return filetext[filetext.index(fam["begin"]):filetext.index(fam["end"])]


def bootstrap_io_type(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-IO markers around a spatial blocks family's committed
    hand region (sliced by the same exact `begin`/`end` anchors extract uses), so a
    future non-reference emit is fully declarative with no hand-placed marker.
    Idempotent: once the markers exist the reference/splice path owns the region."""
    start = filetext.index(fam["begin"])
    end = filetext.index(fam["end"])
    begin_m, end_m = _io_fam_markers(fam)
    return filetext[:start] + begin_m + rendered + end_m + "\n" + filetext[end:]


# --- SQL Input/Output: representations sub-family (sub-family B) ----------------
# The WKT/(E)WKT/MF-JSON/(E/Hex)WKB REPRESENTATION converters every temporal type
# carries: as<Fmt>(temp) outputs and <temp>From<Fmt>(...) constructors, all pure
# wiring to the generic Temporal_*/Tspatial_*/Trgeometry_* representation kernels
# (see full-inherited-generation-program §"sub-family B"). Every CREATE FUNCTION is
# the SAME four-line skeleton (templates/representations.sql.tmpl) — only the
# signature {SIG}, return {RET} and backing symbol {SYM} differ — so ONE skeleton
# emits the whole surface; the per-family shape (which ops, in which order/grouping,
# the section headers, and the per-op/per-type symbol + maxdecimaldigits overrides)
# is data in the manifest `representation_families` table.
#
# The base shape (asText/asBinary/asHexWKB/asMFJSON + From{Text,Binary,HexWKB,MFJSON})
# is uniform, and the EWKT/EWKB forms are a class rule:
#   * ewkt_ewkb : EWKT/EWKB are inherited by every TSpatial<T>. A family whose temporal
#     types all belong to tspatial_type() carries the E twin of every plain form it
#     lists (asEWKT beside asText, asEWKB beside asBinary, asHexEWKB beside asHexWKB,
#     FromEWKT/FromEWKB/FromHexEWKB beside FromText/FromBinary/FromHexWKB); --validate
#     refuses one that lacks a twin, and the twins default to the generic Tspatial_*
#     kernels. Setting the SRID is a different capability: a type whose SRID comes from
#     a table (tnpoint from ways, the point clouds from their schema) or from its grid
#     (the cell indexes) has no setSRID, yet it writes and reads the SRID it has.
#   * text form : a family simply omits from its sequence an op its base type cannot
#     answer (the pointcloud asMFJSON is output-only, as its comment in the file says).
# The endian argument `endian text DEFAULT ''` (asBinary/asEWKB/asHexWKB/asHexEWKB) and
# `maxdecimaldigits integer DEFAULT 15` (only float/coordinate-bearing types, per-type
# via the `maxdd` token) are reproduced verbatim.
#
# Region markers for the eventual Phase-2 emit (mirroring _io_markers); Phase-1
# --validate extracts the committed hand block by section-header ANCHORS instead, so
# the deployed .in.sql files are never touched while the template is being proven.
def _representations_markers(family: str):
    begin = (f"-- GENERATED-REPRESENTATIONS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/representations.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/representation_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-REPRESENTATIONS-END {family}\n"


# From-constructor argument types and the as-output return types (the invariant
# structure of each op; the varying part — symbol, maxdecimaldigits/endian
# presence — is computed below or overridden per family).
_REPR_FROM_ARG = {
    "FromText": "text", "FromEWKT": "text", "FromMFJSON": "text",
    "FromBinary": "bytea", "FromEWKB": "bytea",
    "FromHexWKB": "text", "FromHexEWKB": "text",
}
_REPR_AS_RET = {
    "asText": "text", "asEWKT": "text", "asMFJSON": "text",
    "asBinary": "bytea", "asEWKB": "bytea",
    "asHexWKB": "text", "asHexEWKB": "text",
}
_REPR_ARRAY_OPS = {"asText", "asEWKT"}          # carry a `[]` array overload
_REPR_ENDIAN_OPS = {"asBinary", "asEWKB", "asHexWKB", "asHexEWKB"}
# Default backing symbols shared by (nearly) every family; a family overrides the
# spatial/reference-specific ones (FromText/FromEWKT, asText/asEWKT/asEWKB, and the
# array symbols) via its `syms`/`arrsyms` maps.
_REPR_DEFAULT_SYM = {
    "FromBinary": "Temporal_from_wkb", "FromEWKB": "Temporal_from_wkb",
    "FromHexWKB": "Temporal_from_hexwkb", "FromHexEWKB": "Temporal_from_hexwkb",
    "FromMFJSON": "Temporal_from_mfjson",
    "asMFJSON": "Temporal_as_mfjson", "asBinary": "Temporal_as_wkb",
    "asHexWKB": "Temporal_as_hexwkb", "asHexEWKB": "Temporal_as_hexwkb",
}
# The E forms of a TSpatial<T> family default to the generic spatiotemporal kernels, so
# a family lists the ops it carries and overrides a symbol only where its own kernel
# answers (tpoint's FromText/FromEWKT read through Tpoint_from_ewkt).
_REPR_SPATIAL_SYM = {
    "FromText": "Tspatial_from_ewkt", "FromEWKT": "Tspatial_from_ewkt",
    "asEWKT": "Tspatial_as_ewkt", "asEWKB": "Tspatial_as_ewkb",
    "asHexEWKB": "Tspatial_as_hexewkb",
}
# The E twin of each plain representation op.
_REPR_E_TWIN = {
    "asText": "asEWKT", "asBinary": "asEWKB", "asHexWKB": "asHexEWKB",
    "FromText": "FromEWKT", "FromBinary": "FromEWKB", "FromHexWKB": "FromHexEWKB",
}


@functools.lru_cache(maxsize=None)
def _tspatial_temps() -> frozenset:
    """The temporal types tspatial_type() accepts, read from the catalog predicate."""
    return frozenset(parse_class_members("tspatial_type", catalog_type_names()))


def _repr_spatial(fam: dict) -> bool:
    """True when every temporal type of the family is a TSpatial<T> type."""
    return all(t["temp"] in _tspatial_temps() for t in fam["temps"])


def _repr_sym(op: str, fam: dict) -> str:
    """The backing symbol of a scalar op: the family's own, else the spatiotemporal
    default of a TSpatial<T> family, else the shared default."""
    syms = fam.get("syms", {})
    if op in syms:
        return syms[op]
    if op in _REPR_SPATIAL_SYM and _repr_spatial(fam):
        return _REPR_SPATIAL_SYM[op]
    return _REPR_DEFAULT_SYM.get(op)


def _repr_listed_ops(fam: dict) -> set:
    """Every op name a family's block sequence lists, fused groups included."""
    out = set()

    def walk(item):
        if isinstance(item, list):
            for x in item:
                walk(x)
        elif isinstance(item, str):
            out.add(item)
    for blk in fam["blocks"]:
        for item in blk.get("ops", []):
            walk(item)
    return out


def repr_missing_e_twins(fam: dict) -> list:
    """The E forms a TSpatial<T> family lacks beside the plain forms it lists, the
    `[]` overload of an array-bearing op included."""
    if not _repr_spatial(fam):
        return []
    ops = _repr_listed_ops(fam)
    arrsyms = fam.get("arrsyms", {})
    missing = [e for plain, e in _REPR_E_TWIN.items() if plain in ops and e not in ops]
    missing += [f"{_REPR_E_TWIN[plain]}[]" for plain in sorted(_REPR_ARRAY_OPS)
                if plain in _REPR_E_TWIN and plain in arrsyms
                and _REPR_E_TWIN[plain] not in arrsyms]
    return missing


@functools.lru_cache(maxsize=None)
def _spatialset_types() -> frozenset:
    """The set types spatialset_type() accepts, read from the catalog predicate."""
    return frozenset(parse_class_members("spatialset_type", catalog_type_names()))


# The representation form a set I/O signature declares: `{vs}FromText(text)` reads,
# `asEWKT({vs}, ...)` writes.
_SET_SIG_OP = re.compile(r"^(?:\{vs\}(?P<frm>From[A-Za-z]+)|(?P<as>as[A-Za-z]+))\(")


def _spanfile_sigs(fam: dict):
    """Every signature a span/set family's blocks declare, grouped ones included."""
    for blk in fam["blocks"]:
        if "sig" in blk:
            yield blk["sig"]
        for item in blk.get("group", []):
            if isinstance(item, dict) and "sig" in item:
                yield item["sig"]


def set_missing_e_twins(fam: dict) -> list:
    """The E forms a spatial set family lacks beside the plain forms it lists. A family
    whose set types all belong to spatialset_type() carries the E twin of every plain
    representation form, as a TSpatial<T> family does (repr_missing_e_twins)."""
    sets = [inst.get("vs") for inst in (fam.get("insts") or {}).values()]
    if not sets or not all(s in _spatialset_types() for s in sets):
        return []
    ops = set()
    for sig in _spanfile_sigs(fam):
        m = _SET_SIG_OP.match(sig)
        if m:
            ops.add(m.group("frm") or m.group("as"))
    return [e for plain, e in _REPR_E_TWIN.items() if plain in ops and e not in ops]


def _repr_skeleton(sig: str, ret: str, sym: str) -> str:
    """One representation CREATE FUNCTION from the shared skeleton (no trailing
    newline, so groups/blocks can be joined with explicit blank-line control)."""
    tmpl = read_template("representations.sql.tmpl")
    return (tmpl.replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym).rstrip("\n"))


def _repr_mfjson_sig(t: dict, fam: dict) -> str:
    """asMFJSON's signature: the sole per-family/per-type shape variation.
    `mfjson_maxdd` (defaults to the type's `maxdd`) appends maxdecimaldigits; json is
    the one single-line form."""
    maxdd = t.get("mfjson_maxdd", t.get("maxdd", False))
    if fam.get("mfjson_oneline"):
        return f"asMFJSON({t['temp']}, options integer DEFAULT 0, flags integer DEFAULT 0)"
    sig = (f"asMFJSON({t['temp']}, options integer DEFAULT 0,\n"
           "    flags integer DEFAULT 0")
    return sig + (", maxdecimaldigits integer DEFAULT 15)" if maxdd else ")")


def _repr_fn(op: str, t: dict, fam: dict, array: bool) -> str:
    """Render one representation function for op `op`, type `t`. `array` selects the
    `[]` overload of an array-bearing output op."""
    if op in _REPR_FROM_ARG:                                   # <temp>From<Fmt>(arg)
        sym = _repr_sym(op, fam)
        return _repr_skeleton(f"{t['temp']}{op}({_REPR_FROM_ARG[op]})", t["temp"], sym)
    if op == "asMFJSON":
        sym = fam.get("syms", {}).get(op, _REPR_DEFAULT_SYM[op])
        return _repr_skeleton(_repr_mfjson_sig(t, fam), "text", sym)
    # as<Fmt>(temp[, tail]) output.  maxdecimaldigits only on maxdd types (text/ewkt);
    # endian on the (E/Hex)WKB ops; both reproduced verbatim.
    if op in _REPR_ENDIAN_OPS:
        tail = ", endian text DEFAULT ''"
    elif op in _REPR_ARRAY_OPS and t.get("maxdd"):
        tail = ", maxdecimaldigits integer DEFAULT 15"
    else:
        tail = ""
    ttype = t["temp"] + "[]" if array else t["temp"]
    ret = _REPR_AS_RET[op] + ("[]" if array else "")
    if array:
        sym = fam.get("arrsyms", {})[op]
    else:
        sym = _repr_sym(op, fam)
    return _repr_skeleton(f"{op}({ttype}{tail})", ret, sym)


def _repr_op(op: str, fam: dict) -> str:
    """One op over every family type. From-ops and non-array outputs list their types
    consecutively (no blank); an array output groups each type's scalar+array pair,
    the pairs separated by a blank line (the doc/house style the hand files follow)."""
    temps = fam["temps"]
    # An op carries its `[]` overload only where the family supplies an array symbol
    # for it (th3index's asText is scalar-only, so it withholds the arrsym).
    if op in _REPR_ARRAY_OPS and op in fam.get("arrsyms", {}):
        return "\n\n".join(_repr_fn(op, t, fam, False) + "\n" + _repr_fn(op, t, fam, True)
                           for t in temps)
    return "\n".join(_repr_fn(op, t, fam, False) for t in temps)


def _repr_ops(item, fam: dict) -> str:
    """An op-sequence item: a bare op (blank-separated from its siblings), a list of
    ops fused with NO blank between them (the tnpoint FromBinary+FromHexWKB pairing,
    the pointcloud no-blank run), or a `lit` dict — a verbatim commentary/line run
    that abuts its neighbours with no blank line when it sits inside a fused list
    (the pointcloud output-only asMFJSON / hex-WKB asText rationale comments)."""
    if isinstance(item, list):
        return "\n".join(_repr_ops(op, fam) for op in item)
    if isinstance(item, dict):
        return item["lit"]
    return _repr_op(item, fam)


def render_representations(fam: dict) -> str:
    """Render one family's representation block from its `blocks` sequence. A block is
    either a verbatim `lit` (a section header/separator, kept exactly as the hand
    file) or an `ops` list; blocks and the ops within a block are separated by one
    blank line. A whole-file family (its own dedicated *_inout file) ends at EOF with
    the trailing separator; a region-in-file family ends with the blank line that
    precedes the next section."""
    segs = []
    for blk in fam["blocks"]:
        if "lit" in blk:
            segs.append(blk["lit"])
        else:
            segs.append("\n\n".join(_repr_ops(it, fam) for it in blk["ops"]))
    body = "\n\n".join(segs)
    return body + ("\n" if fam.get("whole_file") else "\n\n")


def extract_representations(filetext: str, fam: dict) -> str:
    """Return the committed representation block. Once the GENERATED-REPRESENTATIONS
    markers are in place, slice by them (like extract_io_type); before the bootstrap
    inserts them, fall back to the section-header anchors: from the `/*` opening the
    block's header down to (exclusive) the `/*` opening the next section's header, or
    EOF for a whole-file family."""
    begin, end_marker = _representations_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end_marker)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        end = len(filetext)
    else:
        j = filetext.index(fam["end"])
        end = filetext.rfind("/*", 0, j)
    return filetext[start:end]


def splice_representations(filetext: str, family: str, rendered: str) -> str:
    begin, end = _representations_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# --- SQL Constructors sub-family (SQL, per-family region-in-file) ----------------
# The Temporal<T> value-and-time constructors every temporal type carries:
# <temp>(<base>, timestamptz|tstzset|tstzspan|tstzspanset) plus the array
# constructors <temp>Seq/<temp>SeqSet/<temp>SeqSetGaps — all pure wiring to the
# generic Tinstant_constructor / Tsequence_from_base_* / Tsequenceset_from_base_* /
# Tsequence_constructor / Tsequenceset_constructor / Tsequenceset_constructor_gaps
# kernels (mirrors sub-family B representations). Every CREATE FUNCTION is the SAME
# four-line skeleton (templates/constructors.sql.tmpl); only the signature {SIG},
# return {RET}, backing symbol {SYM}, an optional strictness ({STRICT}) and an
# optional leading comment ({PRE}) differ — so ONE skeleton emits the whole surface;
# the per-family shape (which ops, the interpolation default, whether the base-span
# constructors carry a `text DEFAULT` interp arg, the SeqSetGaps arg list/strictness,
# the section headers/dividers and per-op/per-type symbol + return overrides) is data
# in the manifest `constructor_families` table.
#
# Two orthogonal capability axes vary the base shape, exactly as the ground-truth
# matrix shows (NOT "all spatial" — the flags are per family):
#   * span_interp : a continuous family (linear-capable: tgeo/tpoint/tcbuffer/tnpoint/
#     tpose/trgeo) carries `text DEFAULT '<interp>'` on the (base,tstzspan) and
#     (base,tstzspanset) constructors; a step-only cell/plug-in family (th3index/
#     tquadbin/tjsonb) omits it. `interp` is the default interpolation string.
#   * SeqSetGaps : a continuous/scalar-distance family adds `maxdist float DEFAULT
#     NULL` to `<temp>SeqSetGaps` (gaps_maxdist), a cell/discrete family exposes only
#     the time gap `maxt interval DEFAULT NULL`, and a step-patch family (tpcpoint/
#     tpcpatch) has NO SeqSetGaps at all (the op is simply absent from its sequence).
# `<temp>SeqSetGaps` is always NON-strict: the canonical `-- The function is not
# strict` comment (its {PRE}) precedes it and STRICT is omitted, reproduced verbatim.
#
# Region markers for the eventual Phase-2 emit (mirroring _representations_markers);
# Phase-1 --validate extracts the committed hand block by section-header ANCHORS
# (marker-aware: sliced by GENERATED-CONSTRUCTORS markers once they exist, else the
# section headers) so the deployed .in.sql files are untouched while the template is
# being proven.
def _constructors_markers(family: str):
    begin = (f"-- GENERATED-CONSTRUCTORS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/constructors.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/constructor_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-CONSTRUCTORS-END {family}\n"


# Default op -> backing C symbol; the fully canonical generic constructor set. A
# family whose instant (or, for rgeo, every) symbol deviates overrides it per op via
# its `syms` map (geo: Tgeoinst_constructor, tpoint: Tpointinst_constructor, rgeo:
# the whole Trgeometry_* family).
_CTOR_SYM = {
    "instant": "Tinstant_constructor",
    "from_tstzset": "Tsequence_from_base_tstzset",
    "from_tstzspan": "Tsequence_from_base_tstzspan",
    "from_tstzspanset": "Tsequenceset_from_base_tstzspanset",
    "seq": "Tsequence_constructor",
    "seqset": "Tsequenceset_constructor",
    "seqsetgaps": "Tsequenceset_constructor_gaps",
}


def _ctor_skeleton(sig: str, ret: str, sym: str, strict: bool, pre: str) -> str:
    """One constructor CREATE FUNCTION from the shared skeleton (no trailing newline,
    so ops/blocks can be joined with explicit blank-line control). `pre` is a leading
    comment line (the `-- The function is not strict` marker, or the tpcpoint interp
    note) or ""; `strict` toggles the ` STRICT` keyword."""
    tmpl = read_template("constructors.sql.tmpl")
    return (tmpl.replace("{PRE}", pre).replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym)
                .replace("{STRICT}", " STRICT" if strict else "").rstrip("\n"))


def _ctor_op_sig(op: str, fam: dict, pair: dict) -> str:
    """The canonical signature for constructor op `op` and one (base,temp) pair.
    `span_interp` decides whether the from-span forms carry a `text DEFAULT` interp
    arg; `inc` selects the array lower/upper inclusion arg spelling; `gaps_maxdist`
    adds the continuous scalar-distance arg to SeqSetGaps."""
    T, B = pair["temp"], pair["base"]
    interp = fam.get("interp", "step")
    span = f", text DEFAULT '{interp}'" if fam.get("span_interp") else ""
    if op == "instant":
        return f"{T}({pair.get('ibase', B)}, timestamptz)"
    if op == "from_tstzset":
        return f"{T}({B}, tstzset)"
    if op == "from_tstzspan":
        return f"{T}({B}, tstzspan{span})"
    if op == "from_tstzspanset":
        return f"{T}({B}, tstzspanset{span})"
    if op == "seq":
        linc, uinc = (("lowerInc", "upperInc") if fam.get("inc") == "camel"
                      else ("lower_inc", "upper_inc"))
        return (f"{T}Seq({T}[], text DEFAULT '{interp}',\n"
                f"    {linc} boolean DEFAULT true, {uinc} boolean DEFAULT true)")
    if op == "seqset":
        return f"{T}SeqSet({T}[])"
    if op == "seqsetgaps":
        if fam.get("gaps_maxdist"):
            return (f"{T}SeqSetGaps({T}[], maxt interval DEFAULT NULL,\n"
                    f"    maxdist float DEFAULT NULL, "
                    f"text DEFAULT '{fam.get('gaps_interp', interp)}')")
        return f"{T}SeqSetGaps({T}[], maxt interval DEFAULT NULL)"
    raise SystemExit(f"unknown constructor op {op!r}")


def _ctor_op(op_spec, fam: dict) -> str:
    """Render constructor op `op_spec` over every family pair, the pairs packed with
    no blank line (matching the dual-base geo/tpoint pairing). An op_spec is a bare op
    name or a dict {op, pre} carrying an extra leading comment (the tpcpoint interp
    note). SeqSetGaps is non-strict and its `-- The function is not strict` marker (and
    any extra `pre`) precedes the FIRST pair only."""
    if isinstance(op_spec, dict):
        op, extra_pre = op_spec["op"], op_spec.get("pre", "")
    else:
        op, extra_pre = op_spec, ""
    strict = op != "seqsetgaps"
    marker = "-- The function is not strict\n" if op == "seqsetgaps" else ""
    sym = fam.get("syms", {}).get(op, _CTOR_SYM[op])
    out = []
    for i, pair in enumerate(fam["pairs"]):
        # The (base,tstzspanset) overload carries a per-pair return override for the
        # two families whose geography/geog overload has the committed wrong-RETURNS
        # copy-paste (geo -> tgeometry, tpoint -> tgeompoint); every other op/pair
        # returns the pair's own temporal type.
        ret = pair.get("spanset_ret", pair["temp"]) if op == "from_tstzspanset" else pair["temp"]
        pre = (extra_pre + marker) if i == 0 else ""
        out.append(_ctor_skeleton(_ctor_op_sig(op, fam, pair), ret, sym, strict, pre))
    return "\n".join(out)


def render_constructors(fam: dict) -> str:
    """Render one family's constructor block from its `blocks` sequence. A block is a
    verbatim `lit` (a section header/divider kept exactly as the hand file), an `ops`
    list (canonical ops rendered from the family flags/pairs, packed with no blank),
    or an explicit `fns` list (the family-specific non-canonical overloads: tcbuffer's
    tcbuffer(tgeompoint,tfloat), rgeo's trgeometry(geometry,tpose)). Blocks are
    separated by one blank line, except a `glue` block joins with a single newline (the
    tjsonb divider whose preceding line carries two trailing spaces, reproduced by
    baking that line into the glued lit). The block ends with the blank line that
    precedes the next section (the section-header anchor slice)."""
    parts = []
    for blk in fam["blocks"]:
        if "lit" in blk:
            text = blk["lit"]
        elif "fns" in blk:
            text = "\n".join(_ctor_skeleton(f["sig"], f["ret"], f["sym"],
                                            f.get("strict", True), f.get("pre", ""))
                             for f in blk["fns"])
        else:
            text = "\n".join(_ctor_op(o, fam) for o in blk["ops"])
        parts.append((blk.get("glue", False), text))
    out = parts[0][1]
    for glue, text in parts[1:]:
        out += ("\n" if glue else "\n\n") + text
    return out + "\n\n"


def extract_constructors(filetext: str, fam: dict) -> str:
    """Return the committed hand constructor block. Marker-aware: if the
    GENERATED-CONSTRUCTORS region exists, slice between its markers; otherwise slice by
    section-header anchors (from the `/*` opening the block's header down to, exclusive,
    the `/*` opening the next section's header), mirroring extract_representations."""
    begin, end = _constructors_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:len(filetext)]
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


def splice_constructors(filetext: str, family: str, rendered: str) -> str:
    begin, end = _constructors_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_constructors(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-CONSTRUCTORS markers around the family's committed hand
    block (sliced by the same section-header anchors extract uses), so a Phase-2 emit
    is fully declarative with no hand-placed marker. Idempotent: once the markers
    exist, the reference/splice path owns the region. Not run while the families are
    reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    end = filetext.rfind("/*", 0, j)
    begin_m, end_m = _constructors_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- SQL Transformations sub-family (SQL, per-family region-in-file) --------------
# The Temporal<T> interpolation-and-time transformation surface every temporal type
# carries: the <temp>Inst/<temp>Seq/<temp>SeqSet subtype casts, setInterp, and the
# time transforms shiftTime/scaleTime/shiftScaleTime/tsample/tprecision — all pure
# wiring to the generic Temporal_as_tinstant/_tsequence/_tsequenceset /
# Temporal_set_interp / Temporal_shift_time/_scale_time/_shift_scale_time /
# Temporal_tsample / Temporal_tprecision kernels (mirrors the constructor sub-family).
# Every CREATE FUNCTION is the SAME four-line skeleton (templates/transformations.sql
# .tmpl); only the signature {SIG}, return {RET}, backing symbol {SYM}, strictness
# ({STRICT}) and an optional leading comment ({PRE}) differ — so ONE skeleton emits
# the whole surface; the per-family shape (which CORE ops in which order/grouping, the
# family-EXTRA transforms — append/merge/round/expand — and the section headers /
# dividers) is data in the manifest `transformation_families` table.
#
# CORE ops bind the generic Temporal_* symbols uniformly (rgeo overrides Inst/Seq/
# SeqSet to its Trgeometry_as_* specializations via `syms`); the <temp>Seq/<temp>SeqSet
# casts are NON-strict and each carries the canonical `-- The function is not strict`
# comment as its {PRE} (a step-only family whose SeqSet takes no interpolation arg sets
# `seqset_notext: true`). FAMILY-EXTRA transforms (and the geo/tpoint merge-array whose
# `AS` line is un-indented, and rgeo's commented-out tsample) go in `fns`/`lit` blocks
# reproduced byte-exact. A dual-base family (geo/tpoint) lists both temporal types in
# `temps` and scopes the per-type Inst/Seq/SeqSet blocks with a block-level `temps`.
#
# The base Temporal<T> file (022_temporal) ALSO declares a numeric-only Tnumber value
# transform trio (shiftValue/scaleValue/shiftScaleValue) whose argument type is the
# base value domain itself (integer/bigint/float), not a CORE-op fixed type — so it
# does not fit the `ops` mechanism (which binds fixed non-temporal argument types) and
# instead uses a `gen` chunk (mirroring the restriction/modification multi-base-type
# mode): one function expanded over the family's `types:` token table, gated by the
# same `numeric`/`orderable` presence flags, with `{TEMP}`/`{BASE}` tokens in its
# `sig`/`ret`. The Seq/SeqSet casts and the odd-indent merge(T,T) overload keep their
# irregularities (SeqSet's tfloat-only interpolation arg; merge's stray extra indent
# on tfloat/ttext) as explicit `fns`/`lit` blocks rather than forcing them through
# either mechanism.
#
# Region markers for the eventual Phase-2 emit (mirroring _constructors_markers);
# Phase-1 --validate extracts the committed hand block by section-header ANCHORS
# (marker-aware) so the deployed .in.sql files are untouched while the template is
# being proven.
def _transformations_markers(family: str):
    begin = (f"-- GENERATED-TRANSFORMATIONS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/transformations.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/transformation_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-TRANSFORMATIONS-END {family}\n"


# Default CORE op -> backing C symbol (the fully canonical generic transformation set).
# A family whose Inst/Seq/SeqSet (or any) symbol deviates overrides it per op via its
# `syms` map (rgeo: Trgeometry_as_tinstant/_tsequence/_tsequenceset).
_XFORM_SYM = {
    "inst": "Temporal_as_tinstant",
    "seq": "Temporal_as_tsequence",
    "seqset": "Temporal_as_tsequenceset",
    "setInterp": "Temporal_set_interp",
    "shiftTime": "Temporal_shift_time",
    "scaleTime": "Temporal_scale_time",
    "shiftScaleTime": "Temporal_shift_scale_time",
    "tsample": "Temporal_tsample",
    "tprecision": "Temporal_tprecision",
    "occurrence": "Temporal_occurrence",
    "occurrenceOrigins": "Temporal_occurrence_origins",
    "occurrences": "Temporal_occurrences",
}

# CORE op -> return type when it is not the temporal type itself ({T} is the
# temporal type): the origins whose occurrence meets a period are a timestamptz
# set, and the occurrences are rows of an origin and its occurrence.
_XFORM_RET = {
    "occurrenceOrigins": "tstzset",
    "occurrences": "TABLE(origin timestamptz, occurrence {T})",
}


# CORE op -> the planner support function of its declaration, as #_XFORM_RET
# holds the return types other than the temporal type: the table function of the
# occurrences gives the planner its number of rows.
_XFORM_SUPPORT = {
    "occurrences": "temporal_occurrences_supportfn",
}


def _xform_skeleton(sig: str, ret: str, sym: str, strict: bool, pre: str,
                    support: str = "") -> str:
    """One transformation CREATE FUNCTION from the shared skeleton (no trailing
    newline). `pre` is a leading comment line (the `-- The function is not strict`
    marker) or ""; `strict` toggles the ` STRICT` keyword; `support` names the
    planner support function from #_XFORM_SUPPORT, stated on the line after `AS`
    as the hand files state `SUPPORT temporal_supportfn`, or is ""."""
    tmpl = read_template("transformations.sql.tmpl")
    return (tmpl.replace("{PRE}", pre).replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym)
                .replace("{SUPPORT}", f"\n  SUPPORT {support}" if support else "")
                .replace("{STRICT}", " STRICT" if strict else "").rstrip("\n"))


def _xform_op_sig(op: str, fam: dict, temp: str) -> str:
    """The canonical signature for CORE transformation op `op` and temporal type
    `temp`. The Seq/SeqSet casts are rendered by #_xform_cast_fns, one signature
    keeping the interpolation of the value and one stating it."""
    T = temp
    if op == "inst":
        return f"{T}Inst({T})"
    if op == "setInterp":
        return f"setInterp({T}, text)"
    if op == "shiftTime":
        return f"shiftTime({T}, interval)"
    if op == "scaleTime":
        return f"scaleTime({T}, interval)"
    if op == "shiftScaleTime":
        return f"shiftScaleTime({T}, interval, interval)"
    if op == "tsample":
        return (f"tsample({T}, duration interval,\n"
                f"  torigin timestamptz DEFAULT '-infinity', "
                f"interp text DEFAULT 'discrete',\n"
                f"  zone text DEFAULT 'UTC')")
    if op == "tprecision":
        return (f"tprecision({T}, duration interval,\n"
                f"  torigin timestamptz DEFAULT '-infinity', "
                f"zone text DEFAULT 'UTC')")
    if op == "occurrence":
        return f"occurrence({T}, ref timestamptz, origin timestamptz)"
    if op == "occurrenceOrigins":
        return (f"occurrenceOrigins({T}, ref timestamptz, origins tstzset,\n"
                f"  period tstzspan)")
    if op == "occurrences":
        return (f"occurrences({T}, ref timestamptz, origins tstzset,\n"
                f"  period tstzspan)")
    raise SystemExit(f"unknown transformation op {op!r}")


def _xform_cast_fns(op: str, fam: dict, temp: str) -> str:
    """Render the Seq or SeqSet cast of type `temp`: `<T>Seq(<T>)` keeps the
    interpolation of the value, an instant taking the default one of its type, and
    `<T>Seq(<T>, text)` states it, both STRICT, as shiftTime and scaleTime state
    only the arguments they read. `seqset_notext` keeps the first alone for the
    SeqSet cast (the families whose sequence sets have no interpolation to state)."""
    T = temp
    name = f"{T}Seq" if op == "seq" else f"{T}SeqSet"
    sym = fam.get("syms", {}).get(op, _XFORM_SYM[op])
    sigs = [f"{name}({T})"]
    if op == "seq" or not fam.get("seqset_notext"):
        sigs.append(f"{name}({T}, text)")
    return "\n".join(_xform_skeleton(sig, T, sym, True, "") for sig in sigs)


def _xform_op_fn(op: str, fam: dict, temp: str) -> str:
    """Render one CORE transformation function for op `op` and type `temp`; every
    op is STRICT, the Seq/SeqSet casts rendered by #_xform_cast_fns."""
    if op in ("seq", "seqset"):
        return _xform_cast_fns(op, fam, temp)
    sym = fam.get("syms", {}).get(op, _XFORM_SYM[op])
    ret = _XFORM_RET.get(op, "{T}").replace("{T}", temp)
    return _xform_skeleton(_xform_op_sig(op, fam, temp), ret, sym, True, "",
                           _XFORM_SUPPORT.get(op, ""))


def _xform_ops_block(blk: dict, fam: dict) -> str:
    """One `ops` block: each CORE op over the block's temporal types (default the
    family `temps`, overridden per block for a dual-base family's per-type grouping),
    packed op-outer / type-inner with no blank line (house style)."""
    temps = blk.get("temps", fam["temps"])
    return "\n".join(_xform_op_fn(op, fam, t) for op in blk["ops"] for t in temps)


def _xform_sub(text: str, t: dict) -> str:
    """Substitute one base type's tokens into a `gen` chunk's sig/ret."""
    return text.replace("{BASE}", t.get("base", "")).replace("{TEMP}", t["temp"])


def render_transformations(fam: dict) -> str:
    """Render one family's transformation block from its `blocks` sequence. A block is
    a verbatim `lit` (a section header/divider/prose comment or a byte-irregular
    function kept exactly as the hand file), an `ops` list (CORE transforms rendered
    from the family flags/temps, packed with no blank), an explicit `fns` list (the
    family-EXTRA overloads: expand/round/appendInstant/appendSequence/merge), or — for
    the base Temporal<T> multi-base-type mode — a `gen` chunk (ONE function expanded
    over the family's `types:` pool that its `presence` class selects, mirroring the
    restriction/modification gen mode). Blocks are separated by one blank line, except
    a `glue` block joins with a single newline (the cbuffer/json dividers whose
    preceding line carries two trailing spaces, and rgeo's trailing commented-out
    tsample). The block ends with the blank line that precedes the next section (the
    section-header anchor slice)."""
    types = fam.get("types") or []
    pools = presence_pools(types)
    parts = []
    for blk in fam["blocks"]:
        if "lit" in blk:
            text = blk["lit"]
        elif "fns" in blk:
            text = "\n".join(_xform_skeleton(f["sig"], f["ret"], f["sym"],
                                             f.get("strict", True), f.get("pre", ""))
                             for f in blk["fns"])
        elif "gen" in blk:
            g = blk["gen"]
            text = "\n".join(_xform_skeleton(_xform_sub(g["sig"], t),
                                             _xform_sub(g.get("ret", "{TEMP}"), t),
                                             g["sym"], g.get("strict", True),
                                             g.get("pre", ""))
                             for t in pools[g.get("presence", "all")])
        else:
            text = _xform_ops_block(blk, fam)
        parts.append((blk.get("glue", False), text))
    out = parts[0][1]
    for glue, text in parts[1:]:
        out += ("\n" if glue else "\n\n") + text
    return out + "\n\n"


def extract_transformations(filetext: str, fam: dict) -> str:
    """Return the committed hand transformation block. Marker-aware: if the
    GENERATED-TRANSFORMATIONS region exists, slice between its markers; otherwise slice
    by section-header anchors (from the `/*` opening the block's header down to,
    exclusive, the `/*` opening the next section's header), mirroring
    extract_constructors."""
    begin, end = _transformations_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:len(filetext)]
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


def splice_transformations(filetext: str, family: str, rendered: str) -> str:
    begin, end = _transformations_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_transformations(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-TRANSFORMATIONS markers around the family's committed hand
    block (sliced by the same section-header anchors extract uses), so a Phase-2 emit is
    fully declarative with no hand-placed marker. Not run while the families are
    reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    end = filetext.rfind("/*", 0, j)
    begin_m, end_m = _transformations_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


def _accessor_names() -> set:
    """Every SQL function name the generated accessor region can carry: the shared
    template's functions plus the gated TNumber/orderable reductions. Used to find and
    remove the pre-existing hand-written definitions when bootstrapping a new family.
    # BINDING-HEADER-PARSE-OK: reads the SQL accessors.sql.tmpl template (not a C
    # header), exactly as render_accessors/_accessor_blocks already do; this is the
    # inherited SQL-region generator, not a catalog-consuming binding."""
    tmpl = read_template("accessors.sql.tmpl")
    return set(re.findall(r"CREATE FUNCTION (\w+)\(", tmpl)) | set(_GATED)


def bootstrap_accessors(filetext: str, fam: dict, rendered: str) -> str:
    """Create the GENERATED-ACCESSORS region for a family that does not have one yet,
    so adding an accessor family is fully declarative (a manifest entry) with NO
    hand-placed marker. The region is inserted where the family's FIRST canonical
    accessor is currently hand-written, and every hand-written definition of a canonical
    accessor (for the family's temporal type(s), wherever it sits in the file — e.g. a
    `valueAtTimestamp` parked in a restriction section) is removed so the region is the
    single source. Idempotent on the next run: the markers now exist, so the normal
    splice/validate path takes over."""
    temps = [t["temp"] for t in (fam.get("types") or [{"temp": fam["temp"]}])]
    names = _accessor_names()

    def block_re(name: str, temp: str):
        return re.compile(rf"^CREATE FUNCTION {re.escape(name)}\({re.escape(temp)}\b"
                          rf"[^;]*?LANGUAGE[^;]*;\n", re.S | re.M)

    first = None
    for name in names:
        for temp in temps:
            m = block_re(name, temp).search(filetext)
            if m and (first is None or m.start() < first):
                first = m.start()
    if first is None:
        raise SystemExit(f"bootstrap accessors {fam['family']}: no canonical accessor "
                         f"of {temps} found in {fam['file']}")
    prefix, rest = filetext[:first], filetext[first:]
    for name in names:
        for temp in temps:
            rest = block_re(name, temp).sub("", rest)
    rest = re.sub(r"\A\n+", "", rest)  # the region supplies its own leading blank line
    begin, end = _accessors_markers(fam["family"])
    text = prefix + begin + rendered + end + "\n" + rest
    return re.sub(r"\n\n\n+", "\n\n", text)  # tidy the blank runs left by the removals


def bootstrap_representations(filetext: str, fam: dict, rendered: str) -> str:
    """Create the GENERATED-REPRESENTATIONS region for a family whose representation
    block is still a bare hand-written section (no markers). Unlike accessors the block
    is CONTIGUOUS — the same section-header anchors extract_representations slices by —
    so wrap exactly that span with the markers; the enclosed text is the rendered block,
    byte-identical to the committed hand block (--validate proves it before the flip).
    Idempotent afterward: the markers exist, so the splice path reproduces this output."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    begin, end = _representations_markers(fam["family"])
    if fam.get("whole_file"):
        return filetext[:start] + begin + rendered + end
    j = filetext.index(fam["end"])
    block_end = filetext.rfind("/*", 0, j)
    return filetext[:start] + begin + rendered + end + "\n" + filetext[block_end:]


# --- B-tree comparison sub-family (SQL, per-family region-in-file) ---------------
# The Temporal<T> comparison-and-B-tree-indexing surface every temporal type carries:
# the six comparison functions lt/le/eq/ne/ge/gt plus cmp (backing the generic
# Temporal_lt/_le/_eq/_ne/_ge/_gt/_cmp kernels), the six B-tree operators
# `< <= = <> >= >` with their COMMUTATOR/NEGATOR clauses, and the
# `CREATE OPERATOR CLASS <temp>_btree_ops ... USING btree` opclass. The CREATE
# FUNCTION set is uniform across families (only the temporal type token varies, the
# backing symbol and RETURNS are fixed lt/le/eq/ne/ge/gt->bool + cmp->int4) so ONE
# four-line skeleton (templates/comparisons.sql.tmpl) emits every function; the
# operators, opclass, section banner and per-type dividers carry per-family
# whitespace/selectivity irregularities (spatial families use tspatial_sel/joinsel,
# the scalar families use scalar per-op selectivity, and the opclass spacing drifts)
# so they are reproduced BYTE-EXACT via `lit` blocks in the manifest, exactly as the
# constructor surface reproduces its section headers and family-extra overloads.
#
# `--validate` extracts the committed hand block by section-header ANCHORS
# (marker-aware, mirroring extract_constructors: sliced by GENERATED-COMPARISONS
# markers once they exist, else by the banner header down to the divider that opens
# the B-tree/hash tail), so the deployed .in.sql files are untouched while the
# template is proven. The pointcloud families (tpcpoint/tpcpatch) are intentionally
# absent from the manifest: their B-tree block interleaves with the hash block with
# no separating divider and reorders the functions (eq/ne/lt/le/ge/gt) with a
# distinct RETURNS spelling and one-line operator layout, so it is not a token-swap
# of the shared skeleton; likewise the base temporal families (span/spanset/tbox/
# temporal) group functions across multiple base types with non-contiguous
# operators/opclasses and Span_*/Tbox_* symbols. Both are classified out by omission
# from the data, never by a code-level skip.
#
# The value-domain Set<T> families ARE in the manifest (`ops: set` selects the
# Set_* kernel table). Their skeleton-rendered `funcs` cover the canonical 4-line
# spelling; a multi-type file (001_set: six alpha base types, 050_geoset:
# geomset+geogset) lists its types op-outer via a `funcs` token LIST. Two shapes are
# reproduced via `lit` instead of the skeleton, encoded, never normalized:
# h3indexset/quadbinset spell the functions in a compact 3-line form (`RETURNS
# boolean AS 'MODULE_PATHNAME', ...`) with `hash()` interleaved between `cmp()`
# and the operators — the region is contiguous, so that interior function stays
# inside it as part of the compact-form `lit` — and the pointcloud sets
# (pcpointset/pcpatchset) have no `/*` divider between the B-tree opclass and the
# hash tail. Both shapes therefore close their region with `end_exact: true`: the
# slice ends exactly at the `end:` anchor (the hash opclass for h3indexset/
# quadbinset, the first hash function for the pointcloud sets) instead of at the
# `/*` opening the section the anchor names, which keeps the hash tail OUT of the
# comparison region so the hash surface can be owned separately.
def _comparisons_markers(family: str):
    begin = (f"-- GENERATED-COMPARISONS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/comparison_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-COMPARISONS-END {family}\n"


# Default op -> (RETURNS, backing C symbol) for the six comparison functions plus the
# B-tree support `cmp`; the fully canonical generic comparison set, identical for
# every temporal family. A value-domain Set<T> family selects the _SET_CMP_OPS table
# instead via `ops: set`; a family that deviates otherwise would override via a
# `funcs` spec, none do today.
_CMP_OPS = [
    ("lt", "boolean", "Temporal_lt"),
    ("le", "boolean", "Temporal_le"),
    ("eq", "boolean", "Temporal_eq"),
    ("ne", "boolean", "Temporal_ne"),
    ("ge", "boolean", "Temporal_ge"),
    ("gt", "boolean", "Temporal_gt"),
    ("cmp", "integer", "Temporal_cmp"),
]
# The base temporal file (022_temporal) spells the same seven functions with
# RETURNS `boolean` and cmp -> `integer` (the derived families spell `bool`/`int4`),
# reproduced verbatim, never normalized; selected via `ops: base`.
_BASE_CMP_OPS = [
    ("lt", "boolean", "Temporal_lt"),
    ("le", "boolean", "Temporal_le"),
    ("eq", "boolean", "Temporal_eq"),
    ("ne", "boolean", "Temporal_ne"),
    ("ge", "boolean", "Temporal_ge"),
    ("gt", "boolean", "Temporal_gt"),
    ("cmp", "integer", "Temporal_cmp"),
]
# The Set<T> comparison surface is the same seven-function skeleton backed by the
# Set_* kernels, in the canonical set-file order (eq/ne before the inequalities,
# unlike the temporal lt-first order) and with cmp spelled `integer` (the temporal
# files spell it `int4`) — both reproduced verbatim, never normalized.
_SET_CMP_OPS = [
    ("eq", "boolean", "Set_eq"),
    ("ne", "boolean", "Set_ne"),
    ("lt", "boolean", "Set_lt"),
    ("le", "boolean", "Set_le"),
    ("ge", "boolean", "Set_ge"),
    ("gt", "boolean", "Set_gt"),
    ("cmp", "integer", "Set_cmp"),
]


def _cmp_funcs(types, ops=_CMP_OPS) -> str:
    """Render the seven comparison CREATE FUNCTIONs from the shared skeleton
    (templates/comparisons.sql.tmpl). `types` is one type token (the temporal shape:
    the seven functions packed with no blank line between them) or a list of tokens
    (the multi-type set files 001_set/050_geoset: grouped op-outer / type-inner —
    every type's eq, then every type's ne, ... — the op groups separated by one
    blank line, no blank within a group). The block ends with the trailing newline
    of the last function; the blank line that separates it from the following
    operators is part of the surrounding `lit` block."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    if isinstance(types, str):
        types = [types]
    groups = ["\n".join(tmpl.replace("{SIG}", f"{name}({t}, {t})")
                            .replace("{RET}", ret).replace("{SYM}", sym)
                        for t in types)
              for name, ret, sym in ops]
    return ("\n\n" if len(types) > 1 else "\n").join(groups) + "\n"


def render_comparisons(fam: dict) -> str:
    """Render one family's comparison block from its `blocks` sequence. A block is a
    verbatim `lit` (the section banner, operators, B-tree opclass and per-type
    dividers, kept exactly as the hand file) or a `funcs` type token / token list (the
    seven comparison functions rendered from the shared skeleton, backed by the
    Temporal_* kernels, or by the Set_* kernels when the family carries `ops: set`).
    Blocks concatenate with no automatic separator — every separator is baked into the
    `lit` blocks — so the rendered text is byte-identical to the committed region."""
    ops = {"set": _SET_CMP_OPS, "base": _BASE_CMP_OPS}.get(fam.get("ops"), _CMP_OPS)
    out = ""
    for blk in fam["blocks"]:
        out += blk["lit"] if "lit" in blk else _cmp_funcs(blk["funcs"], ops)
    return out


def extract_comparisons(filetext: str, fam: dict) -> str:
    """Return the committed hand comparison block. Marker-aware: if the
    GENERATED-COMPARISONS region exists, slice between its markers; otherwise slice
    from the `/*` opening the section banner (found via the family's `begin` header
    anchor) down to, exclusive, the `/*` opening the B-tree/hash tail (found via the
    family's `end` anchor), mirroring extract_constructors. A family whose tail has
    no `/*` divider before it (`end_exact: true`) ends exactly at the anchor."""
    begin, end = _comparisons_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    return filetext[start:j if fam.get("end_exact") else filetext.rfind("/*", 0, j)]


def splice_comparisons(filetext: str, family: str, rendered: str) -> str:
    begin, end = _comparisons_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_comparisons(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-COMPARISONS markers around the family's committed hand
    block (sliced by the same banner/divider anchors extract uses), so a future
    non-reference emit is fully declarative with no hand-placed marker. Idempotent:
    once the markers exist the reference/splice path owns the region. Not run while the
    families are reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    end = j if fam.get("end_exact") else filetext.rfind("/*", 0, j)
    begin_m, end_m = _comparisons_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- Hash sub-family (SQL, per-family region-in-file) -----------------------------
# The Set<T> hash-indexing surface every set type carries: hash() -> integer
# (Set_hash) and hashExtended(, bigint) -> bigint (Set_hash_extended) — canonical
# bare names across the whole tree — plus the `<set>_hash_ops ... USING hash`
# opclass. The CREATE FUNCTIONs are the same four-line skeleton the comparison
# surface renders (templates/comparisons.sql.tmpl) with the _HASH_OPS table
# supplying the signatures; a multi-type file (001_set, 050_geoset) groups them
# op-outer / type-inner exactly like _cmp_funcs (every type's hash, then every
# type's hashExtended, groups separated by one blank line). The opclass is the
# same five-line block per type (packed with no blank line between consecutive
# types), so it renders from the _HASH_OPCLASS skeleton via `opcls` blocks;
# section banners / dividers / blank lines are `lit` blocks, concatenated with no
# automatic separator (the comparison-surface model).
#
# Anchoring reuses the comparison-axis conventions: the region starts at the `/*`
# opening the divider before the `begin` anchor and ends before the `/*` found
# via the `end` anchor; `begin_exact`/`end_exact` slice exactly at the anchor for
# the shapes with no divider (the pointcloud sets' hash block follows the B-tree
# opclass bare), and `whole_file` ends at EOF (001_set's hash section is the file
# tail). The cell index sets (h3indexset, quadbinset, s2cellset) start their
# hash region exactly at their first hash function, which follows the B-tree
# opclass closing their compact-form comparison region.
def _hash_markers(family: str):
    begin = (f"-- GENERATED-HASH-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/hash_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-HASH-END {family}\n"


# Signature pattern -> (RETURNS, backing C symbol) for the two hash functions.
_HASH_OPS = [
    ("hash({t})", "integer", "Set_hash"),
    ("hashExtended({t}, bigint)", "bigint", "Set_hash_extended"),
]
# The Temporal<T> hash surface is the same two-function skeleton backed by the
# Temporal_* kernels; selected via `ops: temporal`.
_TEMP_HASH_OPS = [
    ("hash({t})", "integer", "Temporal_hash"),
    ("hashExtended({t}, bigint)", "bigint", "Temporal_hash_extended"),
]
# The canonical hash opclass block (one per type, packed when a file has several).
_HASH_OPCLASS = ("CREATE OPERATOR CLASS {t}_hash_ops\n"
                 "  DEFAULT FOR TYPE {t} USING hash AS\n"
                 "    OPERATOR    1   = ,\n"
                 "    FUNCTION    1   hash({t}),\n"
                 "    FUNCTION    2   hashExtended({t}, bigint);")


def _hash_funcs(types, ops=_HASH_OPS) -> str:
    """Render the two hash CREATE FUNCTIONs from the shared skeleton, mirroring
    _cmp_funcs: one type token (packed) or a token list (op-outer / type-inner,
    op groups separated by one blank line). `ops` selects the kernel table
    (Set_* by default, Temporal_* for the temporal families)."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    if isinstance(types, str):
        types = [types]
    groups = ["\n".join(tmpl.replace("{SIG}", sig.format(t=t))
                            .replace("{RET}", ret).replace("{SYM}", sym)
                        for t in types)
              for sig, ret, sym in ops]
    return ("\n\n" if len(types) > 1 else "\n").join(groups) + "\n"


def _hash_opclasses(types) -> str:
    """The canonical hash opclass for one type token or a packed token list."""
    if isinstance(types, str):
        types = [types]
    return "\n".join(_HASH_OPCLASS.format(t=t) for t in types) + "\n"


def render_hash(fam: dict) -> str:
    """Render one family's hash block from its `blocks` sequence: verbatim `lit`
    blocks (banners, dividers, blank lines),
    `funcs` type token(s) (the two hash functions from the shared skeleton) and
    `opcls` type token(s) (the canonical opclass). Blocks concatenate with no
    automatic separator, so the rendered text is byte-identical to the committed
    region."""
    ops = _TEMP_HASH_OPS if fam.get("ops") == "temporal" else _HASH_OPS
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "funcs" in blk:
            out += _hash_funcs(blk["funcs"], ops)
        else:
            out += _hash_opclasses(blk["opcls"])
    return out


def extract_hash(filetext: str, fam: dict) -> str:
    """Return the committed hash block. Marker-aware; before the markers exist,
    slice by the comparison-axis anchor conventions (`begin`/`end` headers with
    the `/*` rule, `begin_exact`/`end_exact` for anchor-exact cuts, `whole_file`
    for a file-tail region)."""
    begin, end = _hash_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:]
    j = filetext.index(fam["end"])
    return filetext[start:j if fam.get("end_exact") else filetext.rfind("/*", 0, j)]


def splice_hash(filetext: str, family: str, rendered: str) -> str:
    begin, end = _hash_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_hash(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-HASH markers around the family's committed hand block
    (sliced by the same anchors extract_hash uses), so a future non-reference emit
    is fully declarative with no hand-placed marker. Idempotent: once the markers
    exist the reference/splice path owns the region. Not run while the families
    are reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        end = len(filetext)
    else:
        j = filetext.index(fam["end"])
        end = j if fam.get("end_exact") else filetext.rfind("/*", 0, j)
    begin_m, end_m = _hash_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- Set-operations sub-family (SQL, per-family region-in-file) -------------------
# The Set<T> set-operation surface every set type carries, in the committed file
# order setUnion / setMinus / setIntersection: for each operation the three
# argument directions (value op set, set op value, set op set) as CREATE FUNCTIONs
# from the shared four-line skeleton (templates/comparisons.sql.tmpl), followed by
# the matching operators (`+` for setUnion and `*` for setIntersection with a
# COMMUTATOR clause, `-` for setMinus without one) from the _SETOP_OPERATOR
# skeleton. The return types follow the direction: a union always returns the set;
# minus returns the left argument's type; intersection returns the value type
# unless both arguments are sets. A family declares its (value, set) type pairs
# once (`pairs:`, one pair for a single-type file, several for 002_set_ops and
# 050_geoset); functions and operators are grouped op-outer / pair-inner, the
# three blocks of a pair packed and consecutive pairs separated by one blank
# line. Dividers/blank lines between the op stanzas are `lit` blocks, concatenated
# with no automatic separator (the comparison-surface model). Anchoring reuses the
# hash-axis conventions (begin/end with the `/*` rule, begin_exact/end_exact,
# whole_file for the files whose set operations are the file tail — h3indexset,
# jsonbset, quadbinset, 400_pcset's pcpatchset; quadbinset alone ends with no
# trailing divider, an encoded irregularity).
def _setops_markers(family: str):
    begin = (f"-- GENERATED-SETOPS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/setop_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-SETOPS-END {family}\n"


# Per operation: the three directions as (signature, RETURNS, backing C symbol)
# patterns over the family's (value {v}, set {s}) type pair. Every direction
# dispatches through Setop_base_set / Setop_set_base / Setop_set_set
# (mobilitydb/src/temporal/set_ops.c), all of which PG_RETURN_SET_P, so all
# three declare the set type whatever the family.
_SETOP_FNS = {
    "union": [
        ("setUnion({v}, {s})", "{s}", "Union_value_set"),
        ("setUnion({s}, {v})", "{s}", "Union_set_value"),
        ("setUnion({s}, {s})", "{s}", "Union_set_set"),
    ],
    "minus": [
        ("setMinus({v}, {s})", "{s}", "Minus_value_set"),
        ("setMinus({s}, {v})", "{s}", "Minus_set_value"),
        ("setMinus({s}, {s})", "{s}", "Minus_set_set"),
    ],
    "intersection": [
        ("setIntersection({v}, {s})", "{s}", "Intersection_value_set"),
        ("setIntersection({s}, {v})", "{s}", "Intersection_set_value"),
        ("setIntersection({s}, {s})", "{s}", "Intersection_set_set"),
    ],
}
# Per operation: the operator symbol, its PROCEDURE and whether it commutes.
_SETOP_OPS = {
    "union": ("+", "setUnion", True),
    "minus": ("-", "setMinus", False),
    "intersection": ("*", "setIntersection", True),
}
_SETOP_OPERATOR = ("CREATE OPERATOR {op} (\n"
                   "  PROCEDURE = {proc},\n"
                   "  LEFTARG = {l}, RIGHTARG = {r}{comm}\n"
                   ");")


def _setop_fns(op: str, pairs: list) -> str:
    """The three CREATE FUNCTIONs of one operation for every (value, set) pair:
    a pair's functions packed, consecutive pairs separated by one blank line."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    groups = ["\n".join(tmpl.replace("{SIG}", sig.format(v=v, s=s))
                            .replace("{RET}", ret.format(v=v, s=s))
                            .replace("{SYM}", sym)
                        for sig, ret, sym in _SETOP_FNS[op])
              for v, s in pairs]
    return "\n\n".join(groups) + "\n"


def _setop_ops(op: str, pairs: list) -> str:
    """The three operators of one operation for every (value, set) pair, grouped
    exactly like the functions."""
    sym, proc, commutes = _SETOP_OPS[op]
    comm = f",\n  COMMUTATOR = {sym}" if commutes else ""
    groups = ["\n".join(_SETOP_OPERATOR.format(op=sym, proc=proc, l=l, r=r,
                                               comm=comm)
                        for l, r in ((v, s), (s, v), (s, s)))
              for v, s in pairs]
    return "\n\n".join(groups) + "\n"


def render_setops(fam: dict) -> str:
    """Render one family's set-operation block from its `blocks` sequence:
    verbatim `lit` blocks (dividers, blank lines), `setfns` operation names (the
    three-direction CREATE FUNCTIONs over the family's `pairs`) and `setops`
    operation names (the matching operators). Blocks concatenate with no automatic
    separator, so the rendered text is byte-identical to the committed region."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "setfns" in blk:
            out += _setop_fns(blk["setfns"], fam["pairs"])
        else:
            out += _setop_ops(blk["setops"], fam["pairs"])
    return out


def extract_setops(filetext: str, fam: dict) -> str:
    """Return the committed set-operation block (marker-aware; the hash-axis
    anchor conventions otherwise)."""
    begin, end = _setops_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:]
    j = filetext.index(fam["end"])
    return filetext[start:j if fam.get("end_exact") else filetext.rfind("/*", 0, j)]


def splice_setops(filetext: str, family: str, rendered: str) -> str:
    begin, end = _setops_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_setops(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-SETOPS markers around the family's committed hand
    block (same anchors extract_setops uses); idempotent afterward. Not run while
    the families are reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        end = len(filetext)
    else:
        j = filetext.index(fam["end"])
        end = j if fam.get("end_exact") else filetext.rfind("/*", 0, j)
    begin_m, end_m = _setops_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- Topological-operators sub-family (SQL, per-family region-in-file) ------------
# The Set<T> topological surface every set type carries, in the committed file
# order contains / contained / overlaps: the boolean CREATE FUNCTIONs from the
# shared four-line skeleton (templates/comparisons.sql.tmpl) — contains has the
# (set, value) and (set, set) directions, contained (value, set) and (set, set),
# overlaps (set, set) only — followed by the matching operators `@>` / `<@` / `&&`
# from the _TOPOP_OPERATOR skeleton. Unlike the set operations, both functions and
# operators pack across ALL pairs with no blank line between pairs.
#
# The operators' selectivity clause is where the families (and, inside
# 002_set_ops, the individual pairs) genuinely disagree, so it is data, not
# template: a family carries `selectivity:` as one token or a per-pair list —
# `span` (active RESTRICT = span_sel, JOIN = span_joinsel: the alpha
# int/bigint/float/tstz pairs, h3indexset, quadbinset), `none` (no clause: the
# alpha text/date pairs, jsonbset, the pointcloud sets), `span_comment` /
# `stbox_comment` (the clause present but commented out: cbufferset, npointset,
# poseset / geoset). Each token reproduces the committed spelling verbatim,
# including the missing comma before a commented clause.
def _topops_markers(family: str):
    begin = (f"-- GENERATED-TOPOPS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/topop_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-TOPOPS-END {family}\n"


# Per predicate: signature patterns and backing C symbols (all RETURNS boolean).
_TOPOP_FNS = {
    "contains": [("setContains({s}, {v})", "Contains_set_value"),
                 ("setContains({s}, {s})", "Contains_set_set")],
    "contained": [("setContained({v}, {s})", "Contained_value_set"),
                  ("setContained({s}, {s})", "Contained_set_set")],
    "overlaps": [("setOverlaps({s}, {s})", "Overlaps_set_set")],
}
# Per predicate: operator symbol, PROCEDURE, COMMUTATOR and argument directions.
_TOPOP_OPS = {
    "contains": ("@>", "setContains", "<@", (("{s}", "{v}"), ("{s}", "{s}"))),
    "contained": ("<@", "setContained", "@>", (("{v}", "{s}"), ("{s}", "{s}"))),
    "overlaps": ("&&", "setOverlaps", "&&", (("{s}", "{s}"),)),
}
# selectivity token -> the text closing the COMMUTATOR line and, when present,
# the RESTRICT line (active or commented).
_TOPOP_SEL = {
    "span": ",\n  RESTRICT = span_sel, JOIN = span_joinsel",
    "none": "",
    "span_comment": "\n  -- RESTRICT = span_sel, JOIN = span_joinsel",
    "stbox_comment": "\n  -- RESTRICT = stbox_sel, JOIN = stbox_joinsel",
}


def _topop_sel(fam: dict, idx: int) -> str:
    sel = fam.get("selectivity", "none")
    return sel[idx] if isinstance(sel, list) else sel


def _topop_fns(op: str, pairs: list) -> str:
    """The predicate's CREATE FUNCTIONs for every (value, set) pair, all packed."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    return _with_span_support(
        "\n".join(tmpl.replace("{SIG}", sig.format(v=v, s=s))
                      .replace("{RET}", "boolean").replace("{SYM}", sym)
                  for v, s in pairs
                  for sig, sym in _TOPOP_FNS[op]) + "\n")


def _topop_ops(op: str, fam: dict) -> str:
    """The predicate's operators for every pair, all packed, each closed by the
    pair's selectivity token."""
    sym, proc, comm, dirs = _TOPOP_OPS[op]
    out = []
    for idx, (v, s) in enumerate(fam["pairs"]):
        tail = _TOPOP_SEL[_topop_sel(fam, idx)]
        for l, r in dirs:
            out.append(f"CREATE OPERATOR {sym} (\n"
                       f"  PROCEDURE = {proc},\n"
                       f"  LEFTARG = {l.format(v=v, s=s)}, "
                       f"RIGHTARG = {r.format(v=v, s=s)},\n"
                       f"  COMMUTATOR = {comm}{tail}\n"
                       f");")
    return "\n".join(out) + "\n"


def render_topops(fam: dict) -> str:
    """Render one family's topological block from its `blocks` sequence: verbatim
    `lit` blocks (banners, dividers, blank lines), `topfns` predicate names (the
    CREATE FUNCTIONs) and `topops` predicate names (the operators). Blocks
    concatenate with no automatic separator, so the rendered text is
    byte-identical to the committed region."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "topfns" in blk:
            out += _topop_fns(blk["topfns"], fam["pairs"])
        else:
            out += _topop_ops(blk["topops"], fam)
    return out


def extract_topops(filetext: str, fam: dict) -> str:
    """Return the committed topological block (marker-aware; the hash-axis anchor
    conventions otherwise)."""
    begin, end = _topops_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:]
    j = filetext.index(fam["end"])
    return filetext[start:j if fam.get("end_exact") else filetext.rfind("/*", 0, j)]


def splice_topops(filetext: str, family: str, rendered: str) -> str:
    begin, end = _topops_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_topops(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-TOPOPS markers around the family's committed hand
    block (same anchors extract_topops uses); idempotent afterward. Not run while
    the families are reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        end = len(filetext)
    else:
        j = filetext.index(fam["end"])
        end = j if fam.get("end_exact") else filetext.rfind("/*", 0, j)
    begin_m, end_m = _topops_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- Position-operators sub-family (SQL, per-family region-in-file) ---------------
# The Set<T> position surface is GATED on order: only the six alpha sets of
# 002_set_ops are ordered (`ordered: true` in the setfamilies table), so the one
# `set` entry below is the whole axis and every other set family emits NONE — a
# partial position surface on an unordered type is a defect, not a gap. Each of
# the four positions pairs a value spelling with a time spelling — left/before,
# right/after, overleft/overbefore, overright/overafter — because a family's
# `posops_spelling` picks the name by domain: the value pairs (int/bigint/float/
# text) use left `<<` / right `>>` / overleft `&<` / overright `&>` backed by the
# Left_/Right_/Overleft_/Overright_ kernels, the time pairs (date/tstz) use
# before `<<#` / after `#>>` / overbefore `&<#` / overafter `#&>` backed by
# Before_/After_/Overbefore_/Overafter_. A position's stanza lists the value
# pairs' three directions ((value, set), (set, value), (set, set)) then the time
# pairs', all packed; its operators follow the same order, `<<`/`<<#` commuting
# with `>>`/`#>>` and the over- forms carrying no COMMUTATOR. The selectivity
# clause reuses the topop tokens per pair (`value_selectivity` /
# `time_selectivity` parallel to the pair lists); either key also accepts a map
# keyed by position, because the committed clauses genuinely differ position by
# position (dateset: none on `<<#`/`#>>`/`#&>` but active span on `&<#`) — an
# encoded irregularity, not a rule.
def _posops_markers(family: str):
    begin = (f"-- GENERATED-POSOPS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/posop_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-POSOPS-END {family}\n"


# position -> (value position, time position, value op, time op, value
# COMMUTATOR or None, time COMMUTATOR or None). The SQL name is the family's
# class prefix and the capitalized position (setLeft, setBefore); the C symbol
# is the capitalized position + _value_set/_set_value/_set_set.
_POSOP_TABLE = {
    "left": ("left", "before", "<<", "<<#", ">>", "#>>"),
    "right": ("right", "after", ">>", "#>>", "<<", "<<#"),
    "overleft": ("overleft", "overbefore", "&<", "&<#", None, None),
    "overright": ("overright", "overafter", "&>", "#&>", None, None),
}
_POSOP_DIRS = (("{v}", "{s}", "value_set"), ("{s}", "{v}", "set_value"),
               ("{s}", "{s}", "set_set"))


def _posop_name(fam: dict, pos: str) -> str:
    """The SQL name of a position over the family: its class prefix (the family
    of a posop_families entry names its Set<T> class) and the capitalized
    position, so `left` over `set` is setLeft."""
    return fam["family"] + pos[0].upper() + pos[1:]


def _posop_fns(pos: str, fam: dict) -> str:
    """The position's CREATE FUNCTIONs: the value-spelling name over the value
    pairs then the time-spelling name over the time pairs, all packed."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    vpos, tpos = _POSOP_TABLE[pos][0], _POSOP_TABLE[pos][1]
    out = []
    for p, pairs in ((vpos, fam["pairs"]), (tpos, fam["time_pairs"])):
        name = _posop_name(fam, p)
        for v, s in pairs:
            for l, r, dsym in _POSOP_DIRS:
                out.append(tmpl.replace("{SIG}", f"{name}({l.format(v=v, s=s)}, "
                                                 f"{r.format(v=v, s=s)})")
                               .replace("{RET}", "boolean")
                               .replace("{SYM}", f"{p.capitalize()}_{dsym}"))
    return _with_span_support("\n".join(out) + "\n")


def _posop_ops(pos: str, fam: dict) -> str:
    """The position's operators: the value symbol over the value pairs then the
    time symbol over the time pairs, all packed, each closed by the pair's
    selectivity token (the topop token set)."""
    vpos, tpos, vop, top, vcomm, tcomm = _POSOP_TABLE[pos]
    out = []
    for p, op, comm, pairs, selkey in (
            (vpos, vop, vcomm, fam["pairs"], "value_selectivity"),
            (tpos, top, tcomm, fam["time_pairs"], "time_selectivity")):
        name = _posop_name(fam, p)
        sel = fam.get(selkey, "none")
        if isinstance(sel, dict):
            sel = sel[pos]
        for idx, (v, s) in enumerate(pairs):
            tail = _TOPOP_SEL[sel[idx] if isinstance(sel, list) else sel]
            for l, r, _ in _POSOP_DIRS:
                comm_line = f",\n  COMMUTATOR = {comm}" if comm else ""
                text = (f"CREATE OPERATOR {op} (\n"
                        f"  PROCEDURE = {name},\n"
                        f"  LEFTARG = {l.format(v=v, s=s)}, "
                        f"RIGHTARG = {r.format(v=v, s=s)}{comm_line}{tail}\n"
                        f");")
                out.append(text)
    return "\n".join(out) + "\n"


def render_posops(fam: dict) -> str:
    """Render one family's position block from its `blocks` sequence: verbatim
    `lit` blocks and `posfns` / `posops` position names. Blocks concatenate with
    no automatic separator, so the rendered text is byte-identical to the
    committed region."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "posfns" in blk:
            out += _posop_fns(blk["posfns"], fam)
        else:
            out += _posop_ops(blk["posops"], fam)
    return out


def extract_posops(filetext: str, fam: dict) -> str:
    """Return the committed position block (marker-aware; the hash-axis anchor
    conventions otherwise)."""
    begin, end = _posops_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:]
    j = filetext.index(fam["end"])
    return filetext[start:j if fam.get("end_exact") else filetext.rfind("/*", 0, j)]


def splice_posops(filetext: str, family: str, rendered: str) -> str:
    begin, end = _posops_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_posops(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-POSOPS markers around the family's committed hand
    block (same anchors extract_posops uses); idempotent afterward. Not run while
    the families are reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        end = len(filetext)
    else:
        j = filetext.index(fam["end"])
        end = j if fam.get("end_exact") else filetext.rfind("/*", 0, j)
    begin_m, end_m = _posops_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- Set-distance sub-family (SQL, per-family region-in-file) ---------------------
# The Set<T> distance surface is GATED on metric: only the families whose base
# carries a distance deploy it (the alpha sets minus text in 002_set_ops, geoset,
# cbufferset, npointset, poseset — `metric: true` in the setfamilies table); the
# others (textset, jsonbset, h3indexset, quadbinset, the pointcloud sets) emit
# NONE. setDistance carries the three directions (value, set) / (set, value) /
# (set, set) backed by Distance_value_set / Distance_set_value / Distance_set_set,
# followed by the `<->` operators with COMMUTATOR = <-> and no selectivity
# clause; functions and operators group pair-outer like the set operations (a
# pair's three blocks packed, one blank line between pairs). The RETURNS type is
# per pair (`rets:` parallel to `pairs:`), the type of the difference of two
# values of the base — integer for intset/dateset, bigint for bigintset, float
# for floatset and the spatial families, interval for tstzset — and a pair may
# spell a per-direction list. Every distance region is its file's tail
# (whole_file), closed by a trailing bare divider.
def _distance_markers(family: str):
    begin = (f"-- GENERATED-DISTANCE-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/distance_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-DISTANCE-END {family}\n"


_DIST_DIRS = (("{v}", "{s}", "Distance_value_set"),
              ("{s}", "{v}", "Distance_set_value"),
              ("{s}", "{s}", "Distance_set_set"))


def _dist_dirs(fam: dict):
    """The three directions of a family, with the backing symbols its `syms`
    names when the family has wrappers of its own, the generic ones otherwise."""
    syms = fam.get("syms")
    if not syms:
        return _DIST_DIRS
    return tuple((l, r, sym) for (l, r, _), sym in zip(_DIST_DIRS, syms))


def _dist_spheroid(fam: dict):
    """Per pair, whether its functions read the earth model from a trailing
    `spheroid boolean DEFAULT true`, as `area(stbox, spheroid)` does"""
    return fam.get("spheroid") or [False] * len(fam["pairs"])


def _dist_procs(fam: dict):
    """The procedure of the family's `<->` with its C symbol per direction, or
    None when the operator takes `setDistance` itself. A family whose
    `setDistance` reads an earth model names the procedure in `procedure`, as
    PostGIS backs `<->` by `geography_distance_knn` beside `ST_Distance`: the
    operator then answers with the default model, which the nearest-neighbour
    search of an index also takes, for every pair of the family alike"""
    proc = fam.get("procedure")
    if not proc:
        return None
    return proc, fam["procsyms"]


def _dist_fns(fam: dict) -> str:
    """The three setDistance CREATE FUNCTIONs for every (value, set) pair: a
    pair's functions packed, consecutive pairs separated by one blank line. In a
    family with an operator procedure each function is followed by the
    procedure of its direction."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    procs = _dist_procs(fam)
    groups = []
    for (v, s), ret, sph in zip(fam["pairs"], fam["rets"], _dist_spheroid(fam)):
        rets = ret if isinstance(ret, list) else [ret] * 3
        fns = []
        for i, ((l, r, sym), rd) in enumerate(zip(_dist_dirs(fam), rets)):
            args = f"{l.format(v=v, s=s)}, {r.format(v=v, s=s)}"
            extra = ", spheroid boolean DEFAULT true" if sph else ""
            fns.append(tmpl.replace("{SIG}", f"setDistance({args}{extra})")
                           .replace("{RET}", rd).replace("{SYM}", sym))
            if procs:
                fns.append(tmpl.replace("{SIG}", f"{procs[0]}({args})")
                               .replace("{RET}", rd).replace("{SYM}", procs[1][i]))
        groups.append("\n".join(fns))
    return "\n\n".join(groups) + "\n"


def _dist_ops(fam: dict) -> str:
    """The three `<->` operators for every pair, grouped like the functions."""
    procs = _dist_procs(fam)
    proc = procs[0] if procs else "setDistance"
    groups = []
    for v, s in fam["pairs"]:
        groups.append("\n".join(
            _dist_op("<->", proc, l.format(v=v, s=s), r.format(v=v, s=s))
            for l, r, _ in _DIST_DIRS))
    return "\n\n".join(groups) + "\n"


def _dist_op(op: str, proc: str, left: str, right: str) -> str:
    """One commutative distance operator over its procedure, the operator
    #_dist_ops writes for a set family"""
    return (f"CREATE OPERATOR {op} (\n"
            f"  PROCEDURE = {proc},\n"
            f"  LEFTARG = {left}, RIGHTARG = {right},\n"
            f"  COMMUTATOR = {op}\n"
            f");")


def _dist_fnops(st: dict) -> str:
    """A `fnops` stanza: the functions `proc` names over the rows, packed, then
    the operator `op` over the same rows, as #_dist_fns and #_dist_ops write a
    set family's pairs. A row is (left, right, symbol) with the stanza's `ret`,
    or (left, right, symbol, ret)."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    proc, op = st["proc"], st["op"]
    fns, ops = [], []
    for row in st["rows"]:
        left, right, sym = row[:3]
        ret = row[3] if len(row) > 3 else st["ret"]
        fns.append(tmpl.replace("{SIG}", f"{proc}({left}, {right})")
                       .replace("{RET}", ret).replace("{SYM}", sym))
        ops.append(_dist_op(op, proc, left, right))
    return "\n".join(fns) + "\n\n" + "\n".join(ops) + "\n"


_SPHEROID_ARG = ", spheroid boolean DEFAULT true"


def _dist_fns_st(st: dict) -> str:
    """A `fns` stanza: the functions `proc` names over the rows, packed, as
    #_dist_fnops writes them. A row is (left, right, symbol), optionally
    followed by its return type (null takes the stanza's `ret`) and its
    spheroid flag (default the stanza's `spheroid`); a flagged function takes
    the earth model argument the geodetic families read, as #_dist_fns writes
    it. With `opr` each function is followed by its operator procedure
    `<proc>Opr` over `<symbol>_opr`, which takes no earth model. The `compact`
    style states the return type on the signature line and the language on
    the symbol line."""
    if st.get("style") == "compact":
        tmpl = ("CREATE FUNCTION {SIG} RETURNS {RET}\n"
                "  AS 'MODULE_PATHNAME', '{SYM}' "
                "LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;")
    else:
        tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    proc = st["proc"]
    fns = []
    for row in st["rows"]:
        left, right, sym = row[:3]
        ret = row[3] if len(row) > 3 and row[3] else st["ret"]
        sph = row[4] if len(row) > 4 else st.get("spheroid", False)
        extra = _SPHEROID_ARG if sph else ""
        fns.append(tmpl.replace("{SIG}", f"{proc}({left}, {right}{extra})")
                       .replace("{RET}", ret).replace("{SYM}", sym))
        if st.get("opr"):
            fns.append(tmpl.replace("{SIG}", f"{proc}Opr({left}, {right})")
                           .replace("{RET}", ret).replace("{SYM}", f"{sym}_opr"))
    return "\n".join(fns) + "\n"


def _dist_ops_st(st: dict) -> str:
    """An `ops` stanza: the commutative operator `op` over `proc` for every
    (left, right) row, packed, as #_dist_op writes one; the `argsfirst` style
    states the arguments before the procedure and quotes the commutator, the
    `split` style states each argument on its own line, and the `compact`
    style states the procedure on the first line and the rest on the second;
    `quote` quotes the commutator of the default style."""
    op = st["op"]
    if st.get("style") == "compact":
        ops = [(f"CREATE OPERATOR {op} (PROCEDURE = {st['proc']},\n"
                f"  LEFTARG = {left}, RIGHTARG = {right}, COMMUTATOR = '{op}');")
               for left, right in st["rows"]]
    elif st.get("style") == "argsfirst":
        ops = [(f"CREATE OPERATOR {op} (\n"
                f"  LEFTARG = {left}, RIGHTARG = {right},\n"
                f"  PROCEDURE = {st['proc']},\n"
                f"  COMMUTATOR = '{op}'\n"
                f");") for left, right in st["rows"]]
    elif st.get("style") == "split":
        ops = [(f"CREATE OPERATOR {op} (\n"
                f"  PROCEDURE = {st['proc']},\n"
                f"  LEFTARG = {left},\n"
                f"  RIGHTARG = {right},\n"
                f"  COMMUTATOR = {op}\n"
                f");") for left, right in st["rows"]]
    else:
        ops = [_dist_op(st["op"], st["proc"], left, right)
               for left, right in st["rows"]]
        if st.get("quote"):
            ops = [o.replace(f"COMMUTATOR = {op}\n", f"COMMUTATOR = '{op}'\n")
                   for o in ops]
    return "\n".join(ops) + "\n"


def _dist_delegfns_st(st: dict) -> str:
    """A `delegfns` stanza: the functions `proc` names over the (left, right)
    rows, packed as #_dist_fns_st packs them, each a SQL body calling the
    function of the `via` type, the argument of the `src` type cast to it, as
    a point-valued family reaches the spatial functions of its cast target.
    With `atinstant` the body restricts the `src` argument to the timestamp of
    the instant the call answers."""
    proc, src, via = st["proc"], st["src"], st["via"]
    fns = []
    for left, right in st["rows"]:
        args = [f"${i}::@extschema@.{via}" if t == src else f"${i}"
                for i, t in enumerate((left, right), 1)]
        call = f"@extschema@.{proc}({', '.join(args)})"
        if st.get("atinstant"):
            k = 1 if left == src else 2
            body = (f"    SELECT @extschema@.atTime(${k},\n"
                    f"      @extschema@.getTimestamp(\n"
                    f"        {call}))")
        else:
            body = f"    SELECT {call}"
        fns.append(f"CREATE FUNCTION {proc}({left}, {right})\n"
                   f"  RETURNS {st['ret']}\n"
                   f"  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$\n"
                   f"{body}\n"
                   f"  $$;")
    return "\n".join(fns) + "\n"


def render_distance(fam: dict) -> str:
    """Render one family's distance block from its `blocks` sequence: verbatim
    `lit` blocks plus the `distfns` / `distops` / `fnops` / `fns` /
    `delegfns` / `ops` stanzas. Blocks
    concatenate with no automatic separator, so the rendered text is
    byte-identical to the committed region."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "distfns" in blk:
            out += _dist_fns(fam)
        elif "fnops" in blk:
            out += _dist_fnops(blk["fnops"])
        elif "fns" in blk:
            out += _dist_fns_st(blk["fns"])
        elif "delegfns" in blk:
            out += _dist_delegfns_st(blk["delegfns"])
        elif "ops" in blk:
            out += _dist_ops_st(blk["ops"])
        else:
            out += _dist_ops(fam)
    return out


def extract_distance(filetext: str, fam: dict) -> str:
    """Return the committed distance block (marker-aware; the hash-axis anchor
    conventions otherwise)."""
    begin, end = _distance_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:]
    j = filetext.index(fam["end"])
    return filetext[start:j if fam.get("end_exact") else filetext.rfind("/*", 0, j)]


def splice_distance(filetext: str, family: str, rendered: str) -> str:
    begin, end = _distance_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_distance(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-DISTANCE markers around the family's committed hand
    block (same anchors extract_distance uses); idempotent afterward. Not run
    while the families are reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        end = len(filetext)
    else:
        j = filetext.index(fam["end"])
        end = j if fam.get("end_exact") else filetext.rfind("/*", 0, j)
    begin_m, end_m = _distance_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- SQL Conversions sub-family (SQL, per-family region-in-file) ------------------
# The Temporal<T> cast surface every temporal type carries: the CREATE FUNCTION
# conversion wrappers (timeSpan -> tstzspan, the base numeric cross-casts tbool<->
# tint<->tbigint<->tfloat plus their valueSpan/tbox casts, and the cross-type casts
# to/from the sibling temporal types — tcbuffer<->tgeompoint/tgeometry/tfloat,
# tnpoint<->tgeompoint, tjsonb<->ttext, tpose->tgeompoint/tgeogpoint, trgeometry->
# tpose/tgeompoint/tgeogpoint/tgeometry/stbox/geometry) plus the matching CREATE CAST
# statements. Each CREATE FUNCTION is the SAME four-line skeleton
# (templates/conversions.sql.tmpl); only the signature {SIG}, return {RET}, backing
# symbol {SYM}, strictness ({STRICT}), an optional COST ({COST}, the `cost` of a row)
# and an optional leading comment ({PRE}) differ — so ONE skeleton emits every
# wrapper. The CREATE CAST lines and the one irregular
# SQL wrapper (rgeo's expandSpace, LANGUAGE SQL not C) are NOT the CREATE-FUNCTION
# skeleton, so they are reproduced BYTE-EXACT via `lit` blocks in the manifest,
# exactly as the constructor surface reproduces its section headers and family-extra
# overloads; the wrappers go in `fns` blocks (skeleton-rendered CREATE FUNCTIONs).
# Blocks concatenate with NO automatic separator (every banner / blank line / cast is
# baked into the `lit` blocks, the funcs end with their own trailing newline), so the
# rendered text is byte-identical to the committed region — the comparison-surface model.
#
# `--validate` extracts the committed hand block by section-header ANCHORS
# (marker-aware, mirroring extract_constructors: sliced by GENERATED-CONVERSIONS
# markers once they exist, else by the Conversions banner header down to the `/*` of
# the next section), so the deployed .in.sql files are untouched while the template is
# proven. th3index and tquadbin each carry a typmod self-cast in the I/O area and a
# tstzspan cast buried in the Accessors section, both owned by other axes; between
# them sits a single contiguous "Conversions" region
# (the tbigint cross-casts), which this axis slices like any other family. TWO
# families remain intentionally absent from the manifest: tpcpoint/tpcpatch have no
# contiguous conversion section (tpcpoint's lone tgeompoint cast trails the Accessors
# block; tpcpatch has none). They are classified out by omission from the data, never
# by a code-level skip.
def _conversions_markers(family: str):
    begin = (f"-- GENERATED-CONVERSIONS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/conversions.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/conversion_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-CONVERSIONS-END {family}\n"


def _conv_skeleton(sig: str, ret: str, sym: str, strict: bool, pre: str,
                   cost=None) -> str:
    """One conversion CREATE FUNCTION from the shared skeleton (no trailing newline, so
    blocks can be joined with explicit newline control). `pre` is a leading comment line
    or ""; `strict` toggles the ` STRICT` keyword; `cost` is the declared COST of the
    function, none for the default."""
    tmpl = read_template("conversions.sql.tmpl")
    return (tmpl.replace("{PRE}", pre).replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym)
                .replace("{COST}", f"  COST {cost}\n" if cost is not None else "")
                .replace("{STRICT}", " STRICT" if strict else "").rstrip("\n"))


def render_conversions(fam: dict) -> str:
    """Render one family's conversion block from its `blocks` sequence. A block is a
    verbatim `lit` (the section banner, blank lines, CREATE CAST statements and the one
    irregular LANGUAGE-SQL wrapper, kept exactly as the hand file) or a `fns` list (the
    conversion CREATE FUNCTIONs rendered from the shared skeleton, packed with no blank
    line and closed by one trailing newline). Blocks concatenate with no automatic
    separator — every separator is baked into the `lit` blocks — so the rendered text is
    byte-identical to the committed region (the comparison-surface model)."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        else:
            out += "\n".join(_conv_skeleton(f["sig"], f["ret"], f["sym"],
                                            f.get("strict", True), f.get("pre", ""),
                                            f.get("cost"))
                             for f in blk["fns"]) + "\n"
    return out


def extract_conversions(filetext: str, fam: dict) -> str:
    """Return the committed hand conversion block. Marker-aware: if the
    GENERATED-CONVERSIONS region exists, slice between its markers; otherwise slice from
    the `/*` opening the Conversions banner (found via the family's `begin` header
    anchor) down to, exclusive, the `/*` opening the next section (found via the
    family's `end` anchor), mirroring extract_constructors."""
    begin, end = _conversions_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


def splice_conversions(filetext: str, family: str, rendered: str) -> str:
    begin, end = _conversions_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_conversions(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-CONVERSIONS markers around the family's committed hand block
    (sliced by the same banner/anchor span extract uses), so a future non-reference emit
    is fully declarative with no hand-placed marker. Idempotent: once the markers exist
    the reference/splice path owns the region. Not run while the families are
    reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    end = filetext.rfind("/*", 0, j)
    begin_m, end_m = _conversions_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- SQL Restrictions sub-family (SQL, per-family region-in-file) -----------------
# The Temporal<T> restriction surface every temporal type carries: the CREATE FUNCTION
# wrappers that slice a temporal value by value or time — atValue/minusValue(temp,base),
# atValues/minusValues(temp,set), atTime/minusTime for the four time types (timestamptz,
# tstzset, tstzspan, tstzspanset), the before/after-timestamp variants, and the family-
# specific box/geometry restrictions (atStbox/minusStbox, atTbox/minusTbox, atTpcbox/
# minusTpcbox, atTpcboxFine/minusTpcboxFine, atGeometry/minusGeometry, valueAtTimestamp).
# Every wrapper is the SAME four-line skeleton (templates/restrictions.sql.tmpl); only the
# signature {SIG}, return {RET}, backing symbol {SYM}, strictness ({STRICT}) and an
# optional leading comment ({PRE}) differ — so ONE skeleton emits every wrapper. Section
# banners, blank-line separators, commented-out placeholders and the few wrappers with a
# multi-line signature (which the one-line skeleton cannot render) are reproduced BYTE-
# EXACT via `lit` blocks in the manifest, exactly as the conversion surface reproduces its
# banners and CREATE CAST statements; the skeleton-shaped wrappers go in `fns` blocks.
# Blocks concatenate with NO automatic separator (every banner / blank line is baked into
# the `lit` blocks, the funcs end with their own trailing newline), so the rendered text
# is byte-identical to the committed region — the conversion-surface model.
#
# The base Temporal<T> file (022_temporal) declares the SAME restriction chunk for EVERY
# base type, function-outer / type-inner (all five types' atValue, then all five types'
# minusValue, ...), with three presence classes: every type carries the value/time
# restrictions, only the orderable types (`orderable: true` — tint/tbigint/tfloat/ttext)
# carry atValues/minusValues and the min/max reductions, and only the numeric types
# (`numeric: true` — tint/tbigint/tfloat) carry the span/spanset/tbox restrictions —
# the same per-base-type `types:` token table and presence flags as the accessor
# multi-base-type mode. A `gen` block is one such chunk: its `sig`/`ret` carry
# {TEMP}/{BASE}/{SET}/{SPAN}/{SPANSET} tokens expanded once per type in the pool that
# its `presence` (all/orderable/numeric, default all) selects. Single-type families
# spell their wrappers explicitly in `fns` blocks and are untouched by this mode.
#
# `--validate` extracts the committed hand block by section-header ANCHORS (marker-aware,
# mirroring extract_conversions: sliced by GENERATED-RESTRICTIONS markers once they exist,
# else by the Restriction banner header down to the `/*` of the next non-restriction
# section), so the deployed .in.sql files are untouched while the template is proven.
# tpcpatch stops at its `Spatial relationships` banner: the eIntersects predicate and the
# per-point SRF that trail its restriction area belong to other surfaces, so they are left
# out of the sliced region by the family's `end` anchor.
def _restrictions_markers(family: str):
    begin = (f"-- GENERATED-RESTRICTIONS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/restrictions.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/restriction_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-RESTRICTIONS-END {family}\n"


def _restr_skeleton(sig: str, ret: str, sym: str, strict: bool, pre: str) -> str:
    """One restriction CREATE FUNCTION from the shared skeleton (no trailing newline, so
    blocks can be joined with explicit newline control). `pre` is a leading comment line
    or ""; `strict` toggles the ` STRICT` keyword."""
    tmpl = read_template("restrictions.sql.tmpl")
    return (tmpl.replace("{PRE}", pre).replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym)
                .replace("{STRICT}", " STRICT" if strict else "").rstrip("\n"))


def _restr_sub(text: str, t: dict) -> str:
    """Substitute one base type's tokens into a `gen` chunk's sig/ret. {SPANSET} before
    {SPAN} so the longer token is never clipped by the shorter one's replacement."""
    return (text.replace("{SPANSET}", t.get("spanset", ""))
                .replace("{SPAN}", t.get("span", ""))
                .replace("{SET}", t.get("set", ""))
                .replace("{BASE}", t.get("base", ""))
                .replace("{TEMP}", t["temp"]))


def render_restrictions(fam: dict) -> str:
    """Render one family's restriction block from its `blocks` sequence. A block is a
    verbatim `lit` (the section banners, blank lines, commented-out placeholders and any
    multi-line-signature wrapper, kept exactly as the hand file), a `fns` list (the
    restriction CREATE FUNCTIONs rendered from the shared skeleton, packed with no blank
    line and closed by one trailing newline), or — for the base Temporal<T> multi-base-type
    mode — a `gen` chunk (ONE function expanded over the family's `types:` pool that its
    `presence` class selects, packed like a `fns` list). Blocks concatenate with no
    automatic separator — every separator is baked into the `lit` blocks — so the rendered
    text is byte-identical to the committed region (the conversion-surface model)."""
    types = fam.get("types") or []
    pools = presence_pools(types)
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "gen" in blk:
            g = blk["gen"]
            out += "\n".join(_restr_skeleton(_restr_sub(g["sig"], t),
                                             _restr_sub(g.get("ret", "{TEMP}"), t),
                                             g["sym"], g.get("strict", True),
                                             g.get("pre", ""))
                             for t in pools[g.get("presence", "all")]) + "\n"
        else:
            out += "\n".join(_restr_skeleton(f["sig"], f["ret"], f["sym"],
                                             f.get("strict", True), f.get("pre", ""))
                             for f in blk["fns"]) + "\n"
    return out


def extract_restrictions(filetext: str, fam: dict) -> str:
    """Return the committed hand restriction block. Marker-aware: if the
    GENERATED-RESTRICTIONS region exists, slice between its markers; otherwise slice from
    the `/*` opening the Restriction banner (found via the family's `begin` header anchor)
    down to, exclusive, the `/*` opening the next section (found via the family's `end`
    anchor), mirroring extract_conversions."""
    begin, end = _restrictions_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


def splice_restrictions(filetext: str, family: str, rendered: str) -> str:
    begin, end = _restrictions_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_restrictions(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-RESTRICTIONS markers around the family's committed hand block
    (sliced by the same banner/anchor span extract uses), so a future non-reference emit
    is fully declarative with no hand-placed marker. Idempotent: once the markers exist
    the reference/splice path owns the region. Not run while the families are
    reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    end = filetext.rfind("/*", 0, j)
    begin_m, end_m = _restrictions_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- SQL Modifications sub-family (SQL, per-family region-in-file) ----------------
# The Temporal<T> modification surface every temporal type carries: the CREATE FUNCTION
# wrappers that edit a temporal value — insert/update(temp,temp), deleteTime over the
# four time types (timestamptz, tstzset, tstzspan, tstzspanset), and, where the family
# keeps them in this section, appendInstant/appendSequence(temp,temp) and the
# merge(temp,temp)/merge(temp[]) pair (geo/tpoint carry append/merge in their
# Transformations area instead, so their modification block is insert/update/deleteTime
# only). Every wrapper is the SAME four-line skeleton
# (templates/modifications.sql.tmpl); only the signature {SIG}, return {RET}, backing
# symbol {SYM}, strictness ({STRICT}) and an optional leading comment ({PRE}) differ —
# so ONE skeleton emits every wrapper. Section banners, blank-line separators and any
# comment lines are reproduced BYTE-EXACT via `lit` blocks in the manifest, exactly as
# the conversion surface reproduces its banners and CREATE CAST statements; the
# skeleton-shaped wrappers go in `fns` blocks. Blocks concatenate with NO automatic
# separator (every banner / blank line is baked into the `lit` blocks, the funcs end
# with their own trailing newline), so the rendered text is byte-identical to the
# committed region — the conversion-surface model.
#
# The base Temporal<T> file (022_temporal) declares the SAME modification chunk for EVERY
# base type, function-outer / type-inner (all five types' insert, then all five types'
# update, ...). Unlike the restriction surface, no orderable/numeric gating applies to
# this chunk — every base type carries the same insert/update/deleteTime wrappers — but
# the family keeps the same per-base-type `types:` token table and presence-pool
# mechanism (all/orderable/numeric) as the restriction and accessor multi-base-type
# modes for consistency. A `gen` block is one such chunk: its `sig`/`ret` carry a {TEMP}
# token expanded once per type in the pool that its `presence` (all/orderable/numeric,
# default all) selects. Single-type and dual-type families spell their wrappers
# explicitly in `fns` blocks and are untouched by this mode.
#
# `--validate` extracts the committed hand block by section-header ANCHORS
# (marker-aware, mirroring extract_conversions: sliced by GENERATED-MODIFICATIONS
# markers once they exist, else by the Modification banner header down to the `/*` of
# the next section, or — when the family sets `raw_end` because its hand file runs the
# tiling material straight after deleteTime with no separating banner (th3index,
# tquadbin) — down to the exact `end` anchor text itself), so the deployed .in.sql
# files are untouched while the template is proven.
def _modifications_markers(family: str):
    begin = (f"-- GENERATED-MODIFICATIONS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/modifications.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/modification_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-MODIFICATIONS-END {family}\n"


def _modif_skeleton(sig: str, ret: str, sym: str, strict: bool, pre: str) -> str:
    """One modification CREATE FUNCTION from the shared skeleton (no trailing newline,
    so blocks can be joined with explicit newline control). `pre` is a leading comment
    line or ""; `strict` toggles the ` STRICT` keyword."""
    tmpl = read_template("modifications.sql.tmpl")
    return (tmpl.replace("{PRE}", pre).replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym)
                .replace("{STRICT}", " STRICT" if strict else "").rstrip("\n"))


def _modif_sub(text: str, t: dict) -> str:
    """Substitute one base type's {TEMP} token into a `gen` chunk's sig/ret."""
    return text.replace("{TEMP}", t["temp"])


def render_modifications(fam: dict) -> str:
    """Render one family's modification block from its `blocks` sequence. A block is a
    verbatim `lit` (the section banners, blank lines and comment lines, kept exactly as
    the hand file), a `fns` list (the modification CREATE FUNCTIONs rendered from the
    shared skeleton, packed with no blank line and closed by one trailing newline), or —
    for the base Temporal<T> multi-base-type mode — a `gen` chunk (ONE function expanded
    over the family's `types:` pool that its `presence` class selects, packed like a
    `fns` list). Blocks concatenate with no automatic separator — every separator is
    baked into the `lit` blocks — so the rendered text is byte-identical to the
    committed region (the conversion-surface model)."""
    types = fam.get("types") or []
    pools = presence_pools(types)
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "gen" in blk:
            g = blk["gen"]
            out += "\n".join(_modif_skeleton(_modif_sub(g["sig"], t),
                                             _modif_sub(g.get("ret", "{TEMP}"), t),
                                             g["sym"], g.get("strict", True),
                                             g.get("pre", ""))
                             for t in pools[g.get("presence", "all")]) + "\n"
        else:
            out += "\n".join(_modif_skeleton(f["sig"], f["ret"], f["sym"],
                                             f.get("strict", True), f.get("pre", ""))
                             for f in blk["fns"]) + "\n"
    return out


def _modifications_span(filetext: str, fam: dict):
    """The [start, end) span of the family's committed hand modification block: from
    the `/*` opening the Modification banner (found via the `begin` header anchor) down
    to, exclusive, the `/*` opening the next section (found via the `end` anchor) — or,
    when the family sets `raw_end` because no banner separates the block from what
    follows (th3index/tquadbin run their tiling material straight after deleteTime),
    down to the exact `end` anchor text itself."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    j = filetext.index(fam["end"])
    end = j if fam.get("raw_end") else filetext.rfind("/*", 0, j)
    return start, end


def extract_modifications(filetext: str, fam: dict) -> str:
    """Return the committed hand modification block. Marker-aware: if the
    GENERATED-MODIFICATIONS region exists, slice between its markers; otherwise slice
    the banner/anchor span, mirroring extract_conversions."""
    begin, end = _modifications_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    start, e = _modifications_span(filetext, fam)
    return filetext[start:e]


def splice_modifications(filetext: str, family: str, rendered: str) -> str:
    begin, end = _modifications_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_modifications(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-MODIFICATIONS markers around the family's committed hand
    block (sliced by the same banner/anchor span extract uses), so a future
    non-reference emit is fully declarative with no hand-placed marker. Idempotent:
    once the markers exist the reference/splice path owns the region. Not run while the
    families are reference-only (validate-only)."""
    start, end = _modifications_span(filetext, fam)
    begin_m, end_m = _modifications_markers(fam["family"])
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- SQL Mathematical functions sub-family (SQL, whole-file) ----------------------
# The TNumber<T> mathematical-function surface: the temporal arithmetic wrappers
# tAdd/tSub/tMul/tDiv over every (number, tnumber) direction and base type
# (tbigint/tint/tfloat), the value transforms abs/deltaValue/floor/ceil/round/
# degrees/radians/angularDifference/trend/derivative and the tfloat analytic
# functions exp/ln/log10/sin/cos/tan — all pure wiring to the generic
# Add_/Sub_/Mul_/Div_number_tnumber/tnumber_number/tnumber_tnumber and Tnumber_*/
# Tfloat_* kernels. Every wrapper is the SAME four-line skeleton
# (templates/mathfuncs.sql.tmpl); only the signature {SIG}, return {RET}, backing
# symbol {SYM}, strictness ({STRICT}) and an optional leading comment ({PRE}) differ
# — so ONE skeleton emits every wrapper. The CREATE OPERATOR blocks (+ - * / with
# their COMMUTATOR irregularities), section banners, per-direction comments and
# blank-line separators are reproduced BYTE-EXACT via `lit` blocks in the manifest,
# exactly as the comparison surface reproduces its operators and opclasses; the
# skeleton-shaped wrappers go in `fns` blocks. Blocks concatenate with NO automatic
# separator (every banner / blank line is baked into the `lit` blocks, the funcs end
# with their own trailing newline), so the rendered text is byte-identical to the
# committed region — the conversion-surface model.
#
# `--validate` extracts the committed hand block by section-header ANCHORS
# (marker-aware, mirroring extract_conversions: sliced by GENERATED-MATHFUNCS
# markers once they exist, else from the `/*` opening the file doc header down to
# EOF — the surface is the WHOLE dedicated 026_tnumber_mathfuncs.in.sql file, so the
# family sets `whole_file: true` like the whole-file representation families), so
# the deployed .in.sql file is untouched while the template is proven.
def _mathfuncs_markers(family: str):
    begin = (f"-- GENERATED-MATHFUNCS-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/mathfuncs.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/mathfunc_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-MATHFUNCS-END {family}\n"


def _mathfuncs_skeleton(sig: str, ret: str, sym: str, strict: bool, pre: str) -> str:
    """One mathematical-function CREATE FUNCTION from the shared skeleton (no
    trailing newline, so blocks can be joined with explicit newline control). `pre`
    is a leading comment line or ""; `strict` toggles the ` STRICT` keyword."""
    tmpl = read_template("mathfuncs.sql.tmpl")
    return (tmpl.replace("{PRE}", pre).replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym)
                .replace("{STRICT}", " STRICT" if strict else "").rstrip("\n"))


def render_mathfuncs(fam: dict) -> str:
    """Render one family's mathematical-function block from its `blocks` sequence. A
    block is a verbatim `lit` (the file doc header, section banners, CREATE OPERATOR
    statements and blank lines, kept exactly as the hand file) or a `fns` list (the
    CREATE FUNCTIONs rendered from the shared skeleton, packed with no blank line and
    closed by one trailing newline). Blocks concatenate with no automatic separator —
    every separator is baked into the `lit` blocks — so the rendered text is
    byte-identical to the committed region (the conversion-surface model)."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        else:
            out += "\n".join(_mathfuncs_skeleton(f["sig"], f["ret"], f["sym"],
                                                 f.get("strict", True), f.get("pre", ""))
                             for f in blk["fns"]) + "\n"
    return out


def extract_mathfuncs(filetext: str, fam: dict) -> str:
    """Return the committed hand mathematical-function block. Marker-aware: if the
    GENERATED-MATHFUNCS region exists, slice between its markers; otherwise slice from
    the `/*` opening the file doc header (found via the family's `begin` anchor) down
    to EOF for a whole-file family, or to the `/*` opening the next section (the
    family's `end` anchor), mirroring extract_representations."""
    begin, end = _mathfuncs_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:len(filetext)]
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


def splice_mathfuncs(filetext: str, family: str, rendered: str) -> str:
    begin, end = _mathfuncs_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_mathfuncs(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-MATHFUNCS markers around the family's committed hand block
    (sliced by the same anchor span extract uses), so a future non-reference emit is
    fully declarative with no hand-placed marker. Idempotent: once the markers exist
    the reference/splice path owns the region. Not run while the families are
    reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    begin_m, end_m = _mathfuncs_markers(fam["family"])
    if fam.get("whole_file"):
        return filetext[:start] + begin_m + rendered + end_m
    j = filetext.index(fam["end"])
    end = filetext.rfind("/*", 0, j)
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- span<T> / spanset<T> template files (SQL, whole-file region) -----------------
# Span and SpanSet are ONE C struct parameterized by a basetype, so their SQL
# files (003_span.in.sql, 007_spanset.in.sql) are a single template projected
# over the five instantiations int / bigint / float / date / tstz — never
# per-instantiation SQL. A family declares its `insts:` table once (each key
# maps the tokens {v} = base value type, {sp} = span type, {ss} = spanset
# type, {vs} = value-set type, {rg}/{mr} = the PG range/multirange
# counterparts) and a default emission `order:`; every stanza then falls out
# of one definition:
#   - `fns:`  one CREATE FUNCTION template ({sig}/{ret}/{sym}, rendered from
#     templates/comparisons.sql.tmpl) emitted per instantiation, packed. A
#     stanza may override the default order (`order:` — several WKB stanzas
#     order tstz before date), restrict itself (`only:` — e.g. a float-only
#     function), or carry per-instantiation field overrides (`over:` — e.g.
#     floatspan's asText takes maxdecimaldigits; discrete-vs-continuous
#     differences are expressed the same way).
#   - `stmt:` one arbitrary CREATE-statement template (operator, operator
#     class, type shell/definition, cast, aggregate) emitted per
#     instantiation, packed, with the same order/only overrides.
#   - `group:` a type-outer stanza: a LIST of templates (functions and/or
#     statements) emitted together for each instantiation in turn — the I/O
#     and cast sections' shape, where a type's whole cluster precedes the
#     next type's.
#   - `lit:`  banners, dividers, blank lines and the statements that exist
#     ONCE (e.g. the selectivity-function definitions) or deviate from their
#     stanza's template (e.g. the one-space AS indentation of hash(intspan)/
#     hash(bigintspan)), verbatim.
# The region is the whole file after the license/docblock header (begin_exact
# at the first statement, whole_file to EOF).
def _spanfile_markers(family: str):
    begin = (f"-- GENERATED-SPANFILE-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/span_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-SPANFILE-END {family}\n"


def _spanfile_sub(text: str, tok: dict) -> str:
    """Substitute one instantiation's tokens: {v} = base value type, {sp} =
    span type, {ss} = spanset type, {vs} = value-set type, {rg}/{mr} = the
    PostgreSQL range/multirange counterparts (absent for float, which has no
    canonical range type), {t} = temporal type (the spatial type-I/O entries)."""
    for key in ("ss", "sp", "vs", "mr", "rg", "v", "t"):
        text = text.replace("{" + key + "}", tok.get(key, ""))
    return text


# A portable bounding-box predicate over a value-domain type answers the operator
# its own opclass declares, so it carries the support function that rewrites it
# into that operator. The clause is inserted into the shared four-line skeleton
# here rather than added to the skeleton itself, which a dozen other surfaces
# render and which carries no support function. A topological or position
# predicate carries the prefix of its class (setContains, spanOverlaps, setLeft,
# spanBefore, spansetOverright), the names compared in lower case as the
# declarations fold them.
_SPAN_POSITIONS = ("before", "after", "overbefore", "overafter",
                   "left", "right", "overleft", "overright")
_SPAN_TOPOLOGY = ("overlaps", "contains", "contained", "adjacent", "same")
_SPAN_PORTABLE = {cls + op for cls in ("set", "span", "spanset")
                  for op in _SPAN_TOPOLOGY + _SPAN_POSITIONS}


def _with_span_support(text: str) -> str:
    """Add the value-domain support clause to every portable predicate in the
    rendered functions, leaving every other declaration untouched."""
    out = []
    for decl in text.split("CREATE FUNCTION "):
        if decl and decl.split("(", 1)[0].strip().lower() in _SPAN_PORTABLE:
            decl = decl.replace("  LANGUAGE C",
                                "  SUPPORT span_supportfn\n  LANGUAGE C", 1)
        out.append(decl)
    return "CREATE FUNCTION ".join(out)


def _spanfile_fns(blk: dict, fam: dict) -> str:
    """One CREATE FUNCTION template emitted per instantiation, packed."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    out = []
    for key in blk.get("only") or blk.get("order") or fam["order"]:
        spec = {"sig": blk["sig"], "ret": blk["ret"], "sym": blk["sym"]}
        spec.update(blk.get("over", {}).get(key, {}))
        tok = fam["insts"][key]
        out.append(tmpl.replace("{SIG}", _spanfile_sub(spec["sig"], tok))
                       .replace("{RET}", _spanfile_sub(spec["ret"], tok))
                       .replace("{SYM}", spec["sym"]))
    return _with_span_support("\n".join(out) + "\n")


def _spanfile_group(blk: dict, fam: dict) -> str:
    """A type-outer stanza: a LIST of templates (functions and/or statements)
    emitted together for each instantiation in turn — the shape of the I/O and
    cast sections, where every type carries its _in/_out/_recv/_send (or cast)
    cluster before the next type starts."""
    tmpl = read_template("comparisons.sql.tmpl").rstrip("\n")
    clusters = []
    for key in blk.get("only") or blk.get("order") or fam["order"]:
        tok = fam["insts"][key]
        parts = []
        for it in blk["group"]:
            if "sig" in it:
                parts.append(tmpl.replace("{SIG}", _spanfile_sub(it["sig"], tok))
                                 .replace("{RET}", _spanfile_sub(it["ret"], tok))
                                 .replace("{SYM}", it["sym"]))
            else:
                parts.append(_spanfile_sub(it["stmt"], tok))
        clusters.append("\n".join(parts))
    # A type's whole cluster precedes the next type's, separated by `sep`
    # (default: packed; the I/O sections separate clusters by one blank line).
    return _with_span_support((("\n" + blk.get("sep", "")).join(clusters)) + "\n")


def _spanfile_stmts(blk: dict, fam: dict) -> str:
    """One arbitrary CREATE-statement template (operator, operator class, type
    shell/definition, cast, aggregate) emitted per instantiation, packed."""
    out = []
    for key in blk.get("only") or blk.get("order") or fam["order"]:
        out.append(_spanfile_sub(blk["stmt"], fam["insts"][key]))
    return "\n".join(out) + "\n"


def render_spanfile(fam: dict) -> str:
    """Render one template file's region from its `blocks` sequence. Blocks
    concatenate with no automatic separator, so the rendered text is
    byte-identical to the committed file."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "group" in blk:
            out += _spanfile_group(blk, fam)
        elif "sig" in blk:
            out += _spanfile_fns(blk, fam)
        else:
            out += _spanfile_stmts(blk, fam)
    return out


def extract_spanfile(filetext: str, fam: dict) -> str:
    """Return the committed region (marker-aware; else begin_exact + EOF, or —
    when the entry carries an `end:` anchor because its region is a SECTION of a
    file whose neighbouring sections belong to other axes, e.g. the Set<T>
    sections of 001_set.in.sql — begin_exact up to the exact `end:` text)."""
    begin, end = _spanfile_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    if "end" in fam:
        return filetext[filetext.index(fam["begin"]):filetext.index(fam["end"])]
    return filetext[filetext.index(fam["begin"]):]


def splice_spanfile(filetext: str, family: str, rendered: str) -> str:
    begin, end = _spanfile_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_spanfile(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-SPANFILE markers around the file body (everything
    from the first statement to EOF, or up to the `end:` anchor for a
    region-in-file entry); idempotent afterward. Not run while the families are
    reference-only (validate-only)."""
    start = filetext.index(fam["begin"])
    begin_m, end_m = _spanfile_markers(fam["family"])
    if "end" in fam:
        return (filetext[:start] + begin_m + rendered + end_m
                + filetext[filetext.index(fam["end"]):])
    return filetext[:start] + begin_m + rendered + end_m


# --- SQL Aggregates sub-family (SQL, whole-file) ----------------------------------
# The Temporal<T> aggregate surface every temporal type carries in its dedicated
# *_aggfuncs.in.sql file: the extent/tCount/wCount/merge/appendInstant/appendSequence
# aggregate machinery — the transition/final CREATE FUNCTIONs wired to the generic
# Tspatial_extent_transfn / Temporal_tcount_transfn / Temporal_wcount_transfn /
# Temporal_merge_transfn / Temporal_app_tinst_transfn / Temporal_app_tseq_transfn /
# Temporal_tagg_finalfn / Temporal_append_finalfn kernels — plus the CREATE AGGREGATE
# statements on top of them. Every machinery CREATE FUNCTION is the SAME four-line
# skeleton (templates/aggregates.sql.tmpl); only the signature {SIG} (which may span
# lines: the interp/maxdist/maxt overloads), return {RET}, backing symbol {SYM},
# strictness ({STRICT}) and an optional leading comment ({PRE}) differ — so ONE
# skeleton emits every machinery function. The CREATE AGGREGATE statements, section
# banners, comment lines and blank-line separators are reproduced BYTE-EXACT via
# `lit` blocks in the manifest, exactly as the comparison surface reproduces its
# operators and opclasses; the skeleton-shaped functions go in `fns` blocks. Blocks
# concatenate with NO automatic separator (every banner / blank line is baked into
# the `lit` blocks, the funcs end with their own trailing newline), so the rendered
# text is byte-identical to the committed region — the conversion-surface model.
#
# `--validate` extracts the committed hand block by section-header ANCHORS
# (marker-aware, mirroring extract_conversions: sliced by GENERATED-AGGREGATES
# markers once they exist, else from the `/*` opening the file doc header down to
# EOF — each family owns its WHOLE dedicated *_aggfuncs.in.sql file, so every family
# sets `whole_file: true` like the whole-file representation families), so the
# deployed .in.sql files are untouched while the template is proven. The base
# `family: temporal` entry (040_temporal_aggfuncs.in.sql) governs the alpha
# base-type quintet (tbool/tint/tbigint/tfloat/ttext) by the same `fns`/`lit`
# transcription every other family here uses — its per-type groupings (extent's
# tstzspan-vs-tbox STYPE split, tAnd/tOr's tbool-only scope, tMin/tMax/tSum/tAvg's
# per-type kernel symbols) are irregular enough that a `gen`/`types:` chunk (the
# 022_temporal restriction/modification/transformation/tiling precedent) would not
# be a faithful mirror. 015_span_aggfuncs (span_families) and
# 042_temporal_waggfuncs (moving-window aggregates, no sibling family carries an
# equivalent surface) stay out of this axis.
def _aggregates_markers(family: str):
    begin = (f"-- GENERATED-AGGREGATES-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/aggregates.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/aggregate_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-AGGREGATES-END {family}\n"


def _agg_skeleton(sig: str, ret: str, sym: str, strict: bool, pre: str) -> str:
    """One aggregate-machinery CREATE FUNCTION from the shared skeleton (no trailing
    newline, so blocks can be joined with explicit newline control). `pre` is a
    leading comment line or ""; `strict` toggles the ` STRICT` keyword."""
    tmpl = read_template("aggregates.sql.tmpl")
    return (tmpl.replace("{PRE}", pre).replace("{SIG}", sig).replace("{RET}", ret)
                .replace("{SYM}", sym)
                .replace("{STRICT}", " STRICT" if strict else "").rstrip("\n"))


def render_aggregates(fam: dict) -> str:
    """Render one family's aggregate block from its `blocks` sequence. A block is a
    verbatim `lit` (the file doc header, section banners, CREATE AGGREGATE statements,
    comment lines and blank lines, kept exactly as the hand file) or a `fns` list (the
    machinery CREATE FUNCTIONs rendered from the shared skeleton, packed with no blank
    line and closed by one trailing newline). Blocks concatenate with no automatic
    separator — every separator is baked into the `lit` blocks — so the rendered text
    is byte-identical to the committed region (the conversion-surface model)."""
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        else:
            out += "\n".join(_agg_skeleton(f["sig"], f["ret"], f["sym"],
                                           f.get("strict", True), f.get("pre", ""))
                             for f in blk["fns"]) + "\n"
    return out


def extract_aggregates(filetext: str, fam: dict) -> str:
    """Return the committed hand aggregate block. Marker-aware: if the
    GENERATED-AGGREGATES region exists, slice between its markers; otherwise slice
    from the `/*` opening the file doc header (found via the family's `begin` anchor)
    down to EOF for a whole-file family, or to the `/*` opening the next section (the
    family's `end` anchor), mirroring extract_representations."""
    begin, end = _aggregates_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:len(filetext)]
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


def splice_aggregates(filetext: str, family: str, rendered: str) -> str:
    begin, end = _aggregates_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_aggregates(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-AGGREGATES markers around the family's committed hand
    block (sliced by the same anchor span extract uses), so a future non-reference
    emit is fully declarative with no hand-placed marker. Idempotent: once the markers
    exist the reference/splice path owns the region. Not run while the families are
    reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = filetext.rfind("/*", 0, i)
    begin_m, end_m = _aggregates_markers(fam["family"])
    if fam.get("whole_file"):
        return filetext[:start] + begin_m + rendered + end_m
    j = filetext.index(fam["end"])
    end = filetext.rfind("/*", 0, j)
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- SQL Multidimensional tiling sub-family (SQL, region-in-file or whole-file) ---
# The TSpatial<T> tiling surface: the in-file "Multidimensional tiling" section every
# spatial family carries (the time_<temp> composite type + the timeSplit SRF wired to
# the generic Temporal_time_split kernel) and, for the families with a dedicated
# *_tile.in.sql file, the whole spaceBoxes/timeBoxes/spaceTimeBoxes box surface and
# the spaceSplit/spaceTimeSplit SRFs with their composite types — wired to the
# Tgeo_*/Trgeometry_* tiling kernels, the size-collapsing overloads delegating via
# `LANGUAGE SQL` one-liners. Every CREATE FUNCTION is the SAME four-line skeleton
# (templates/tiling.sql.tmpl); only the signature {SIG} (which may span lines),
# return {RET}, body {AS} (a C symbol `'MODULE_PATHNAME', '<sym>'` for a `sym` entry
# or a `'SELECT ...'` delegation for a `sql` entry, which also selects {LANG} C/SQL)
# and an optional leading comment ({PRE}) differ — so ONE skeleton emits every
# function; tiling functions are uniformly `IMMUTABLE STRICT PARALLEL SAFE`. The
# CREATE TYPE composite-type statements, section banners and blank-line separators
# are reproduced BYTE-EXACT via `lit` blocks in the manifest, exactly as the
# conversion surface reproduces its CREATE CASTs; the skeleton-shaped functions go in
# `fns` blocks. Blocks concatenate with NO automatic separator, so the rendered text
# is byte-identical to the committed region — the conversion-surface model.
#
# `--validate` extracts the committed hand block by section-header ANCHORS
# (marker-aware, mirroring extract_conversions: sliced by GENERATED-TILING markers
# once they exist, else from the `/*` opening the "Multidimensional tiling" banner
# down to the `/*` of the Comparison section — or to EOF for a `whole_file` family
# owning its dedicated *_tile.in.sql file), so the deployed .in.sql files are
# untouched while the template is proven. 058_tpoint_tile, 119_tpose_tile and
# 445_tpcpoint_tile drift from the tgeo reference shape but are still ONE skeleton
# each, selected per family/fn rather than per-token: every family spells its
# LANGUAGE clause `IMMUTABLE STRICT PARALLEL SAFE`, the one order the deployed SQL
# uses, so ONE template serves them all; 119_tpose
# _tile and 445_tpcpoint_tile delegate through dollar-quoted `LANGUAGE SQL ... AS $$
# <body> $$;` cast chains instead of the `AS '<sym-or-select>'` one-liner — a `body`
# fn entry (the verbatim dollar-quoted SQL) selects templates/tiling_delegate.sql
# .tmpl instead. 025_temporal_tile groups the base-type quintet (tbool/tint/tbigint/
# tfloat/ttext) function-outer / type-inner, the 022_temporal restriction/modification
# precedent: a `gen` chunk (ONE function expanded over the family's `types:` pool that
# its `presence` class selects — `all` every type, `numeric` tint/tbigint/tfloat only)
# with {TEMP}/{BASE}/{BASEFULL}/{SPAN}/{VDEF} tokens in its sig/ret (`_tiling_sub`,
# mirroring `_restr_sub`); the non-multiplied span/tbox-generic bins()/getBin()/
# valueTiles()/timeTiles()/valueTimeTiles()/getValueTile()/getTBoxTimeTile()/
# getValueTimeTile() functions that precede/interleave the per-type groups appear
# exactly once each, so they stay verbatim `lit` text rather than going through a
# `gen`/`fns` skeleton. th3index/tquadbin carry the SAME time_<temp>/timeSplit
# material as the single/dual-type spatial families above (a `lit` composite type +
# one `fns` timeSplit + the spans()/splitNSpans()/splitEachNSpans() trio also present
# in the json/tjsonb family) but run it straight after the Modification block with NO
# "Multidimensional tiling" section header to anchor on — `begin_exact: true` anchors
# the family's `begin` string (the literal `CREATE TYPE time_th3index AS (` text) at
# its own index instead of backing up to a preceding `/*` comment open, mirroring the
# comparison/hash/setops/topops/posops axes' `begin_exact`/`end_exact` convention; the
# `end` anchor (the "Comparison functions and B-tree / hash indexing" banner) still
# resolves by the default backward `/*` search since that IS a real banner.
def _tiling_markers(family: str):
    begin = (f"-- GENERATED-TILING-BEGIN {family} — "
             "tools/codegen/inherited/generate.py from templates/tiling.sql.tmpl;\n"
             "-- DO NOT EDIT BY HAND; edit the template + manifest.d/tiling_families.yaml "
             "and re-run.\n")
    return begin, f"-- GENERATED-TILING-END {family}\n"


def _tiling_skeleton(f: dict, fam: dict = None) -> str:
    """One tiling CREATE FUNCTION from the shared skeleton (no trailing newline, so
    blocks can be joined with explicit newline control). A `body` entry is a
    dollar-quoted SQL delegation (`LANGUAGE SQL ... AS $$ <body> $$;`, the 119_tpose
    _tile/445_tpcpoint_tile shape, templates/tiling_delegate.sql.tmpl). Otherwise a
    `sym` entry is a C-backed function (`AS 'MODULE_PATHNAME', '<sym>'`, LANGUAGE C);
    a `sql` entry is a size-collapsing delegation (`AS '<select>'`, LANGUAGE SQL);
    `pre` is a leading comment line or ""; templates/tiling.sql.tmpl spells the
    LANGUAGE clause `IMMUTABLE STRICT PARALLEL SAFE` for every family, the one
    order the deployed SQL uses."""
    if "body" in f:
        tmpl = read_template("tiling_delegate.sql.tmpl")
        return (tmpl.replace("{SIG}", f["sig"]).replace("{RET}", f["ret"])
                    .replace("{BODY}", f["body"]).rstrip("\n"))
    tmpl = read_template("tiling.sql.tmpl")
    if "sym" in f:
        asx, lang = f"'MODULE_PATHNAME', '{f['sym']}'", "C"
    else:
        asx, lang = f"'{f['sql']}'", "SQL"
    return (tmpl.replace("{PRE}", f.get("pre", "")).replace("{SIG}", f["sig"])
                .replace("{RET}", f["ret"]).replace("{AS}", asx)
                .replace("{LANG}", lang).rstrip("\n"))


def _tiling_sub(text: str, t: dict) -> str:
    """Substitute one base type's tokens into a `gen` chunk's sig/ret, mirroring
    `_restr_sub`. {BASEFULL} before {BASE} so the longer token is never clipped by
    the shorter one's replacement."""
    return (text.replace("{BASEFULL}", t.get("basefull", ""))
                .replace("{BASE}", t.get("base", ""))
                .replace("{SPAN}", t.get("span", ""))
                .replace("{VDEF}", t.get("vdef", ""))
                .replace("{TEMP}", t["temp"]))


# The split functions of the manual's Splitting Operations, per box kind: the box
# its name carries, the array its functions return and the prefix of the C
# symbols they call, Temporal for the time spans, Tnumber for the value boxes,
# Tgeo for the spatiotemporal boxes and Tpointcloud for the point cloud boxes.
_SPLIT_KINDS = {"spans": ("Spans", "tstzspan[]", "Temporal"),
                "tboxes": ("Tboxes", "tbox[]", "Tnumber"),
                "stboxes": ("Stboxes", "stbox[]", "Tgeo"),
                "tpcboxes": ("Tpcboxes", "tpcbox[]", "Tpointcloud")}


def _tiling_splits(st: dict) -> str:
    """A `splits` stanza, expanded over its `temps` as the `gen` chunk of
    #render_tiling expands over a pool, each function from #_tiling_skeleton: per
    kind of its `kinds`, splitN<Box> and then splitEachN<Box>, each a group of one
    function per type, packed with no blank line, the groups one blank line apart,
    and then their merge twins mergeN<Box> and mergeEachN<Box> and the query
    merge mergeQuery<Box>, whose second argument is a box of the kind.
    `prefix` names, per kind, the C prefix of a type with kernels of its own
    (Trgeometry, Geo), and `comment` heads each group with its `-- <name>()` line."""
    groups = []
    for kind in st["kinds"]:
        box, ret, prefix = _SPLIT_KINDS[kind]
        prefix = (st.get("prefix") or {}).get(kind, prefix)
        boxtype = ret[:-len("[]")]
        for name, sym, arg in ((f"splitN{box}", f"split_n_{kind}", "integer"),
                               (f"splitEachN{box}", f"split_each_n_{kind}",
                                "integer"),
                               (f"mergeN{box}", f"merge_n_{kind}", "integer"),
                               (f"mergeEachN{box}", f"merge_each_n_{kind}",
                                "integer"),
                               (f"mergeQuery{box}", f"merge_query_{kind}",
                                boxtype)):
            pre = f"-- {name}()\n" if st.get("comment") else ""
            items = [_tiling_skeleton({"sig": f"{name}({t}, {arg})", "ret": ret,
                                       "sym": f"{prefix}_{sym}",
                                       "pre": pre if i == 0 else ""})
                     for i, t in enumerate(st["temps"])]
            groups.append("\n".join(items) + "\n")
    return "\n".join(groups)


def render_tiling(fam: dict) -> str:
    """Render one family's tiling block from its `blocks` sequence. A block is a
    verbatim `lit` (the section banners, CREATE TYPE statements and blank lines, kept
    exactly as the hand file), a `fns` list (the tiling CREATE FUNCTIONs rendered
    from the shared skeleton, packed with no blank line and closed by one trailing
    newline), a `splits` stanza (#_tiling_splits), or — for the base Temporal<T>
    multi-base-type mode (025_temporal_tile)
    — a `gen` chunk (ONE function expanded over the family's `types:` pool that its
    `presence` class selects, packed like a `fns` list, mirroring render_restrictions).
    Blocks concatenate with no automatic separator — every separator is baked into
    the `lit` blocks — so the rendered text is byte-identical to the committed region
    (the conversion-surface model)."""
    types = fam.get("types") or []
    pools = presence_pools(types)
    out = ""
    for blk in fam["blocks"]:
        if "lit" in blk:
            out += blk["lit"]
        elif "gen" in blk:
            g = blk["gen"]
            items = []
            for t in pools[g.get("presence", "all")]:
                f = dict(g)
                f["sig"] = _tiling_sub(g["sig"], t)
                f["ret"] = _tiling_sub(g.get("ret", "{TEMP}"), t)
                items.append(_tiling_skeleton(f, fam))
            out += "\n".join(items) + "\n"
        elif "splits" in blk:
            out += _tiling_splits(blk["splits"])
        else:
            out += "\n".join(_tiling_skeleton(f, fam) for f in blk["fns"]) + "\n"
    return out


def extract_tiling(filetext: str, fam: dict) -> str:
    """Return the committed hand tiling block. Marker-aware: if the GENERATED-TILING
    region exists, slice between its markers; otherwise slice from the `/*` opening
    the tiling banner (found via the family's `begin` anchor) down to EOF for a
    whole-file family, or to the `/*` opening the next section (the family's `end`
    anchor), mirroring extract_representations. `begin_exact` (th3index/tquadbin,
    whose timeSplit material has no "Multidimensional tiling" banner to back up to)
    anchors `begin` at its own index instead, mirroring the comparison/hash axes;
    `end_exact` (the split functions of a boxops file) ends the block at the first
    `end` past its start, mirroring #extract_distance."""
    begin, end = _tiling_markers(fam["family"])
    if begin in filetext:
        b = filetext.index(begin) + len(begin)
        e = filetext.index(end)
        return filetext[b:e]
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    if fam.get("whole_file"):
        return filetext[start:len(filetext)]
    if fam.get("end_exact"):
        return filetext[start:filetext.index(fam["end"], start)]
    j = filetext.index(fam["end"])
    return filetext[start:filetext.rfind("/*", 0, j)]


def splice_tiling(filetext: str, family: str, rendered: str) -> str:
    begin, end = _tiling_markers(family)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def bootstrap_tiling(filetext: str, fam: dict, rendered: str) -> str:
    """Insert the GENERATED-TILING markers around the family's committed hand block
    (sliced by the same anchor span extract uses), so a future non-reference emit is
    fully declarative with no hand-placed marker. Idempotent: once the markers exist
    the reference/splice path owns the region. Not run while the families are
    reference-only (validate-only)."""
    i = filetext.index(fam["begin"])
    start = i if fam.get("begin_exact") else filetext.rfind("/*", 0, i)
    begin_m, end_m = _tiling_markers(fam["family"])
    if fam.get("whole_file"):
        return filetext[:start] + begin_m + rendered + end_m
    if fam.get("end_exact"):
        end = filetext.index(fam["end"], start)
    else:
        j = filetext.index(fam["end"])
        end = filetext.rfind("/*", 0, j)
    return filetext[:start] + begin_m + rendered + end_m + filetext[end:]


# --- SQL comparison-operator behaviour (ONE mechanism for every family) -------
# The ever/always (`?=`/`%=`/`?<>`/`%<>`/...) and temporal-valued (`#=`/`#<>`/`#<`/
# ...) SQL comparison surface is a single, whole-file, DATA-driven engine used by
# every family that has it: the single-(base,temp)-pair families that reach it via
# `subtypes:` + `files: [compops, ...]` (cbuffer, jsonb, quadbin, h3index, npoint,
# pose, trgeometry, pcpoint, pcpatch — `render()` builds their one-pair spec from
# the subtype's own base/temp/basesym fields, see `_compops_spec_from_subtype`) and
# the multi-pair families that declare an explicit `compops_families:` entry
# (temporal: 5 base types sharing one generic base/temporal C symbol per op;
# tgeo/tpoint: 2 base types — geometry/geography — sharing one generic geo/tgeo C
# symbol per op). Every compops file is fully generated (the subtypes whole-file
# model, GENERATED banner included); there is no hand-written region left to
# splice.
#
# A "pair" is one (base, temp) SQL-type combination the family compares. Every
# pair always gets the eq/ne predicates; a pair whose `orderable: true` additionally
# gets lt/le/gt/ge (temporal's int/bigint/float/text — not boolean). The family-level
# `basesym`/`tempsym` are the tokens the C symbol names use in place of the SQL
# type names (default: the pair's own base/temp names, i.e. one C function per SQL
# type — cbuffer's `Ever_eq_cbuffer_tcbuffer`); a family whose C implementation
# dispatches on the runtime Oid instead overrides them to one token shared by every
# pair (temporal: "base"/"temporal" -> `Ever_eq_base_temporal`; tgeo/tpoint:
# "geo"/"tgeo" -> `Ever_eq_geo_tgeo` for BOTH the geometry and the geography pair).
# One further irregularity this does NOT paper over: the temporal-VALUED
# (`#=`-family) temp-temp direction resolves through a single, fully-generic MEOS
# entry point regardless of family (`Teq_temporal_temporal`, never
# `Teq_tgeo_tgeo`), so that one symbol is fixed text, not `{tempsym}_{tempsym}` —
# encoded once in `_compops_t_group`, not per family.
#
# Statement-group order (proven by round-tripping every already-governed family —
# the template's own emission order and the tgeo/tpoint committed files already
# agree byte-for-byte on it, so it is both the majority AND the mechanism's native
# shape; 030_temporal_compops was the one outlier, internally inconsistent between
# its own regions, normalized here to match): DIRECTION outer (base-temp,
# temp-base, temp-temp), PREDICATE next (eq, ne, then lt, le, gt, ge for the
# orderable pairs), QUANTIFIER innermost for the ever/always region (Ever func(s),
# Ever op(s), Always func(s), Always op(s)); the temporal-valued region follows
# every ever/always direction, grouped PREDICATE outer then PAIR (each pair's
# base-temp/temp-base/temp-temp triad together).
#
_COMPOPS_TOP = "/" + "*" * 77
_COMPOPS_BOT = " " + "*" * 77 + "/"
_COMPOPS_SOLO = "/" + "*" * 77 + "/"


def _compops_h2(text: str) -> str:
    """A `/***** {text} *****/` section banner — the shared MobilityDB SQL file
    style (license header, boxops, tiling, ... all use the same 79-column rule)."""
    return f"{_COMPOPS_TOP}\n * {text}\n{_COMPOPS_BOT}\n\n"


# key (the C symbol token), the operation the SQL name spells out after its e/a/t
# quantifier (eEqual, aLessThan, tGreaterEqual), orderable-only, ever/always operator +
# negator, temporal operator + commutator. Fixed across every family (a property of the
# predicate itself, not a per-family choice) — the (LessThan, GreaterThan) and
# (LessEqual, GreaterEqual) pairs share the same shape, just swapped.
_COMPOPS_PREDICATES = [
    {"key": "eq", "cap": "Equal", "ordered": False,
     "ever_op": "?=", "always_op": "%=", "ever_neg": "%<>", "always_neg": "?<>",
     "t_op": "#=", "t_comm": "#="},
    {"key": "ne", "cap": "NotEqual", "ordered": False,
     "ever_op": "?<>", "always_op": "%<>", "ever_neg": "%=", "always_neg": "?=",
     "t_op": "#<>", "t_comm": "#<>"},
    {"key": "lt", "cap": "LessThan", "ordered": True,
     "ever_op": "?<", "always_op": "%<", "ever_neg": "%>=", "always_neg": "?>=",
     "t_op": "#<", "t_comm": "#>"},
    {"key": "le", "cap": "LessEqual", "ordered": True,
     "ever_op": "?<=", "always_op": "%<=", "ever_neg": "%>", "always_neg": "?>",
     "t_op": "#<=", "t_comm": "#>="},
    {"key": "gt", "cap": "GreaterThan", "ordered": True,
     "ever_op": "?>", "always_op": "%>", "ever_neg": "%<=", "always_neg": "?<=",
     "t_op": "#>", "t_comm": "#<"},
    {"key": "ge", "cap": "GreaterEqual", "ordered": True,
     "ever_op": "?>=", "always_op": "%>=", "ever_neg": "%<", "always_neg": "?<",
     "t_op": "#>=", "t_comm": "#<="},
    # The ever/always overlaps compares a temporal value with the BOX of its
    # type (_compops_box) rather than with its base type: `temp ?&& box` holds
    # when the value lies in the box at some instant, `temp1 ?&& temp2` when the
    # boxes of the two values overlap at an instant they share. No operator
    # negates it, and it has no temporal-valued form. A family states it with
    # `overlaps: true` once MEOS answers it for the family's types.
    {"key": "overlaps", "cap": "Overlaps", "ordered": False, "box": True,
     "ever_op": "?&&", "always_op": "%&&", "ever_neg": None, "always_neg": None,
     "t_op": None, "t_comm": None},
]


def _compops_box(temp: str) -> str | None:
    """The bounding box type of the temporal type `temp`, read where
    #render_tempopclass reads it: the box whose index operator classes take
    `temp` as a partner on the topological axis (manifest.d/boxtypes.yaml), the
    box the overlaps operator `&&` of `temp` reads, or the spatiotemporal box
    for a subtype whose `boxmembers` carry the topological axis, as
    #render_family_tempopclass reads them; None when no box lists it."""
    mf = load_manifest()
    for bt in mf.get("boxtypes", []):
        for p in (bt.get("opclasses") or {}).get("partners") or []:
            if p["type"] == temp and "topo" in p.get("axes", []):
                return bt["box"]
    for sub in mf.get("subtypes", []):
        if sub["temp"] == temp and "topo" in (sub.get("boxmembers") or []):
            return "stbox"
    return None

def _box_spanset(box: str) -> str | None:
    """The span set type the box type `box` states with `spanset:` in
    manifest.d/boxtypes.yaml (`tstzspanset` for `tstzspan`), the operand its
    operators also take; None for a box that is no span."""
    for bt in load_manifest().get("boxtypes", []):
        if bt["box"] == box:
            return bt.get("spanset")
    return None

def _ever_overlaps_box(temp: str) -> str | None:
    """The box with which the temporal type `temp` declares the ever and always
    overlaps `?&&` and `%&&`, as #_compops_ea_group declares them for a
    `compops_families` entry or a subtype stating `overlaps`, or None when its
    family declares none. The index operator classes take these operators
    against this box alone: a value lying in the box at some instant has a
    bounding box overlapping it, which is the test the classes prune with,
    whereas two values meeting within the band of a constructed point, as two
    temporal network points do, need not have overlapping boxes."""
    mf = load_manifest()
    declared = any(fam.get("overlaps") and
                   any(p["temp"] == temp for p in fam.get("pairs") or [])
                   for fam in mf.get("compops_families", []))
    declared = declared or any(sub["temp"] == temp and sub.get("overlaps")
                               for sub in mf.get("subtypes", []))
    return _compops_box(temp) if declared else None


def _compops_box_tside(tempsym: str, box: str) -> str:
    """The temporal side of the C symbol of an overlaps with the box `box`, the
    narrower of the family's `tempsym` and the `tside` the box states in
    manifest.d/boxtypes.yaml: `temporal`, the root of the temporal types, gives
    way to the box's side (`tnumber` for `tbox`), and a family narrower than
    the box's side keeps its own (`tgeo` for `stbox`, whose side is
    `tspatial`). Two temporal values keep the family's `tempsym`."""
    if tempsym != "temporal":
        return tempsym
    for bt in load_manifest().get("boxtypes", []):
        if bt["box"] == box:
            return bt.get("tside", tempsym)
    return tempsym

_COMPOPS_T_HEADING = {
    "eq": "Temporal equal", "ne": "Temporal not equal",
    "lt": "Temporal less than", "le": "Temporal less than or equal",
    "gt": "Temporal greater than", "ge": "Temporal greater than or equal",
}

_COMPOPS_DIRECTIONS = ["base_temp", "temp_base", "temp_temp"]


def _compops_lr(direction: str, pair: dict, basesym: str, tempsym: str):
    """The (LEFTARG, RIGHTARG) SQL types and the (left, right) C-symbol tokens for
    one pair in one direction."""
    if direction == "base_temp":
        return pair["base"], pair["temp"], basesym, tempsym
    if direction == "temp_base":
        return pair["temp"], pair["base"], tempsym, basesym
    return pair["temp"], pair["temp"], tempsym, tempsym


def _compops_func(sig: str, ret: str, sym: str, support: str | None) -> str:
    tmpl = read_template("compops_func.sql.tmpl")
    sup = f"  SUPPORT {support}\n" if support else ""
    return (tmpl.replace("{SIG}", sig).replace("{RET}", ret).replace("{SYM}", sym)
                .replace("{SUPPORT}", sup).rstrip("\n"))


def _compops_op_ea(op: str, l: str, r: str, proc: str, neg: str | None,
                    rest: str, join: str, comm: str | None = None) -> str:
    """An ever/always operator, written as #_compops_op_t writes a temporal
    one; an operator no other operator negates states no NEGATOR, and one
    whose arguments do not commute states no COMMUTATOR."""
    tmpl = read_template("compops_op_evalways.sql.tmpl")
    if neg is None:
        tmpl = tmpl.replace("  NEGATOR = {NEG},\n", "")
    if comm is None:
        tmpl = tmpl.replace("  COMMUTATOR = {COMM},\n", "")
    return (tmpl.replace("{OP}", op).replace("{L}", l).replace("{R}", r)
                .replace("{PROC}", proc).replace("{NEG}", neg or "")
                .replace("{COMM}", comm or "")
                .replace("{REST}", rest).replace("{JOIN}", join).rstrip("\n"))


def _compops_ea_commutator(pred: dict, op: str) -> str:
    """The commutator of an ever or always operator, as #_compops_op_t's callers give a
    temporal comparison its own: the operator itself for the overlaps and the (not)
    equal (`?=`, `%<>`), its converse for an order comparison (`?<` and `?>`, `%<=` and
    `%>=`)."""
    if pred.get("box") or pred["key"] in ("eq", "ne"):
        return op
    return op.translate(str.maketrans("<>", "><"))


def _compops_op_t(op: str, proc: str, l: str, r: str, comm: str) -> str:
    tmpl = read_template("compops_op_temporal.sql.tmpl")
    return (tmpl.replace("{OP}", op).replace("{PROC}", proc).replace("{L}", l)
                .replace("{R}", r).replace("{COMM}", comm).rstrip("\n"))


def _compops_ea_group(pred: dict, direction: str, pairs: list, basesym: str,
                       tempsym: str) -> str:
    """One direction's Ever+Always func/op block for one predicate; empty if no
    pair in this family carries the predicate (an orderable-only predicate on a
    family with no orderable pair)."""
    applic = [p for p in pairs if not pred["ordered"] or in_class(p["temp"], "orderable")]
    if pred.get("box"):
        # The overlaps compares the temporal value with its box: the box takes
        # the place of the base type, in the SQL and in the C symbol alike, and
        # the temporal side of a symbol with a box is #_compops_box_tside
        applic = [{**p, "base": p["box"], "basesym": p["box"],
                   "tempsym": _compops_box_tside(tempsym, p["box"])}
                  for p in applic if p.get("box")]
        # A pair stating `overlaps: box` has the forms with a box alone, MEOS
        # answering no overlaps of two of its values
        if direction == "temp_temp":
            applic = [p for p in applic if p.get("overlaps") != "box"]
        # A box that is a span has the forms with its span set too, in the two
        # directions with a box (Ever_overlaps_tstzspanset_temporal)
        else:
            applic = applic + [{**p, "base": ss, "basesym": ss}
                               for p in applic if (ss := _box_spanset(p["box"]))]
    # The equal compares a temporal value with a set of its base values as the
    # overlaps compares it with its box: the set takes the place of the base type,
    # in the SQL and in the C symbol alike (Ever_eq_h3indexset_th3index), true
    # when the value ever (always) takes a value of the set; it states no not
    # equal, so no NEGATOR, and no index support of its own
    elif pred["key"] == "eq" and direction != "temp_temp":
        applic = applic + [{**p, "base": p["set"], "basesym": p["set"], "setform": True}
                           for p in pairs if p.get("set")]
    if not applic:
        return ""
    out = ""
    for qual, prefix, op_key, neg_key in (
            ("Ever", "e", "ever_op", "ever_neg"),
            ("Always", "a", "always_op", "always_neg")):
        funcs, ops = [], []
        for p in applic:
            l, r, lsym, rsym = _compops_lr(direction, p, p.get("basesym", basesym),
                tempsym if direction == "temp_temp" else p.get("tempsym", tempsym))
            sym = f"{qual}_{pred['key']}_{lsym}_{rsym}"
            support = (p.get("eqsupport") if pred["key"] == "eq" and not p.get("setform")
                       else None)
            funcs.append(_compops_func(f"{prefix}{pred['cap']}({l}, {r})",
                                        "boolean", sym, support))
            # Every ever or always comparison has a commutator, the operator
            # answering it with its arguments swapped: the overlaps and the
            # (not) equal ask the same of their two arguments in either order,
            # so each is its own, and an order comparison commutes with its
            # converse (x ?< t is t ?> x); the commutator lets an index on the
            # temporal value answer the other operand written first
            ops.append(_compops_op_ea(pred[op_key], l, r, f"{prefix}{pred['cap']}",
                                       None if p.get("setform") else pred[neg_key],
                                       p["rest"], p["join"],
                                       _compops_ea_commutator(pred, pred[op_key])))
        out += "\n".join(funcs) + "\n\n" + "\n".join(ops) + "\n\n"
    return out


def _compops_t_group(pred: dict, pairs: list, basesym: str, tempsym: str) -> str:
    """The temporal-valued (`#=`-family) region for one predicate: one
    base-temp/temp-base/temp-temp triad per applicable pair, pairs separated by a
    plain section rule; empty for a predicate with no temporal-valued form."""
    if pred["t_op"] is None:
        return ""
    applic = [p for p in pairs if not pred["ordered"] or in_class(p["temp"], "orderable")]
    if not applic:
        return ""
    groups = []
    for p in applic:
        funcs, ops = [], []
        for direction in _COMPOPS_DIRECTIONS:
            l, r, lsym, rsym = _compops_lr(direction, p, basesym, tempsym)
            if direction == "temp_temp":
                lsym = rsym = "temporal"
            sym = f"T{pred['key']}_{lsym}_{rsym}"
            funcs.append(_compops_func(f"t{pred['cap']}({l}, {r})", "tbool", sym, None))
            ops.append(_compops_op_t(pred["t_op"], f"t{pred['cap']}", l, r,
                                      pred["t_comm"]))
        groups.append("\n".join(funcs) + "\n\n" + "\n".join(ops) + "\n\n")
    return (_COMPOPS_SOLO + "\n\n").join(groups)


def render_compops_body(spec: dict) -> str:
    """One family's whole compops file body (license header through EOF; the
    caller prepends the GENERATED banner). `spec`: `brief` (the @file @brief noun
    phrase), optional `note` (an extra @note paragraph — temporal only), family
    `basesym`/`tempsym` (the C-symbol tokens; default to the first pair's own
    base/temp SQL name), optional `support` ({sig, ret, sym} for a self-declared
    index-support function — temporal/tgeo; a family whose support function is
    declared by a sibling file, e.g. tpoint/cbuffer, omits it and just references
    the name via each pair's `eqsupport`), and `pairs` (each {base, temp, rest,
    join}, optional `orderable`, `eqsupport`) — by the time this function sees
    them, every pair already carries `base` (either hand-paired 1:1 with `temp`
    in a `subtypes:` entry via `_compops_spec_from_subtype`, or derived from
    `temp` by `render_compops` for a `compops_families` entry; see
    `catalog_temptype_basetype`)."""
    pairs = spec["pairs"]
    basesym = spec.get("basesym") or pairs[0]["base"]
    tempsym = spec.get("tempsym") or pairs[0]["temp"]
    note = ""
    if spec.get("note"):
        note = "\n * @note " + spec["note"].replace("\n", "\n * ")
    header = read_template("compops.sql.tmpl")
    out = header.replace("{BRIEF}", spec["brief"]).replace("{NOTE}", note)
    if spec.get("support"):
        s = spec["support"]
        out += _compops_h2("Index Support Function")
        out += _compops_func(s["sig"], s["ret"], s["sym"], None) + "\n\n"
    out += _compops_h2("Ever/Always Comparison Functions")
    for i, direction in enumerate(_COMPOPS_DIRECTIONS):
        for pred in _COMPOPS_PREDICATES:
            out += _compops_ea_group(pred, direction, pairs, basesym, tempsym)
        if i < len(_COMPOPS_DIRECTIONS) - 1:
            out += _COMPOPS_SOLO + "\n\n"
    for pred in _COMPOPS_PREDICATES:
        t = _compops_t_group(pred, pairs, basesym, tempsym)
        if not t:
            continue
        out += _compops_h2(_COMPOPS_T_HEADING[pred["key"]]) + t
    out = re.sub(r"\n{3,}", "\n\n", out)
    return out.rstrip("\n") + "\n" + _COMPOPS_SOLO + "\n"


def _base_set(base: str) -> str:
    """The set type of a base type, as the `setfamilies:` table of
    manifest.d/setfamilies.yaml pairs them (`h3index` -> `h3indexset`): what the
    equal of a set form compares with, as #_compops_box gives the box the
    overlaps compares with."""
    for row in load_manifest().get("setfamilies", []):
        if row.get("base") == base:
            return row["set"]
    raise SystemExit(f"setfamilies: no set of the base type {base!r}")


def _compops_spec_from_subtype(sub: dict) -> dict:
    """The one-pair spec for a `subtypes:` family reaching compops via its generic
    `files:` list. The selectivity pair and the Eq support function follow the
    family's bounding-box class (INHERITANCE_MAP.md section 10), so a spatial
    subtype gets `tspatial_sel`/`tspatial_joinsel` + `tspatial_supportfn` while an
    alpha one gets `temporal_sel`/`temporal_joinsel` and no support function —
    there is no `temporal_supportfn` to name, and the alpha reference (ttext in
    `030_temporal_compops.in.sql`) declares none. No ordered comparisons."""
    family = subtype_selectivity(sub)
    pair = {"base": sub["base"], "temp": sub["temp"],
            "rest": f"{family}_sel", "join": f"{family}_joinsel"}
    if family != "temporal":
        pair["eqsupport"] = f"{family}_supportfn"
    # The ever and always overlaps, stated by the subtype as `overlaps: true`
    # for the three forms or `overlaps: box` for the two forms with a box
    if sub.get("overlaps"):
        pair["box"] = _compops_box(sub["temp"])
        pair["overlaps"] = sub["overlaps"]
    # The ever and always equal to a value of a set of the base values, stated
    # by the subtype as `eqset: true`; the set is the base's in the setfamilies
    # table
    if sub.get("eqset"):
        pair["set"] = _base_set(sub["base"])
    return {
        "brief": sub["brief"],
        "basesym": sub.get("basesym", sub["base"]),
        "tempsym": sub["temp"],
        "pairs": [pair],
    }


def render_compops(fam: dict) -> str:
    """One `compops_families:` entry's whole file (GENERATED banner + body).

    A `compops_families:` `pairs:` entry names only its `temp` type; `base` is
    derived here from `catalog_temptype_basetype()` (never hand-paired) so a
    pair can never name a base other than the temporal type's own — a pair
    naming `temp: tfloat` and `base: integer` would render `tGreaterThan(tfloat,
    integer)` while the C entry point still derives float8 from the temp type
    alone. A pair that still carries a `base:` key (a stale manifest, or an
    attempt to reintroduce a hand-paired base) is rejected rather than
    silently overridden."""
    bases = catalog_temptype_basetype()
    pairs = []
    for p in fam["pairs"]:
        if "base" in p:
            raise SystemExit(
                f"compops_families {fam['family']!r}: pair temp={p['temp']!r} "
                "declares a base: key; base is derived from the catalog's own "
                "temptype_basetype() association (catalog_temptype_basetype), "
                "never paired by hand. Remove the base: key.")
        if p["temp"] not in bases:
            raise SystemExit(
                f"compops_families {fam['family']!r}: temp={p['temp']!r} has "
                "no temptype_basetype entry in meos_catalog.c's "
                "MEOS_RELTYPE_CATALOG.")
        pair = {**p, "base": bases[p["temp"]]}
        if fam.get("overlaps"):
            pair["box"] = _compops_box(p["temp"])
        pairs.append(pair)
    spec = {**fam, "pairs": pairs}
    return generated(render_compops_body(spec), "compops.sql.tmpl")


def target_path(behaviour: str, sub: dict, positions: dict) -> pathlib.Path:
    # The within-50-bin offset defaults to the shared `positions` map (the tight
    # cbuffer-anchored layout); a family on the tgeo-aligned layout overrides a
    # behaviour's offset via a per-subtype `positions` map (rgeo: indexes at +23).
    pos = {**positions, **sub.get("positions", {})}
    num = sub["bin"] + pos[behaviour]
    # The SQL family directory defaults to the base type name (quadbin, cbuffer),
    # but a family whose directory differs from its base type (h3: dir `h3`, base
    # `h3index`) overrides it with an explicit `fam`.
    fam = sub.get("fam", sub["base"])
    # The filename type token defaults to the temp type, but a family whose files
    # abbreviate it (rgeo: type `trgeometry`, files `..._trgeo_...`) overrides it
    # with an explicit `stem`.
    stem = sub.get("stem", sub["temp"])
    return ROOT / "mobilitydb" / "sql" / fam / f"{num}_{stem}_{behaviour}.in.sql"


def strip_banner(text: str) -> str:
    """Drop the generated-file note that follows the licence banner of a
    generated file"""
    # Lets the generated text be compared to a hand-written committed reference
    # (which has none).
    return re.sub(r"\n/\* GENERATED by [^\n]*\n \* [^\n]*re-run\. \*/\n", "", text,
                  count=1)


COVERAGE_EXCEPTIONS = HERE / "coverage_exceptions.txt"

# BINDING-HEADER-PARSE-OK: this is MobilityDB's own in-repo SQL generator reading
# the catalog it ships with, not a binding consuming meos-idl.json. The catalog is
# the single source of truth for class membership, so the generator reads the
# predicate bodies rather than carrying its own copy of the hierarchy.
CLASS_PREDICATE_SOURCES = (
    "meos/src/temporal/meos_catalog.c",
    "meos/src/temporal/tcellindex.c",
)
CATALOG_NAMES = "meos/src/temporal/meos_catalog.c"


def catalog_type_names() -> dict:
    """`T_<X>` -> the canonical lowercase type name from the catalog name array."""
    src = (ROOT / CATALOG_NAMES).read_text()
    return dict(re.findall(r'\[(T_[A-Z0-9_]+)\]\s*=\s*\{\s*"([^"]+)"', src))


# meos_catalog.c's `MEOS_TYPE_NAMES` spells the five scalar catalog base types
# whose SQL keyword differs from the internal/pg_type name (bool/int4/int8/
# float8, matching pg_type.typname) with that internal spelling; the generated
# SQL spells them with the SQL-standard keyword instead (boolean/integer/
# bigint/float) — a fixed fact about PostgreSQL's own type-name aliasing, not a
# per-family choice, so it is applied uniformly wherever a catalog base name
# feeds a compops pair.
_CATALOG_BASE_SQL_ALIAS = {
    "bool": "boolean", "int4": "integer", "int8": "bigint", "float8": "float",
}


def catalog_temptype_basetype() -> dict:
    """temp SQL type name -> base SQL type name, read from meos_catalog.c's
    `MEOS_RELTYPE_CATALOG[...].temptype_basetype` field — the exact table the
    MEOS entry point for the compops functions reads at runtime
    (temptype_basetype(), read by tcomp_temporal_base() in
    meos/src/temporal/temporal_compops.c). This is the SoT `render_compops`
    uses to derive a `compops_families:` pair's `base` from its `temp`, so a
    pair can never name a base other than the temporal type's own."""
    names = catalog_type_names()
    src = (ROOT / CATALOG_NAMES).read_text()
    out = {}
    # The field is read wherever it sits in the row: a designated initialiser
    # names its fields, so their order carries no meaning and a row gaining
    # another field must not silently empty this map.
    for temp_enum, base_enum in re.findall(
            r"\[(T_[A-Z0-9_]+)\]\s*=\s*\{[^}]*?\.temptype_basetype\s*=\s*(T_[A-Z0-9_]+)",
            src):
        base = names[base_enum]
        out[names[temp_enum]] = _CATALOG_BASE_SQL_ALIAS.get(base, base)
    return out


def parse_class_members(predicate: str, names: dict) -> list:
    """The temporal types a catalog class predicate accepts, canonically named.

    Every predicate is a flat `type == T_X || type == T_Y` disjunction, so the
    membership is read directly off the body. Preprocessor lines are ignored: a
    family gated behind `#if QUADBIN` is still a member of the class. Names are
    resolved through the catalog name array, never by lowercasing the enum.
    """
    for rel in CLASS_PREDICATE_SOURCES:
        src = (ROOT / rel).read_text()
        m = re.search(r"\n" + predicate + r"\(MeosType type[^)]*\)\s*\{(.*?)\n\}",
                      src, re.S)
        if not m:
            continue
        body = "\n".join(l for l in m.group(1).splitlines()
                         if not l.lstrip().startswith("#"))
        out = []
        for enum in re.findall(r"(T_[A-Z0-9_]+)", body):
            if enum not in names:
                raise SystemExit(f"{predicate}(): {enum} is absent from the "
                                 f"catalog name array")
            out.append(names[enum])
        return out
    raise SystemExit(f"class predicate {predicate}() not found in "
                     f"{', '.join(CLASS_PREDICATE_SOURCES)}")


def check_classes(mf: dict) -> int:
    """The manifest's class membership agrees with the catalog predicates.

    Membership is derived from the predicate bodies; the manifest records the
    expected result so that adding a type to a class in MEOS fails here until
    the generated surface follows.
    """
    classes = mf.get("classes") or {}
    if not classes:
        print("no classes: block in the manifest")
        return 1
    names = catalog_type_names()
    ok = True
    for name in sorted(classes):
        spec = classes[name]
        live = parse_class_members(spec["predicate"], names)
        want = spec.get("members") or []
        if live == want:
            print(f"[OK  ] {name:12} {spec['predicate']:22} {len(live):2} members")
            continue
        ok = False
        print(f"[DRIFT] {name:12} {spec['predicate']}")
        print(f"        catalog : {' '.join(live)}")
        print(f"        manifest: {' '.join(want)}")
    if not ok:
        print("class membership FAILED - update the manifest and the surface it drives")
        return 1
    print(f"class membership OK - {len(classes)} classes match the catalog")
    return 0


# tdoubleN are internal working types with no SQL surface, so they are not part
# of any behaviour's expected membership.
INTERNAL_TEMP_TYPES = ("tdouble2", "tdouble3", "tdouble4")

# Which renderer produces each axis's SQL. Coverage is measured from that output
# rather than from manifest keys: the manifest names the type an entry stands for
# in at least five different ways (types[].temp, insts.*.t, temps, blocks[].funcs,
# blocks[].opcls), so a key-based reading silently undercounts any axis whose
# vocabulary it does not know. The rendered SQL names the types whatever the
# entry looks like.
AXIS_RENDERERS = {
    "accessor_families": lambda f: render_accessors(f),
    "io_families": lambda f: render_io_type(f),
    "representation_families": lambda f: render_representations(f),
    "constructor_families": lambda f: render_constructors(f),
    "transformation_families": lambda f: render_transformations(f),
    "comparison_families": lambda f: render_comparisons(f),
    "hash_families": lambda f: render_hash(f),
    "setop_families": lambda f: render_setops(f),
    "topop_families": lambda f: render_topops(f),
    "posop_families": lambda f: render_posops(f),
    "distance_families": lambda f: render_distance(f),
    "conversion_families": lambda f: render_conversions(f),
    "restriction_families": lambda f: render_restrictions(f),
    "modification_families": lambda f: render_modifications(f),
    "mathfunc_families": lambda f: render_mathfuncs(f),
    "tiling_families": lambda f: render_tiling(f),
    "compops_families": lambda f: render_compops(f),
    "aggregate_families": lambda f: render_aggregates(f),
    "tempspatialrel_families": lambda f: render_tempspatialrels(f),
    "span_families": lambda f: render_spanfile(f),
    "spatialrel_families":
        lambda f: (render_native_spatialrels(f) if f.get("impl") == "native"
                   else render_dwithin(f) if f.get("dwithin")
                   else render_spatialrels(f)),
}


# A declaration's subject is the type the operation is *about*, not every
# temporal type its text happens to mention. The RETURNS clause is dropped
# before matching: a type merely produced by a function is not a type it
# covers, or `applyPose(geometry, tpose) RETURNS tgeompoint` would report
# tgeompoint as having a representation surface. Symmetrically, an ARGUMENT
# that happens to be a temporal type is not automatically the subject either:
# a constructor `tcbuffer(tgeompoint, tfloat)` is about tcbuffer, not about
# tgeompoint or tfloat — those are just the raw position/radius inputs the
# constructor happens to take (rgeo's `trgeometry(geometry, tpose)` is the
# same shape). The rule that resolves both: when the declared name IS itself
# one of the candidate types, the name alone is the subject and the arguments
# are incidental (constructors, `CREATE TYPE {TEMP} (`); otherwise the name is
# a generic verb (`atValue`, `asText`, `{TEMP}_in`) and the subject is
# whichever candidate type the argument list names. conversion_families is the
# one axis where neither half of that split is incidental: a conversion or
# CAST genuinely relates two temporal types (`tint(tfloat)` is coverage for
# both tint's and tfloat's conversion surface, and pose's `tgeompoint(tpose)`
# is tpose's only conversion declaration since there is no reverse
# `tpose(tgeompoint)`), so it keeps scanning the whole declaration instead of
# picking one side.
DECLARATION = re.compile(
    r"CREATE (?:OR REPLACE )?(?:FUNCTION|TYPE|CAST|OPERATOR)[^\n;]*", re.I)
RETURNS_CLAUSE = re.compile(r"\bRETURNS\s+\w+", re.I)
DECL_NAME = re.compile(
    r"^CREATE (?:OR REPLACE )?(?:FUNCTION|TYPE|CAST|OPERATOR)\s*([A-Za-z_]\w*)?", re.I)
WHOLE_DECL_AXES = {"conversion_families"}


def _decl_subject(subject: str, candidates: list) -> set:
    """The candidate type(s) one declaration (RETURNS already stripped) is a
    coverage subject for: the name if the name IS a candidate type, else
    whichever candidate type(s) the argument list names."""
    m = DECL_NAME.match(subject)
    name = m.group(1)
    if name in candidates:
        return {name}
    args = subject[m.end():]
    return {temp for temp in candidates if re.search(rf"\b{temp}\b", args)}


def rendered_temp_types(axis: str, entries: list, candidates: list) -> set:
    """The temporal types an axis's rendered SQL declares a surface for."""
    render = AXIS_RENDERERS.get(axis)
    if render is None:
        return set()
    whole = axis in WHOLE_DECL_AXES
    out = set()
    for entry in entries:
        if not isinstance(entry, dict):
            continue
        try:
            text = render(entry)
        except Exception:
            continue
        for decl in DECLARATION.finditer(text):
            subject = RETURNS_CLAUSE.sub("", decl.group(0))
            if whole:
                out.update(t for t in candidates if re.search(rf"\b{t}\b", subject))
            else:
                out.update(_decl_subject(subject, candidates))
    return out


# The subtypes: mechanism (the module-level render(), used by --check/--validate
# to emit per-subtype files) produces five of these axes' SQL straight from
# templates/<behaviour>.sql.tmpl instead of a *_families entry, keyed by the
# behaviour name in a subtypes: entry's `files` list (gist/spgist/indexes have no
# *_families axis of their own to feed, so they stay unmeasured here). A type on
# the subtypes track counts as covered on the axis its behaviour corresponds to,
# the same way a *_families entry does.
# The value-domain classes, in the order the manual's §9 presents them. An axis
# whose SQL names one of their members is scored against them rather than
# against the temporal members.
VALUE_DOMAIN_CLASSES = ("set", "span", "spanset")

SUBTYPE_AXIS_BEHAVIOUR = {
    "compops_families": "compops",
    "topop_families": "topops",
    "posop_families": "posops",
    "spatialrel_families": "spatialrels",
}


def rendered_subtype_types(axis: str, subtypes: list, candidates: list) -> set:
    """The temporal types the subtypes: mechanism's rendered SQL declares a
    surface for, on the behaviour (if any) that feeds this axis."""
    behaviour = SUBTYPE_AXIS_BEHAVIOUR.get(axis)
    if behaviour is None:
        return set()
    out = set()
    for sub in subtypes:
        if behaviour not in (sub.get("files") or []):
            continue
        for decl in DECLARATION.finditer(render(behaviour, sub)):
            subject = RETURNS_CLAUSE.sub("", decl.group(0))
            out.update(_decl_subject(subject, candidates))
    return out


# The axis a `tempsql` stanza of a box type serves, with the operations it renders
# and whether it renders their position form.
TEMPBOX_AXIS_OPS = {
    "topop_families": ("boxtopops", False),
    "posop_families": ("boxposops", True),
}


def rendered_tempbox_types(axis: str, mf: dict, candidates: list) -> set:
    """The temporal types the `tempsql` stanzas of the box types declare a surface
    for on this axis, measured on their rendered SQL as #rendered_subtype_types
    measures that of the subtypes: mechanism."""
    if axis not in TEMPBOX_AXIS_OPS:
        return set()
    key, pos = TEMPBOX_AXIS_OPS[axis]
    out = set()
    for bt in mf.get("boxtypes") or []:
        for stanza in tempsql_stanzas(bt):
            sql = render_tempbox_sql(bt, stanza, mf.get(key, []), pos=pos)
            for decl in DECLARATION.finditer(sql):
                subject = RETURNS_CLAUSE.sub("", decl.group(0))
                out.update(_decl_subject(subject, candidates))
    return out


def report_gaps(mf: dict) -> int:
    """Per behaviour, which members of its class its rendered SQL does not name.

    Reports rather than gates: class completeness is the target being worked
    towards, so this prints the remaining members as an ordered backlog.
    """
    classes = mf.get("classes") or {}
    if not classes:
        print("no classes: block in the manifest")
        return 1
    every = [m for m in classes["temporal"]["members"]
             if m not in INTERNAL_TEMP_TYPES]
    # An axis serving the value domain declares no temporal type at all, so a
    # temporal-only candidate list finds nothing there and the axis reads as
    # unmeasured however much SQL it emits -- the set, span and span set
    # operations are three such axes. Their candidates are the members of the
    # value-domain classes, which set_type / span_type / spanset_type derive
    # exactly as temporal_type derives the temporal ones. The retry runs ONLY
    # where the temporal pass comes back empty, so every axis that measures
    # today keeps the owner class and the count it reports today.
    value_domain = [m for name in VALUE_DOMAIN_CLASSES
                    for m in ((classes.get(name) or {}).get("members") or [])]
    ranked = sorted(classes.items(), key=lambda kv: len(kv[1].get("members") or []))
    subtypes = mf.get("subtypes") or []
    for axis in sorted(AXIS_RENDERERS):
        entries = mf.get(axis) or []
        if not entries and axis not in SUBTYPE_AXIS_BEHAVIOUR:
            continue
        scored_on = "temporal"
        have = (rendered_temp_types(axis, entries, every)
                | rendered_subtype_types(axis, subtypes, every)
                | rendered_tempbox_types(axis, mf, every))
        if not have and value_domain:
            scored_on = "value domain"
            have = (rendered_temp_types(axis, entries, value_domain)
                    | rendered_subtype_types(axis, subtypes, value_domain))
        if not have:
            print(f"[   ?] {axis:30} unmeasured - rendering named no type")
            continue
        owner, members = ((scored_on, value_domain) if scored_on == "value domain"
                          else ("temporal", classes["temporal"]["members"]))
        if scored_on == "value domain":
            # The coarse set class is the wrong denominator here: a distance is
            # defined for a set whose base type carries a metric, so scoring it
            # against every set reports textset and jsonbset as a backlog they
            # can never join. The members that CAN carry the behaviour are those
            # of the narrowest class each covered type belongs to -- which for
            # an axis covering a whole class returns that class unchanged.
            picked = []
            for t in sorted(have):
                for name, spec in ranked:
                    if t in (spec.get("members") or []):
                        if name not in picked:
                            picked.append(name)
                        break
            members = list(dict.fromkeys(
                m for name in picked for m in classes[name]["members"]))
            owner = picked[0] if len(picked) == 1 else "value domain"
        else:
            for name, spec in ranked:
                if have <= set(spec.get("members") or []):
                    owner, members = name, spec["members"]
                    break
        want = [m for m in members if m not in INTERNAL_TEMP_TYPES]
        missing = [m for m in want if m not in have]
        print(f"[{len(want) - len(missing):2}/{len(want):2}] {axis:30} {owner:12} "
              f"missing: {' '.join(missing) if missing else '-'}")
    return 0


def manifest_files(mf: dict) -> set:
    """Every mobilitydb/sql path the manifest governs, repo-relative.

    A *_families entry names its path outright. A subtypes: entry does not: emit
    mode DERIVES the path from the entry's bin and the behaviour's offset, so the
    same derivation runs here, through `target_path` — the function the emit loop
    itself calls — rather than a second copy free to drift from it. Omitting them
    understates coverage and disarms the ratchet's `[DONE]` arm for every file the
    subtypes track writes: such a file IS governed, so listing it as an exception
    has to fail, and it cannot fail while `covered` does not know the path.

    A `reference: true` subtype is excluded, matching emit mode, which skips it:
    that file stays hand-owned and `--validate` is what checks its regions.

    A box type's `boxbox` stanza names the SQL file of its box-by-box region in
    `sqlfile`, which emit mode writes.
    Its `opclasses` stanza names the file of each of its index operator classes,
    and the `files` of each of its partners name the GiST and SP-GiST files emit
    mode splices that partner's operator classes into.
    """
    out = set()
    for value in mf.values():
        if not isinstance(value, list):
            continue
        for entry in value:
            if isinstance(entry, dict) and entry.get("file"):
                out.add(entry["file"])
            if isinstance(entry, dict) and (entry.get("boxbox") or {}).get("sqlfile"):
                out.add(entry["boxbox"]["sqlfile"])
            if isinstance(entry, dict):
                out.update(cls["file"] for cls in
                           (entry.get("opclasses") or {}).get("classes") or [])
                for part in (entry.get("opclasses") or {}).get("partners") or []:
                    out.update(path for path in (part.get("files") or {}).values()
                               if path)
            for stanza in tempsql_stanzas(entry) if isinstance(entry, dict) else []:
                out.update(stanza[key] for key in ("file", "posfile") if stanza.get(key))
    positions = mf.get("positions") or {}
    for sub in mf.get("subtypes") or []:
        if sub.get("reference"):
            continue
        for behaviour in sub.get("files") or []:
            out.add(str(target_path(behaviour, sub, positions).relative_to(ROOT)))
    return out


def read_exceptions() -> list:
    """The still-ungoverned files, one path per line; '#' starts a comment."""
    if not COVERAGE_EXCEPTIONS.exists():
        return []
    lines = COVERAGE_EXCEPTIONS.read_text().splitlines()
    return [l.strip() for l in lines if l.strip() and not l.lstrip().startswith("#")]


def check_coverage(mf: dict) -> int:
    """Every .in.sql is governed by the manifest or listed as an exception.

    The exception list is a ratchet: it may only shrink. A file that is neither
    governed nor listed is a new hand-written surface and fails; a listed file
    that has since become governed must be removed from the list.
    """
    covered = manifest_files(mf)
    listed = set(read_exceptions())
    sqldir = ROOT / "mobilitydb" / "sql"
    found = sorted(str(p.relative_to(ROOT)) for p in sqldir.rglob("*.in.sql"))

    ungoverned = [f for f in found if f not in covered and f not in listed]
    stale = sorted(f for f in listed if f in covered)
    missing = sorted(f for f in listed if f not in found)

    for f in ungoverned:
        print(f"[NEW ] ungoverned and unlisted: {f}")
    for f in stale:
        print(f"[DONE] now governed, remove from coverage_exceptions.txt: {f}")
    for f in missing:
        print(f"[GONE] listed but absent from the tree, remove it: {f}")

    governed = len(covered & set(found))
    print(f"coverage: {governed}/{len(found)} governed, "
          f"{len(listed) - len(stale) - len(missing)} still excepted")
    if ungoverned or stale or missing:
        print("coverage ratchet FAILED - see the entries above")
        return 1
    print("coverage ratchet OK")
    return 0


# --- C index-tree constructors (box-type axis) ----------------------------
# The constructors of the in-memory index trees of MEOS, one per tree and box
# type, are generated into the region between these markers in the tree's
# `file` (manifest.d/indextrees.yaml): the R-tree constructors
# rtree_create_<box>(void) and the space-partitioning tree constructors
# sptree_create_<box>(SPTreeKind), each calling its tree's engine with the
# MeosType of the box. A box built under a flag is guarded by it.
def _indextrees_markers(tree: str, tmpl: str):
    """BEGIN/END markers of a tree's constructors, naming their template"""
    begin = (f"/* GENERATED-INDEXTREES-BEGIN {tree} — tools/codegen/inherited/"
             f"generate.py from templates/{tmpl}; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/indextrees.yaml and re-run. */\n")
    return begin, f"/* GENERATED-INDEXTREES-END {tree} */\n"


def _indextree_details(text: str) -> str:
    """The @details lines of a constructor, wrapped at 80 columns, an @ref
    staying on the line of the name it refers to"""
    lines = textwrap.wrap(text.replace("@ref ", "@ref\0"), width=80,
                          initial_indent=" * @details ", subsequent_indent=" * ",
                          break_long_words=False, break_on_hyphens=False)
    return "\n".join(lines).replace("@ref\0", "@ref ")


def render_indextree(tree: dict, boxes: list) -> str:
    """The constructors of a tree, one per box, separated by a blank line"""
    tmpl = read_template(tree["template"]).rstrip("\n")
    out = []
    for box in boxes:
        note = (box.get("notes") or {}).get(tree["tree"])
        details = f"{note} {tree['details']}" if note else tree["details"]
        text = (tmpl.replace("{INGROUP}", box.get("ingroup", "meos_misc"))
                    .replace("{NOUN}", box["noun"])
                    .replace("{DETAILS}", _indextree_details(details))
                    .replace("{BOX}", box["box"])
                    .replace("{MEOSTYPE}", box["meostype"]))
        if box.get("guard"):
            text = f"#if {box['guard']}\n{text}\n#endif /* {box['guard']} */"
        out.append(text)
    return "\n\n".join(out) + "\n"


def splice_indextree(filetext: str, tree: dict, rendered: str) -> str:
    """Replace the text strictly between the tree's markers with `rendered`"""
    begin, end = _indextrees_markers(tree["tree"], tree["template"])
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# The typed entry points of a tree -- insert, load, search and the opening of a
# nearest-neighbour scan, one set per C type of box -- are generated into a
# region of their own in the tree's `file`, as #render_indextree writes its
# constructors. A span carries its span type, which an entry point tests with
# #ensure_span_isof_type; a box of another C type is of one type, which it tests
# with #ensure_same_index_bboxtype.
def _indextyped_markers(tree: str, tmpl: str):
    """BEGIN/END markers of a tree's typed entry points, as
    #_indextrees_markers names those of its constructors"""
    begin = (f"/* GENERATED-INDEXTYPED-BEGIN {tree} — tools/codegen/inherited/"
             f"generate.py from templates/{tmpl}; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/indextrees.yaml and re-run. */\n")
    return begin, f"/* GENERATED-INDEXTYPED-END {tree} */\n"


def render_indextree_typed(tree: dict, ctypes: list) -> str:
    """The typed entry points of a tree, one set per C type of box"""
    tmpl = read_template(tree["typed_template"]).rstrip("\n")
    name = tree["tree"]
    out = []
    for ct in ctypes:
        boxtype = ct["boxtype"]
        if boxtype.startswith("T_"):
            check = f"ensure_same_index_bboxtype({name}->bboxtype, {boxtype})"
            check_box, check_query, load_check = check, check, check
        else:
            check_box = f"ensure_span_isof_type(bbox, {name}->bboxtype)"
            check_query = f"ensure_span_isof_type(query, {name}->bboxtype)"
            load_check = (f"ensure_index_spans_type({name}->bboxtype, "
                          "boxes, count)")
        text = (tmpl.replace("{INGROUP}", ct["ingroup"])
                    .replace("{A_NOUN}", ct["a_noun"])
                    .replace("{NOUNS}", ct["nouns"])
                    .replace("{A_TREE}", tree["a_noun"])
                    .replace("{THE_TREE}", tree["noun"][0].upper()
                             + tree["noun"][1:])
                    .replace("{CHECK_BOX}", check_box)
                    .replace("{CHECK_QUERY}", check_query)
                    .replace("{LOAD_CHECK}", load_check)
                    .replace("{TREETYPE}", tree["treetype"])
                    .replace("{CURSOR}", tree["cursor"])
                    .replace("{CTYPE}", ct["ctype"])
                    .replace("{CBOX}", ct["cbox"])
                    .replace("{TREE}", name))
        if ct.get("guard"):
            text = f"#if {ct['guard']}\n{text}\n#endif /* {ct['guard']} */"
        out.append(text)
    return "\n\n".join(out) + "\n"


def splice_indextree_typed(filetext: str, tree: dict, rendered: str) -> str:
    """Replace the text strictly between the tree's typed markers with
    `rendered`, as #splice_indextree does for its constructors"""
    begin, end = _indextyped_markers(tree["tree"], tree["typed_template"])
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# --- C GiST support functions (box-type axis) -------------------------------
# The GiST support functions of a box type, one set per entry of `boxes` in
# manifest.d/boxgist.yaml, are generated into the region between the box's
# markers in its `file`, as #render_indextree writes the index-tree
# constructors; the function turning a query argument into a box, the compress
# methods and the sort hash stay beside the region, written by hand, since they
# read the temporal types of the family.
def _boxgist_markers(box: str):
    """BEGIN/END markers of a box type's GiST support functions, as
    #_indextrees_markers names those of a tree"""
    begin = (f"/* GENERATED-BOXGIST-BEGIN {box} — tools/codegen/inherited/"
             "generate.py from templates/boxgist.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxgist.yaml and re-run. */\n")
    return begin, f"/* GENERATED-BOXGIST-END {box} */\n"


_BOXGIST_BOUND = """
  /* Boxes with no nearest approach, which the operator answers with NULL,
   * order after every distance */
  if (distance < 0.0)
    distance = DBL_MAX;
  /* An inner entry, and a leaf entry the executor rechecks, carry a bounding
   * box rather than the value, so what they report is lowered to stay under
   * the distance the ordering operator computes. The exact leaf of a column of
   * boxes reports the operator's own answer and keeps it */
  if (! GIST_LEAF(entry) || *recheck)
    distance = {SHARED}_index_distance_bound(distance, {SHAREDCAST}key,
      {SHAREDCAST}&query);

"""


# A box type stating the lower bound its index reports (#stbox_index_distance)
# reports it for an entry carrying a box and the operator's answer otherwise
_BOXGIST_INDEXDISTANCE = """  /* An inner entry, and a leaf entry the executor rechecks, carry a bounding
   * box rather than the value, so what they report is a lower bound of the
   * distance the ordering operator computes (#{INDEXFN}). The exact
   * leaf of a column of boxes reports the operator's own answer */
  double distance = (! GIST_LEAF(entry) || *recheck) ?
    {INDEXDISTANCE} : {DISTANCE};
  /* Boxes with no nearest approach, which the operator answers with NULL,
   * order after every distance */
  if (distance < 0.0)
    distance = DBL_MAX;

"""


def render_boxgist(box: dict, samekinds: dict) -> str:
    """The GiST support functions of a box type, rendered from its template as
    #render_indextree renders a tree's constructors"""
    fields = "".join(f"b1->{f} == b2->{f} && " for f in box.get("samefields") or [])
    same = textwrap.indent(samekinds[box["same"]].replace("{FIELDS}", fields),
                           "    ")
    bound = _BOXGIST_BOUND if box["bound"] else "\n"
    text = read_template("boxgist.c.tmpl")
    if box.get("indexdistance"):
        text = text.replace("  double distance = {DISTANCE};\n{BOUND}",
                            _BOXGIST_INDEXDISTANCE
                            .replace("{INDEXFN}", box["indexdistance"].split("(")[0])
                            .replace("{INDEXDISTANCE}", box["indexdistance"]))
    text = text.replace("{BOUND}", bound)
    for key, val in (("{SAME}", same), ("{CONSISTENT}", box["consistent"]),
                     ("{TEMPDISTANCE}", box["tempdistance"]),
                     ("{GETBOX}", box["getbox"]), ("{DATUMGET}", box["datumget"]),
                     ("{GETARG}", box["getarg"]), ("{RETURN}", box["ret"]),
                     ("{DISTANCE}", box["distance"]),
                     ("{SHAREDCAST}", box["sharedcast"]),
                     ("{SHARED}", box["shared"]), ("{PREFIX}", box["prefix"]),
                     ("{CTYPE}", box["ctype"]), ("{MEOSTYPE}", box["meostype"]),
                     ("{TEMPNOUN}", box["tempnoun"]), ("{NOUN}", box["noun"]),
                     ("{BOX}", box["box"])):
        text = text.replace(key, val)
    return text


def splice_boxgist(filetext: str, box: str, rendered: str) -> str:
    """Replace the text strictly between the box's markers with `rendered`, as
    #splice_indextree does for a tree"""
    begin, end = _boxgist_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# --- C SP-GiST support functions (box-type axis) ----------------------------
# The SP-GiST support functions of a box type, one set per entry of `boxes` in
# manifest.d/boxspgist.yaml, are generated into the region between the box's
# markers in its `file`, as #render_boxgist writes the GiST ones; the median
# centroid of its quad-tree pick-split and its compress functions stay beside
# the region, written by hand, since they read the fields of the box and the
# temporal types of the family.
def _boxspgist_markers(box: str):
    """BEGIN/END markers of a box type's SP-GiST support functions, as
    #_boxgist_markers names its GiST ones"""
    begin = (f"/* GENERATED-BOXSPGIST-BEGIN {box} — tools/codegen/inherited/"
             "generate.py from templates/boxspgist.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxspgist.yaml and re-run. */\n")
    return begin, f"/* GENERATED-BOXSPGIST-END {box} */\n"


_BOXSPGIST_RECHECK = {
    "all": "  /* Every strategy is rechecked */\n  out->recheck = true;\n",
    "strategy": ("  /* Initialize the value to do not recheck, will be updated below */\n"
                 "  out->recheck = false;\n"),
}


def _boxspgist_poscases(posaxes: list, posops: list, dims: str) -> str:
    """The position strategies of the inner consistent function, those of
    manifest.d/boxposops.yaml on the axes of the box. An axis states its
    operations in the order low, overlow, high, overhigh, and a node can hold a
    box answering one only where it is not wholly on the other side of the
    query: low is refuted by overhigh, overlow by high, high by overlow and
    overhigh by low"""
    def strat(op):
        return "Over" + op[4:].capitalize() if op.startswith("Over") else op

    def kernel(op):
        s = strat(op)
        return s[0].lower() + s[1:] + dims

    out = []
    for axis in ("x", "y", "z", "t"):
        if axis not in posaxes:
            continue
        low, overlow, high, overhigh = [o["op"] for o in posops if o["axis"] == axis]
        for op, refuter in ((low, "Over" + high.lower()), (overlow, high),
                            (high, "Over" + low.lower()), (overhigh, low)):
            out.append(f"        case RT{strat(op)}StrategyNumber:\n"
                       f"          flag = ! {kernel(refuter)}(&next_nodebox, &queries[i]);\n"
                       "          break;\n")
    return "".join(out)


def _boxspgist_nodetest(test: str, box: dict) -> str:
    """The overlap or containment test of a node, on the bound its level splits
    on for a k-d tree when the box has such kernels"""
    whole = f"{test}{box['dims']}(&next_nodebox, &queries[i])"
    if not box["kdnode"]:
        return whole
    return (f"(idxtype == SPGIST_QUADTREE) ?\n            {whole} :\n"
            f"            {test}KD(&next_nodebox, &queries[i], in->level)")


def render_boxspgist(box: dict, posaxes: list, posops: list) -> str:
    """The SP-GiST support functions of a box type, rendered from its template
    as #render_boxgist renders the GiST ones"""
    if box.get("indexdistance"):
        distance = ("      /* A leaf key is a bounding box the executor rechecks, so what it\n"
                    "       * reports is a lower bound of the operator's own distance */\n"
                    f"      distances[i] = {box['indexdistance']};")
    elif box["bound"]:
        distance = ("      /* A leaf key is a bounding box the executor rechecks, so what it\n"
                    "       * reports is lowered to stay under the operator's own distance */\n"
                    f"      distances[i] = {box['box']}_index_distance_bound(\n"
                    f"        {box['distance']}, &box, key);")
    else:
        distance = f"      distances[i] = {box['distance']};"
    text = read_template("boxspgist.c.tmpl")
    for key, val in (("{RECHECKINIT}", _BOXSPGIST_RECHECK[box["leafrecheck"]]),
                     ("{LEAFEXTRA}", box.get("leafextra") or ""),
                     ("{LEAFDISTANCE}", distance),
                     ("{POSCASES}", _boxspgist_poscases(posaxes, posops,
                                                        box["dims"])),
                     ("{OVERLAP}", _boxspgist_nodetest("overlap", box)),
                     ("{CONTAIN}", _boxspgist_nodetest("contain", box)),
                     ("{GETBOX}", box["getbox"]), ("{DATUMGET}", box["datumget"]),
                     ("{PGETDATUM}", box["pgetdatum"]), ("{SORTED}", box["sorted"]),
                     ("{NODE}", box["node"]), ("{DIMS}", box["dims"]),
                     ("{PREFIX}", box["prefix"]), ("{CTYPE}", box["ctype"]),
                     ("{MEOSTYPE}", box["meostype"]), ("{NOUN}", box["noun"]),
                     ("{BOX}", box["box"])):
        text = text.replace(key, val)
    return text


def _boxmest_markers(row: str):
    """BEGIN/END markers of the multi-entry extract methods of a box splitter
    row, as #_boxspgist_markers marks the SP-GiST support of a box"""
    begin = (f"/* GENERATED-BOXMEST-BEGIN {row} — tools/codegen/inherited/"
             "generate.py from templates/boxmest.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxsplit.yaml and re-run. */\n")
    return begin, f"/* GENERATED-BOXMEST-END {row} */\n"


def render_boxmest(row: dict) -> str:
    """The multi-entry extract methods of a box splitter row, one per split it
    states in `mestsplits`, from templates/boxmest.c.tmpl, whose method of a
    split `<split>` is the chunk defining `{CSTEM}_mest_<split>split`; each
    calls the internal twin of the row's splitter or merge"""
    text = read_template("boxmest.c.tmpl")
    chunks = {}
    for chunk in text.split("\nPG_FUNCTION_INFO_V1(")[1:]:
        name = re.match(r"\{CSTEM\}_mest_(\w+)split\)", chunk).group(1)
        chunks[name] = "\nPG_FUNCTION_INFO_V1(" + chunk.rstrip("\n") + "\n"
    out = "".join(chunks[s] for s in row["mestsplits"])
    # A box carrying flags (a tbox, an stbox, a tpcbox) gains the key of the box
    # of the whole value, marked as a structure of its own (#mest_keys_whole),
    # which the box operators read; a span carries no flags and keys the pieces
    # alone
    keys = ("mest_keys(boxes, sizeof(Span), *nkeys)" if row["CTYPE"] == "Span"
            else "mest_keys_whole(temp, boxes, sizeof({CTYPE}), nkeys)")
    out = out.replace("{KEYS}", keys)
    for key in ("CSTEM", "PFX", "BOXES", "CTYPE", "NOUN", "NOUNBOXES"):
        out = out.replace("{" + key + "}", row[key])
    return out + "\n"


def splice_boxmest(filetext: str, row: str, rendered: str) -> str:
    """Replace the text strictly between the row's markers with `rendered`, as
    #splice_boxspgist does for the SP-GiST support"""
    begin, end = _boxmest_markers(row)
    if begin not in filetext:
        # A row without a region yet gains one at the end of the file
        return filetext.rstrip("\n") + "\n\n" + begin + rendered + end
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def splice_boxspgist(filetext: str, box: str, rendered: str) -> str:
    """Replace the text strictly between the box's markers with `rendered`, as
    #splice_boxgist does for the GiST ones"""
    begin, end = _boxspgist_markers(box)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


# --- C box splitters (box-type axis) -----------------------------------------
# The functions returning the boxes of the instants or segments of a temporal
# value and splitting them into N boxes or N elements per box, one set per
# entry of `rows` in manifest.d/boxsplit.yaml, are generated into the region
# between the row's markers in its `file`, as #render_boxgist writes the GiST
# support functions. A row names the box type, the prefixes of its instant,
# sequence and sequence set functions, and a C expression for each primitive
# the template calls, so the reading of a box that differs from one type to
# another is data of the row: #render_boxsplit replaces each call
# {NAME}(a, b, ...) of the template by the row's expression for NAME, {0},
# {1}, ... being the arguments, the first of them the value the box is read
# from, which a temporal rigid geometry reads its reference geometry from.
def _boxsplit_markers(row: str):
    """BEGIN/END markers of a row's box splitters, as #_boxgist_markers names
    the GiST support functions of a box type"""
    begin = (f"/* GENERATED-BOXSPLIT-BEGIN {row} — tools/codegen/inherited/"
             "generate.py from templates/boxsplit.c.tmpl; DO NOT EDIT BY HAND;\n"
             " * edit the template + manifest.d/boxsplit.yaml and re-run. */\n")
    return begin, f"/* GENERATED-BOXSPLIT-END {row} */\n"


def _boxsplit_call_args(text: str, start: int):
    """The arguments of the call whose '(' is at `start`, split at the commas
    outside any parenthesis, and the index just past its ')'"""
    depth, args, cur, i = 0, [], "", start + 1
    while True:
        c = text[i]
        if c == "(":
            depth += 1
        elif c == ")":
            if depth == 0:
                args.append(cur.strip())
                return args, i + 1
            depth -= 1
        elif c == "," and depth == 0:
            args.append(cur.strip())
            cur = ""
            i += 1
            continue
        cur += c
        i += 1


def _wrap_code(text: str, width: int = 80) -> str:
    """Refill at ', ' every code statement or signature of a rendered region
    that a long row name pushes past `width`, its continuation lines indented
    two columns past its first line as the templates lay them out; a statement
    within `width` keeps the template's layout, and comment lines go to
    #_wrap_doc"""
    lines, out, i = text.split("\n"), [], 0
    while i < len(lines):
        unit = [lines[i]]
        while unit[-1].endswith(",") and i + 1 < len(lines) and \
                not unit[-1].lstrip().startswith(("*", "/*")):
            i += 1
            unit.append(lines[i])
        i += 1
        if all(len(line) <= width for line in unit) or \
                unit[0].lstrip().startswith(("*", "/*")):
            out += unit
            continue
        indent = unit[0][:len(unit[0]) - len(unit[0].lstrip())]
        cont = indent + "  "
        words = " ".join(line.strip() for line in unit).split(", ")
        line = indent + words[0]
        for n, word in enumerate(words[1:], 2):
            # A word other than the last carries the ',' that follows it
            comma = 0 if n == len(words) else 1
            if len(line) + 2 + len(word) + comma <= width:
                line += ", " + word
            else:
                out.append(line + ",")
                line = cont + word
        out.append(line)
    return _wrap_doc("\n".join(out), width)


def render_boxsplit(row: dict) -> str:
    """The box splitters of a row, rendered from their template as
    #render_boxgist renders the GiST support functions of a box type: the
    primitive calls first, then the plain tokens"""
    text = read_template("boxsplit.c.tmpl")
    for name, expr in row["calls"].items():
        token = "{" + name + "}("
        while token in text:
            i = text.index(token)
            args, end = _boxsplit_call_args(text, i + len(token) - 1)
            text = text[:i] + expr.format(*args) + text[end:]
    for key, val in row.items():
        if key not in ("row", "file", "calls", "mestfile", "mestsplits"):
            text = text.replace("{" + key + "}", val)
    return _wrap_code(text)


def splice_boxsplit(filetext: str, row: str, rendered: str) -> str:
    """Replace the text strictly between the row's markers with `rendered`, as
    #splice_boxgist does for a box type"""
    begin, end = _boxsplit_markers(row)
    b = filetext.index(begin) + len(begin)
    e = filetext.index(end)
    return filetext[:b] + rendered + filetext[e:]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--check", action="store_true", help="dry-run: list target paths")
    ap.add_argument("--validate", action="store_true",
                    help="regenerate reference subtypes and diff vs committed")
    ap.add_argument("--coverage", action="store_true",
                    help="every .in.sql is manifest-governed or listed in "
                         "coverage_exceptions.txt (the list may only shrink)")
    ap.add_argument("--classes", action="store_true",
                    help="the manifest classes: block matches the catalog "
                         "class predicates")
    ap.add_argument("--gaps", action="store_true",
                    help="per behaviour, which members of its class are not "
                         "covered yet")
    ap.add_argument("--only", help="restrict to one temp type (e.g. tquadbin)")
    args = ap.parse_args()

    if args.coverage:
        return check_coverage(load_manifest())

    if args.classes:
        return check_classes(load_manifest())

    if args.gaps:
        return report_gaps(load_manifest())

    mf = load_manifest()
    positions = mf["positions"]
    subs = mf["subtypes"]
    if args.only:
        subs = [s for s in subs if s["temp"] == args.only]

    if args.validate:
        ok = True
        for sub in mf["subtypes"]:
            if not sub.get("reference"):
                continue
            for beh in sub["files"]:
                p = target_path(beh, sub, positions)
                gen = strip_banner(render(beh, sub))
                cur = p.read_text() if p.exists() else ""
                same = gen == cur
                ok = ok and same
                print(f"[{'OK ' if same else 'DIFF'}] self-regen {sub['temp']} "
                      f"{beh} -> {p.relative_to(ROOT)}")
                if not same:
                    g, c = gen.splitlines(), cur.splitlines()
                    for n, (a, b) in enumerate(zip(g, c), 1):
                        if a != b:
                            print(f"     first diff line {n}:\n       gen: {a!r}\n"
                                  f"       cur: {b!r}")
                            break
                    if len(g) != len(c):
                        print(f"     line count gen={len(g)} cur={len(c)}")
        # The multi-entry test of the temporal point clouds
        p = ROOT / MEST_TPC_TEST
        same = p.exists() and p.read_text() == render_tpcmesttest()
        ok = ok and same
        print(f"[{'OK ' if same else 'DIFF'}] self-regen mest tpc -> {MEST_TPC_TEST}")
        # The control of the multi-entry tests
        p = ROOT / MEST_CONTROL_TEST
        same = p.exists() and p.read_text() == render_mestcontroltest()
        ok = ok and same
        print(f"[{'OK ' if same else 'DIFF'}] self-regen mest control -> "
              f"{MEST_CONTROL_TEST}")
        # The multi-entry tests of the sets and span sets
        for typ, base, f in valuemest_test_files():
            p = ROOT / f
            same = p.exists() and p.read_text() == render_valuemesttest(typ, base)
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen mest valuetest {typ} "
                  f"-> {f}")
        # The index tests, each the test #render_indextest writes for its type
        bytemp = {sub["temp"]: sub for sub in mf["subtypes"]}
        for test, which, f in [(t, i, f) for t in mf.get("indextests", [])
                               for i, f in enumerate(indextest_files(t))]:
            p = ROOT / f
            gen = render_indextest(test, bytemp.get(test["temp"]) or {"temp": test["temp"], "base": test["base"]}, which)
            mgen = render_mestindextest(test, bytemp.get(test["temp"]) or
                                        {"temp": test["temp"], "base": test["base"]},
                                        which)
            if mgen:
                mp = ROOT / mest_indextest_file(f)
                msame = mp.exists() and mp.read_text() == mgen
                ok = ok and msame
                print(f"[{'OK ' if msame else 'DIFF'}] self-regen mest indextest "
                      f"{test['temp']} -> {mp.relative_to(ROOT)}")
            cur = p.read_text() if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen indextest {test['temp']} "
                  f"-> {p.relative_to(ROOT)}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for bt in mf.get("boxtypes", []):
            if not (bt.get("posaxes") and bt.get("posreference")):
                continue
            p = ROOT / posfile(bt)
            gen = render_posops_c(bt, mf.get("boxposops", []))
            cur = extract_posops_c(p.read_text(), bt["box"]) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen posops {bt['box']} "
                  f"-> {pathlib.Path(posfile(bt))}")
            if not same:
                for n, (a, b) in enumerate(zip(gen.splitlines(), cur.splitlines()), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
        for bt in mf.get("boxtypes", []):
            if not bt.get("reference"):
                continue
            p = ROOT / bt["file"]
            gen = render_boxops(bt)
            cur = extract_boxops(p.read_text(), bt["box"]) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen boxops {bt['box']} "
                  f"-> {pathlib.Path(bt['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for bt in nadregions(mf):
            p = ROOT / bt["nadfile"]
            tmpl = _nadtmpl(bt)
            gen = render_nadpairs_c(bt) if bt.get("nadpairs") else render_nadops_c(bt)
            cur = extract_nadops_c(p.read_text(), bt["region"], tmpl) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen nadops {bt['region']} "
                  f"-> {pathlib.Path(bt['nadfile'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("spatialrel_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_dwithin(fam) if fam.get("dwithin") else render_spatialrels(fam)
            cur = extract_spatialrels(p.read_text(), fam["family"]) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen spatialrels {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("accessor_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_accessors(fam)
            cur = extract_accessors(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen accessors {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("io_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_io_type(fam)
            cur = extract_io_type(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen io {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("representation_families", []):
            missing = repr_missing_e_twins(fam)
            if missing:
                ok = False
                print(f"[DIFF] representations {fam['family']}: a TSpatial<T> family "
                      f"carries the E twin of every plain form; it lacks "
                      f"{', '.join(missing)}")
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_representations(fam)
            cur = extract_representations(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen representations {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("constructor_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_constructors(fam)
            cur = extract_constructors(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen constructors {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("transformation_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_transformations(fam)
            cur = extract_transformations(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen transformations {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("comparison_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_comparisons(fam)
            cur = extract_comparisons(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen comparisons {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("hash_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_hash(fam)
            cur = extract_hash(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen hash {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("setop_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_setops(fam)
            cur = extract_setops(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen setops {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("topop_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_topops(fam)
            cur = extract_topops(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen topops {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("posop_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_posops(fam)
            cur = extract_posops(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen posops {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("distance_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_distance(fam)
            cur = extract_distance(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen distance {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("conversion_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_conversions(fam)
            cur = extract_conversions(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen conversions {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("restriction_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_restrictions(fam)
            cur = extract_restrictions(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen restrictions {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("modification_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_modifications(fam)
            cur = extract_modifications(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen modifications {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("mathfunc_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_mathfuncs(fam)
            cur = extract_mathfuncs(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen mathfuncs {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("tiling_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_tiling(fam)
            cur = extract_tiling(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen tiling {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        # compops_families entries are whole-file generated (never reference-only,
        # see render_compops above) — their --validate coverage is the plain
        # git-clean check after a default run, same as every other non-reference
        # whole-file axis (subtypes' non-reference members, tquadbin/th3index/...).
        for fam in mf.get("aggregate_families", []):
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_aggregates(fam)
            cur = extract_aggregates(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen aggregates {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("spatialrel_families", []):
            if fam.get("impl") != "native":
                continue
            p = ROOT / fam["file"]
            gen = render_native_spatialrels(fam)
            cur = p.read_text() if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen spatialrels "
                  f"{fam['family']} -> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("tempspatialrel_families", []):
            p = ROOT / fam["file"]
            gen = render_tempspatialrels(fam)
            cur = p.read_text() if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen tempspatialrels "
                  f"{fam['family']} -> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        for fam in mf.get("span_families", []):
            missing = set_missing_e_twins(fam)
            if missing:
                ok = False
                print(f"[DIFF] spanfile {fam['family']}: a spatial set family carries the "
                      f"E twin of every plain form; it lacks {', '.join(missing)}")
            if not fam.get("reference"):
                continue
            p = ROOT / fam["file"]
            gen = render_spanfile(fam)
            cur = extract_spanfile(p.read_text(), fam) if p.exists() else ""
            same = gen == cur
            ok = ok and same
            print(f"[{'OK ' if same else 'DIFF'}] self-regen spanfile {fam['family']} "
                  f"-> {pathlib.Path(fam['file'])}")
            if not same:
                g, c = gen.splitlines(), cur.splitlines()
                for n, (a, b) in enumerate(zip(g, c), 1):
                    if a != b:
                        print(f"     first diff line {n}:\n       gen: {a!r}\n"
                              f"       cur: {b!r}")
                        break
                if len(g) != len(c):
                    print(f"     line count gen={len(g)} cur={len(c)}")
        return 0 if ok else 1

    for sub in subs:
        if sub.get("reference"):
            continue
        for beh in sub["files"]:
            p = target_path(beh, sub, positions)
            if args.check:
                print(f"would write {p.relative_to(ROOT)}")
                continue
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(render(beh, sub))
            print(f"wrote {p.relative_to(ROOT)}")

    # The index test of each type the axis lists (#render_indextest)
    bytemp = {sub["temp"]: sub for sub in subs}
    for test in mf.get("indextests", []):
        for which, f in enumerate(indextest_files(test)):
            p = ROOT / f
            if args.check:
                print(f"would write {p.relative_to(ROOT)}")
                continue
            p.write_text(render_indextest(test, bytemp.get(test["temp"]) or {"temp": test["temp"], "base": test["base"]}, which))
            print(f"wrote {p.relative_to(ROOT)}")
            # Its multi-entry twin, where the type has a multi-entry class
            # (#render_mestindextest)
            text = render_mestindextest(test, bytemp.get(test["temp"]) or
                                        {"temp": test["temp"], "base": test["base"]},
                                        which)
            if text:
                mp = ROOT / mest_indextest_file(f)
                mp.write_text(text)
                print(f"wrote {mp.relative_to(ROOT)}")
    # The multi-entry tests of the sets and span sets
    for typ, base, f in valuemest_test_files():
        p = ROOT / f
        if args.check:
            print(f"would write {f}")
            continue
        p.write_text(render_valuemesttest(typ, base))
        print(f"wrote {f}")

    for fam in mf.get("tempspatialrel_families", []):
        p = ROOT / fam["file"]
        if args.check:
            print(f"would write {p.relative_to(ROOT)}")
            continue
        p.write_text(render_tempspatialrels(fam))
        print(f"wrote {p.relative_to(ROOT)}")

    for bt in mf.get("boxtypes", []):
        if bt.get("reference"):
            continue
        p = ROOT / bt["file"]
        if args.check:
            print(f"would splice boxops {bt['box']} -> {bt['file']}")
            continue
        p.write_text(splice_boxops(p.read_text(), bt["box"], render_boxops(bt)))
        print(f"spliced boxops {bt['box']} -> {bt['file']}")

    for bt in mf.get("boxtypes", []):
        if not bt.get("posaxes") or bt.get("posreference"):
            continue
        p = ROOT / posfile(bt)
        if args.check:
            print(f"would splice posops {bt['box']} -> {posfile(bt)}")
            continue
        rendered = render_posops_c(bt, mf.get("boxposops", []))
        text = p.read_text()
        if _posops_c_markers(bt["box"])[0] in text:
            p.write_text(splice_posops_c(text, bt["box"], rendered))
            print(f"spliced posops {bt['box']} -> {posfile(bt)}")
        else:
            p.write_text(bootstrap_posops_c(text, bt, rendered))
            print(f"bootstrapped posops {bt['box']} -> {posfile(bt)}")

    for bt in mf.get("boxtypes", []):
        if not bt.get("boxbox"):
            continue
        path = bt["boxbox"]["file"]
        p = ROOT / path
        if args.check:
            print(f"would splice boxbox {bt['box']} -> {path}")
            continue
        rendered = render_boxbox_c(bt, mf.get("boxtopops", []),
                                   mf.get("boxposops", []))
        p.write_text(splice_boxbox_c(p.read_text(), bt["box"], rendered))
        print(f"spliced boxbox {bt['box']} -> {path}")
        sqlpath = bt["boxbox"].get("sqlfile")
        if sqlpath:
            p = ROOT / sqlpath
            rendered = render_boxbox_sql(bt, mf.get("boxtopops", []),
                                         mf.get("boxposops", []))
            p.write_text(splice_boxbox_sql(p.read_text(), bt["box"], rendered))
            print(f"spliced boxbox {bt['box']} -> {sqlpath}")

    for bt in mf.get("boxtypes", []):
        for cls in (bt.get("opclasses") or {}).get("classes") or []:
            p = ROOT / cls["file"]
            if args.check:
                print(f"would splice boxopclass {cls['name']} -> {cls['file']}")
                continue
            rendered = render_boxopclass(bt, cls, mf.get("boxstrategies", []))
            p.write_text(splice_boxopclass(p.read_text(), cls["name"], rendered))
            print(f"spliced boxopclass {cls['name']} -> {cls['file']}")
        for part in (bt.get("opclasses") or {}).get("partners") or []:
            for kind, am in TEMPOPCLASS_KINDS.items():
                path = (part.get("files") or {}).get(am)
                if not path:
                    continue
                name = f"{part['type']}_{kind}_ops"
                p = ROOT / path
                if args.check:
                    print(f"would splice tempopclass {name} -> {path}")
                    continue
                rendered = render_tempopclass(part["type"], bt, part["axes"],
                                              part.get("distwith") or [], kind,
                                              mf.get("boxstrategies", []),
                                              part.get("valspan"), part.get("opnames"))
                p.write_text(splice_tempopclass(p.read_text(), name, rendered))
                print(f"spliced tempopclass {name} -> {path}")

    # The files of the extension mobilitydb_mest, written whole: each clones a
    # GiST or SP-GiST file and holds the multi-entry classes of the box types
    # whose partners that file holds (#render_mestfile)
    mestfiles = {}
    # The extraction methods each declared once, in the first file holding a
    # class taking it, as #render_mestfile states; a file holding no class is
    # left out
    declared = set()
    # The multi-entry classes of the sets and span sets, whose files load
    # first and so declare the twins of the span the later files take
    for path in MEST_VALUE_FILES:
        mestfiles.setdefault(mest_path(path), []).append(
            render_valuemestfile(path, declared))
    for bt in mf.get("boxtypes", []):
        oc = bt.get("opclasses") or {}
        if not oc.get("mestsplits"):
            continue
        # The partners of the box type, then the subtype families over it
        # stating their splits, their files those #target_path writes their
        # GiST and SP-GiST classes to (#render_family_tempopclass)
        partners = list(oc.get("partners") or [])
        if bt["box"] == "stbox":
            for sub in subs:
                if not sub.get("mestsplits"):
                    continue
                files = {am: str(target_path(am, sub, positions)
                                 .relative_to(ROOT))
                         for am in ("gist", "spgist")
                         if am in (sub.get("files") or [])}
                partners.append({"type": sub["temp"], "files": files,
                                 "mestsplits": sub["mestsplits"],
                                 "meststem": sub.get("meststem")})
        for am in ("gist", "spgist"):
            groups = {}
            for part in partners:
                path = (part.get("files") or {}).get(am)
                if path:
                    groups.setdefault(path, []).append(part)
            for path, parts in groups.items():
                text = render_mestfile(bt, am, parts, mf.get("boxstrategies", []),
                                       declared)
                if text:
                    mestfiles.setdefault(mest_path(path), []).append(text)
    if mestfiles:
        # The functions every multi-entry class takes, loaded first
        path = "mobilitydb/mest/temporal/000_mest.in.sql"
        if args.check:
            print(f"would write mest {path}")
        else:
            p = ROOT / path
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(read_template("mestcommon.sql.tmpl"))
            print(f"wrote mest {path}")
    for path, parts in mestfiles.items():
        am = "mgist" if path.endswith("_mgist.in.sql") else "mspgist"
        text = (read_template("mestfile.sql.tmpl").replace("{AM}", am)
                + "\n".join(parts))
        if args.check:
            print(f"would write mest {path}")
            continue
        p = ROOT / path
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text)
        print(f"wrote mest {path}")

    for bt in mf.get("boxtypes", []):
        for stanza in tempsql_stanzas(bt):
            for key, ops in (("file", "boxtopops"), ("posfile", "boxposops")):
                path = stanza.get(key)
                if not path:
                    continue
                p = ROOT / path
                if args.check:
                    print(f"would splice tempbox {bt['box']} -> {path}")
                    continue
                rendered = render_tempbox_sql(bt, stanza, mf.get(ops, []),
                                              pos=(key == "posfile"))
                p.write_text(splice_tempbox_sql(p.read_text(), bt["box"], rendered))
                print(f"spliced tempbox {bt['box']} -> {path}")

    for bt in nadregions(mf):
        p = ROOT / bt["nadfile"]
        if args.check:
            print(f"would splice nadops {bt['region']} -> {bt['nadfile']}")
            continue
        tmpl = _nadtmpl(bt)
        pairs = bool(bt.get("nadpairs"))
        rendered = render_nadpairs_c(bt) if pairs else render_nadops_c(bt)
        text = p.read_text()
        if _nadops_c_markers(bt["region"], tmpl)[0] in text:
            p.write_text(splice_nadops_c(text, bt["region"], rendered, tmpl))
            print(f"spliced nadops {bt['region']} -> {bt['nadfile']}")
        else:
            boot = bootstrap_nadpairs_c if pairs else bootstrap_nadops_c
            p.write_text(boot(text, bt, rendered))
            print(f"bootstrapped nadops {bt['region']} -> {bt['nadfile']}")

    for fam in mf.get("spatialrel_families", []):
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        if fam.get("impl") == "native":
            # A native SQL family owns its whole file, as a temporal one does
            if args.check:
                print(f"would write {p.relative_to(ROOT)}")
                continue
            p.write_text(render_native_spatialrels(fam))
            print(f"wrote {p.relative_to(ROOT)}")
            continue
        if args.check:
            print(f"would splice spatialrels {fam['family']} -> {fam['file']}")
            continue
        p.write_text(splice_spatialrels(p.read_text(), fam["family"],
                                        render_spatialrels(fam)))
        print(f"spliced spatialrels {fam['family']} -> {fam['file']}")

    for fam in mf.get("accessor_families", []):
        if fam.get("reference"):
            # A reference family self-regenerates for --validate to prove against
            # (marker-bound once bootstrapped, anchor-bound if still `blocks`-mode
            # bare hand text); never write it here, matching every other axis.
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _accessors_markers(fam["family"])
        if begin not in text:
            # No region yet -> BOOTSTRAP it once from the manifest entry (no hand-placed
            # marker). After this the markers exist and the reference/splice path owns it.
            if args.check:
                print(f"would bootstrap accessors {fam['family']} -> {fam['file']}")
                continue
            p.write_text(bootstrap_accessors(text, fam, render_accessors(fam)))
            print(f"bootstrapped accessors {fam['family']} -> {fam['file']}")
            continue
        if args.check:
            print(f"would splice accessors {fam['family']} -> {fam['file']}")
            continue
        p.write_text(splice_accessors(text, fam["family"], render_accessors(fam)))
        print(f"spliced accessors {fam['family']} -> {fam['file']}")

    for fam in mf.get("io_families", []):
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _io_fam_markers(fam)
        if begin not in text and "begin" in fam:
            # No region yet -> BOOTSTRAP it once from the manifest entry (the block is a
            # bare hand section). After this the markers exist and the splice path owns it.
            if args.check:
                print(f"would bootstrap io {fam['family']} -> {fam['file']}")
                continue
            p.write_text(bootstrap_io_type(text, fam, render_io_type(fam)))
            print(f"bootstrapped io {fam['family']} -> {fam['file']}")
            continue
        if fam.get("reference"):
            continue
        if args.check:
            print(f"would splice io {fam['family']} -> {fam['file']}")
            continue
        p.write_text(splice_io_type(text, fam, render_io_type(fam)))
        print(f"spliced io {fam['family']} -> {fam['file']}")

    for fam in mf.get("representation_families", []):
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _representations_markers(fam["family"])
        if begin not in text:
            # No region yet -> BOOTSTRAP it once from the manifest entry (the block is a
            # bare hand section). After this the markers exist and the splice path owns it.
            if args.check:
                print(f"would bootstrap representations {fam['family']} -> {fam['file']}")
                continue
            p.write_text(bootstrap_representations(text, fam, render_representations(fam)))
            print(f"bootstrapped representations {fam['family']} -> {fam['file']}")
            continue
        if fam.get("reference"):
            continue
        if args.check:
            print(f"would splice representations {fam['family']} -> {fam['file']}")
            continue
        p.write_text(splice_representations(text, fam["family"], render_representations(fam)))
        print(f"spliced representations {fam['family']} -> {fam['file']}")

    for fam in mf.get("constructor_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors io/representations). A future non-reference family
        # bootstraps its GENERATED-CONSTRUCTORS region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _constructors_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} constructors "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_constructors(text, fam["family"], render_constructors(fam)))
            print(f"spliced constructors {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_constructors(text, fam, render_constructors(fam)))
            print(f"bootstrapped constructors {fam['family']} -> {fam['file']}")

    for fam in mf.get("transformation_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors). A future non-reference family
        # bootstraps its GENERATED-TRANSFORMATIONS region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _transformations_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} transformations "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_transformations(text, fam["family"],
                                                render_transformations(fam)))
            print(f"spliced transformations {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_transformations(text, fam, render_transformations(fam)))
            print(f"bootstrapped transformations {fam['family']} -> {fam['file']}")

    for fam in mf.get("comparison_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors/io/representations). A future
        # non-reference family bootstraps its GENERATED-COMPARISONS region once, then
        # splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _comparisons_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} comparisons "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_comparisons(text, fam["family"], render_comparisons(fam)))
            print(f"spliced comparisons {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_comparisons(text, fam, render_comparisons(fam)))
            print(f"bootstrapped comparisons {fam['family']} -> {fam['file']}")

    for fam in mf.get("hash_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors comparisons). A future non-reference family
        # bootstraps its GENERATED-HASH region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _hash_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} hash "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_hash(text, fam["family"], render_hash(fam)))
            print(f"spliced hash {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_hash(text, fam, render_hash(fam)))
            print(f"bootstrapped hash {fam['family']} -> {fam['file']}")

    for fam in mf.get("setop_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors comparisons/hash). A future non-reference family
        # bootstraps its GENERATED-SETOPS region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _setops_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} setops "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_setops(text, fam["family"], render_setops(fam)))
            print(f"spliced setops {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_setops(text, fam, render_setops(fam)))
            print(f"bootstrapped setops {fam['family']} -> {fam['file']}")

    for fam in mf.get("topop_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors comparisons/hash/setops). A future non-reference
        # family bootstraps its GENERATED-TOPOPS region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _topops_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} topops "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_topops(text, fam["family"], render_topops(fam)))
            print(f"spliced topops {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_topops(text, fam, render_topops(fam)))
            print(f"bootstrapped topops {fam['family']} -> {fam['file']}")

    for fam in mf.get("posop_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors comparisons/hash/setops/topops). A future
        # non-reference family bootstraps its GENERATED-POSOPS region once, then
        # splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _posops_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} posops "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_posops(text, fam["family"], render_posops(fam)))
            print(f"spliced posops {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_posops(text, fam, render_posops(fam)))
            print(f"bootstrapped posops {fam['family']} -> {fam['file']}")

    for fam in mf.get("distance_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors the other set axes). A future non-reference
        # family bootstraps its GENERATED-DISTANCE region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _distance_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} distance "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_distance(text, fam["family"], render_distance(fam)))
            print(f"spliced distance {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_distance(text, fam, render_distance(fam)))
            print(f"bootstrapped distance {fam['family']} -> {fam['file']}")

    for fam in mf.get("conversion_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors/comparisons). A future non-reference
        # family bootstraps its GENERATED-CONVERSIONS region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _conversions_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} conversions "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_conversions(text, fam["family"], render_conversions(fam)))
            print(f"spliced conversions {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_conversions(text, fam, render_conversions(fam)))
            print(f"bootstrapped conversions {fam['family']} -> {fam['file']}")

    for fam in mf.get("restriction_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors/comparisons/conversions). A future
        # non-reference family bootstraps its GENERATED-RESTRICTIONS region once, then
        # splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _restrictions_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} restrictions "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_restrictions(text, fam["family"], render_restrictions(fam)))
            print(f"spliced restrictions {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_restrictions(text, fam, render_restrictions(fam)))
            print(f"bootstrapped restrictions {fam['family']} -> {fam['file']}")

    for fam in mf.get("modification_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors/comparisons/conversions). A future
        # non-reference family bootstraps its GENERATED-MODIFICATIONS region once, then
        # splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _modifications_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} modifications "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_modifications(text, fam["family"],
                                              render_modifications(fam)))
            print(f"spliced modifications {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_modifications(text, fam, render_modifications(fam)))
            print(f"bootstrapped modifications {fam['family']} -> {fam['file']}")

    for fam in mf.get("mathfunc_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors/comparisons/conversions). A future
        # non-reference family bootstraps its GENERATED-MATHFUNCS region once, then
        # splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _mathfuncs_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} mathfuncs "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_mathfuncs(text, fam["family"], render_mathfuncs(fam)))
            print(f"spliced mathfuncs {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_mathfuncs(text, fam, render_mathfuncs(fam)))
            print(f"bootstrapped mathfuncs {fam['family']} -> {fam['file']}")
    for fam in mf.get("span_families", []):
        # Reference families are validate-only: keep the committed hand file, never
        # emit into .in.sql (mirrors the other set axes). A future non-reference
        # family bootstraps its GENERATED-SPANFILE region once, then splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _spanfile_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} spanfile "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_spanfile(text, fam["family"], render_spanfile(fam)))
            print(f"spliced spanfile {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_spanfile(text, fam, render_spanfile(fam)))
            print(f"bootstrapped spanfile {fam['family']} -> {fam['file']}")

    for fam in mf.get("aggregate_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors/comparisons/conversions). A future
        # non-reference family bootstraps its GENERATED-AGGREGATES region once, then
        # splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _aggregates_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} aggregates "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_aggregates(text, fam["family"], render_aggregates(fam)))
            print(f"spliced aggregates {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_aggregates(text, fam, render_aggregates(fam)))
            print(f"bootstrapped aggregates {fam['family']} -> {fam['file']}")
    for fam in mf.get("tiling_families", []):
        # Reference families are validate-only: keep the committed hand block, never
        # emit into .in.sql (mirrors constructors/comparisons/conversions). A future
        # non-reference family bootstraps its GENERATED-TILING region once, then
        # splices.
        if fam.get("reference"):
            continue
        p = ROOT / fam["file"]
        text = p.read_text()
        begin, _ = _tiling_markers(fam["family"])
        if args.check:
            print(f"would {'splice' if begin in text else 'bootstrap'} tiling "
                  f"{fam['family']} -> {fam['file']}")
            continue
        if begin in text:
            p.write_text(splice_tiling(text, fam["family"], render_tiling(fam)))
            print(f"spliced tiling {fam['family']} -> {fam['file']}")
        else:
            p.write_text(bootstrap_tiling(text, fam, render_tiling(fam)))
            print(f"bootstrapped tiling {fam['family']} -> {fam['file']}")
    for fam in mf.get("compops_families", []):
        # Whole-file generated, like every subtypes non-reference member (no
        # splice/bootstrap: there is no hand-written region left to preserve).
        p = ROOT / fam["file"]
        if args.check:
            print(f"would write compops {fam['family']} -> {fam['file']}")
            continue
        p.write_text(render_compops(fam))
        print(f"wrote compops {fam['family']} -> {fam['file']}")
    trees = mf.get("indextrees") or {}
    for tree in trees.get("trees", []):
        p = ROOT / tree["file"]
        if args.check:
            print(f"would splice indextrees {tree['tree']} -> {tree['file']}")
            continue
        p.write_text(splice_indextree(p.read_text(), tree,
                                      render_indextree(tree, trees["boxes"])))
        print(f"spliced indextrees {tree['tree']} -> {tree['file']}")
        p.write_text(splice_indextree_typed(
            p.read_text(), tree, render_indextree_typed(tree, trees["ctypes"])))
        print(f"spliced indextyped {tree['tree']} -> {tree['file']}")
    gist = mf.get("boxgist") or {}
    for box in gist.get("boxes", []):
        p = ROOT / box["file"]
        if args.check:
            print(f"would splice boxgist {box['box']} -> {box['file']}")
            continue
        p.write_text(splice_boxgist(p.read_text(), box["box"],
                                    render_boxgist(box, gist["samekinds"])))
        print(f"spliced boxgist {box['box']} -> {box['file']}")
    posaxes = {bt["box"]: bt.get("posaxes", []) for bt in mf.get("boxtypes", [])}
    for box in (mf.get("boxspgist") or {}).get("boxes", []):
        p = ROOT / box["file"]
        if args.check:
            print(f"would splice boxspgist {box['box']} -> {box['file']}")
            continue
        p.write_text(splice_boxspgist(p.read_text(), box["box"],
                                      render_boxspgist(box, posaxes[box["box"]],
                                                       mf["boxposops"])))
        print(f"spliced boxspgist {box['box']} -> {box['file']}")
    for row in (mf.get("boxsplit") or {}).get("rows", []):
        p = ROOT / row["file"]
        if args.check:
            print(f"would splice boxsplit {row['row']} -> {row['file']}")
            continue
        p.write_text(splice_boxsplit(p.read_text(), row["row"],
                                     render_boxsplit(row)))
        print(f"spliced boxsplit {row['row']} -> {row['file']}")
    for row in (mf.get("boxsplit") or {}).get("rows", []):
        if not row.get("mestfile"):
            continue
        p = ROOT / row["mestfile"]
        if args.check:
            print(f"would splice boxmest {row['row']} -> {row['mestfile']}")
            continue
        p.write_text(splice_boxmest(p.read_text(), row["row"],
                                    render_boxmest(row)))
        print(f"spliced boxmest {row['row']} -> {row['mestfile']}")
    # The C bodies of the consistent twins the classes call, each in the
    # multi-entry file of the directory defining the method it stands for
    mestdirs = {str(pathlib.Path(r["mestfile"]).parent): r["mestfile"]
                for r in (mf.get("boxsplit") or {}).get("rows", [])
                if r.get("mestfile")}
    twins = {}
    for path, parts in mestfiles.items():
        for twin, a, orig in mest_twins_of("\n".join(parts)):
            sym = sql_c_symbol(orig)
            src = next(f for f in sorted((ROOT / "mobilitydb/src").rglob("*.c"))
                       if re.search(rf"^{sym}\(PG_FUNCTION_ARGS\)", f.read_text(),
                                    re.M))
            target = mestdirs[str(src.parent.relative_to(ROOT))]
            twins.setdefault(target, [])
            if sym not in twins[target]:
                twins[target].append(sym)
    # The control of the multi-entry tests (#render_mestcontroltest), from the
    # classes the files above hold
    if args.check:
        print(f"would write {MEST_CONTROL_TEST}")
    else:
        (ROOT / MEST_CONTROL_TEST).write_text(render_mestcontroltest())
        print(f"wrote {MEST_CONTROL_TEST}")
    # The multi-entry test of the temporal point clouds (#render_tpcmesttest)
    if args.check:
        print(f"would write {MEST_TPC_TEST}")
    else:
        (ROOT / MEST_TPC_TEST).write_text(render_tpcmesttest())
        print(f"wrote {MEST_TPC_TEST}")
    # The tiers of the multi-entry classes (#render_mesttiers)
    target = "mobilitydb/src/temporal/temporal_mest.c"
    if args.check:
        print(f"would splice mesttiers -> {target}")
    else:
        p = ROOT / target
        p.write_text(splice_mesttiers(p.read_text(), render_mesttiers()))
        print(f"spliced mesttiers -> {target}")
    for target, syms in sorted(twins.items()):
        fam = pathlib.Path(target).parent.name
        if args.check:
            print(f"would splice mestconsistent {fam} -> {target}")
            continue
        p = ROOT / target
        p.write_text(splice_mestconsistent(p.read_text(), fam,
                                           render_mestconsistent(sorted(syms))))
        print(f"spliced mestconsistent {fam} -> {target}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
