#!/usr/bin/env bash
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

#
# Reject int64_t / uint64_t in MobilityDB public-facing headers, and
# every other <stdint.h> integer spelling in the MEOS API headers.
#
# Why
# ---
# PostgreSQL's c.h provides the integer typedefs int8 to int64 and uint8
# to uint64 that the rest of the codebase uses uniformly. The MEOS API
# headers, meos/include/meos*.h, the headers every binding reads through
# the MEOS-API catalog, spell an integer of every width by its PostgreSQL
# name, so a slot reads one name per width in every header and every
# binding. The C99 stdint.h spellings resolve to the same underlying
# types as PG's aliases on every supported platform for 8 / 16 / 32 bits,
# so there the rule is one of regularity.
#
# The 64-bit case is different. On Linux glibc (LP64) int64_t is
# typed as 'long int' which matches PG's int64. On macOS Darwin libc
# (also LP64) int64_t is typed as 'long long int' while PG's int64
# stays 'long int'. Both are 64 bits and ABI-identical on the wire,
# but the C type system considers 'long int' and 'long long int' as
# distinct on macOS, so a function declared with int64_t in a header
# and defined with int64 in the implementation emits 'conflicting
# types' on macOS / Clang -- silently fine on Linux because the
# spellings resolve to the same type there.
#
# That exact mix breaks the build on macOS / PG 17 when a header
# declares a signature with int64_t while the implementation uses
# int64 (or vice versa). Keeping the 64-bit spellings consistent at
# the header / implementation boundary prevents that regression.
#
# Scope
# -----
# Headers under:
#   meos/include/          -- MEOS standalone API surface
#   mobilitydb/pg_include/ -- MobilityDB extension internal headers
#
# Vendored trees (mobilitydb/postgis, pgtypes) are intentionally
# excluded -- those follow upstream conventions and are touched only
# when syncing from upstream PostGIS / PostgreSQL.
#
# Implementation files (meos/src, mobilitydb/src) are not scanned --
# stdint types may legitimately appear in printf format specifiers,
# hash seeds, and isolated locals where they are well-contained.

set -euo pipefail

# The PG aliases are defined from the C99 types in the vendored pgtypes/c.h and in
# pgtypes/pg_basetypes.h, with the same declarations, and nowhere else, which
# tools/scripts/check_typedef_sites.py verifies. Both spell int64 as
# `typedef int64_t int64`: int64_t is the only spelling that resolves to the same
# 64-bit type on EVERY platform (long int on Linux LP64, long long on Windows LLP64
# and macOS), whereas a hardcoded `long int` is 32-bit on Windows. Both sit under
# pgtypes/, which this check does not scan. The ban covers all API signatures, which
# use the int64 / uint64 aliases.
violations=$(grep -rEn '\bu?int64_t\b' \
  meos/include \
  mobilitydb/pg_include \
  2>/dev/null || true)

if [ -n "$violations" ]; then
  cat >&2 <<'EOF'
ERROR: int64_t / uint64_t found in MobilityDB public headers.

Use int64 / uint64 (PostgreSQL convention) instead. Reason: macOS
toolchains type int64_t as 'long long int' while PG types int64 as
'long int' -- both are 64 bits but the C type system treats them as
distinct, producing 'conflicting types' diagnostics when a header
declaration and an implementation disagree on which spelling to use.

Offending lines:
EOF
  echo "$violations" >&2
  exit 1
fi

# Below 64 bits the API headers use the PostgreSQL names as well. The
# headers spliced into them from other libraries, postgis_ext_defs.in.h and
# h3_ext_defs.in.h, keep the spelling of the library they state.
narrow=$(grep -En '\bu?int(8|16|32)_t\b' meos/include/meos*.h 2>/dev/null || true)

if [ -n "$narrow" ]; then
  cat >&2 <<'EOF'
ERROR: a <stdint.h> integer spelling found in the MEOS API headers.

Use the PostgreSQL name of its width instead: int8, int16, int32, uint8,
uint16 or uint32, as int64 and uint64 are used for 64 bits.

Offending lines:
EOF
  echo "$narrow" >&2
  exit 1
fi

echo "OK: no int64_t / uint64_t in MobilityDB public headers."
echo "OK: the MEOS API headers spell every integer by its PostgreSQL name."
