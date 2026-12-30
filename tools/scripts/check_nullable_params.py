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

"""Check that every pointer argument of a public MEOS function states whether it
accepts NULL.

A pointer argument that accepts NULL carries the @nullable tag inside its own
@param entry, `@param[in] newjb New value @nullable`; on an output the tag states that
a caller may pass NULL to skip it. One without the tag must not
be NULL, and the function says so by validating it: `VALIDATE_NOT_NULL(ptr, ...)`,
a `VALIDATE_<TYPE>(ptr, ...)`, `ensure_not_null(ptr)` or an `ensure_valid_*` naming
it, in its own body or in the body of the function it hands the argument to. So:

- a tagged argument that is also validated states two contracts at once;
- an untagged argument the body tests against NULL accepts NULL without saying so;
- an untagged argument with no validation leaves its contract unstated.

An array of texts whose elements may be NULL carries @nullable_elements in the same
entry. The function reads such an element, itself or through a function it hands the
array to, a lifted one included, by testing it against NULL. So:

- an untagged array one of whose elements is so read accepts a NULL element without
  saying so;
- a tagged array none of whose elements is so read states what the code does not do.

The catalog of the bindings reads a @param entry by the name the installed header gives
the argument, so an entry stating a tag or an output names the argument as the header
does.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
BASELINE_PATH = REPO_ROOT / "tools" / "scripts" / "nullable_params_baseline.txt"

# The definition of a function and its return type, as check_error_sentinels.py
# reads them, a static one included since an argument is validated through it
FUNC_DEF = re.compile(r"^([a-z_][a-z0-9_]*)\s*\(")
RET_TYPE = re.compile(
    r"^(?:static\s+)?(?:inline\s+)?"
    r"((?:const\s+)?[A-Za-z_][A-Za-z0-9_]*(?:\s*\*+)?)\s*$")
# A public function, as check_error_sentinels.py tells one
PUBLIC_DOC = re.compile(r"@ingroup\s+meos_(?!internal)")
# An @param entry: its direction and the names it documents
PARAM = re.compile(r"@param\[([^\]]*)\]\s+(\w+(?:\s*,\s*\w+)*)")
# The tag, and a line that opens with it rather than ending a @param entry
TAG = re.compile(r"(?<![\w@])@nullable\b")
TAG_LINE = re.compile(r"^\s*\*\s*@nullable\b")
# What an @param entry states of its argument besides its description
STATED = re.compile(r"(?<![\w@])@(?:nullable|nullable_elements|freed|borrowed)\b")
# A function an installed header declares, with its arguments
DECLARATION = re.compile(r"^extern\s+[^;(){}]*?\b(\w+)\s*(\((?:[^()]|\([^()]*\))*\))\s*;",
                         re.M)
# A command Doxygen reads inside a paragraph, so a line opening with it
# continues the entry above rather than starting another
INLINE = re.compile(r"@(?:p|c|a|b|e|em|ref|link)\b")
# The tag of an array whose elements may be NULL, and a line that opens with it
ELEMENTS_TAG = re.compile(r"(?<![\w@])@nullable_elements\b")
ELEMENTS_LINE = re.compile(r"^\s*\*\s*@nullable_elements\b")
# A test of an element of an array against NULL, and the one that raises, beside
# #NULL_TEST and #REFUSAL, which read the argument itself
ELEMENT_TEST = (r"(?:!\s*{0}\[[^\]]+\](?!\s*(?:->|\[))|\b{0}\[[^\]]+\]\s*[=!]=\s*NULL\b"
                r"|\bif\s*\(\s*{0}\[[^\]]+\]\s*\)|\b{0}\[[^\]]+\]\s*\?)")
ELEMENT_REFUSAL = (r"\bif\s*\(\s*(?:!\s*{0}\[[^\]]+\]|{0}\[[^\]]+\]\s*==\s*NULL)\s*\)"
                   r"\s*\{{?\s*meos_error\s*\(")
# The function a lifted call names, and the array it is given
LIFTED = re.compile(r"&\s*([a-z_][a-z0-9_]*)\b")
# The prose form the tag replaces
PROSE = re.compile(r"may be\s+`?NULL`?|can be\s+`?NULL`?|`?NULL`?\s+is allowed",
                   re.I)
# A validation stating that an argument must not be NULL: the argument is one of
# the arguments of the macro or of ensure_not_null. An ensure_valid_* function is
# read through its own definition, as any function an argument is handed to, since
# one of them may test an argument against NULL and accept it
VALIDATOR = re.compile(r"\b(VALIDATE_[A-Z0-9_]+|ensure_not_null)\s*\(")
# A test of an argument against NULL that answers instead of refusing it
NULL_TEST = (r"(?:!\s*{0}\b(?!\s*->)|\b{0}\s*[=!]=\s*NULL\b|\bNULL\s*[=!]=\s*{0}\b"
             r"|\bif\s*\(\s*{0}\s*\)|\b{0}\s*(?:&&|\?))")
# A test of an argument against NULL that raises, the guard VALIDATE_NOT_NULL expands
# to, written out
REFUSAL = (r"\bif\s*\(\s*(?:!\s*{0}|{0}\s*==\s*NULL)\s*\)\s*\{{?\s*"
           r"meos_error\s*\(")
CALL = re.compile(r"\b([a-z_][a-z0-9_]*)\s*\(")


def call_args(text: str, start: int) -> list[str]:
    """Return the arguments of the call whose opening parenthesis is at start,
    split at the commas of its own depth, the parameter reading #scan of
    check_error_sentinels.py has no need for."""
    depth, cur, out = 0, [], []
    for ch in text[start:]:
        if ch == "(":
            depth += 1
            if depth == 1:
                continue
        elif ch == ")":
            depth -= 1
            if depth == 0:
                out.append("".join(cur).strip())
                return out
        elif ch == "," and depth == 1:
            out.append("".join(cur).strip())
            cur = []
            continue
        cur.append(ch)
    return out


def bare(expr: str) -> str:
    """The identifier an argument expression passes, a cast stripped, else ''."""
    expr = re.sub(r"^\(\s*[^()]*\)\s*", "", expr.strip())
    return expr if re.fullmatch(r"[A-Za-z_]\w*", expr) else ""


def params_of(lines: list[str], i: int) -> list[tuple[str, str]]:
    """Return the (type, name) of the parameters of the definition at line i,
    beside #scan of check_error_sentinels.py, which reads none."""
    sig = []
    k = i
    while k < len(lines):
        sig.append(lines[k])
        if ")" in lines[k]:
            break
        k += 1
    text = " ".join(sig)
    inner = text[text.index("(") + 1:text.rindex(")")]
    out = []
    for part in inner.split(","):
        # UNUSED, an attribute after the name, is not the name
        part = re.sub(r"\s+UNUSED$", "", part.strip())
        m = re.match(r"^(.*?)(\w+)\s*(\[\s*\])?$", part)
        if not m or part == "void":
            continue
        out.append((m.group(1).strip() + ("*" if m.group(3) else ""), m.group(2)))
    return out


def entries_of(doc: list[str]) -> dict[str, tuple[str, str]]:
    """Return, for each name a @param entry documents, its direction and the text
    of the entry, continuation lines included, the way #scan of
    check_error_sentinels.py joins a doxygen block's continuations."""
    out = {}
    current = None
    for dl in doc:
        body = dl.strip().lstrip("*").strip()
        m = PARAM.search(dl)
        if m:
            current = (m.group(1).replace(" ", ""),
                       [s.strip() for s in m.group(2).split(",")])
            for name in current[1]:
                out[name] = (current[0], body)
        elif body.startswith("@") and not INLINE.match(body):
            current = None
        elif current is not None:
            for name in current[1]:
                out[name] = (current[0], out[name][1] + " " + body)
    return out


def definitions(path: Path, rel: str) -> tuple[list[dict], list[tuple[str, str]]]:
    """Return the function definitions of one source file, read as #scan of
    check_error_sentinels.py reads them, with what each states about its pointer
    arguments, and the misplaced tags of the file."""
    lines = path.read_text(errors="ignore").splitlines()
    misplaced = [(f"{rel}\t@nullable line\t{ln.strip()}",
                  f"{rel}:{i + 1}: @nullable ends the @param entry of the "
                  f"argument it qualifies, never a line of its own")
                 for i, ln in enumerate(lines) if TAG_LINE.match(ln)]
    misplaced += [(f"{rel}\t@nullable_elements line\t{ln.strip()}",
                   f"{rel}:{i + 1}: @nullable_elements ends the @param entry of the "
                   f"array it qualifies, never a line of its own")
                  for i, ln in enumerate(lines) if ELEMENTS_LINE.match(ln)]
    defs = []
    for i, line in enumerate(lines):
        m = FUNC_DEF.match(line)
        if not m or i == 0 or not RET_TYPE.match(lines[i - 1].strip()):
            continue
        static = lines[i - 1].strip().startswith("static")
        # the doxygen block sits above the return type
        doc = []
        j = i - 2
        while j >= 0 and not lines[j].lstrip().startswith("/**") and \
                not lines[j].startswith("}"):
            doc.append(lines[j])
            j -= 1
            if i - j > 60:
                break
        doc.reverse()
        # the body runs to the first line that closes it at column 0
        k = i
        while k < len(lines) and lines[k] != "{" and not lines[k].rstrip().endswith("{"):
            k += 1
        body = []
        k += 1
        while k < len(lines) and lines[k] != "}":
            body.append(lines[k])
            k += 1
        text = "\n".join(body)
        params = params_of(lines, i)
        entries = entries_of(doc)
        # the guarded arguments, each with the offset of its first guard in the body
        guarded, calls = {}, []
        for c in VALIDATOR.finditer(text):
            for a in call_args(text, c.end() - 1):
                guarded.setdefault(bare(a), c.start())
        # a refusal written out is a guard, and its test answers nothing
        testtext = text
        for _, n in params:
            refusal = REFUSAL.format(re.escape(n))
            r = re.search(refusal, text)
            if r:
                guarded[n] = min(guarded.get(n, r.start()), r.start())
                testtext = re.sub(refusal, "meos_error(", testtext)
        for c in CALL.finditer(text):
            if VALIDATOR.match(text, c.start()):
                continue
            for pos, a in enumerate(call_args(text, c.end() - 1)):
                if bare(a):
                    calls.append((bare(a), c.group(1), pos, c.start()))
        defs.append({
            "rel": rel, "line": i + 1, "name": m.group(1), "static": static,
            "public": not static and bool(PUBLIC_DOC.search("\n".join(doc))),
            "params": params, "entries": entries, "guarded": guarded,
            "calls": calls, "text": text, "testtext": testtext})
    return defs, misplaced


def is_text_array(ctype: str) -> bool:
    """Whether a parameter type, as #params_of answers it, is an array of texts."""
    return re.sub(r"\s+|\bconst\b", "", ctype) == "text**"


def element_readers(by_name: dict[str, dict]) -> dict[str, set[str]]:
    """Return, for each function, its arrays of texts one of whose elements may be
    NULL: the function tests the element against NULL without raising, or hands the
    array to a function that does, closed over the calls as the validators of #collect
    are. A lifted function receives the array as a Datum and is named by its address,
    so the array reaches every array of texts of the functions that one calls."""
    reads = {name: set() for name in by_name}
    arrays = {name: [n for t, n in d["params"] if is_text_array(t)]
              for name, d in by_name.items()}
    for name, d in by_name.items():
        for n in arrays[name]:
            text = re.sub(ELEMENT_REFUSAL.format(re.escape(n)), "meos_error(", d["text"])
            if re.search(ELEMENT_TEST.format(re.escape(n)), text):
                reads[name].add(n)

    def lifted_reads(d, n):
        """Whether d hands n as a Datum to a lifted function that reads its elements,
        the call #hands_to_validator of #collect does not follow."""
        if not re.search(r"\bPointerGetDatum\(\s*" + re.escape(n) + r"\s*\)", d["text"]):
            return False
        return any(reads.get(callee)
                   for f in LIFTED.findall(d["text"]) if f in by_name
                   for callee in CALL.findall(by_name[f]["text"]))

    changed = True
    while changed:
        changed = False
        for name, d in by_name.items():
            for n in arrays[name]:
                if n in reads[name]:
                    continue
                handed = any(
                    arg == n and callee in by_name and
                    pos < len(by_name[callee]["params"]) and
                    by_name[callee]["params"][pos][1] in reads[callee]
                    for arg, callee, pos, _ in d["calls"])
                if handed or lifted_reads(d, n):
                    reads[name].add(n)
                    changed = True
    return reads


def element_findings(defs: list[dict]) -> list[tuple[str, str]]:
    """Return every public function whose @nullable_elements tags disagree with the
    elements it reads (#element_readers), as #collect does for @nullable."""
    by_name = {}
    for d in defs:
        by_name.setdefault(d["name"], d)
    reads = element_readers(by_name)
    findings = []
    for d in defs:
        if not d["public"]:
            continue
        rel, line, name = d["rel"], d["line"], d["name"]
        for ctype, arg in d["params"]:
            direction, entry = d["entries"].get(arg, ("in", ""))
            tagged = bool(ELEMENTS_TAG.search(entry))
            read = is_text_array(ctype) and direction == "in" and arg in reads[name]
            if tagged and not read:
                findings.append((f"{rel}\t{name}\t{arg} elements tagged unread",
                                 f"{rel}:{line}: {name}() tags {arg} "
                                 f"@nullable_elements and reads no NULL element"))
            elif read and not tagged:
                findings.append((f"{rel}\t{name}\t{arg} elements read untagged",
                                 f"{rel}:{line}: {name}() reads a NULL element of "
                                 f"{arg}: end its @param entry with "
                                 f"@nullable_elements"))
    return findings


def declared_params(root: Path) -> dict[str, set[str]]:
    """Return the names an installed header gives the arguments of each function, a
    comment left out, as #params_of answers those of a definition."""
    out = {}
    for path in sorted(root.glob("meos/include/meos*.h")):
        text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", path.read_text(errors="ignore"),
                      flags=re.S)
        for m in DECLARATION.finditer(text):
            args = [re.search(r"\(\s*\*\s*(\w+)\s*\)|(\w+)\s*(?:\[[^\]]*\]\s*)*$", a)
                    for a in call_args(m.group(2), 0)]
            out[m.group(1)] = {a.group(1) or a.group(2) for a in args if a}
    return out


def name_findings(defs: list[dict], declared: dict[str, set[str]]) -> list[tuple[str, str]]:
    """Return each @param entry that states a tag or an output of an argument the
    installed header names otherwise, beside #element_findings."""
    out = []
    for d in defs:
        if not d["public"] or d["name"] not in declared:
            continue
        for arg, (direction, entry) in d["entries"].items():
            if arg in declared[d["name"]] or not ("out" in direction or STATED.search(entry)):
                continue
            out.append((f"{d['rel']}\t{d['name']}\t{arg} named otherwise in the header",
                        f"{d['rel']}:{d['line']}: {d['name']}() documents {arg}, which its "
                        f"declaration in the installed header names otherwise"))
    return out


def collect(root: Path) -> list[tuple[str, str]]:
    """Return every finding under meos/src and pgtypes, where the public MEOS
    functions are defined, as #collect of check_error_sentinels.py does under
    meos/src. An argument counts as validated where the function validates it at
    entry, or hands it, ONE call deep, to a function that does; an ensure_* validator
    counts through the validators it is built from, since a pair validator is the
    canonical guard of an external function, and one defined static inline in a
    header, outside these sources, counts for the arguments it is given. A deeper
    delegation is not credited, as it may reach a guard of another argument."""
    defs, findings = [], []
    for path in sorted(list(root.glob("meos/src/**/*.c")) +
                       list(root.glob("pgtypes/**/*.c"))):
        d, mis = definitions(path, str(path.relative_to(root)))
        defs += d
        findings += mis
    by_name = {}
    for d in defs:
        by_name.setdefault(d["name"], d)
    def accepts(d, n, at):
        """Whether d tests n against NULL before offset at of its body, where it
        first refuses n, or anywhere when nothing refuses it, as #hands_to_validator
        reads one argument of one definition: a test behind the refusal never sees
        NULL, so it states nothing about the argument."""
        return any(at is None or t.start() < at
                   for t in re.finditer(NULL_TEST.format(re.escape(n)), d["text"]))

    # a parameter the function tests against NULL before refusing it is one it
    # accepts NULL for, whatever it validates afterwards
    tested = {d["name"]: {n for _, n in d["params"] if accepts(d, n, d["guarded"].get(n))}
              for d in defs}
    # where each argument is first handed to a validator, one call deep
    via = {d["name"]: {} for d in defs}
    valid = {d["name"]: {n for _, n in d["params"]
                         if n in d["guarded"] and n not in tested[d["name"]]}
             for d in defs}

    def hands_to_validator(arg, callee, pos):
        """Whether handing an argument to callee at pos validates it, a call that
        #collect of check_error_sentinels.py, the nearest routine, does not follow."""
        c = by_name.get(callee)
        if c is None:
            return callee.startswith("ensure_")
        return pos < len(c["params"]) and c["params"][pos][1] in valid[callee]

    # the validators, closed over the validators they call
    changed = True
    while changed:
        changed = False
        for d in defs:
            if not d["name"].startswith("ensure_"):
                continue
            for arg, callee, pos, off in d["calls"]:
                at = min(off, d["guarded"].get(arg, off))
                if callee.startswith("ensure_") and arg not in valid[d["name"]] and \
                        not accepts(d, arg, at) and \
                        hands_to_validator(arg, callee, pos):
                    valid[d["name"]].add(arg)
                    via[d["name"]].setdefault(arg, off)
                    changed = True
    # every other function: its own guard, or one call deep
    for d in defs:
        if d["name"].startswith("ensure_"):
            continue
        for arg, callee, pos, off in d["calls"]:
            at = min(off, d["guarded"].get(arg, off))
            if not accepts(d, arg, at) and hands_to_validator(arg, callee, pos):
                valid[d["name"]].add(arg)
                via[d["name"]].setdefault(arg, off)
    for d in defs:
        if not d["public"]:
            continue
        rel, line, name = d["rel"], d["line"], d["name"]
        for ctype, arg in d["params"]:
            direction, entry = d["entries"].get(arg, ("in", ""))
            tagged = bool(TAG.search(entry))
            # an output, which a caller may pass as NULL to skip, states it as an
            # input does
            if "*" not in ctype:
                continue
            if PROSE.search(entry):
                findings.append((f"{rel}\t{name}\t{arg} prose",
                                 f"{rel}:{line}: {name}() states in prose that "
                                 f"{arg} accepts NULL: end its @param entry "
                                 f"with @nullable"))
                continue
            validated = arg in valid[name]
            # a validation behind a test of the argument against NULL does not
            # refuse NULL: the test answers for it first; a test behind the
            # validation never sees NULL
            refused = [x for x in (d["guarded"].get(arg), via[name].get(arg))
                       if x is not None]
            tested = accepts(d, arg, min(refused)) if validated and refused else \
                bool(re.search(NULL_TEST.format(re.escape(arg)), d["testtext"]))
            if tagged and validated and not tested:
                findings.append((f"{rel}\t{name}\t{arg} tagged and validated",
                                 f"{rel}:{line}: {name}() tags {arg} @nullable "
                                 f"and validates that it is not NULL"))
            elif not tagged and not validated and tested:
                findings.append((f"{rel}\t{name}\t{arg} tested untagged",
                                 f"{rel}:{line}: {name}() tests {arg} against "
                                 f"NULL: end its @param entry with @nullable"))
            elif not tagged and not validated:
                findings.append((f"{rel}\t{name}\t{arg} unstated",
                                 f"{rel}:{line}: {name}() neither tags {arg} "
                                 f"@nullable nor validates that it is not NULL"))
    return findings + element_findings(defs) + name_findings(defs, declared_params(root))


def main() -> int:
    """Check the tree against the baseline, as #main of check_error_sentinels.py
    does."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rebaseline", action="store_true",
                        help="write the current findings as the new baseline")
    parser.add_argument("--report", action="store_true",
                        help="print every finding, baselined ones included")
    args = parser.parse_args()
    findings = collect(REPO_ROOT)

    if args.rebaseline:
        header = ("# Findings of tools/scripts/check_nullable_params.py that are\n"
                  "# grandfathered in, keyed by file, function and argument so\n"
                  "# that an edit above a finding does not read as a new one.\n"
                  "# The list only shrinks: a new finding fails the check.\n"
                  "# Regenerate with --rebaseline after a fix.\n")
        BASELINE_PATH.write_text(header + "\n".join(sorted(k for k, _ in findings))
                                 + "\n")
        print(f"wrote {len(findings)} finding(s) to "
              f"{BASELINE_PATH.relative_to(REPO_ROOT)}")
        return 0
    if args.report:
        for _, text in findings:
            print(text)
        print(f"{len(findings)} finding(s)")
        return 0

    baseline = set()
    if BASELINE_PATH.exists():
        baseline = {ln for ln in BASELINE_PATH.read_text().splitlines()
                    if ln and not ln.startswith("#")}
    new = [text for key, text in findings if key not in baseline]
    if new:
        print("Every pointer argument of a public MEOS function either ends its "
              "@param entry with @nullable or is validated not NULL, and an entry "
              "names its argument as the installed header does:\n")
        for text in new:
            print(text)
        return 1
    stale = sorted(baseline - {key for key, _ in findings})
    if stale:
        print(f"{len(stale)} baselined finding(s) no longer occur. "
              f"Run --rebaseline after a fix to shrink the baseline:\n")
        for key in stale:
            print(key)
    print(f"nullable-params: clean ({len(baseline)} baselined).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
