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

"""Check that every public MEOS function tests each double and each interval it
takes.

Why
---
No MEOS value holds a NaN: a NaN has no position among the numbers, so a
value, a span bound or a coordinate holding one cannot be compared, bounded or
indexed. A public function validates its arguments at entry, so each double it
takes is tested with ensure_finite there, whatever the function does with it
afterwards. A double left untested reaches code that cannot answer it, where
the census of the public functions finds NaN values returned and assertions
failing.

An infinite interval moves every timestamp out of the time line and states no
duration, so each interval a public function takes is tested as well, with
ensure_finite_interval or through a function that tests it.

What is read
------------
The public definitions under meos/src, as check_public_declared.py reads them
(#public_definitions): a /** ... */ block in a public group followed by the
return type and the function name. The parameters are read up to the closing
parenthesis of the signature and the body up to its closing brace, counting
the braces, with the comments removed (#_strip_comments_for_scan of
check_meos_error_returns.py), so that a test named in a comment is no test. A
parameter declared `double <name>` is tested when the body calls
ensure_finite(<name>).

A parameter declared `const Interval *<name>` is tested when the body calls
ensure_finite_interval(<name>), or passes <name> to a function of meos/src
that tests the parameter it is passed for. The functions testing a parameter
are found by repeating the reading over every definition of meos/src until no
other one is found (#interval_testers).

An array of doubles, `const double *`, is tested element by element by the
constructors that take one; an out-parameter, `double *`, carries no input.
Neither is read here.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from check_public_declared import public_definitions  # noqa: E402
from check_meos_error_returns import _strip_comments_for_scan  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
DEFINITION_ROOT = "meos/src"

DOUBLE_PARAM = re.compile(r"^(?:const\s+)?double\s+(\w+)$")
INTERVAL_PARAM = re.compile(r"^(?:const\s+)?Interval\s*\*\s*(\w+)$")
DEFINITION = re.compile(r"^(\w+)\(")

# A bare timestamptz keeps its infinities, as in PostgreSQL, whose addition of
# an interval timestamptz_shift is, and interval_to_parts raises the error of
# an interval that has no parts
FREE_INTERVALS = {
    ("timestamptz_shift", "interv"),
    ("interval_to_parts", "interv"),
}

# A pixel value of a raster, its nodata value, the initial value of a band
# and the constant of its map algebra, is a NaN in GDAL for a float band with
# no data, so whether MEOS refuses one is a decision of its own, recorded on
# the portable naming assessment (NAN-POLICY.md). The georeferencing of a
# raster is tested like every other double.
PIXEL_VALUES = {
    ("raquet_make", "nodata"),
    ("raster_tile_value_quadbin", "nodata"),
    ("raster_make", "nodataval"),
    ("raster_add_band", "initialvalue"),
    ("raster_add_band", "nodataval"),
    ("raster_reclass", "nodataval"),
    ("add_float_raster", "d"),
    ("add_raster_float", "d"),
    ("sub_float_raster", "d"),
    ("sub_raster_float", "d"),
    ("mul_float_raster", "d"),
    ("mul_raster_float", "d"),
    ("div_float_raster", "d"),
    ("div_raster_float", "d"),
}


def signature_and_body(lines, start):
    """Return the parameter text and the body of the definition whose name
    opens line @p start (0-based), the body delimited by counting braces"""
    sig, i = [], start
    while i < len(lines) and "{" not in lines[i]:
        sig.append(lines[i])
        i += 1
    params = " ".join(sig)
    params = params[params.find("(") + 1:params.rfind(")")]
    depth, body = 0, []
    while i < len(lines):
        depth += lines[i].count("{") - lines[i].count("}")
        body.append(lines[i])
        if depth == 0:
            break
        i += 1
    return params, "\n".join(body)


def calls(body, name):
    """Yield the function and the position of each argument of the calls of
    @p body that is @p name alone, a cast before it left out"""
    for m in re.finditer(r"\b(\w+)\s*\(", body):
        depth, arg, args = 1, "", []
        for c in body[m.end():]:
            depth += (c == "(") - (c == ")")
            if depth == 0:
                break
            if c == "," and depth == 1:
                args.append(arg)
                arg = ""
            else:
                arg += c
        for i, a in enumerate(args + [arg]):
            if re.sub(r"^\((?:const\s+)?Interval\s*\*\)\s*", "",
                      a.strip()) == name:
                yield m.group(1), i


def interval_testers():
    """Return the pairs of a function of meos/src and the position of an
    interval it tests, itself or through another function"""
    passed = {}
    for path in sorted((REPO_ROOT / DEFINITION_ROOT).rglob("*.c")):
        lines = _strip_comments_for_scan(
            path.read_text(encoding="utf-8", errors="replace")).split("\n")
        for start, line in enumerate(lines):
            d = DEFINITION.match(line)
            if not d:
                continue
            params, body = signature_and_body(lines, start)
            for i, p in enumerate(params.split(",")):
                m = INTERVAL_PARAM.match(p.strip())
                if m:
                    passed[d.group(1), i] = set(calls(body, m.group(1)))
    testers = {("ensure_finite_interval", 0)}
    while True:
        found = {k for k, v in passed.items() if v & testers} - testers
        if not found:
            return testers
        testers |= found


def main() -> int:
    scanned = public = tested = intervals = failures = 0
    testers = interval_testers()
    for path in sorted((REPO_ROOT / DEFINITION_ROOT).rglob("*.c")):
        scanned += 1
        rel = path.relative_to(REPO_ROOT).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        lines = _strip_comments_for_scan(text).split("\n")
        for line, name, _group in public_definitions(path):
            public += 1
            params, body = signature_and_body(lines, line - 1)
            for i, p in enumerate(params.split(",")):
                m = INTERVAL_PARAM.match(p.strip())
                if m and (name, m.group(1)) not in FREE_INTERVALS:
                    intervals += 1
                    if (name, i) not in testers:
                        print(f"{rel}:{line}: {name} does not test its "
                              f"interval {m.group(1)} with "
                              "ensure_finite_interval")
                        failures += 1
                m = DOUBLE_PARAM.match(p.strip())
                if not m or (name, m.group(1)) in PIXEL_VALUES:
                    continue
                tested += 1
                if not re.search(r"\bensure_finite\s*\(\s*" + m.group(1) +
                                 r"\s*\)", body):
                    print(f"{rel}:{line}: {name} does not test its double "
                          f"{m.group(1)} with ensure_finite")
                    failures += 1
    if not public or not tested or not intervals:
        print("ERROR: check_nan_guards read no public definition, no double "
              "or no interval parameter; the definition root is wrong.", file=sys.stderr)
        return 1
    if failures:
        print(f"\nERROR: {failures} double or interval parameter(s) untested over "
              f"{public} public definitions in {scanned} files.",
              file=sys.stderr)
        print("Test the parameter with ensure_finite or "
              "ensure_finite_interval at entry, after the "
              "validation the function already does and with the error value "
              "it returns.", file=sys.stderr)
        return 1
    print(f"OK: the {tested} double parameters and the {intervals} intervals "
          f"of {public} public definitions in {scanned} files are tested.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
