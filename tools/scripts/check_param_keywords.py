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

"""Check that no parameter of a public MEOS function is named by a keyword
of a binding language.

Why
---
Every binding of MEOS is generated from the catalog, which takes each
parameter name from the prototype in the public headers. A name that is a
keyword in the language of a binding, `ref` in C# or `box` in Rust, can be
emitted there only escaped or mangled (`@ref`, `ref_`, `r#box`), each
generator in its own way, so that a user of one binding meets a name no
other binding gives. A name free in every language is emitted by every
generator as it is, as chapter 18 of the manual makes each portable SQL name
free in every engine.

The check therefore states one thing: no parameter of an extern prototype of
a public header, meos/include/meos*.h, is a keyword of C#, Go, Rust, Python,
Java or JavaScript.

Scope
-----
The public headers are the ones installed and read by the catalog. A
parameter is read as the last identifier of its declaration, the way
#declarator_names of check_typedef_sites.py reads a declarator, after the
comments are blanked by #strip_comments of the same script.
"""

from __future__ import annotations

import keyword
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_typedef_sites import strip_comments  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent.parent

KEYWORDS = {
  "C#": set("abstract as base bool break byte case catch char checked class "
    "const continue decimal default delegate do double else enum event "
    "explicit extern false finally fixed float for foreach goto if implicit "
    "in int interface internal is lock long namespace new null object "
    "operator out override params private protected public readonly ref "
    "return sbyte sealed short sizeof stackalloc static string struct switch "
    "this throw true try typeof uint ulong unchecked unsafe ushort using "
    "virtual void volatile while".split()),
  "Go": set("break case chan const continue default defer else fallthrough "
    "for func go goto if import interface map package range return select "
    "struct switch type var".split()),
  "Rust": set("as break const continue crate else enum extern false fn for "
    "if impl in let loop match mod move mut pub ref return self Self static "
    "struct super trait true type unsafe use where while async await dyn "
    "abstract become box do final macro override priv typeof unsized "
    "virtual yield try".split()),
  "Python": set(keyword.kwlist),
  "Java": set("abstract assert boolean break byte case catch char class "
    "const continue default do double else enum extends final finally float "
    "for goto if implements import instanceof int interface long native new "
    "package private protected public return short static strictfp super "
    "switch synchronized this throw throws transient try void volatile while "
    "true false null var record yield".split()),
  "JavaScript": set("break case catch class const continue debugger default "
    "delete do else export extends false finally for function if import in "
    "instanceof new null return super switch this throw true try typeof var "
    "void while with yield let static enum await implements package "
    "protected interface private public arguments eval".split()),
}

PROTOTYPE = re.compile(r"extern\s+[^;{]*?\b(\w+)\s*\(([^;]*?)\)\s*;", re.S)


def parameters(plist: str) -> list[str]:
  """Return the names a parameter list declares, split at the commas outside
  brackets"""
  depth, cur, parts = 0, "", []
  for ch in plist:
    if ch in "([":
      depth += 1
    elif ch in ")]":
      depth -= 1
    if ch == "," and depth == 0:
      parts.append(cur)
      cur = ""
    else:
      cur += ch
  parts.append(cur)
  names = []
  for part in parts:
    part = re.sub(r"\[.*?\]", "", part).strip()
    m = re.search(r"(\w+)\s*$", part)
    if m and part not in ("void", "..."):
      names.append(m.group(1))
  return names


def collect(root: Path) -> list[str]:
  """Return one line per parameter named by a keyword of a binding language"""
  found = []
  for path in sorted((root / "meos/include").glob("meos*.h")):
    text = strip_comments(path.read_text(encoding="utf-8"))
    for m in PROTOTYPE.finditer(text):
      line = text.count("\n", 0, m.start()) + 1
      for name in parameters(m.group(2)):
        langs = [lang for lang, words in KEYWORDS.items() if name in words]
        if langs:
          found.append(f"{path.relative_to(root)}:{line}: {m.group(1)}() "
            f"parameter `{name}` is a keyword of {', '.join(langs)}")
  return found


def main() -> int:
  found = collect(REPO_ROOT)
  if found:
    print("A parameter of a public MEOS function is named by a keyword of a "
      "binding language, which the binding can emit only escaped or mangled; "
      "rename it in MEOS:\n")
    for line in found:
      print("  " + line)
    return 1
  print("param-keywords: clean (no public parameter is a keyword of C#, Go, "
    "Rust, Python, Java or JavaScript).")
  return 0


if __name__ == "__main__":
  sys.exit(main())
