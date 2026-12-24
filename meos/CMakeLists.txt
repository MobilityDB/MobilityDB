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
  message(STATUS "Showing debug messages for expandable data structures")
endif()

#-----------------------------------------------------------------------------
# Install directories
#-----------------------------------------------------------------------------

if(MEOS)
  include(GNUInstallDirs)
endif()

#-----------------------------------------
# PostgreSQL and PostGIS
#-----------------------------------------

if(WIN32 AND NOT MEOS)
  link_directories(${POSTGRESQL_LIBRARIES})
  link_libraries(postgres)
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

#--------------------------------
# Headers and macros of MEOS
#--------------------------------

add_library(meos_headers INTERFACE)
target_include_directories(meos_headers INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(meos_headers INTERFACE
  server_headers pgtypes_headers postgis_headers)
if(H3)
  # The installed meos_h3.h includes <h3/h3api.h>, the layout H3 installs, so
  # the directory holding h3/ is on the include path beside H3_INCLUDE_DIR
  get_filename_component(H3_INCLUDE_PARENT "${H3_INCLUDE_DIR}" DIRECTORY)
  target_include_directories(meos_headers INTERFACE
    ${H3_INCLUDE_PARENT} ${H3_INCLUDE_DIR})
endif()
target_compile_definitions(meos_headers INTERFACE
  ${FAMILY_DEFINITIONS}
  MEOS_IS_BIG_ENDIAN=${MEOS_IS_BIG_ENDIAN}
  POSTGRESQL_VERSION_NUMBER=${POSTGRESQL_VERSION_NUMBER})
# Code used only to debug, which a build for the coverage leaves out
if(CMAKE_BUILD_TYPE MATCHES Debug)
  message(STATUS "CMAKE_BUILD_TYPE = ${CMAKE_BUILD_TYPE}")
  target_compile_definitions(meos_headers INTERFACE DEBUG_BUILD=1)
else()
  target_compile_definitions(meos_headers INTERFACE DEBUG_BUILD=0)
endif()
if(MEOS)
  # The directory the data files of MEOS are installed into below, where the
  # library reads them unless the host names another file
  target_compile_definitions(meos_headers INTERFACE
    "MEOS_DATAROOTDIR=\"${CMAKE_INSTALL_FULL_DATAROOTDIR}\"")
endif()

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
  foreach(_family ${FAMILIES})
    target_compile_options(${_family} PRIVATE "/W4")
  endforeach()
endif()

#--------------------------------
# Build MEOS library
#--------------------------------

foreach(_target meos_base temporal geo coremath ${FAMILIES})
  list(APPEND MEOS_OBJECTS "$<TARGET_OBJECTS:${_target}>")
endforeach()
# The vendored code that only one family uses
if(H3)
  list(APPEND MEOS_OBJECTS "$<TARGET_OBJECTS:h3core>")
endif()
if(RASTER)
  list(APPEND MEOS_OBJECTS "$<TARGET_OBJECTS:librtcore>")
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

# What links to MEOS, such as the unit tests, reads its headers
target_link_libraries(${MEOS_LIB_NAME} meos_headers)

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
  # The object library cannot pass on what it links to
  target_link_libraries(${MEOS_LIB_NAME} pointcloud_libpc)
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

  # Read a header into a variable. A change of the header runs CMake again, so
  # that make install does not install the text of before the change.
  function(read_header _var _file)
    file(READ "${CMAKE_SOURCE_DIR}/meos/include/${_file}" _text)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
      "${CMAKE_SOURCE_DIR}/meos/include/${_file}")
    set(${_var} "${_text}" PARENT_SCOPE)
  endfunction()

  # Replace a text of a header by another one. If a change of the header has
  # removed the text, stop, because the installed header would be wrong.
  function(replace_in_header _var _old _new)
    string(FIND "${${_var}}" "${_old}" _position)
    if(_position EQUAL -1)
      message(FATAL_ERROR "The installed headers cannot be generated: "
        "${_var} no longer contains the text\n${_old}\n"
        "Change this text in meos/CMakeLists.txt as well")
    endif()
    string(REPLACE "${_old}" "${_new}" _text "${${_var}}")
    set(${_var} "${_text}" PARENT_SCOPE)
  endfunction()

  # Read files
  read_header(MEOS_H meos.h)
  read_header(MEOS_INTERNAL_H meos_internal.h)
  read_header(MEOS_ERROR_H meos_error.h)
  read_header(MEOS_ALLOC_H meos_alloc.h)
  read_header(MEOS_ARRAY_H meos_array.h)
  read_header(MEOS_ARRAY_INTERNAL_H base/meos_array_internal.h)
  read_header(MEOS_GEO_H meos_geo.h)
  read_header(MEOS_JSON_H meos_json.h)
  read_header(MEOS_H3_H meos_h3.h)
  read_header(POSTGRES_EXT_DEFS_IN_H postgres_ext_defs.in.h)
  read_header(POSTGIS_EXT_DEFS_IN_H postgis_ext_defs.in.h)
  # The SRID block of the liblwgeom.h postgis/CMakeLists.txt configures, from
  # SRID_MAXIMUM to SRID_INVALID, so the installed header states the values of
  # this build's SRID_MAX
  file(READ "${CMAKE_BINARY_DIR}/postgis/liblwgeom/liblwgeom.h" LIBLWGEOM_H)
  string(REGEX MATCH "/\\*\\*\n\\* Maximum allowed SRID value[^\n]*\n.*#define SRID_INVALID [^\n]*\n"
    LIBLWGEOM_SRID_DEFS "${LIBLWGEOM_H}")
  if(NOT LIBLWGEOM_SRID_DEFS)
    message(FATAL_ERROR "The configured liblwgeom.h states no SRID block")
  endif()
  replace_in_header(POSTGIS_EXT_DEFS_IN_H "@LIBLWGEOM_SRID_DEFS@\n" "${LIBLWGEOM_SRID_DEFS}")
  read_header(H3_EXT_DEFS_IN_H h3_ext_defs.in.h)

  # Generate meos_export.h
  replace_in_header(MEOS_H "#if MEOS\n#include \"postgres_int_defs.h\"\n#else\n#include <postgres.h>\n#include <common/pg_prng.h>\n#include <utils/date.h>\n#include <utils/timestamp.h>\n#endif" "${POSTGRES_EXT_DEFS_IN_H}")
  replace_in_header(MEOS_H "#include \"meos_error.h\"\n" "${MEOS_ERROR_H}")
  replace_in_header(MEOS_H "#include \"meos_alloc.h\"\n" "${MEOS_ALLOC_H}")
  replace_in_header(MEOS_H "#include \"meos_array.h\"\n" "${MEOS_ARRAY_H}")
  file(WRITE "${CMAKE_BINARY_DIR}/meos_export.h" "${MEOS_H}")

  # Generate meos_internal_export.h
  replace_in_header(MEOS_INTERNAL_H "#include \"temporal/meos_catalog.h\"" "#include \"meos_catalog.h\"")
  # meos.h, which it includes, already declares what meos_array.h does
  replace_in_header(MEOS_ARRAY_INTERNAL_H "#include \"meos_array.h\"\n" "")
  replace_in_header(MEOS_INTERNAL_H "#include \"base/meos_array_internal.h\"\n" "${MEOS_ARRAY_INTERNAL_H}")
  file(WRITE "${CMAKE_BINARY_DIR}/meos_internal_export.h" "${MEOS_INTERNAL_H}")

  # Generate meos_geo_export.h
  replace_in_header(MEOS_GEO_H "#include <liblwgeom.h>" "${POSTGIS_EXT_DEFS_IN_H}")
  file(WRITE "${CMAKE_BINARY_DIR}/meos_geo_export.h" "${MEOS_GEO_H}")

  if(H3)
    # Generate meos_h3_export.h: replace the include of h3_ext_defs.in.h,
    # which is not installed, with its content
    replace_in_header(MEOS_H3_H "#include \"h3_ext_defs.in.h\"\n" "${H3_EXT_DEFS_IN_H}")
    file(WRITE "${CMAKE_BINARY_DIR}/meos_h3_export.h" "${MEOS_H3_H}")
  endif()

  if(JSON)
    # Generate meos_json_export.h. The library build pulls the Jsonb / JsonPath
    # types from the internal <pgtypes.h> umbrella; for the installed PUBLIC
    # header replace it with the public type headers <pg_numeric.h> (Numeric)
    # and <pg_json.h> (the opaque Jsonb / JsonPath types).
    replace_in_header(MEOS_JSON_H "#include <pgtypes.h>\n" "#include <pg_numeric.h>\n#include <pg_json.h>\n\n${POSTGIS_EXT_DEFS_IN_H}")
    file(WRITE "${CMAKE_BINARY_DIR}/meos_json_export.h" "${MEOS_JSON_H}")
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

  # The public header of every family. Those of h3 and json are generated above
  foreach(_family ${FAMILIES})
    if(_family MATCHES "^(h3|json)$")
      set(_header "${CMAKE_BINARY_DIR}/meos_${_family}_export.h")
    else()
      set(_header "${CMAKE_SOURCE_DIR}/meos/include/meos_${_family}.h")
    endif()
    install(
      FILES "${_header}"
      DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
      RENAME "meos_${_family}.h")
  endforeach()
  if(NPOINT)
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/examples/data/ways.csv"
      DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}")
    install(
      FILES "${CMAKE_SOURCE_DIR}/meos/examples/data/ways1000.csv"
      DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}")
  endif()
  if(POINTCLOUD)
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
  # family. Each family is emitted with the value the library was compiled with,
  # 1 and 0 alike, so that the installed library describes its own feature set.
  set(_meos_pc_cflags -DMEOS=1)
  foreach(_definition ${FAMILY_DEFINITIONS})
    list(APPEND _meos_pc_cflags -D${_definition})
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
