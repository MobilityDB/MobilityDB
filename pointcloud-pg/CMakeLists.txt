# libpc, the core library of pgPointCloud, see POINTCLOUD_REVISION. The upstream
# build also configures the PostgreSQL extension and needs pg_config. libpc
# itself needs only LibXml2 and zlib, so this builds it without PostgreSQL.
#
# The file depends on nothing else in MobilityDB, so that the projects under
# contrib/ can add this directory too.

find_package(LibXml2 REQUIRED)
find_package(ZLIB REQUIRED)

set(LIBPC_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib)
set(LIBPC_BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/lib)

# pc_api.h includes pc_config.h, which the configure script of upstream writes.
# The template leaves every value undefined, as libpc reads only HAVE_LAZPERF.
# A pc_config.h that the script has written in lib/ comes first.
configure_file(lib/pc_config.h.in lib/pc_config.h COPYONLY)

# Its stringbuffer.c and that of liblwgeom define the same functions on the same
# structure. When it is part of MEOS, the macro MEOS leaves in it only the two
# functions liblwgeom does not export. It is a library of its own to hide these
# two: librttopo, which PostgreSQL may load with postgis_raster, exports a
# function of the same name, and would take the calls.
add_library(pointcloud_libpc_stringbuffer OBJECT lib/stringbuffer.c)
set_target_properties(pointcloud_libpc_stringbuffer PROPERTIES
  C_VISIBILITY_PRESET hidden)

add_library(pointcloud_libpc_objects OBJECT
  lib/hashtable.c
  lib/pc_bytes.c
  lib/pc_dimstats.c
  lib/pc_filter.c
  lib/pc_mem.c
  lib/pc_patch.c
  lib/pc_patch_dimensional.c
  lib/pc_patch_lazperf.c
  lib/pc_patch_uncompressed.c
  lib/pc_point.c
  lib/pc_pointlist.c
  lib/pc_schema.c
  lib/pc_sort.c
  lib/pc_stats.c
  lib/pc_util.c
  lib/pc_val.c
  )
# MEOS programs call these functions, so they stay exported. The extension of
# pgPointCloud exports its own libpc under the same names, and where it is loaded
# first it would take the calls of this copy. Protected visibility, which only
# ELF has, binds them to this copy.
if(UNIX AND NOT APPLE)
  set_target_properties(pointcloud_libpc_objects PROPERTIES
    C_VISIBILITY_PRESET protected)
endif()

foreach(_target pointcloud_libpc_stringbuffer pointcloud_libpc_objects)
  set_target_properties(${_target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_include_directories(${_target} PRIVATE
    ${LIBPC_SOURCE_DIR} ${LIBPC_BINARY_DIR})
  target_link_libraries(${_target} PRIVATE LibXml2::LibXml2 ZLIB::ZLIB)
  # MobilityDB does not maintain these sources
  if(NOT MSVC)
    target_compile_options(${_target} PRIVATE "-w")
  endif()
endforeach()

# The archive, and what a target that links it needs
add_library(pointcloud_libpc STATIC
  $<TARGET_OBJECTS:pointcloud_libpc_objects>
  $<TARGET_OBJECTS:pointcloud_libpc_stringbuffer>)
set_target_properties(pointcloud_libpc PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  OUTPUT_NAME pc)
target_include_directories(pointcloud_libpc PUBLIC
  ${LIBPC_SOURCE_DIR} ${LIBPC_BINARY_DIR})
target_link_libraries(pointcloud_libpc PUBLIC LibXml2::LibXml2 ZLIB::ZLIB)
# The laz compression, which the configure script of upstream adds with
# --with-lazperf
if(EXISTS ${LIBPC_SOURCE_DIR}/liblazperf.a)
  target_link_libraries(pointcloud_libpc PUBLIC
    ${LIBPC_SOURCE_DIR}/liblazperf.a stdc++)
endif()
