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
# MobilityDB CMake file
#-------------------------------------

message(STATUS "-------------------")
message(STATUS "Building MobilityDB")
message(STATUS "-------------------")

# Set the version and name of the MobilityDB library
set(MOBILITYDB_LIB_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
set(MOBILITYDB_LIB_NAME "${CMAKE_PROJECT_NAME}-${MOBILITYDB_LIB_VERSION}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Set the name of the PostgreSQL extension
string(TOLOWER ${CMAKE_PROJECT_NAME} MOBILITYDB_LOWERCASE_NAME)
set(MOBILITYDB_EXTENSION_FILE "${MOBILITYDB_LOWERCASE_NAME}--${PROJECT_VERSION}.sql")
set(MOBILITYDB_DATAGEN_EXTENSION_FILE "${MOBILITYDB_LOWERCASE_NAME}_datagen--${PROJECT_VERSION}.sql")
set(MOBILITYDB_MEST_EXTENSION_FILE "${MOBILITYDB_LOWERCASE_NAME}_mest--${PROJECT_VERSION}.sql")

# Option to build the extension mobilitydb_mest, the multi-entry operator
# classes of the temporal types, which require the access methods of the mest
# extension where it is installed
option(MEST
  "Set MEST (default=OFF) to build the extension mobilitydb_mest, which requires
  the mest extension
  "
  OFF
)

# Option to show debug messages for analyzing the selectivity estimation
option(DEBUG_SELECTIVITY
  "Set DEBUG_SELECTIVITY (default=OFF) to show debug messages for analyzing the
  selectivity estimation
  "
  OFF
)

if(DEBUG_SELECTIVITY)
  message(STATUS "Showing debug messages for selectivity estimation")
endif()

#-------------------------------------
# PostgreSQL and PostGIS
#-------------------------------------

if(WIN32)
  link_directories(${POSTGRESQL_LIBRARIES})
  link_libraries(postgres)
endif()

#--------------------------------
# Headers of MobilityDB
#--------------------------------

add_library(mobilitydb_headers INTERFACE)
target_include_directories(mobilitydb_headers INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/pg_include")
# The headers of the part of PostGIS that runs in the server
target_include_directories(mobilitydb_headers SYSTEM INTERFACE
  "${CMAKE_SOURCE_DIR}/postgis/libpgcommon")
target_link_libraries(mobilitydb_headers INTERFACE meos_headers)

add_subdirectory("src")

# Must be after add_library
if(CMAKE_GENERATOR STREQUAL "Visual Studio 17 2022")
  # Enable all warnings on MobilityDB
  target_compile_options(pg_temporal PRIVATE "/W4")
  target_compile_options(pg_geo PRIVATE "/W4")
  foreach(_family ${FAMILIES})
    target_compile_options(pg_${_family} PRIVATE "/W4")
  endforeach()
endif()

#--------------------------------
# Build MobilityDB library
#--------------------------------

foreach(_target temporal geo ${FAMILIES})
  list(APPEND PROJECT_OBJECTS "$<TARGET_OBJECTS:pg_${_target}>")
endforeach()
list(APPEND PROJECT_OBJECTS "$<TARGET_OBJECTS:libpgcommon>")

# Build the library
add_library(${MOBILITYDB_LIB_NAME} SHARED ${PROJECT_OBJECTS})
if(APPLE)
  # On macOS PG extensions are loaded as dylibs via dlopen. Let unresolved
  # symbols (palloc, errmsg, etc.) be resolved at load time against the
  # running postgres process. -bundle_loader is invalid with -dynamiclib.
  set_target_properties(${MOBILITYDB_LIB_NAME} PROPERTIES
    SUFFIX ".dylib"
    LINK_FLAGS "-Wl,-undefined,dynamic_lookup"
  )
endif()

#--------------------------------
# Specify libraries to link
#--------------------------------

# Link to MEOS static library (built with MEOS=0)
# This was built by the meos subdirectory before mobilitydb subdirectory
target_link_libraries(${MOBILITYDB_LIB_NAME} meos)

# Link to pgtypes and postgis static libraries
target_link_libraries(${MOBILITYDB_LIB_NAME} pgtypes)
target_link_libraries(${MOBILITYDB_LIB_NAME} postgis)

target_link_libraries(${MOBILITYDB_LIB_NAME} ${JSON-C_LIBRARIES})
target_link_libraries(${MOBILITYDB_LIB_NAME} ${PROJ_LIBRARIES})
if(H3)
  target_link_libraries(${MOBILITYDB_LIB_NAME} ${H3_LIBRARY})
endif()
if(RASTER)
  # The raster objects decode raster files through GDAL; link it here since the
  # requirement does not propagate through $<TARGET_OBJECTS:pg_raster>.
  target_link_libraries(${MOBILITYDB_LIB_NAME} ${GDAL_LIBRARY})
endif()
if(POINTCLOUD)
  # The object library cannot pass on what it links to
  target_link_libraries(${MOBILITYDB_LIB_NAME} pointcloud_libpc)
endif()
if(WIN32)
  message(STATUS "Adding PostGIS as a target link library")
  target_link_libraries(${MOBILITYDB_LIB_NAME} ${POSTGIS_LIBRARY})
endif()

#--------------------------------
# Belongs to MobilityDB
#--------------------------------

message(STATUS "Including SQL definitions and tests")
add_subdirectory(sql)
add_subdirectory(datagen)
if(MEST)
  add_subdirectory(mest)
endif()
add_subdirectory(test)

add_custom_target(mobilitydb_sql ALL DEPENDS ${CMAKE_BINARY_DIR}/${MOBILITYDB_EXTENSION_FILE})
add_custom_target(mobilitydb_datagen_sql ALL DEPENDS ${CMAKE_BINARY_DIR}/${MOBILITYDB_DATAGEN_EXTENSION_FILE})
add_custom_target(mobilitydb_control ALL DEPENDS ${CMAKE_BINARY_DIR}/mobilitydb.control)
if(MEST)
  add_custom_target(mobilitydb_mest_sql ALL DEPENDS ${CMAKE_BINARY_DIR}/${MOBILITYDB_MEST_EXTENSION_FILE})
  add_custom_target(mobilitydb_mest_control ALL DEPENDS ${CMAKE_BINARY_DIR}/mobilitydb_mest.control)
endif()

install(
  FILES "${CMAKE_BINARY_DIR}/mobilitydb.control" "${CMAKE_BINARY_DIR}/${MOBILITYDB_EXTENSION_FILE}"
  DESTINATION "${POSTGRESQL_SHARE_DIR}/extension")
install(TARGETS ${MOBILITYDB_LIB_NAME} DESTINATION "${POSTGRESQL_DYNLIB_DIR}")
install(
  FILES "${CMAKE_BINARY_DIR}/mobilitydb_datagen.control" "${CMAKE_BINARY_DIR}/${MOBILITYDB_DATAGEN_EXTENSION_FILE}"
  DESTINATION "${POSTGRESQL_SHARE_DIR}/extension")
if(MEST)
  install(
    FILES "${CMAKE_BINARY_DIR}/mobilitydb_mest.control" "${CMAKE_BINARY_DIR}/${MOBILITYDB_MEST_EXTENSION_FILE}"
    DESTINATION "${POSTGRESQL_SHARE_DIR}/extension")
endif()

#-----------------------------------------------------------------------------
# The End
#-----------------------------------------------------------------------------
