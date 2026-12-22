add_library(libpgcommon OBJECT
  gserialized_gist.c
  lwgeom_cache.c
  lwgeom_pg.c
  # lwgeom_transform.c: the Proj object cache is MEOS's, in
  # meos/src/geo/tspatial_transform_cache.c, in both builds
  shared_gserialized.c
  )

# The part of PostGIS that runs in the PostgreSQL server
target_link_libraries(libpgcommon PRIVATE
  postgis_headers server_headers pgtypes_headers)
# MobilityDB does not maintain these sources
if(NOT MSVC)
  target_compile_options(libpgcommon PRIVATE "-w")
endif()
