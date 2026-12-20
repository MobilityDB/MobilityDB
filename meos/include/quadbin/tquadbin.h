/*****************************************************************************
 *
 * This MobilityDB code is provided under The PostgreSQL License.
 * Copyright (c) 2016-2026, Université libre de Bruxelles and MobilityDB
 * contributors
 *
 * MobilityDB includes portions of PostGIS version 3 source code released
 * under the GNU General Public License (GPLv2 or later).
 * Copyright (c) 2001-2026, PostGIS contributors
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose, without fee, and without a written
 * agreement is hereby granted, provided that the above copyright notice and
 * this paragraph and the following two paragraphs appear in all copies.
 *
 * IN NO EVENT SHALL UNIVERSITE LIBRE DE BRUXELLES BE LIABLE TO ANY PARTY FOR
 * DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES, INCLUDING
 * LOST PROFITS, ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION,
 * EVEN IF UNIVERSITE LIBRE DE BRUXELLES HAS BEEN ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 *
 * UNIVERSITE LIBRE DE BRUXELLES SPECIFICALLY DISCLAIMS ANY WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY
 * AND FITNESS FOR A PARTICULAR PURPOSE. THE SOFTWARE PROVIDED HEREUNDER IS ON
 * AN "AS IS" BASIS, AND UNIVERSITE LIBRE DE BRUXELLES HAS NO OBLIGATIONS TO
 * PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
 *
 *****************************************************************************/

/**
 * @file
 * @brief Internal declarations for the tquadbin type-inheritance boilerplate
 * @details This header is the analogue of `meos/include/h3/th3index.h`.
 * It carries the extern decls for the static helpers in `tquadbin.c`
 * that do not belong in the public `meos_quadbin.h`. The validity
 * macro `VALIDATE_TQUADBIN(temp, ret)`, used in every lifted function
 * and public accessor, lives in the public `meos_quadbin.h` alongside
 * the other type-validation macros so bindings can use it directly.
 *
 * Quadbin is the square/Web-Mercator (planar) counterpart of the
 * hexagonal/geodetic H3 index, so its temporal point bridge uses
 * `tgeompoint` rather than `tgeogpoint`.
 */

#ifndef __TQUADBIN_H__
#define __TQUADBIN_H__

#include <stdbool.h>
#include <stdint.h>

#include <meos.h>
#include <meos_quadbin.h>
#include "temporal/meos_catalog.h"
#include "temporal/temporal.h"

/*****************************************************************************
 * Validators (bodies in tquadbin.c)
 *****************************************************************************/

/**
 * @brief Ensure a (tquadbin, tquadbin) operand pair is safe to combine —
 * both are the right temptype and are synchronisable.
 */
pg_nodiscard extern bool ensure_valid_tquadbin_tquadbin(const Temporal *temp1,
  const Temporal *temp2);

/**
 * @brief Ensure a (tquadbin, quadbin) pair — the bare `Quadbin` is validated
 * only for non-zero (quadbin cells are non-zero by construction; zero is the
 * canonical invalid sentinel).
 */
pg_nodiscard extern bool ensure_valid_tquadbin_quadbin(const Temporal *temp, Quadbin cell);

/**
 * @brief Ensure a (tquadbin, tgeompoint) pair — used by the Web-Mercator
 * planar point bridges.
 */
pg_nodiscard extern bool ensure_valid_tquadbin_tgeompoint(const Temporal *temp1,
  const Temporal *temp2);

/*****************************************************************************
 * Split of a temporal point by the cells it crosses (body in tquadbin_ops.c,
 * typed by tgeompoint_quadbin_split and tgeogpoint_quadbin_split in the
 * same file)
 *****************************************************************************/

extern Temporal **tpoint_quadbin_split(const Temporal *temp,
  int32 resolution, bool border_inc, Datum **cells, int *count);

#endif /* __TQUADBIN_H__ */
