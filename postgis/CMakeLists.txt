# The raster core reads POSTGIS_GDAL_VERSION as major * 10000 + minor * 100 +
# patch, the encoding its version guards compare against, so derive it from the
# GDAL release CMake found. A build without the raster core reports 0, the
# value for a build carrying no GDAL.
set(POSTGIS_GDAL_VERSION 0)
if(RASTER)
  string(REGEX MATCH "^([0-9]+)\\.([0-9]+)\\.([0-9]+)" _gdal_version "${GDAL_VERSION}")
  if(_gdal_version)
    math(EXPR POSTGIS_GDAL_VERSION
      "${CMAKE_MATCH_1} * 10000 + ${CMAKE_MATCH_2} * 100 + ${CMAKE_MATCH_3}")
  else()
    message(FATAL_ERROR "Cannot read the GDAL version from '${GDAL_VERSION}'")
  endif()
  message(STATUS "POSTGIS_GDAL_VERSION: ${POSTGIS_GDAL_VERSION}")
endif()

# PostGIS
configure_file(liblwgeom/liblwgeom.h.in liblwgeom/liblwgeom.h)
configure_file(postgis_config.h.in postgis_config.h)
if(RASTER)
  configure_file(raster_config.h.in raster_config.h)
endif()

# The code reads geos_c.h for the types of the functions that convert between
# the geometries of PostGIS and GEOS. geos-none has a geos_c.h with these types
# only, so that the sources stay as they are and the build needs no GEOS. It
# comes first, before a directory that may hold the geos_c.h of the system.
add_library(postgis_headers INTERFACE)
target_include_directories(postgis_headers SYSTEM INTERFACE
  "${CMAKE_SOURCE_DIR}/meos/include/geos-none"
  ${PROJ_INCLUDE_DIRS}
  ${JSON-C_INCLUDE_DIRS}
  "${CMAKE_SOURCE_DIR}/postgis/liblwgeom"
  "${CMAKE_SOURCE_DIR}/postgis"
  "${CMAKE_BINARY_DIR}/postgis/liblwgeom"
  "${CMAKE_BINARY_DIR}/postgis")

add_subdirectory(liblwgeom)
if(NOT MEOS)
  add_subdirectory(libpgcommon)
endif()
if(RASTER)
  add_subdirectory(rt_core)
endif()
add_subdirectory(ryu)

set(POSTGIS_OBJECTS ${POSTGIS_OBJECTS} "$<TARGET_OBJECTS:liblwgeom>")
if(RASTER)
  set(POSTGIS_OBJECTS ${POSTGIS_OBJECTS} "$<TARGET_OBJECTS:librtcore>")
endif()
set(POSTGIS_OBJECTS ${POSTGIS_OBJECTS} "$<TARGET_OBJECTS:ryu>")

add_library(postgis STATIC ${POSTGIS_OBJECTS})
# The geometry library calls entry points that meos/src/geo/geo_lwgeom_none.c
# answers (lwgeom_centroid from lwkmeans.c, ...). Where MEOS is the archive
# linked into the extension, the two archives depend on each other, and CMake
# reads the MEOS archive again after this one. /* MEOS */
if(NOT MEOS)
  target_link_libraries(postgis meos)
endif()
