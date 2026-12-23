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

"""Check that every MEOS error sentinel is the maximum of its return type, or a
value outside the answers of the function where that maximum is one of them."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
BASELINE_PATH = REPO_ROOT / "tools" / "scripts" / "error_sentinels_baseline.txt"

# The sentinel each return type must use
EXPECTED = {
    "int": "INT_MAX",
    "int32": "INT_MAX",
    "int32_t": "INT_MAX",
    "int64": "INT64_MAX",
    "int64_t": "INT64_MAX",
    "uint32": "UINT32_MAX",
    "uint32_t": "UINT32_MAX",
    "uint64": "UINT64_MAX",
    "uint64_t": "UINT64_MAX",
    "double": "DBL_MAX",
    "float8": "DBL_MAX",
    "bool": "false",
    "DateADT": "DATEVAL_NOEND",
    "TimestampTz": "DT_NOEND",
}
# Spellings that resolve to the right value but are not the canonical one
ALIASES = {
    "LONG_MAX": "INT64_MAX",
    "PG_INT64_MAX": "INT64_MAX",
    "PG_INT32_MAX": "INT_MAX",
    "infinity": "DBL_MAX",
}
# `long` is 32 bits on LLP64 Windows, which this project builds
# (.github/workflows/windows_msys2.yml), so LONG_MAX silently becomes
# INT32_MAX there. INT64_MAX is the portable spelling.
NON_PORTABLE = {"LONG_MAX", "ULONG_MAX"}
# The relationship predicates answer with three-valued logic -- 1 true,
# 0 false, -1 unknown -- so -1 is their canonical sentinel, not a maximum.
# It is out of their value domain, which is what the rule actually asks for.
PREDICATE = re.compile(
    r"^(ever|always|eacomp|spatialrel)_|"
    r"^[ea]raster_value|"
    r"^[ea](contains|covers|coveredby|crosses|disjoint|dwithin|equals|"
    r"intersects|overlaps|touches|within)_")
# A function that answers a question in an int is three-valued whatever it is
# called: it says true, false, or unknown, and -1 is its unknown. The name of
# the family is not always enough to tell, so the documented contract decides
# as well -- a brief that promises true or false, or a return of 1 and 0.
PREDICATE_DOC = re.compile(r"@brief Return true if|@return\s+1 if")
# A locator answers where a value sits in a segment, as a fraction. Its -1.0
# says the value is not located there, which is an answer and not a failure,
# and it is already outside the fractions it otherwise returns.
LOCATOR = re.compile(r"locate")
# A count answers how many of something there are, so its domain is the
# non-negative integers and the maximum sits INSIDE it: a tree of INT_MAX
# entries is a count, not a failure, and a caller cannot tell the two apart.
# -1 is outside that domain, which is what the rule actually asks for -- the
# same argument the predicates, the locators and the box distance below make.
# The documented contract decides rather than the name, a count being spelled
# num_bands, numpoints, num_entries and search alike. It is stated in the brief
# for an accessor and in the return line for a search, which collects into an
# out-parameter and answers how many it collected.
COUNT_DOC = re.compile(r"@(?:brief|return)\s+[^\n]*\bnumber of\b", re.I)
# A distance of finite operands can itself be the largest value of its type.
# The maximum is therefore inside the domain of a distance and cannot mean
# error, so the error takes -1 -- outside the domain of a distance, which is
# never negative. Operands with no distance, an empty geometry or values that
# share no time, take the same -1 without raising, and meos_errno() tells the
# two apart. That is what the rule actually asks for, exactly as it asks it of
# the predicates and the locators above. A distance is read from the group that
# documents it, every distance group being named after _dist,
DISTANCE_GROUP = re.compile(r"@ingroup\s+meos_\w*_dist\b")
# or, for a distance documented in another group, from its note stating the
# domain the -1 lies outside, read as the predicates and the counts are read
# from their doc. A length, an area, a perimeter, a volume and a radius answer
# every value from 0 to the largest double as a distance does, so their note
# states the same domain and their error takes -1.0 the same way
DISTANCE_DOC = re.compile(r"\bAn? \w+ is never negative")
# A comparator answers -1, 0 or 1, so its domain is those three values and the
# maximum lies outside it. That is the same domain rule the counts, the
# predicates and the box distance follow, landing on INT_MAX here precisely
# because -1 is already one of the answers. What this catches is the public
# comparator that answers INT_MAX SILENTLY: the value is in the code and in no
# contract, so neither a reader nor a binding generator can find it, and the
# check below reads a documented value it never finds. A comparator whose body
# has no failing path states no error value, and the body test below is what
# lets it through: h3index_cmp, quadbin_cmp, s2cell_cmp,
# int32_cmp and int64_cmp take their operands by value, validate nothing and
# answer -1, 0 or 1 for every pair, so an INT_MAX in their contract would
# promise a value they never produce.
CMP = re.compile(r"_cmp$")
# An SRID accessor answers the SRIDs from 0 to SRID_MAXIMUM, and its error
# value is SRID_INVALID, the value liblwgeom states outside them, which the
# bindings read from the catalog as the guard `== SRID_INVALID`. It lies
# outside the answers as the -1 of a count does, which is what the rule asks.
SRID_ACCESSOR = re.compile(r"(?:^|_)srid(?:_|$)")
PUBLIC_DOC = re.compile(r"@ingroup\s+meos_(?!internal)")
# A pointer return: any sentinel other than NULL is wrong
POINTER = re.compile(r"\*\s*$")

FUNC_DEF = re.compile(r"^([a-z_][a-z0-9_]*)\s*\(")
RET_TYPE = re.compile(r"^((?:const\s+)?[A-Za-z_][A-Za-z0-9_]*(?:\s*\*+)?)\s*$")
VALIDATE = re.compile(r"\bVALIDATE_[A-Z0-9_]+\s*\([^,]+,\s*([^)]+?)\s*\)")
# The contract is an @errval tag. A tag carries ONE token, because whoever
# reads it takes the first one and everything written after that is lost --
# a value ending in a comma is read WITH the comma, which is the same bite
# @sqlop takes when it names more than one operator. The vocabulary is a
# name, a number, or a reference to the function computing the sentinel. A
# number may have a decimal point, so a token cannot end at the first dot:
# -1.0 read as -1 is a different sentinel.
ERRVAL = re.compile(r"@errval\s+(.*?)\s*$")
ERRVAL_TOKEN = re.compile(r"^(?:-?\d+\.\d+|-?\d+|[A-Za-z_][A-Za-z0-9_]*|"
                          r"#[A-Za-z_][A-Za-z0-9_]*\(\))$")
# The prose form the tag replaces. A contract written as prose again is
# invisible to this check, so the check refuses it rather than passing a file
# whose contract it can no longer see. One doc line mentions an error without
# contracting one: a three-valued predicate states its whole return domain,
# and -1 there is the "unknown" of that domain rather than a sentinel this
# check governs.
# Both boundaries, as the sibling checks anchor their keywords: the left one
# is what keeps "approximation error" out of the match.
PROSE = re.compile(r"\b[Oo]n error\b")
# A predicate states its domain over two lines as readily as over one, so the
# exemption reads the line together with the one above it.
PROSE_EXEMPT = re.compile(r"-1\s+on error")
DOC_RETURN = re.compile(r"@errval\s+(-?\d+\.\d+|-?\d+|[A-Za-z_][A-Za-z0-9_]*)"
                        r"\s*$")


def sentinel_for(rettype: str) -> str | None:
    """Return the sentinel the given return type must use, if it has one."""
    rettype = rettype.strip()
    if POINTER.search(rettype):
        return "NULL"
    return EXPECTED.get(rettype.replace("const ", "").strip())


def normalize(token: str) -> str:
    """Return the canonical spelling of a sentinel token."""
    token = token.strip().rstrip(";")
    return ALIASES.get(token, token)


def scan(path: Path, rel: str) -> list[tuple[str, str]]:
    """Return the sentinel findings of one source file.

    Each finding is a stable key and the text a reader sees. The key names the
    file, the function and the sentinel, never the line: an edit anywhere above
    a finding moves its line, and a baseline keyed by line would read every
    finding below an inserted line as new.
    """
    findings = []
    lines = path.read_text().splitlines()
    for i, line in enumerate(lines):
        e = ERRVAL.search(line)
        if e and not ERRVAL_TOKEN.match(e.group(1)):
            findings.append((f"{rel}\t@errval\t{e.group(1)}",
                             f"{rel}:{i + 1}: @errval takes one token, "
                             f"not {e.group(1)!r}"))
        prev = lines[i - 1].strip().lstrip("*").strip() if i else ""
        if (line.lstrip().startswith("*") and PROSE.search(line) and
                not PROSE_EXEMPT.search(f"{prev} {line.strip().lstrip('*')}")):
            findings.append((f"{rel}\tprose\t{line.strip()}",
                             f"{rel}:{i + 1}: state the error value as "
                             f"@errval, not as prose"))
    for i, line in enumerate(lines):
        m = FUNC_DEF.match(line)
        if not m or i == 0:
            continue
        rt = RET_TYPE.match(lines[i - 1].strip())
        if not rt or lines[i - 1].strip().startswith("static"):
            continue
        name, rettype = m.group(1), rt.group(1)
        want = sentinel_for(rettype)
        if want is None:
            continue

        # the doxygen block sits above the return type
        doc = []
        j = i - 2
        while j >= 0 and not lines[j].lstrip().startswith("/**"):
            doc.append(lines[j])
            j -= 1
            if i - j > 40:
                break
        # a doxygen block is read in source order and with its continuations
        # joined, so that a sentence wrapped over two lines still reads as one
        doctext = " ".join(dl.strip().lstrip("*").strip() for dl in
                           reversed(doc))
        documented = documented_raw = None
        for dl in doc:
            d = DOC_RETURN.search(dl)
            if d:
                documented_raw = d.group(1).strip().rstrip(";")
                documented = normalize(d.group(1))
                break

        # the body runs to the first line that closes it at column 0
        body = []
        k = i + 1
        while k < len(lines) and lines[k] != "}":
            body.append(lines[k])
            k += 1
        if want == "INT_MAX" and (PREDICATE.match(name) or
                                  PREDICATE_DOC.search(doctext)):
            want = "-1"
        if want in ("INT_MAX", "INT64_MAX") and COUNT_DOC.search("\n".join(doc)):
            want = "-1"
        if want == "INT_MAX" and SRID_ACCESSOR.search(name):
            want = "SRID_INVALID"
        if want == "DBL_MAX" and LOCATOR.search(name):
            want = "-1.0"
        if want in ("DBL_MAX", "INT_MAX", "INT64_MAX") and (
                DISTANCE_GROUP.search("\n".join(doc)) or
                DISTANCE_DOC.search("\n".join(doc))):
            want = "-1.0" if want == "DBL_MAX" else "-1"

        if (documented is None and want == "INT_MAX" and CMP.search(name) and
                PUBLIC_DOC.search("\n".join(doc)) and
                any("INT_MAX" in bl for bl in body)):
            findings.append(
                (f"{rel}\t{name}\tundocumented INT_MAX",
                 f"{rel}:{i + 1}: {name}() answers INT_MAX on error and states "
                 f"no contract: add \"@return On error return @p INT_MAX\""))

        validated = validated_raw = None
        for bl in body:
            v = VALIDATE.search(bl)
            if v:
                validated_raw = v.group(1).strip().rstrip(";")
                validated = normalize(v.group(1))
                break

        for raw, where in ((validated_raw, "validates with"),
                           (documented_raw, "documents")):
            if raw in NON_PORTABLE:
                findings.append((f"{rel}\t{name}\t{where} {raw}",
                                 f"{rel}:{i + 1}: {name}() {where} {raw}, which "
                                 f"is 32 bits on LLP64 Windows: use INT64_MAX"))

        # A public function answering a number or a time states the error
        # value it returns, since its callers and the bindings read it from
        # that tag alone
        if (documented is None and want not in ("NULL", "false") and
                PUBLIC_DOC.search("\n".join(doc)) and
                (validated is not None or
                 any(re.search(r"\breturn\s+" + re.escape(want) + r"\s*;", bl)
                     for bl in body))):
            findings.append((f"{rel}\t{name}\tstates no error value",
                             f"{rel}:{i + 1}: {name}() returns an error value "
                             f"and states none: add \"@errval {want}\""))

        if validated is not None and validated != want:
            findings.append((f"{rel}\t{name}\tvalidates with {validated}",
                             f"{rel}:{i + 1}: {name}() returns {rettype} but "
                             f"validates with {validated}, expected {want}"))
        if documented is not None and documented != want:
            findings.append((f"{rel}\t{name}\tdocuments {documented}",
                             f"{rel}:{i + 1}: {name}() returns {rettype} but "
                             f"documents {documented}, expected {want}"))
        # An error value is a value the function never answers, so a contract
        # naming it as an answer as well states two meanings for one value,
        # which no caller can tell apart. A number always has a value outside
        # its answers to take instead; a pointer and a bool have none, and
        # their missing answer is told from an error by meos_errno() alone.
        if (documented is not None and documented == want and
                want not in ("NULL", "false") and
                any(re.search(r"\b" + re.escape(documented) + r"\b", dl) and
                    "@errval" not in dl for dl in doc)):
            findings.append((f"{rel}\t{name}\tanswers {documented}",
                             f"{rel}:{i + 1}: {name}() states {documented} as "
                             f"its error value and as an answer"))
    return findings


def collect(root: Path) -> list[tuple[str, str]]:
    """Return every sentinel finding under meos/src."""
    findings = []
    for path in sorted(root.glob("meos/src/**/*.c")):
        findings.extend(scan(path, path.relative_to(root).as_posix()))
    return sorted(findings, key=lambda f: f[1])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rebaseline", action="store_true",
                        help="write the current findings as the new baseline")
    parser.add_argument("--report", action="store_true",
                        help="print every finding, baselined ones included")
    args = parser.parse_args()

    findings = collect(REPO_ROOT)

    if args.rebaseline:
        header = ("# Findings of tools/scripts/check_error_sentinels.py that are\n"
                  "# grandfathered in, keyed by file, function and sentinel so that\n"
                  "# an edit above a finding does not read as a new one. The list only\n"
                  "# shrinks: a new mismatch fails the check. Regenerate with\n"
                  "# --rebaseline after a fix.\n")
        BASELINE_PATH.write_text(header + "\n".join(k for k, _ in findings) + "\n")
        print(f"wrote {len(findings)} findings to "
              f"{BASELINE_PATH.relative_to(REPO_ROOT)}")
        return 0

    if args.report:
        for _, line in findings:
            print(line)
        print(f"\n{len(findings)} sentinel mismatch(es)")
        return 0

    baseline = set()
    if BASELINE_PATH.exists():
        baseline = {ln for ln in BASELINE_PATH.read_text().splitlines()
                    if ln and not ln.startswith("#")}

    new = [text for key, text in findings if key not in baseline]
    if new:
        print("An error sentinel must be the maximum of the return type "
              "(int INT_MAX, int64 INT64_MAX, double DBL_MAX, pointer NULL), "
              "or a value outside the answers where the maximum is one of "
              "them (-1 for a distance, a count, an unknown relationship; "
              "-1.0 for a double distance or a fraction):\n")
        for line in new:
            print(f"  {line}")
        return 1

    # A baseline that lists findings the tree no longer has is out of date,
    # not broken: the invariant this check enforces is that no NEW finding
    # appears. Reporting it as a failure would redden every pull request
    # whose branch predates the last shrink, for housekeeping it did not do,
    # so it is a notice and the shrink happens with the next --rebaseline.
    stale = sorted(baseline - {key for key, _ in findings})
    if stale:
        print(f"{len(stale)} baselined finding(s) no longer occur. "
              f"Run --rebaseline after a fix to shrink the baseline:\n")
        for line in stale:
            print(f"  {line}")

    print(f"error-sentinels: clean ({len(baseline)} baselined).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
