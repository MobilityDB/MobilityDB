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

"""Check that every argument a public MEOS function frees or keeps says so.

A call that frees one of its pointer arguments states it in the argument's own @param
entry: the @freed tag, `@param[in] rtree The RTree to free @freed`, or the direction
`@param[in,out]`, under which the result replaces the argument it frees. The binding
releasing a MEOS value reads the tag from the catalog, so a function freeing an argument
without saying so lets a binding free the same value twice, and a tag on an argument the
function keeps lets it leak. So:

- an argument the body frees (`pfree(arg)`, `meos_free(arg)`, `free(arg)`, a call of the
  free function of the allocator held in a `meos_free_fn` variable, or handed to
  a parameter of another function that is tagged @freed or that its body frees, a static helper such
  as reachabilitystate_finish included) carries @freed or is documented @param[in,out];
- an argument tagged @freed is freed by the body, directly or through such a hand-over;
- an argument the body frees only where a bool argument is true
  (`if (expand) pfree(temp);`, or a hand-over of that argument to a function so freeing it)
  names it, `@param[in,out] temp Temporal value @freed{expand}`, @param[in,out] included,
  since a binding giving the value up when the call keeps it leaks it; the functions
  documented as internal, which the catalog carries too, are held to this rule as well;
- a tagged argument is a pointer;
- an argument the body returns (`return state;`) is documented @param[in,out], since the
  result is then the argument, which a binding must not release beside it;
- an argument the body stores in a value it makes (`cursor->rtree = rtree;`), directly or
  by handing it to an argument another function tags @borrowed, as
  rtree_nn_cursor_open_stbox hands its tree to rtree_nn_cursor_open, ends its @param
  entry with @borrowed, and an argument tagged @borrowed is so stored: the result reads
  it until it is released, so a binding holds the argument as long as the result.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

from check_nullable_params import (FUNC_DEF, PUBLIC_DOC, RET_TYPE, bare, call_args,
                                   entries_of, params_of)

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
TAG = re.compile(r"(?<![\w@])@freed\b(?:\{(\w+)\})?")
BORROWED = re.compile(r"(?<![\w@])@borrowed\b")
RELEASE = r"\b(?:pfree|meos_free|free{1})\s*\(\s*{0}\s*\)"
# A variable holding the free function of the installed allocator, which
# meos_free calls (`meos_free_fn free_fn = ...;`)
FREE_FN = re.compile(r"\bmeos_free_fn\s+([a-z_][a-z0-9_]*)\s*=")
CALL = re.compile(r"\b([a-z_][a-z0-9_]*)\s*\(")
IF = re.compile(r"\bif\s*\(")
COMMENT = re.compile(r"/\*.*?\*/", re.S)
# A function documented in a group of MEOS, the internal ones included
GROUPED = re.compile(r"@ingroup\s+meos_")
# When a call frees an argument: always, or where one of the bool arguments named is true
ALWAYS = True
When = "bool | frozenset[str]"


def definitions(path: Path) -> list[dict]:
    """The function definitions of one source file, with their Doxygen entries and
    body, read as #definitions of check_nullable_params.py reads them."""
    lines = path.read_text(errors="ignore").splitlines()
    defs = []
    for i, line in enumerate(lines):
        m = FUNC_DEF.match(line)
        if not m or i == 0 or not RET_TYPE.match(lines[i - 1].strip()):
            continue
        doc, j = [], i - 2
        while j >= 0 and not lines[j].lstrip().startswith("/**") and \
                not lines[j].startswith("}"):
            doc.append(lines[j])
            j -= 1
            if i - j > 60:
                break
        doc.reverse()
        k = i
        while k < len(lines) and lines[k] != "{" and not lines[k].rstrip().endswith("{"):
            k += 1
        body, k = [], k + 1
        while k < len(lines) and lines[k] != "}":
            body.append(lines[k])
            k += 1
        defs.append({"name": m.group(1), "file": path, "line": i + 1,
                     "public": bool(PUBLIC_DOC.search("\n".join(doc))),
                     "grouped": bool(GROUPED.search("\n".join(doc))),
                     "params": params_of(lines, i), "entries": entries_of(doc),
                     "body": COMMENT.sub(" ", "\n".join(body))})
    return defs


def both(a: When, b: When) -> When:
    """When a call frees an argument that either of two of its statements frees."""
    return ALWAYS if a is ALWAYS or b is ALWAYS else a | b


def tagged(d: dict) -> dict[str, When]:
    """The arguments of a definition whose @param entry carries @freed, each with when
    the tag states the call frees it."""
    out = {}
    for n, (_, text) in d["entries"].items():
        m = TAG.search(text)
        if m:
            out[n] = frozenset({m.group(1)}) if m.group(1) else ALWAYS
    return out


def closing(text: str, start: int, pair: str) -> int:
    """The offset of the delimiter closing the one at start, as #call_args counts them."""
    depth = 0
    for k in range(start, len(text)):
        depth += (text[k] == pair[0]) - (text[k] == pair[1])
        if depth == 0:
            return k
    return len(text)


def guards(d: dict, at: int) -> frozenset[str]:
    """The bool arguments that are true at an offset of the body: those that are a term of
    the condition of an `if` whose statement holds the offset."""
    flags = {n for c, n in d["params"] if c.replace("const", "").strip() == "bool"}
    body, out = d["body"], set()
    for m in IF.finditer(body, 0, at):
        end = closing(body, m.end() - 1, "()")
        if end >= at:
            continue
        rest = end + 1 + len(body[end + 1:]) - len(body[end + 1:].lstrip())
        last = closing(body, rest, "{}") if body[rest:rest + 1] == "{" else \
            body.find(";", rest)
        cond = body[m.end():end]
        if last >= at and "||" not in cond:
            out |= {t.strip() for t in cond.split("&&")} & flags
    return frozenset(out)


def freed(d: dict, freeing: dict[str, list]) -> dict[str, When]:
    """The pointer arguments the body frees, directly or by handing them to an argument
    another function frees (#tagged), each with when it frees them. A hand-over to a
    function freeing the argument where its own bool argument is true frees it where the
    value passed for that one is: never for `false`."""
    out: dict[str, When] = {}
    flags = {n for c, n in d["params"] if c.replace("const", "").strip() == "bool"}
    fns = "".join("|" + v for v in FREE_FN.findall(d["body"]))

    def add(name: str, when: When, at: int) -> None:
        # Where several bool arguments must all be true, the first in order states it
        held = guards(d, at)
        if when is ALWAYS and held:
            when = frozenset({min(held)})
        out[name] = both(out[name], when) if name in out else when

    for ctype, name in d["params"]:
        if "*" not in ctype:
            continue
        for m in re.finditer(RELEASE.format(re.escape(name), fns), d["body"]):
            add(name, ALWAYS, m.start())
        for c in CALL.finditer(d["body"]):
            callee = freeing.get(c.group(1))
            if not callee:
                continue
            args = call_args(d["body"], c.end() - 1)
            for k, a in enumerate(args):
                if bare(a) != name or k >= len(callee) or not callee[k]:
                    continue
                if callee[k] is ALWAYS:
                    add(name, ALWAYS, c.start())
                    continue
                for pos in callee[k]:
                    passed = args[pos].strip() if pos < len(args) else ""
                    if passed != "false":
                        add(name, frozenset({passed}) if passed in flags else ALWAYS,
                            c.start())
    return out


def borrowed(d: dict) -> set[str]:
    """The arguments of a definition whose @param entry carries @borrowed."""
    return {n for n, (_, text) in d["entries"].items() if BORROWED.search(text)}


def stored(d: dict, storing: dict[str, list[bool]]) -> set[str]:
    """The pointer arguments the body stores in a value it makes, a member assigned the
    argument itself (`cursor->rtree = rtree;`), or handed to an argument another function
    tags @borrowed, whose result reads it in turn: that value reads the argument until it
    is released. A helper storing an argument in a state that ends with the call states no
    such tag, so only the tagged hand-over counts."""
    out = set()
    for ctype, name in d["params"]:
        if "*" not in ctype:
            continue
        if re.search(r"->\s*\w+\s*=\s*(?:\([^()]*\)\s*)?" + re.escape(name) + r"\s*;",
                     d["body"]):
            out.add(name)
            continue
        for c in CALL.finditer(d["body"]):
            callee = storing.get(c.group(1))
            if not callee:
                continue
            args = call_args(d["body"], c.end() - 1)
            if any(bare(a) == name and k < len(callee) and callee[k]
                   for k, a in enumerate(args)):
                out.add(name)
                break
    return out


def returned(d: dict) -> set[str]:
    """The non-const pointer arguments the body returns: the result is then the argument,
    which the caller must not release beside it."""
    return {name for ctype, name in d["params"]
            if "*" in ctype and "const" not in ctype and
            re.search(r"\breturn\s+\(?\s*" + re.escape(name) + r"\s*\)?\s*;", d["body"])}


def collect(root: Path) -> list[str]:
    """Every finding under meos/src and pgtypes, where the public MEOS functions are
    defined, as #collect of check_nullable_params.py reads them."""
    defs = []
    for path in sorted(list(root.glob("meos/src/**/*.c")) +
                       list(root.glob("pgtypes/**/*.c"))):
        defs += definitions(path)
    # For a hand-over, which positions of each function free their argument: tagged
    # @freed, or freed by the body, directly or through a hand-over, so that a static
    # helper with no tag of its own (reachabilitystate_finish) is read as freeing. A
    # position holds False, ALWAYS, or the positions of the bool arguments it depends on
    freeing: dict[str, list] = {}
    changed = True
    while changed:
        changed = False
        for d in defs:
            t, f = tagged(d), freed(d, freeing)
            f = {n: both(t[n], f[n]) if n in t and n in f else (t.get(n) or f[n])
                 for n in t | f}
            if not f:
                continue
            names = [n for _, n in d["params"]]
            row = [w if w is ALWAYS or not w else
                   frozenset(names.index(x) for x in w if x in names)
                   for w in (f.get(n, False) for n in names)]
            old = freeing.get(d["name"])
            if old is not None and len(old) == len(row):
                row = [both(a, b) if a and b else (a or b) for a, b in zip(old, row)]
            if row != old:
                freeing[d["name"]] = row
                changed = True
    # For a hand-over, which positions of each function its documentation lends to the
    # value it makes, tagged @borrowed
    storing: dict[str, list[bool]] = {}
    for d in defs:
        b = borrowed(d)
        if b:
            storing[d["name"]] = [n in b for _, n in d["params"]]
    findings = []
    for d in defs:
        if not d["grouped"]:
            continue
        rel = d["file"].relative_to(root)
        t, f = tagged(d), freed(d, freeing)
        for n in sorted(f):
            stated = t.get(n, ALWAYS)
            if stated != f[n]:
                when = "always" if f[n] is ALWAYS else "when " + ", ".join(sorted(f[n]))
                tag = "@freed" if f[n] is ALWAYS else "@freed{" + min(f[n]) + "}"
                findings.append(f"{rel}:{d['line']}: {d['name']}() frees {n} {when}, whose "
                                f"@param entry does not state {tag}")
        if not d["public"]:
            continue
        inout = {n for n, (dirn, _) in d["entries"].items() if dirn == "in,out"}
        ptypes = {n: c for c, n in d["params"]}
        for n in sorted(f.keys() - t.keys() - inout):
            findings.append(f"{rel}:{d['line']}: {d['name']}() frees {n}, whose @param "
                            f"entry neither ends with @freed nor is [in,out]")
        for n in sorted(t.keys() - f.keys()):
            findings.append(f"{rel}:{d['line']}: {d['name']}() tags {n} @freed and "
                            f"does not free it")
        for n in sorted(returned(d) - inout):
            findings.append(f"{rel}:{d['line']}: {d['name']}() returns {n}, whose @param "
                            f"entry is not [in,out]")
        b, s = borrowed(d), stored(d, storing)
        for n in sorted(s - b):
            findings.append(f"{rel}:{d['line']}: {d['name']}() stores {n} in a value it "
                            f"makes, whose @param entry does not end with @borrowed")
        for n in sorted(b - s):
            findings.append(f"{rel}:{d['line']}: {d['name']}() tags {n} @borrowed and "
                            f"does not store it")
        for n in sorted(t):
            if "*" not in ptypes.get(n, "*"):
                findings.append(f"{rel}:{d['line']}: {d['name']}() tags {n} @freed, "
                                f"which is not a pointer")
    return findings


def main() -> int:
    """Report every finding; there is no baseline, since the tree carries none."""
    argparse.ArgumentParser(description=__doc__).parse_args()
    findings = collect(REPO_ROOT)
    if findings:
        print("Every argument a public MEOS function frees ends its @param entry with "
              "@freed or is [in,out], with the bool argument it depends on when it does, "
              "every argument it stores ends it with @borrowed, "
              "and every tagged argument is freed or stored:\n")
        for text in findings:
            print("  " + text)
        print(f"\n{len(findings)} finding(s)")
        return 1
    print("Every argument a public MEOS function frees or stores states it, and every "
          "@freed or @borrowed argument is freed or stored")
    return 0


if __name__ == "__main__":
    sys.exit(main())
