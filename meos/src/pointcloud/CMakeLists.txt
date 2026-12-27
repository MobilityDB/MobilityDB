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

set(POINTCLOUD_SRCS
  # Static base types — opaque byte-level helpers that treat
  # pcpoint / pcpatch as varlena blobs. Schema-aware dimension
  # access lives in the PG wrapper layer (needs pointcloud_formats
  # lookup).
  pcpoint.c
  pcpatch.c

  # Set types over pcpoint / pcpatch, the typed functions of the generic set
  # kernels of meos/src/temporal/set.c, as geo/geoset.c is for geometries.
  # Same-pcid on the constructor path is enforced inside set_make_exp.
  pcset.c

  # Bounding-box type — fixed-size struct mirroring STBox with an
  # extra pcid field. Pcpatch → TPCBox is free (embedded
  # PCBOUNDS); pcpoint → TPCBox goes via the schema hook.
  tpcbox.c

  # TPCBox bbox helpers for temporal pointcloud types (set-from-
  # instant, expand, array aggregation). These are called by the
  # generic temporal_bbox machinery in meos/src/temporal. The topological
  # bounding-box operators taking a temporal point cloud sit beside the
  # dispatchers they call, as in meos/src/geo/tgeo_boxops.c.
  tpc_boxops.c

  # Position bounding-box operators taking a temporal point cloud, mirroring
  # meos/src/geo/tspatial_posops.c.
  tpc_posops.c

  # Function-pointer hook that lets the MEOS-layer bbox helpers
  # resolve a pgpointcloud PCSCHEMA by pcid without touching PG
  # catalogs. The PG extension installs the implementation in
  # mobilitydb_init.
  schema_hook.c

  # GiST / SP-GiST strategy dispatch tables for TPCBox, mirroring
  # meos/src/geo/stbox_index.c.  Pure leaf/inner consistency
  # logic — the GiST support functions live in the PG layer.
  tpcbox_index.c

  # Transitional vendoring of pgPointCloud's pc_(point|patch)_(de)serialize
  # helpers. They live in upstream's pgsql/pc_pgsql.c so they don't reach
  # libpc.a; this file self-empties (#if !PC_API_HAS_SERIALIZE) once
  # upstream's PR moves them into lib/. See pgsql_compat.h for details.
  pgsql_compat.c

  # C-side decompose/filter/rebuild primitive for pcpatch. The
  # foundation per-point operators (atTpcbox per-point, eIntersects,
  # fast points(tpcpatch) SRF) delegate into.
  pcpatch_decompose.c

  # Per-point geo-spatial predicates for tpcpoint: eintersects_tpcpoint_geo,
  # nad_tpcpoint_geo.
  tpcpoint_spatialfuncs.c

  # Geometric representation of pcpatch / tpcpatch: pcpatch_to_geom,
  # tpcpatch_to_tgeometry.
  tpcpatch_spatialfuncs.c

  # Temporal<T> value surface (constructors, accessors, restrictions) for the
  # temporal pgpointcloud types, generated from the tjsonb reference by
  # tools/codegen/temporal_basetype/generate.py.
  tpcpoint.c
  tpcpatch.c

  # Ever/always and temporal comparisons for the temporal pgpointcloud
  # types — typed wrappers over the generic eacomp_* / tcomp_* kernels,
  # mirroring meos/src/cbuffer/tcbuffer_compops.c.
  tpc_compops.c
)

# Probe whether the linked libpc.a already declares pc_patch_deserialize
# at the lib/ level (i.e. upstream merged the move). Default OFF until
# the subtree is bumped to a release including the change. The probe
# includes pc_api.h, which includes the pc_config.h that
# pointcloud-pg/CMakeLists.txt writes.
include(CheckCSourceCompiles)
set(CMAKE_REQUIRED_INCLUDES
  ${CMAKE_SOURCE_DIR}/pointcloud-pg/lib
  ${CMAKE_BINARY_DIR}/pointcloud-pg/lib)
check_c_source_compiles("
  #include \"pc_api.h\"
  int main(void) { (void)&pc_patch_deserialize; return 0; }
" PC_API_HAS_SERIALIZE)
unset(CMAKE_REQUIRED_INCLUDES)
if(PC_API_HAS_SERIALIZE)
  set(_has_serialize 1)
  message(STATUS "pgPointCloud serialize helpers found in lib/pc_api.h — vendored shim disabled")
else()
  set(_has_serialize 0)
  message(STATUS "pgPointCloud serialize helpers not in lib/pc_api.h — vendored shim active (pgsql_compat.c)")
endif()

# The functions MEOS alone states are selected by file, as in meos/src/geo
if(MEOS)
  list(APPEND POINTCLOUD_SRCS pcpatch_meos.c)
endif()

add_library(pointcloud OBJECT ${POINTCLOUD_SRCS})

# libpc, with its include directories
target_link_libraries(pointcloud PRIVATE meos_headers pointcloud_libpc)
target_compile_definitions(pointcloud PRIVATE
  PC_API_HAS_SERIALIZE=${_has_serialize})
