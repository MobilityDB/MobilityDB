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

#-------------------------------------
# MEOS CMake file
#-------------------------------------

message(STATUS "-------------------------")
message(STATUS "Building the MEOS library")
message(STATUS "-------------------------")

# Set the version and name of the MEOS library
set(MEOS_LIB_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
set(MEOS_LIB_NAME "meos")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Option to show debug messages for analyzing the expandable data structures
option(DEBUG_EXPAND
  "Set DEBUG_EXPAND (default=OFF) to show debug messages for analyzing the
  expandable data structures
  "
  OFF
)

if(DEBUG_EXPAND)
  add_definitions(-DDEBUG_EXPAND=1)
  message(STATUS "Showing debug messages for expandable data structures")
endif()

#-----------------------------------------------------------------------------
# Install directories
#-----------------------------------------------------------------------------

if(MEOS)
  include(GNUInstallDirs)
  # The directory the data files of MEOS are installed into below, where the
  # library reads them unless the host names another file
  add_compile_definitions(MEOS_DATAROOTDIR="${CMAKE_INSTALL_FULL_DATAROOTDIR}")
endif()

#-----------------------------------------
# Set default PostgreSQL Version for MEOS
#-----------------------------------------

set(POSTGRESQL_VERSION_STRING "PostgreSQL 18.0")
set(POSTGRESQL_VERSION_NUMBER "180000")
set(POSTGRESQL_VERSION_MAJOR "18")
set(POSTGRESQL_VERSION_MINOR "0")

if (NOT MEOS)
  set(PG_MIN_MAJOR_VERSION "14")
  set(PG_MAX_MAJOR_VERSION "18")
  find_package(POSTGRESQL ${PG_MIN_MAJOR_VERSION} REQUIRED)
  if(NOT POSTGRES_VERSION VERSION_LESS PG_MAX_MAJOR_VERSION)
    message(FATAL_ERROR "Not supporting PostgreSQL ${POSTGRESQL_VERSION}")
  endif()

  include_directories(SYSTEM ${POSTGRESQL_INCLUDE_DIR})
  if(WIN32)
    include_directories(SYSTEM ${POSTGRESQL_INCLUDE_DIR}/port/win32)
    if(MSVC)
      include_directories(SYSTEM ${POSTGRESQL_INCLUDE_DIR}/port/win32_msvc/)
    endif()
    link_directories(${POSTGRESQL_LIBRARIES})
    link_libraries(postgres)
  endif()
endif()

# MobilityDB definitions for PostgreSQL version-dependent code
add_definitions(-DPOSTGRESQL_VERSION_STRING="${POSTGRESQL_VERSION_STRING}")
add_definitions(-DPOSTGRESQL_VERSION_NUMBER=${POSTGRESQL_VERSION_NUMBER})

#--------------------------------------
# Set default PostGIS Version for MEOS
#--------------------------------------

set(POSTGIS_VERSION_STRING "PostGIS 3.6.0")
set(POSTGIS_VERSION_NUMBER "30600")
set(POSTGIS_VERSION_MAJOR "3")
set(POSTGIS_VERSION_MINOR "6")
set(POSTGIS_VERSION_MICRO "0")
set(POSTGIS_VERSION "3.6.0")

set(SRID_MAX "999999")
set(SRID_USR_MAX "998999")

# POSTGIS_PGSQL_VERSION is used in PostGIS for PostgreSQL version-dependent code
# Note that we cannot add ${POSTGRESQL_VERSION_MINOR} since, e.g., for version
# 13.13 it will yield 143 which is not intended
math(EXPR POSTGIS_PGSQL_VERSION "${POSTGRESQL_VERSION_MAJOR} * 10")
message(STATUS "POSTGIS_PGSQL_VERSION=${POSTGIS_PGSQL_VERSION}")

add_definitions(-DPOSTGIS_VERSION_STRING="${POSTGIS_VERSION_STRING}")
add_definitions(-DPOSTGIS_VERSION_NUMBER=${POSTGIS_VERSION_NUMBER})
add_definitions(-DPOSTGIS_PGSQL_VERSION=${POSTGIS_PGSQL_VERSION})

#--------------------------------
# MobilityDB directories
#--------------------------------

# PostgreSQL
include_directories(SYSTEM "${CMAKE_SOURCE_DIR}/pgtypes")
include_directories(SYSTEM "${CMAKE_BINARY_DIR}/pgtypes")

# PostGIS
include_directories(SYSTEM "${CMAKE_SOURCE_DIR}/postgis/liblwgeom")
include_directories(SYSTEM "${CMAKE_SOURCE_DIR}/postgis")
include_directories(SYSTEM "${CMAKE_BINARY_DIR}/postgis/liblwgeom")
include_directories(SYSTEM "${CMAKE_BINARY_DIR}/postgis")

if (NOT MEOS)
  include_directories(SYSTEM "${CMAKE_SOURCE_DIR}/postgis/libpgcommon")
endif()

# MEOS computes on 128-bit integers: the exact arithmetic of its geometry
# and the correctly rounded trigonometry vendored under core-math/, whose sin,
# cos and atan2 take the C23 _BitInt(128) where the compiler has it and
# __int128 otherwise. The test below compiles that same choice. A compiler
# with neither, GCC on a 32-bit target or MSVC's cl.exe, cannot build MEOS;
# on Windows clang-cl has __int128 in the MSVC environment
include(CheckCSourceCompiles)
check_c_source_compiles("
#if (defined(__clang__) && __clang_major__ >= 14) || \
  (defined(__GNUC__) && __GNUC__ >= 14 && __BITINT_MAXWIDTH__ && \
   __BITINT_MAXWIDTH__ >= 128)
typedef unsigned _BitInt(128) u128;
#else
typedef unsigned __int128 u128;
#endif
int main(void) { u128 a = 3; a <<= 100; return (int) (a >> 100) - 3; }"
  MEOS_HAS_UINT128)
if(NOT MEOS_HAS_UINT128)
  message(FATAL_ERROR "MEOS needs a compiler with an unsigned 128-bit integer "
    "(__int128 or _BitInt(128)), which GCC and Clang have on 64-bit targets; "
    "GCC on a 32-bit target and MSVC's cl.exe have none (on Windows, use "
    "MinGW-w64 GCC or clang-cl)")
endif()

# MEOS
include_directories("include")
add_subdirectory("src")

# Must be after add_library
if(CMAKE_GENERATOR STREQUAL "Unix Makefiles" OR CMAKE_GENERATOR STREQUAL "Ninja")
  # liblwgeom and ryu compile clean under the standard -Wall -Wextra, so they
  # are linted like MEOS instead of being silenced. /* MEOS */
elseif(CMAKE_GENERATOR STREQUAL "Visual Studio 17 2022")
  # Disable all warnings on embedded code from PostgreSQL and PostGIS
  target_compile_options(liblwgeom PRIVATE "/W0")
  target_compile_options(ryu PRIVATE "/W0")
  # Enable all warnings on MEOS and MobilityDB
  target_compile_options(temporal PRIVATE "/W4")
  target_compile_options(geo PRIVATE "/W4")
  if(CBUFFER)
    target_compile_options(cbuffer PRIVATE "/W4")
  endif()
  if(H3)
    target_compile_options(h3 PRIVATE "/W4")
  endif()
  if(JSON)
    target_compile_options(json PRIVATE "/W4")
  endif()
  if(NPOINT)
    target_compile_options(npoint PRIVATE "/W4")
  endif()
  if(POSE)
    target_compile_options(pose PRIVATE "/W4")
  endif()
  if(RGEO)
    target_compile_options(rgeo PRIVATE "/W4")
  endif()
endif()

#--------------------------------
# Build MEOS library
#--------------------------------

# MEOS
set(MEOS_OBJECTS "$<TARGET_OBJECTS:temporal>")
set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:geo>")

# The correctly rounded trigonometry vendored under core-math/, built as the
# vendored ryu is (postgis/ryu/CMakeLists.txt): an object library whose
# symbols stay out of the dynamic table of the shared library
add_library(coremath OBJECT
  "${CMAKE_SOURCE_DIR}/core-math/src/binary64/sin/sin.c"
  "${CMAKE_SOURCE_DIR}/core-math/src/binary64/cos/cos.c"
  "${CMAKE_SOURCE_DIR}/core-math/src/binary64/sinpi/sinpi.c"
  "${CMAKE_SOURCE_DIR}/core-math/src/binary64/cospi/cospi.c"
  "${CMAKE_SOURCE_DIR}/core-math/src/binary64/atan2/atan2.c")
# sin and cos round with __builtin_roundeven, which GCC lowers to a call to
# the C23 roundeven where the target has no instruction for it; the Windows
# C runtime lacks roundeven, and meos_roundeven.c supplies it there
set(CMAKE_REQUIRED_LIBRARIES m)
check_c_source_compiles("
#include <math.h>
int main(void) { volatile double x = 2.5; return (int) __builtin_roundeven(x) - 2; }"
  MEOS_HAS_ROUNDEVEN)
unset(CMAKE_REQUIRED_LIBRARIES)
if(NOT MEOS_HAS_ROUNDEVEN)
  message(STATUS "Supplying roundeven, which the C library lacks, to core-math/")
  target_sources(coremath PRIVATE
    "${CMAKE_SOURCE_DIR}/meos/src/temporal/meos_roundeven.c")
endif()
# core-math/ raises and tests the floating-point exceptions it names; <fenv.h>
# defines the macro of an exception only where the target supports it, and
# WebAssembly supports none, so Emscripten defines none of them. A macro the
# target lacks names the empty set of exceptions, which the functions of
# <fenv.h> raise and report as none, the meaning C gives an unsupported one
include(CheckSymbolExists)
foreach(_fe FE_INVALID FE_INEXACT FE_OVERFLOW FE_UNDERFLOW)
  check_symbol_exists(${_fe} "fenv.h" MEOS_HAS_${_fe})
  if(NOT MEOS_HAS_${_fe})
    message(STATUS "Stating ${_fe}, which <fenv.h> lacks, as no exception to core-math/")
    target_compile_definitions(coremath PRIVATE ${_fe}=0)
  endif()
endforeach()
# For the same reason the STDC FENV_ACCESS pragma of core-math/ has no
# floating-point environment to enable on WebAssembly, and Emscripten's clang
# ignores it with a warning; the pragma keeps its meaning on every other target
if(EMSCRIPTEN)
  target_compile_options(coremath PRIVATE "-Wno-ignored-pragmas")
endif()
set_property(TARGET coremath PROPERTY C_VISIBILITY_PRESET hidden)
set_property(TARGET coremath PROPERTY POSITION_INDEPENDENT_CODE ON)
set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:coremath>")
if(CBUFFER)
  message(STATUS "Including circular buffers")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:cbuffer>")
endif()
if(JSON)
  message(STATUS "Including JSON types")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:json>")
endif()
if(H3)
  message(STATUS "Including temporal H3 index objects")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:h3>")
  # The core library of H3 vendored under h3lib/, built as core-math/ is: an
  # object library whose symbols stay out of the dynamic table of MEOS, which
  # also loads libh3, its public names prefixed by H3_PREFIX and its internal
  # ones by meos/src/h3/h3lib_names.h, included before every source, so that
  # a static libmeos links beside a static libh3, and its h3api.h configured
  # with the release H3_REQUIRED_VERSION names. h3_vertex.c reads
  # its integer addressing for the vertices of decision D8 of the cell walks
  set(H3LIB_DIR "${CMAKE_SOURCE_DIR}/h3lib")
  string(REPLACE "." ";" _h3_parts "${H3_REQUIRED_VERSION}")
  list(GET _h3_parts 0 H3_VERSION_MAJOR)
  list(GET _h3_parts 1 H3_VERSION_MINOR)
  list(GET _h3_parts 2 H3_VERSION_PATCH)
  configure_file("${H3LIB_DIR}/include/h3api.h.in"
    "${CMAKE_BINARY_DIR}/h3lib/h3api.h" @ONLY)
  file(GLOB _h3lib_srcs "${H3LIB_DIR}/lib/*.c")
  # faceijk.c and vertex.c are read through h3_vertex.c, which includes them
  # for their tables and their static functions
  list(REMOVE_ITEM _h3lib_srcs "${H3LIB_DIR}/lib/faceijk.c"
    "${H3LIB_DIR}/lib/vertex.c")
  add_library(h3core OBJECT ${_h3lib_srcs}
    "${CMAKE_SOURCE_DIR}/meos/src/h3/h3_vertex.c")
  target_include_directories(h3core BEFORE PRIVATE
    "${CMAKE_BINARY_DIR}/h3lib" "${H3LIB_DIR}/include" "${H3LIB_DIR}/lib")
  target_compile_definitions(h3core PRIVATE H3_PREFIX=meos_)
  set(H3LIB_NAMES "${CMAKE_SOURCE_DIR}/meos/src/h3/h3lib_names.h")
  if(MSVC)
    target_compile_options(h3core PRIVATE "/FI${H3LIB_NAMES}")
  else()
    target_compile_options(h3core PRIVATE -include "${H3LIB_NAMES}")
  endif()
  if(NOT MSVC)
    # The vendored sources compare signed and unsigned integers
    set_source_files_properties(${_h3lib_srcs} PROPERTIES
      COMPILE_OPTIONS "-Wno-sign-compare")
  endif()
  set_property(TARGET h3core PROPERTY C_VISIBILITY_PRESET hidden)
  set_property(TARGET h3core PROPERTY POSITION_INDEPENDENT_CODE ON)
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:h3core>")
  # The decimal literals of the constants of the grid D8 reads exactly, read
  # from the vendored sources themselves: the center and the azimuth of the
  # first axis of each face (faceCenterPoint, faceAxesAzRadsCII of faceijk.c),
  # the gnomonic length of the unit (RES0_U_GNOMONIC of constants.h) and the
  # turn of the centers of a Class III resolution (M_AP7_ROT_RADS)
  file(READ "${H3LIB_DIR}/lib/faceijk.c" _fijk)
  string(REGEX MATCH "faceCenterPoint\\[NUM_ICOSA_FACES\\] = {([^;]*)};"
    _m "${_fijk}")
  string(REGEX MATCHALL "-?[0-9]+\\.[0-9]+" _centers "${CMAKE_MATCH_1}")
  string(REGEX MATCH "faceAxesAzRadsCII\\[NUM_ICOSA_FACES\\]\\[3\\] = {([^;]*)};"
    _m "${_fijk}")
  string(REGEX MATCHALL "-?[0-9]+\\.[0-9]+" _axes "${CMAKE_MATCH_1}")
  file(READ "${H3LIB_DIR}/include/constants.h" _consts)
  string(REGEX MATCH "#define RES0_U_GNOMONIC ([0-9.]+)" _m "${_consts}")
  set(_gnomonic "${CMAKE_MATCH_1}")
  string(REGEX MATCH "#define M_AP7_ROT_RADS ([0-9.]+)" _m "${_consts}")
  set(_ap7 "${CMAKE_MATCH_1}")
  list(LENGTH _centers _nc)
  list(LENGTH _axes _na)
  if(NOT _nc EQUAL 60 OR NOT _na EQUAL 60 OR NOT _gnomonic OR NOT _ap7)
    message(FATAL_ERROR "The constants of the grid are not found in h3lib/")
  endif()
  set(_lit "/* Generated by meos/CMakeLists.txt from h3lib/lib/faceijk.c and\n"
    " * h3lib/include/constants.h: the decimal literals of the grid of H3 */\n"
    "static const char *const H3_FACE_CENTER[20][3] = {\n")
  foreach(_f RANGE 19)
    math(EXPR _i "${_f} * 3")
    math(EXPR _j "${_i} + 1")
    math(EXPR _k "${_i} + 2")
    list(GET _centers ${_i} _x)
    list(GET _centers ${_j} _y)
    list(GET _centers ${_k} _z)
    string(APPEND _lit "  { \"${_x}\", \"${_y}\", \"${_z}\" },\n")
  endforeach()
  string(APPEND _lit "};\nstatic const char *const H3_FACE_AXIS[20] = {\n")
  foreach(_f RANGE 19)
    math(EXPR _i "${_f} * 3")
    list(GET _axes ${_i} _a)
    string(APPEND _lit "  \"${_a}\",\n")
  endforeach()
  string(APPEND _lit
    "};\nstatic const char H3_RES0_U_GNOMONIC[] = \"${_gnomonic}\";\n"
    "static const char H3_AP7_ROT_RADS[] = \"${_ap7}\";\n")
  # Apart from the configured h3api.h, which the first-party sources, built
  # on libh3, must not read
  file(WRITE "${CMAKE_BINARY_DIR}/h3lit/h3lib_literals.h" "${_lit}")
  target_include_directories(h3 PRIVATE "${CMAKE_BINARY_DIR}/h3lit")
endif()
if(NPOINT)
  message(STATUS "Including network points")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:npoint>")
endif()
if(POINTCLOUD)
  message(STATUS "Including pgpointcloud temporal types")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:pointcloud>")
endif()
if(POSE)
  message(STATUS "Including geoposes")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:pose>")
endif()
if(QUADBIN)
  message(STATUS "Including temporal QUADBIN index objects")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:quadbin>")
endif()
if(RASTER)
  message(STATUS "Including raster chip sampling objects")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:raster>")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:librtcore>")
endif()
if(RGEO)
  message(STATUS "Including rigid geometries")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:rgeo>")
endif()
if(S2CELL)
  message(STATUS "Including temporal Google S2 index objects")
  set(MEOS_OBJECTS ${MEOS_OBJECTS} "$<TARGET_OBJECTS:s2cell>")
endif()

if(MEOS AND BUILD_SHARED_LIBS)
  # Build as SHARED library for standalone use. pgPointCloud's libpc objects are
  # folded in whole, as the self-contained static library below folds them, so
  # the shared library exports every function of the installed pc_api.h,
  # pc_patch_sort and pc_patch_is_sorted of pc_sort.c included, which no MEOS
  # function calls and which the libpc.a archive would leave out.
  set(MEOS_SHARED_OBJECTS ${MEOS_OBJECTS})
  if(POINTCLOUD)
    set(MEOS_SHARED_OBJECTS ${MEOS_SHARED_OBJECTS} "$<TARGET_OBJECTS:pointcloud_libpc_objects>")
    set(MEOS_SHARED_OBJECTS ${MEOS_SHARED_OBJECTS} "$<TARGET_OBJECTS:pointcloud_libpc_stringbuffer>")
  endif()
  add_library(${MEOS_LIB_NAME} SHARED ${MEOS_SHARED_OBJECTS})
  message(STATUS "Building MEOS as SHARED library")

  if(APPLE)
    set_target_properties(${MEOS_LIB_NAME} PROPERTIES
      SUFFIX ".dylib"
      LINK_FLAGS "-Wl,-undefined,dynamic_lookup"
    )
  endif()
elseif(MEOS)
  # Build as a SELF-CONTAINED STATIC library for standalone use. A consumer
  # that embeds MEOS in a single relocatable module cannot ship a sidecar
  # libmeos next to it, so the archive must carry every in-tree object the
  # shared library resolves through its own link line — otherwise the consumer
  # inherits a dangling dependency on a libpgtypes.a/libpostgis.a/libpc.a that
  # `make install` never installs. Fold those objects in here, exactly as the
  # optional families above are folded in, so the install produces one archive
  # and consumers link one library.
  set(MEOS_STATIC_OBJECTS ${MEOS_OBJECTS})
  set(MEOS_STATIC_OBJECTS ${MEOS_STATIC_OBJECTS} "$<TARGET_OBJECTS:pgtypes_objects>")
  set(MEOS_STATIC_OBJECTS ${MEOS_STATIC_OBJECTS} "$<TARGET_OBJECTS:liblwgeom>")
  set(MEOS_STATIC_OBJECTS ${MEOS_STATIC_OBJECTS} "$<TARGET_OBJECTS:ryu>")
  if(POINTCLOUD)
    set(MEOS_STATIC_OBJECTS ${MEOS_STATIC_OBJECTS} "$<TARGET_OBJECTS:pointcloud_libpc_objects>")
    set(MEOS_STATIC_OBJECTS ${MEOS_STATIC_OBJECTS} "$<TARGET_OBJECTS:pointcloud_libpc_stringbuffer>")
  endif()
  add_library(${MEOS_LIB_NAME} STATIC ${MEOS_STATIC_OBJECTS})
  message(STATUS "Building MEOS as self-contained STATIC library")

  # The archive is meant to be linked into a downstream shared module. Place it
  # where the shared library would land (CMAKE_LIBRARY_OUTPUT_DIRECTORY governs
  # shared libraries only) so the build tree looks the same under either linkage.
  set_target_properties(${MEOS_LIB_NAME} PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  # Build as STATIC library for linking into MobilityDB
  add_library(${MEOS_LIB_NAME} STATIC ${MEOS_OBJECTS})
  message(STATUS "Building MEOS as STATIC library for MobilityDB")

  # Make sure the static library is position-independent (needed for shared lib)
  set_target_properties(${MEOS_LIB_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

# Make include/*.h in meos (including meos_error.h) available in pgtypes
target_include_directories(meos PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

#--------------------------------
# Specify libraries to link
#--------------------------------

target_link_libraries(${MEOS_LIB_NAME} ${JSON-C_LIBRARIES})
target_link_libraries(${MEOS_LIB_NAME} ${PROJ_LIBRARIES})
if(H3)
  target_link_libraries(${MEOS_LIB_NAME} ${H3_LIBRARY})
endif()
if(RASTER)
  # The raster OBJECT library decodes raster files through GDAL; its link
  # requirements do not propagate through $<TARGET_OBJECTS:raster>, so GDAL is
  # linked into the MEOS library here (mirroring the H3 and pointcloud blocks).
  target_link_libraries(${MEOS_LIB_NAME} ${GDAL_LIBRARY})
endif()

# Link the application to pgtypes and postgis
target_link_libraries(${MEOS_LIB_NAME} pgtypes)
target_link_libraries(${MEOS_LIB_NAME} postgis)
if(POINTCLOUD)
  # The pointcloud OBJECT library can't propagate its link requirements
  # directly through $<TARGET_OBJECTS:…>, so we duplicate the libpc.a
  # static link (plus its xml2/z deps) here, mirroring the equivalent
  # block in mobilitydb/CMakeLists.txt. See
  # meos/src/pointcloud/CMakeLists.txt for where libpc.a is located.
  #
  # libpc.a and PostGIS's liblwgeom both once defined stringbuffer.c's symbols
  # (shared upstream origin). That duplication needed a GNU-ld-only
  # --allow-multiple-definition hack that Apple ld64 rejects; it is now resolved
  # at the source level (meos/src/pointcloud/CMakeLists.txt compiles libpc's
  # stringbuffer.c reduced to the two symbols PostGIS does not export), so the
  # link carries one definition of every symbol
  # and needs no such flag — which is what lets the -DALL build link under Apple
  # ld64, not just GNU ld.
  target_link_libraries(${MEOS_LIB_NAME}
    pointcloud_libpc)
  # If the pgPointCloud subtree was built --with-lazperf=DIR, the
  # shim's pgsql_compat.c references lazperf_(un)compress_from_*compressed.
  # Pull in liblazperf.a (and stdc++ for its C++ base) when present.
  if(EXISTS ${CMAKE_SOURCE_DIR}/pointcloud-pg/lib/liblazperf.a)
    target_link_libraries(${MEOS_LIB_NAME}
      ${CMAKE_SOURCE_DIR}/pointcloud-pg/lib/liblazperf.a stdc++)
  endif()
endif()

# postgis (libpostgis.a) references the PROJ (proj_*) and GeographicLib
# geodesic (geod_*) symbols. With GNU ld these dependency import/static
# libraries must appear AFTER their consumer on the link line, otherwise their
# archive members are never pulled in and the link fails with undefined
# references (seen on Windows/MSYS2 UCRT64, where libproj.dll.a is an import
# library treated like an archive). Re-list PROJ after postgis so it resolves
# postgis's symbols. The repetition is harmless on platforms where order does
# not matter (e.g. Linux shared objects).
target_link_libraries(${MEOS_LIB_NAME} ${PROJ_LIBRARIES})
# MEOS calls the C math library (sqrt, atan2, hypot, ...), which a C link does
# not add by itself, so it is named here rather than left to a dependency that
# happens to load it. MSVC carries the math functions in its C runtime.
if(NOT MSVC)
  target_link_libraries(${MEOS_LIB_NAME} m)
endif()

#--------------------------------
# Belongs to MEOS
#--------------------------------

if(MEOS)
  # Customize the meos.in.h and meos_internal.in.h files for external include with MEOS library

  # Read files
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/meos.h" MEOS_H)
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/meos_internal.h" MEOS_INTERNAL_H)
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/meos_error.h" MEOS_ERROR_H)
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/meos_geo.h" MEOS_GEO_H)
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/meos_json.h" MEOS_JSON_H)
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/meos_h3.h" MEOS_H3_H)
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/postgres_ext_defs.in.h" POSTGRES_EXT_DEFS_IN_H)
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/postgis_ext_defs.in.h" POSTGIS_EXT_DEFS_IN_H)
  # The SRID block of the liblwgeom.h postgis/CMakeLists.txt configures, from
  # SRID_MAXIMUM to SRID_INVALID, so the installed header states the values of
  # this build's SRID_MAX
  file(READ "${CMAKE_BINARY_DIR}/postgis/liblwgeom/liblwgeom.h" LIBLWGEOM_H)
  string(REGEX MATCH "/\\*\\*\n\\* Maximum allowed SRID value[^\n]*\n.*#define SRID_INVALID [^\n]*\n"
    LIBLWGEOM_SRID_DEFS "${LIBLWGEOM_H}")
  if(NOT LIBLWGEOM_SRID_DEFS)
    message(FATAL_ERROR "The configured liblwgeom.h states no SRID block")
  endif()
  string(REPLACE "@LIBLWGEOM_SRID_DEFS@\n" "${LIBLWGEOM_SRID_DEFS}"
    POSTGIS_EXT_DEFS_IN_H "${POSTGIS_EXT_DEFS_IN_H}")
  file(READ "${CMAKE_SOURCE_DIR}/meos/include/h3_ext_defs.in.h" H3_EXT_DEFS_IN_H)

  # Generate meos_export.h
  string(REPLACE "#if MEOS\n#include \"postgres_int_defs.h\"\n#else\n#include <postgres.h>\n#include <common/pg_prng.h>\n#include <utils/date.h>\n#include <utils/timestamp.h>\n#endif" "${POSTGRES_EXT_DEFS_IN_H}" MEOS_EXP_H1 "${MEOS_H}")
  string(REPLACE "#ifndef __MEOS_ERROR_H__\n#define __MEOS_ERROR_H__\n" "" MEOS_EXP_H2 "${MEOS_EXP_H1}")
  string(REPLACE "#include \"meos_error.h\"\n" "${MEOS_ERROR_H}" MEOS_EXP_H "${MEOS_EXP_H2}")
  file(WRITE "${CMAKE_BINARY_DIR}/meos_export.h" "${MEOS_EXP_H}")

  # Generate meos_internal_export.h
  string(REGEX REPLACE "#include \"temporal/meos_catalog.h\"" "#include \"meos_catalog.h\"" MEOS_INTERNAL_EXP_H "${MEOS_INTERNAL_H}")
  file(WRITE "${CMAKE_BINARY_DIR}/meos_internal_export.h" "${MEOS_INTERNAL_EXP_H}")

  # Generate meos_geo_export.h
  string(REGEX REPLACE "#include <liblwgeom.h>" "${POSTGIS_EXT_DEFS_IN_H}" MEOS_GEO_EXP_H "${MEOS_GEO_H}")
  file(WRITE "${CMAKE_BINARY_DIR}/meos_geo_export.h" "${MEOS_GEO_EXP_H}")

  if(H3)
    # Generate meos_h3_export.h: replace the include of h3_ext_defs.in.h,
    # which is not installed, with its content
    string(REPLACE "#include \"h3_ext_defs.in.h\"\n" "${H3_EXT_DEFS_IN_H}" MEOS_H3_EXP_H "${MEOS_H3_H}")
    file(WRITE "${CMAKE_BINARY_DIR}/meos_h3_export.h" "${MEOS_H3_EXP_H}")
  endif()

  if(JSON)
    # Generate meos_json_export.h. The library build pulls the Jsonb / JsonPath
    # types from the internal <pgtypes.h> umbrella; for the installed PUBLIC
    # header replace it with the public type headers <pg_numeric.h> (Numeric)
    # and <pg_json.h> (the opaque Jsonb / JsonPath types).
    string(REGEX REPLACE "#include <pgtypes.h>\n" "#include <pg_numeric.h>\n#include <pg_json.h>\n\n${POSTGIS_EXT_DEFS_IN_H}" MEOS_JSON_EXP_H "${MEOS_JSON_H}")
    file(WRITE "${CMAKE_BINARY_DIR}/meos_json_export.h" "${MEOS_JSON_EXP_H}")
  endif()

  # Files from ${CMAKE_BINARY_DIR}
  install(FILES "${CMAKE_BINARY_DIR}/meos_export.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    RENAME "meos.h")
  install(
    FILES "${CMAKE_BINARY_DIR}/meos_internal_export.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    RENAME "meos_internal.h")
  install(
    FILES "${CMAKE_BINARY_DIR}/meos_geo_export.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    RENAME "meos_geo.h")
  install(
    FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_tls.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(
    FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_cellindex.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

  # Files from ${CMAKE_SOURCE_DIR}

  # The base types every other header here is written against, and which the
  # spliced <meos.h> reads as well
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_basetypes.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_bool.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_date.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_float.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_int.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_interval.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_numeric.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_text.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_time.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_timestamp.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES "${CMAKE_SOURCE_DIR}/pgtypes/pg_json.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

  install(
    FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_internal_geo.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(
    FILES "${CMAKE_SOURCE_DIR}/meos/src/geo/spatial_ref_sys.csv"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}")
  if(POINTCLOUD)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/src/pointcloud/pointcloud_schemas.xml"
      DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}")
  endif()

  if(CBUFFER)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_cbuffer.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  endif()
  if(H3)
    install(
      FILES "${CMAKE_BINARY_DIR}/meos_h3_export.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
      RENAME "meos_h3.h")
  endif()
  if(JSON)
    install(
      FILES "${CMAKE_BINARY_DIR}/meos_json_export.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
      RENAME "meos_json.h")
  endif()
  if(NPOINT)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_npoint.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/examples/data/ways.csv"
      DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}")
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/examples/data/ways1000.csv"
      DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}")
  endif()
  if(POSE)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_pose.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  endif()
  if(RGEO)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_rgeo.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  endif()
  if(S2CELL)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_s2cell.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  endif()
  if(QUADBIN)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_quadbin.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  endif()
  if(POINTCLOUD)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_pointcloud.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    # The pgPointCloud serialization shim header is part of the public
    # point-cloud surface a standalone consumer needs to build a patch
    # value (meos_pc_patch_serialize, SERIALIZED_PATCH); install it under
    # pointcloud/ so it is reached as <pointcloud/pgsql_compat.h> from the
    # install prefix without adding the source tree to the include path.
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/pointcloud/pgsql_compat.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/pointcloud")
    # pgsql_compat.h includes pc_api.h, which states PCSCHEMA and PCDIMENSION,
    # the structures the public point-cloud surface answers with. The three
    # travel beside it so that the surface compiles from the install prefix
    # alone, each reaching the next as a quoted include of the same directory.
    install(
      FILES "${CMAKE_SOURCE_DIR}/pointcloud-pg/lib/pc_api.h"
            "${CMAKE_SOURCE_DIR}/pointcloud-pg/lib/hashtable.h"
            "${CMAKE_BINARY_DIR}/pointcloud-pg/lib/pc_config.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/pointcloud")
  endif()
  if(RASTER)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/include/meos_raster.h"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  endif()

  install(
    FILES "${CMAKE_SOURCE_DIR}/meos/include/temporal/meos_catalog.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(TARGETS ${MEOS_LIB_NAME} DESTINATION "${CMAKE_INSTALL_LIBDIR}")
  message(STATUS "Building MEOS:")
  message(STATUS "  Install prefix: '${CMAKE_INSTALL_PREFIX}'")
  message(STATUS "  Library file: '${CMAKE_INSTALL_LIBDIR}'")
  message(STATUS "  Include file: '${CMAKE_INSTALL_INCLUDEDIR}'")
endif()

#-----------------------------------------------------------------------------
# Configure pkg-config file meos.pc
#-----------------------------------------------------------------------------

if(MEOS)
  # Consider CMAKE_INSTALL_PREFIX with spaces
  string(REPLACE " " "\\ " prefix ${CMAKE_INSTALL_PREFIX})
  set(exec_prefix "$\{prefix\}")
  if(IS_ABSOLUTE "${CMAKE_INSTALL_INCLUDEDIR}")
    set(includedir "${CMAKE_INSTALL_INCLUDEDIR}")
  else()
    set(includedir "$\{prefix\}/${CMAKE_INSTALL_INCLUDEDIR}")
  endif()
  if(IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
    set(libdir "${CMAKE_INSTALL_LIBDIR}")
  else()
    set(libdir "$\{exec_prefix\}/${CMAKE_INSTALL_LIBDIR}")
  endif()
  set(VERSION ${MEOS_LIB_VERSION})

  # A shared libmeos records its own dependencies, so `pkg-config --libs meos`
  # is enough to link against it. A static libmeos cannot: the archive carries
  # only MEOS's own objects, so every external library it calls into has to
  # reach the consumer's link line. Publish them as Libs.private, which is what
  # `pkg-config --static --libs meos` appends. These are spelled as link flags
  # rather than reused from the find_package results, because those results are
  # CMake imported target names or absolute paths into the build machine's
  # /usr/lib — neither belongs in an installed .pc file. The enabled
  # families decide which entries apply, mirroring target_link_libraries above.
  set(MEOS_PC_LIBS_PRIVATE "")
  if(NOT BUILD_SHARED_LIBS)
    set(_meos_pc_libs -lproj -ljson-c)
    if(H3)
      list(APPEND _meos_pc_libs -lh3)
    endif()
    if(RASTER)
      list(APPEND _meos_pc_libs -lgdal)
    endif()
    if(POINTCLOUD)
      list(APPEND _meos_pc_libs -lxml2 -lz)
    endif()
    list(APPEND _meos_pc_libs -lm)
    string(REPLACE ";" " " MEOS_PC_LIBS_PRIVATE "${_meos_pc_libs}")
  endif()

  # The public headers gate declarations on the family macros -- meos.h alone
  # carries #if MEOS, #if POINTCLOUD and #if JSON blocks -- so a consumer that
  # compiles without them sees a different API than the library exports: a
  # declaration it cannot link, or a function it cannot see. Nothing else in the
  # installed tree records which families the library was built with, leaving
  # every consumer to hand-maintain its own list of -D flags and guess.
  #
  # These are the RESOLVED per-family values, not the ALL alias: ALL selects the
  # families at configure time and is never passed to a compiler, so a consumer
  # given -DALL=1 still evaluates #if POINTCLOUD as false and silently loses the
  # family. Each family is emitted with its value, 1 and 0 alike, mirroring the
  # add_definitions() pairs in the top-level CMakeLists, so that the installed
  # library describes its own feature set.
  set(_meos_pc_cflags -DMEOS=1)
  foreach(_family CBUFFER H3 JSON NPOINT POINTCLOUD POSE QUADBIN RASTER RGEO S2CELL)
    if(${_family})
      list(APPEND _meos_pc_cflags -D${_family}=1)
    else()
      list(APPEND _meos_pc_cflags -D${_family}=0)
    endif()
  endforeach()
  string(REPLACE ";" " " MEOS_PC_CFLAGS "${_meos_pc_cflags}")

  configure_file(
    ${CMAKE_SOURCE_DIR}/tools/meos.pc.in
    ${CMAKE_BINARY_DIR}/meos.pc
    @ONLY)

  install(
    FILES ${CMAKE_BINARY_DIR}/meos.pc
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()

#-----------------------------------------------------------------------------
# Unit tests
#-----------------------------------------------------------------------------

# The unit tests link against libmeos, which only a MEOS build produces
if(MEOS AND BUILD_TESTING)
  add_subdirectory(test/unit)
endif()

#-----------------------------------------------------------------------------
# The End
#-----------------------------------------------------------------------------
