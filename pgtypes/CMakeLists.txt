# PostgreSQL Types

include(CheckCSourceCompiles)
include(CheckIncludeFile)
include(CheckStructHasMember)
include(CheckSymbolExists)
include(CheckTypeSize)

# ---------------------------------------------------------------------------
# Detect whether the system declares BSD string helpers natively (macOS does,
# glibc does not). The generated pg_config.h consumes these values.
# ---------------------------------------------------------------------------
check_symbol_exists(strlcat "string.h" HAS_STRLCAT)
check_symbol_exists(strlcpy "string.h" HAS_STRLCPY)
if(HAS_STRLCAT)
  set(HAVE_DECL_STRLCAT 1)
else()
  set(HAVE_DECL_STRLCAT 0)
endif()
if(HAS_STRLCPY)
  set(HAVE_DECL_STRLCPY 1)
else()
  set(HAVE_DECL_STRLCPY 0)
endif()

# ---------------------------------------------------------------------------
# Platform sizes / alignments / ABI-derived types.
#
# These mirror what PG's own autoconf computes; they appear as @VAR@
# placeholders in pgtypes/pg_config.h.in and have to be substituted at
# configure time, otherwise the generated header lands with empty
# `#define SIZEOF_LONG` lines and downstream `#if SIZEOF_LONG == 8`
# checks fail to parse.
# ---------------------------------------------------------------------------
check_type_size("void *"    SIZEOF_VOID_P)
check_type_size("size_t"    SIZEOF_SIZE_T)
check_type_size("long"      SIZEOF_LONG)
check_type_size("long long" SIZEOF_LONG_LONG)

# Pick the canonical 64-bit type and printf modifier for the host ABI.
#   * LP64 (Linux/macOS/*BSD x86_64, ARM64) — long is 64 bits, modifier "l".
#   * LLP64 (Windows MSYS2/MinGW x86_64) — long is 32 bits; use long long.
# Also set HAVE_LONG_INT_64 / HAVE_LONG_LONG_INT_64 so the matching
# `#cmakedefine` lines in pg_config.h.in expand correctly (c.h's
# `#if SIZEOF_LONG == 8 / #elif SIZEOF_LONG_LONG == 8` chain depends
# on this for non-LP64 platforms).
if(SIZEOF_LONG EQUAL 8)
  set(PG_INT64_TYPE "long int")
  set(INT64_MODIFIER "\"l\"")
  set(HAVE_LONG_INT_64 1)
else()
  set(PG_INT64_TYPE "long long int")
  set(INT64_MODIFIER "\"ll\"")
  set(HAVE_LONG_LONG_INT_64 1)
endif()

# Standard alignments — identical across LP64 and LLP64 ABIs except ALIGNOF_LONG.
set(ALIGNOF_SHORT 2)
set(ALIGNOF_INT 4)
set(ALIGNOF_DOUBLE 8)
if(SIZEOF_LONG EQUAL 8)
  set(ALIGNOF_LONG 8)
else()
  set(ALIGNOF_LONG 4)
endif()
set(MAXIMUM_ALIGNOF 8)

# 128-bit integer type (GCC/Clang extension). Used by int128 fast paths in
# numeric/timestamp arithmetic. If the compiler doesn't support it the
# `#cmakedefine` lines in pg_config.h.in collapse to `/* #undef ... */`.
check_c_source_compiles("__int128 v = 0; int main(void){return 0;}" HAVE_INT128)
if(HAVE_INT128)
  set(PG_INT128_TYPE "__int128")
  set(ALIGNOF_PG_INT128_TYPE 16)
endif()

# ---------------------------------------------------------------------------
# Compiler and C library features. Where one is missing, PostgreSQL falls back
# to portable code, which is slower, and checks less at compile time.
# WORDS_BIGENDIAN comes from the root CMakeLists.txt.
# ---------------------------------------------------------------------------
check_c_source_compiles("int main(void) { return __builtin_bswap16(1); }"
  HAVE__BUILTIN_BSWAP16)
check_c_source_compiles("int main(void) { return __builtin_bswap32(1); }"
  HAVE__BUILTIN_BSWAP32)
check_c_source_compiles("int main(void) { return (int) __builtin_bswap64(1); }"
  HAVE__BUILTIN_BSWAP64)
check_c_source_compiles("int main(void) { return __builtin_clz(1u); }"
  HAVE__BUILTIN_CLZ)
check_c_source_compiles("int main(void) { return __builtin_ctz(1u); }"
  HAVE__BUILTIN_CTZ)
check_c_source_compiles("int main(void) { return __builtin_popcount(1u); }"
  HAVE__BUILTIN_POPCOUNT)
check_c_source_compiles("int main(void) { __builtin_unreachable(); }"
  HAVE__BUILTIN_UNREACHABLE)
check_c_source_compiles(
  "int main(void) { int r; return __builtin_add_overflow(1, 1, &r); }"
  HAVE__BUILTIN_OP_OVERFLOW)
check_c_source_compiles(
  "int main(void) { return __builtin_types_compatible_p(int, long); }"
  HAVE__BUILTIN_TYPES_COMPATIBLE_P)
check_c_source_compiles("int main(void) { _Static_assert(1, \"\"); return 0; }"
  HAVE__STATIC_ASSERT)
check_include_file(strings.h HAVE_STRINGS_H)
check_symbol_exists(strtoll "stdlib.h" HAVE_STRTOLL)
check_struct_has_member("struct tm" tm_zone "time.h" HAVE_STRUCT_TM_TM_ZONE)
# The spelling GCC, Clang and MSVC all take, in C and in C++
set(pg_restrict __restrict)

# ---------------------------------------------------------------------------
# PostgreSQL constants — fixed by the upstream source we've imported here.
# Values mirror PG 18's defaults.
# ---------------------------------------------------------------------------
set(BLCKSZ 8192)
set(XLOG_BLCKSZ 8192)
set(NAMEDATALEN 64)
set(MEMSET_LOOP_LIMIT 1024)
set(PG_MAJORVERSION 18)

# `gnu_printf` gives GCC format-string checking for the %z, %lld extensions PG
# uses (needed on MinGW, where the default `printf` archetype has MS semantics).
# Clang does not support the `gnu_printf` archetype (it warns
# `-Wignored-attributes`) and its plain `printf` archetype already understands
# these C99 modifiers, so use `printf` everywhere except real GCC.
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
  set(PG_PRINTF_ATTRIBUTE gnu_printf)
else()
  set(PG_PRINTF_ATTRIBUTE printf)
endif()

configure_file(pg_config.h.in pg_config.h @ONLY)
include_directories(SYSTEM "${CMAKE_SOURCE_DIR}/pgtypes")
include_directories(SYSTEM "${CMAKE_BINARY_DIR}/pgtypes")

# Native Windows MSVC has no <dirent.h>; put the vendored win32_msvc shim header
# on the include path so the MEOS code that includes <dirent.h> (pgfnames.c,
# pgtz.c, ...) resolves it. MinGW ships its own, so this is MSVC-only.
if(WIN32 AND MSVC)
  include_directories(SYSTEM "${CMAKE_SOURCE_DIR}/pgtypes/port/win32_msvc")
endif()

# When building the MobilityDB extension (MEOS=OFF) on Windows or macOS, the
# pgtypes "frontend"-style files duplicate symbols that the postgres backend
# already provides (palloc, pg_strncasecmp, pg_snprintf, enlargeStringInfo,
# pg_strtoint32, session_timezone, etc.).
#
#   * Windows: linking both yields multiple-definition errors. With my fix the
#     duplicates are dropped and libpostgres' import stubs satisfy the calls.
#   * macOS: link succeeds (pgtypes' definitions just live in the dylib) but
#     unlike glibc, dyld does NOT perform symbol interposition by default, so
#     the dylib's local palloc (which uses malloc) is used, and the backend
#     later pfree's blocks it didn't allocate -> SIGABRT.
#   * Linux glibc handles this via symbol interposition (RTLD_GLOBAL extension
#     loading), so we still ship those files there.
#
# The few conflicting functions inside varlena.c / timestamp.c (which also host
# unique helpers used by MobilityDB) are instead gated with `#if MEOS`: their
# clean-named bodies are compiled only into standalone libmeos, and the
# extension build (MEOS=OFF, all platforms) resolves them against the backend's
# exported symbols. localtime.c's extension-only meos_ensure_timezone() stub is
# the one body still keyed on PG_EXT_NO_BACKEND_DUPS.
if((WIN32 OR APPLE) AND NOT MEOS)
  set(PGTYPES_EXT_NO_BACKEND_DUPS TRUE)
  add_definitions(-DPG_EXT_NO_BACKEND_DUPS=1)
else()
  set(PGTYPES_EXT_NO_BACKEND_DUPS FALSE)
endif()

# The time zone database. Standalone MEOS carries its own, compiled from the
# tzdata.zi of the PostgreSQL release it tracks (timezone/tzdata_embedded.c),
# as PostgreSQL carries the zone files it compiles from the same source: it
# reads the same zones on every platform, with or without a zone directory on
# the host. An explicit -DMEOS_TZDATA_DIR makes it read the zone files of that
# directory instead, as PostgreSQL's --with-system-tzdata does. The extension
# build reads the zones of the PostgreSQL server it runs in, from
# /usr/share/zoneinfo outside Windows.
if(MEOS_TZDATA_DIR)
  add_definitions(-DSYSTEMTZDIR="${MEOS_TZDATA_DIR}")
  message(STATUS "Directory of the time zone database: ${MEOS_TZDATA_DIR}")
elseif(MEOS)
  message(STATUS "Time zone database: compiled into the library")
elseif(NOT WIN32)
  add_definitions(-DSYSTEMTZDIR="/usr/share/zoneinfo")
  message(STATUS "Directory of the time zone database: /usr/share/zoneinfo")
endif()

# Create an empty list that contains the source files of the pgtypes library.
# The subdirectories below will append its source files to the list.
set(PGTYPES_SOURCES "")

add_subdirectory(access)
add_subdirectory(catalog)
add_subdirectory(common)
# pgtypes/libpq pulls in BSD socket headers (<netinet/in.h>, <netdb.h>)
# that don't exist in MSYS2/MinGW's UCRT64 toolchain. The MEOS-side
# code that consumes JSON paths uses jsonpath grammar from
# pgtypes/utils, not libpq, so libpq is unnecessary on Windows.
if(NOT WIN32)
  add_subdirectory(libpq)
endif()
# The vendored PostgreSQL node helpers (list/copy/equal/...) and regex engine
# duplicate symbols the PostgreSQL backend already provides. The MobilityDB
# extension requires PostgreSQL 18, whose backend exposes them, so it resolves
# these against the server (at load on Linux/macOS, against libpostgres.a on
# Windows). Only the standalone MEOS library, which has no server, needs the
# vendored copies; building them into the extension causes a multiple-definition
# link failure on the statically-linked MinGW/UCRT64 toolchain.
if(MEOS)
  add_subdirectory(nodes)
endif()
add_subdirectory(parser)
add_subdirectory(port)
if(MEOS)
  add_subdirectory(regex)
endif()
add_subdirectory(timezone)
add_subdirectory(utils)

# Compile the source files once, as an object library, so that the archive
# below and a self-contained static libmeos (meos/CMakeLists.txt) can both
# consume the same objects without compiling them twice. The archive keeps the
# name and the contents it has always had, so every existing consumer — the
# MobilityDB extension and the shared libmeos — links exactly as before.
add_library(pgtypes_objects OBJECT ${PGTYPES_SOURCES})

# In the extension build the functions and variables pgtypes shares with the
# backend bind to the backend's, which the server initializes (its settings,
# its time zone, its memory contexts), so these objects keep the default
# visibility the hidden preset of the extension build would otherwise remove
if(NOT MEOS)
  set_property(TARGET pgtypes_objects PROPERTY C_VISIBILITY_PRESET default)
endif()

# Create the list of object files
set(PGTYPES_OBJECTS "$<TARGET_OBJECTS:pgtypes_objects>")

# Define a static library for pgtypes
add_library(pgtypes STATIC ${PGTYPES_OBJECTS})

# The include directories go on both targets: the object library needs them to
# compile the sources, and the archive needs them to carry the same usage
# requirements to its consumers as it did when it owned the sources.
foreach(_pgtypes_target pgtypes_objects pgtypes)
  target_include_directories(${_pgtypes_target} PUBLIC "${CMAKE_SOURCE_DIR}/pgtypes")
  target_include_directories(${_pgtypes_target} PUBLIC "${CMAKE_BINARY_DIR}/pgtypes")
  # The pgtypes sources include the MEOS public headers (meos.h, meos_error.h,
  # meos_tls.h); expose meos/include on the target so they resolve from any
  # pgtypes subdirectory depth (a relative ../../meos/include path only resolved
  # for the depth-2 files and broke the standalone -DMEOS build of the others).
  target_include_directories(${_pgtypes_target} PUBLIC "${CMAKE_SOURCE_DIR}/meos/include")
endforeach()

