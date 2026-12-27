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

add_library(pg_h3 OBJECT
  h3index.c
  # The DggsCellOps faces shared with quadbin and s2cell, wrapped where
  # quadbin_ops.c and s2cell_ops.c wrap theirs.
  h3index_ops.c
  h3index_sets.c
  th3index.c
  th3index_inspection.c
  th3index_hierarchy.c
  th3index_latlng.c
  th3index_edges.c
  th3index_vertices.c
  th3index_traversal.c
  th3index_metrics.c
  th3index_compops.c
  th3index_spatialrels.c
  # Static-geometry → H3 cell / cell set + the Set ever-intersects
  # predicate that consumes the resulting cell set against a th3index
  # trip path (cross-platform spatial prefilter).
  h3_geo.c
  # 287_th3index_casts.in.sql reuses functions defined in 282 — no
  # standalone C wrapper file needed for the cast SQL.
  # 274_th3index_accessors.in.sql routes directly to the generic
  # Temporal_start_value / Temporal_value_n / … symbols, so no
  # standalone C wrapper file is needed for the accessors either.
  )
target_link_libraries(pg_h3 PRIVATE mobilitydb_headers)
