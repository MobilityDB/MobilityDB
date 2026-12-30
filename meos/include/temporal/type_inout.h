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
 * @brief Basic routines for spans (a.k.a. ranges) composed of two `Datum`
 * values and two Boolean values stating whether the bounds are inclusive
 */

#ifndef __TYPE_INOUT_H__
#define __TYPE_INOUT_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include "temporal/meos_catalog.h"

/*****************************************************************************
 * Definitions taken from the file liblwgeom_internal.h
 *****************************************************************************/

/* Any (absolute) values outside this range will be printed in scientific
 * notation */
#define OUT_MIN_DOUBLE 1E-8
#define OUT_MAX_DOUBLE 1E15
#define OUT_DEFAULT_DECIMAL_DIGITS 15

/* 17 digits are sufficient for round-tripping
 * Then we might add up to 8 (from OUT_MIN_DOUBLE) max leading zeroes (or
 * 2 digits for "e+") */
#define OUT_MAX_DIGITS 17 + 8

/* Limit for the max amount of characters that a double can use, including dot
 * and sign */
#define OUT_MAX_BYTES_DOUBLE (1 /* Sign */ + 2 /* 0.x */ + OUT_MAX_DIGITS)
#define OUT_DOUBLE_BUFFER_SIZE OUT_MAX_BYTES_DOUBLE + 1 /* +1 including NULL */

/*****************************************************************************/

/**
 * @brief Structure used for passing the parse state between the parsing
 * functions
 */
typedef struct
{
  const uint8_t *wkb;     /**< Points to start of WKB */
  size_t wkb_size;        /**< Expected size of WKB */
  bool swap_bytes;        /**< Do an endian flip? */
  uint8_t type;           /**< Current type we are handling */
  uint8_t spantype;       /**< Current span type we are handling */
  uint8_t basetype;       /**< Current base type we are handling */
  uint8_t temptype;       /**< Current temporal type we are handling */
  uint8_t subtype;        /**< Current temporal subtype we are handling */
  int32_t srid;           /**< Current SRID we are handling */
  bool ordered;           /**< Is the set ordered? */
  bool hasx;              /**< X? */
  bool hasz;              /**< Z? */
  bool hast;              /**< T? */
  bool geodetic;          /**< Geodetic? */
  bool has_srid;          /**< SRID? */
  interpType interp;      /**< Interpolation */
  bool error;             /**< An error was found */
  const uint8_t *pos;     /**< Current parse position */
} meos_wkb_parse_state;

/**
 * @brief Return the number of bytes of a WKB array that are left to read
 */
static inline size_t
wkb_bytes_left(const meos_wkb_parse_state *s)
{
  return (size_t) (s->wkb + s->wkb_size - s->pos);
}

/*****************************************************************************/

extern uint8_t *datum_as_wkb(Datum value, MeosType type, uint8_t variant,
  size_t *size_out);
extern char *datum_as_hexwkb(Datum value, MeosType type, uint8_t variant,
  size_t *size);

extern Datum type_from_wkb(const uint8_t *wkb, size_t size, MeosType type);
extern Datum type_from_hexwkb(const char *hexwkb, size_t size, MeosType type);

extern uint8_t *double_to_wkb_buf(const double d, uint8_t *buf,
  uint8_t variant);
extern uint8_t *int32_to_wkb_buf(const int i, uint8_t *buf, uint8_t variant);
extern uint8_t *span_to_wkb_buf(const Span *s, uint8_t *buf, uint8_t variant,
  bool component);
extern size_t span_to_wkb_size(const Span *s, bool component);
extern uint8_t *type_header_to_wkb_buf(MeosType type, uint8_t *buf,
  uint8_t variant);

extern bool wkb_parse_state_start(meos_wkb_parse_state *s, const uint8_t *wkb,
  size_t size);
extern int16_t int16_from_wkb_state(meos_wkb_parse_state *s);
extern int32_t int32_from_wkb_state(meos_wkb_parse_state *s);
extern double double_from_wkb_state(meos_wkb_parse_state *s);

/*****************************************************************************/

#endif /* __TYPE_INOUT_H__ */
