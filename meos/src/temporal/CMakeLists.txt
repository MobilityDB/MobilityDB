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

set(TEMPORAL_SOURCES
  doublen.c
  lifting.c
  meos.c
  meos_catalog.c
  skiplist.c
  set.c
  set_aggfuncs.c
  set_ops.c
  span.c
  span_aggfuncs.c
  span_index.c
  span_ops.c
  span_spgist.c
  span_sel.c
  span_stats.c
  stats_state.c
  spanset.c
  spanset_ops.c
  tbool_ops.c
  tbox.c
  tbox_index.c
  tcellindex.c
  temporal.c
  temporal_aggfuncs.c
  temporal_analytics.c
  temporal_boxops.c
  temporal_compops.c
  temporal_modif.c
  temporal_posops.c
  temporal_restrict.c
  temporal_rtree.c
  temporal_sptree.c
  temporal_sel.c
  temporal_stats.c
  temporal_tile.c
  temporal_waggfuncs.c
  tinstant.c
  tnumber_distance.c
  tnumber_mathfuncs.c
  tnumber_spgist.c
  tsequence.c
  tsequenceset.c
  ttext_funcs.c
  type_in.c
  type_out.c
  type_parser.c
  type_util.c
)

add_library(temporal OBJECT ${TEMPORAL_SOURCES})
target_link_libraries(temporal PRIVATE meos_headers)
# The versions that meos_version() and meos_full_version() return
target_compile_definitions(temporal PRIVATE
  "MEOS_VERSION_STRING=\"${MEOS_VERSION_STRING}\""
  "POSTGRESQL_VERSION_STRING=\"${POSTGRESQL_VERSION_STRING}\""
  "POSTGIS_VERSION_STRING=\"${POSTGIS_VERSION_STR}\"")
if(DEBUG_EXPAND)
  target_compile_definitions(temporal PRIVATE DEBUG_EXPAND=1)
endif()
# skiplist.c defines ffsl(), which finds the lowest bit set, where the C library
# has none
check_symbol_exists(ffsl "string.h" HAS_FFSL)
if(NOT HAS_FFSL)
  message(STATUS "No ffsl functions provided")
  target_compile_definitions(temporal PRIVATE NO_FFSL)
endif()
