add_library(libpgcommon OBJECT
  gserialized_gist.c
  lwgeom_cache.c
  lwgeom_pg.c
  # lwgeom_transform.c: the Proj object cache is MEOS's, in
  # meos/src/geo/tspatial_transform_cache.c, in both builds
  shared_gserialized.c
  )

# The part of PostGIS that runs in the PostgreSQL server
target_include_directories(libpgcommon SYSTEM PRIVATE
  ${POSTGRESQL_INCLUDE_DIR}
  ${CMAKE_SOURCE_DIR}/pgtypes
  ${CMAKE_BINARY_DIR}/pgtypes)
if(WIN32)
  target_include_directories(libpgcommon SYSTEM PRIVATE
    ${POSTGRESQL_INCLUDE_DIR}/port/win32)
  if(MSVC)
    target_include_directories(libpgcommon SYSTEM PRIVATE
      ${POSTGRESQL_INCLUDE_DIR}/port/win32_msvc)
  endif()
endif()
# MobilityDB does not maintain these sources
if(NOT MSVC)
  target_compile_options(libpgcommon PRIVATE "-w")
endif()
