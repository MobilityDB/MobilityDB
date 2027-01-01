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

# Unit tests of the exact predicates of meos/include/geo/geo_funcs.h
#
# These programs test internal functions of the geometry engine, as the
# programs of ../rgeo do for the rigid geometries: they need the internal
# headers, so CMake builds them, and their names end in _unit.c so that CI
# does not take them for tests of the public API.
#
# Run them with
#   ctest -R _unit

add_executable(arc_cross_unit arc_cross_unit.c)
target_link_libraries(arc_cross_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME arc_cross_unit COMMAND arc_cross_unit)

add_executable(relate_arc_end_unit relate_arc_end_unit.c)
target_link_libraries(relate_arc_end_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME relate_arc_end_unit COMMAND relate_arc_end_unit)

add_executable(relate_repeated_vertex_unit relate_repeated_vertex_unit.c)
target_link_libraries(relate_repeated_vertex_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME relate_repeated_vertex_unit COMMAND relate_repeated_vertex_unit)

add_executable(relate_sliver_unit relate_sliver_unit.c)
target_link_libraries(relate_sliver_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME relate_sliver_unit COMMAND relate_sliver_unit)

add_executable(relate_cache_unit relate_cache_unit.c)
target_link_libraries(relate_cache_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME relate_cache_unit COMMAND relate_cache_unit)

add_executable(cross3_overflow_unit cross3_overflow_unit.c)
target_link_libraries(cross3_overflow_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME cross3_overflow_unit COMMAND cross3_overflow_unit)

add_executable(incircle_range_unit incircle_range_unit.c)
target_link_libraries(incircle_range_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME incircle_range_unit COMMAND incircle_range_unit)

add_executable(empty_point_unit empty_point_unit.c)
target_link_libraries(empty_point_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME empty_point_unit COMMAND empty_point_unit)

add_executable(ray_cast_unit ray_cast_unit.c)
target_link_libraries(ray_cast_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME ray_cast_unit COMMAND ray_cast_unit)

add_executable(shift_signs_unit shift_signs_unit.c)
target_include_directories(shift_signs_unit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(shift_signs_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME shift_signs_unit COMMAND shift_signs_unit)

add_executable(trig_nearest_unit trig_nearest_unit.c)
target_include_directories(trig_nearest_unit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(trig_nearest_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME trig_nearest_unit COMMAND trig_nearest_unit)

add_executable(mercator_lat_unit mercator_lat_unit.c)
target_include_directories(mercator_lat_unit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mercator_lat_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME mercator_lat_unit COMMAND mercator_lat_unit)

add_executable(geodetic_fraction_unit geodetic_fraction_unit.c)
target_include_directories(geodetic_fraction_unit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(geodetic_fraction_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME geodetic_fraction_unit COMMAND geodetic_fraction_unit)

add_executable(within_time_unit within_time_unit.c)
target_link_libraries(within_time_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME within_time_unit COMMAND within_time_unit)

add_executable(spheroid_within_unit spheroid_within_unit.c)
target_include_directories(spheroid_within_unit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(spheroid_within_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME spheroid_within_unit COMMAND spheroid_within_unit)

add_executable(simple_traj_unit simple_traj_unit.c)
target_link_libraries(simple_traj_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME simple_traj_unit COMMAND simple_traj_unit)

add_executable(planar_meet_unit planar_meet_unit.c)
target_link_libraries(planar_meet_unit ${MEOS_LIB_NAME} postgis pgtypes m)
add_test(NAME planar_meet_unit COMMAND planar_meet_unit)
