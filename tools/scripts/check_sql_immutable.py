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

"""Check that every SQL function of the extensions declares the volatility it
needs: STABLE for the few listed here, IMMUTABLE for every other one.

Why
---
PostgreSQL evaluates an IMMUTABLE function of constants once, when it plans
the query, and keeps the result in the plan. It also lets an index store the
result. Both are wrong for a function whose result changes with the session
time zone, with a row of a table or with a file: a prepared statement answers
the old result, and an index misses rows or returns rows that do not match.
Such a function is STABLE.

A function that reads reference data through a value of its type is IMMUTABLE
all the same, so that an index can use it: geometry(npoint) reads the ways
table, for instance.

PostgreSQL gives a function stating no volatility the class VOLATILE, so a
definition that omits the clause is VOLATILE without anyone having decided it.
A trigger function is the one exception, and it is read from the definition
itself: PL/pgSQL refuses an INSERT, UPDATE or DELETE inside a function that is
not VOLATILE, and a trigger runs on a table, never in a query.

What is read
------------
Every CREATE FUNCTION statement of the scanned files, delimited by the
semicolon that ends it outside a quoted string, a dollar-quoted body and a
comment, since a PL/pgSQL body holds semicolons of its own. Its volatility is
read outside its body, where the clauses are. The statement passes when it
returns trigger or states the class it needs and no other.

Scope
-----
The SQL the extensions install: mobilitydb/sql and the sql directory of each
extension under contrib. The scripts of mobilitydb/datagen are not part of an
extension: they build random data, and a function calling random() is
VOLATILE.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent.parent

SCANNED_GLOBS = (
    "mobilitydb/sql/**/*.sql",
    "contrib/*/sql/*.sql",
)

CREATE = re.compile(r"\A\s*CREATE\s+(?:OR\s+REPLACE\s+)?FUNCTION\s+([\w.]+)",
                    re.I)
RETURNS_TRIGGER = re.compile(r"\bRETURNS\s+trigger\b", re.I)
VOLATILITY = re.compile(r"\b(IMMUTABLE|STABLE|VOLATILE)\b", re.I)

# The functions whose result changes while their arguments do not. A new one is
# added here with its reason.
STABLE_FUNCTIONS = frozenset({
    # They read the session time zone, as jsonb_path_exists_tz and the other
    # _tz functions of PostgreSQL, which are STABLE too
    "jsonbPathExistsTz",
    "jsonbPathMatchTz",
    "jsonbPathQueryTz",
    "jsonbPathQueryArrayTz",
    "jsonbPathQueryFirstTz",
    "jsonbsetPathExistsTz",
    "jsonbsetPathMatchTz",
    "jsonbsetPathQueryArrayTz",
    "jsonbsetPathQueryFirstTz",
    "tjsonbPathExistsTz",
    "tjsonbPathMatchTz",
    "tjsonbPathQueryArrayTz",
    "tjsonbPathQueryFirstTz",
    # They read the schema a pcid names from the schema tables
    "pointCloudSchemaSRID",
    "pointCloudSchemaCompression",
    "pointCloudSchemaNDims",
})
# A function taking the path of a file reads that file. The argument tells it,
# since its name also names the form that takes a raster.
READS_FILE = re.compile(r"\bpath\s+text\b(?!\s*\[)", re.I)

DOLLAR = re.compile(r"\$(\w*)\$")


def statements(text):
    """Yield (first_line_number, clauses) for each statement of @p text.

    The clauses are the statement's text with its comments, quoted strings
    and dollar-quoted bodies replaced by a blank, so a keyword inside a body
    or a comment is never read as a clause. The end of a statement is found
    by walking the text, as #comment_blocks of check_doxygen_groups.py
    delimits a block by its tokens: a regex cannot tell a semicolon of a body
    from the one ending the statement.
    """
    i, n = 0, len(text)
    start_line, line = 1, 1
    out: list[str] = []
    while i < n:
        c = text[i]
        if text.startswith("--", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
            continue
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            line += text.count("\n", i, j)
            out.append(" ")
            i = j
            continue
        if c == "'":
            j = i + 1
            while j < n:
                if text.startswith("''", j):
                    j += 2
                    continue
                if text[j] == "'":
                    break
                j += 1
            j = min(j + 1, n)
            line += text.count("\n", i, j)
            out.append(" ")
            i = j
            continue
        if c == "$":
            m = DOLLAR.match(text, i)
            if m:
                tag = m.group(0)
                j = text.find(tag, m.end())
                j = n if j < 0 else j + len(tag)
                line += text.count("\n", i, j)
                out.append(" ")
                i = j
                continue
        if c == ";":
            yield start_line, "".join(out)
            out = []
            i += 1
            start_line = line
            continue
        if c == "\n":
            line += 1
            if not "".join(out).strip():
                start_line = line
        out.append(c)
        i += 1


def scan(path: Path):
    """Return the number of functions @p path defines and the (line, name,
    finding) of each whose volatility is not the one it needs, each statement
    read as #statements delimits it, as #scan of check_doxygen_groups.py reads
    the blocks #comment_blocks delimits."""
    text = path.read_text(encoding="utf-8", errors="replace")
    count = 0
    findings: list[tuple[int, str, str]] = []
    for line, clauses in statements(text):
        match = CREATE.match(clauses)
        if not match:
            continue
        count += 1
        if RETURNS_TRIGGER.search(clauses):
            continue
        stated = {v.upper() for v in VOLATILITY.findall(clauses)}
        needed = ("STABLE" if match.group(1) in STABLE_FUNCTIONS or
                  READS_FILE.search(clauses) else "IMMUTABLE")
        if stated == {needed}:
            continue
        what = ("states no volatility, so PostgreSQL makes it VOLATILE"
                if not stated else "declares " + " and ".join(sorted(stated)))
        what += f", and needs {needed}"
        findings.append((line, match.group(1), what))
    return count, findings


def main() -> int:
    """Report each function of the scanned files that does not declare the
    volatility it needs, with the guard against reading nothing of #main of
    check_doxygen_groups.py."""
    functions = 0
    files = 0
    failures = 0
    for pattern in SCANNED_GLOBS:
        for path in sorted(REPO_ROOT.glob(pattern)):
            if not path.is_file():
                continue
            files += 1
            count, findings = scan(path)
            functions += count
            rel = path.relative_to(REPO_ROOT).as_posix()
            for line, name, what in findings:
                print(f"{rel}:{line}: {name} {what}")
                failures += 1

    if not files or not functions:
        print("ERROR: check_sql_immutable read no CREATE FUNCTION; the globs "
              "are wrong.", file=sys.stderr)
        return 1
    if failures:
        print(f"\nERROR: {failures} of {functions} functions over {files} files "
              "do not declare the volatility they need.",
              file=sys.stderr)
        print("Declare the function LANGUAGE <C|SQL> IMMUTABLE STRICT PARALLEL "
              "SAFE. If its result changes with the session time zone, a table "
              "or a file, declare it STABLE and add it to STABLE_FUNCTIONS.",
              file=sys.stderr)
        return 1
    print(f"OK: {functions} functions over {files} files declare the "
          "volatility they need or return trigger.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
