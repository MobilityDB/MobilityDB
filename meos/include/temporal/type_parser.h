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
 * @brief Functions for parsing temporal types
 */

#ifndef __TYPE_PARSER_H__
#define __TYPE_PARSER_H__

/* MEOS */
#include <meos.h>
#include "temporal/meos_catalog.h"

/*****************************************************************************/

pg_nodiscard extern bool ensure_end_input(const char **str, const char *type);
extern void p_whitespace(const char **str);
extern bool p_delimchar(const char **str, char delim);
extern bool p_obrace(const char **str);
pg_nodiscard extern bool ensure_obrace(const char **str, const char *type);
extern bool p_cbrace(const char **str);
pg_nodiscard extern bool ensure_cbrace(const char **str, const char *type);
extern bool p_obracket(const char **str);
extern bool p_cbracket(const char **str);
extern bool p_oparen(const char **str);
pg_nodiscard extern bool ensure_oparen(const char **str, const char *type);
extern bool p_cparen(const char **str);
pg_nodiscard extern bool ensure_cparen(const char **str, const char *type);
extern bool p_comma(const char **str);
extern bool basetype_parse(const char **str, MeosType basetypid, char delim,
  Datum *result);
extern bool double_parse(const char **str, double *result);
extern bool elem_parse(const char **str, MeosType basetype, Datum *result);
extern Set *set_parse(const char **str, MeosType basetype);
extern bool span_parse(const char **str, MeosType spantype, bool end,
  Span *span);
extern SpanSet *spanset_parse(const char **str, MeosType spantype);
extern TBox *tbox_parse(const char **str);
extern TimestampTz timestamp_parse(const char **str);
extern bool interp_parse(const char **str, MeosType temptype,
  interpType *result);
extern TInstant *tinstant_parse(const char **str, MeosType temptype, bool end);
extern TSequence *tdiscseq_parse(const char **str, MeosType temptype);
extern TSequence *tcontseq_parse(const char **str, MeosType temptype, 
  interpType interp, bool end);
extern TSequenceSet *tsequenceset_parse(const char **str, MeosType temptype,
  interpType interp);
extern Temporal *temporal_parse(const char **str, MeosType temptype);
extern Temporal *temporal_in_subtype(Temporal *temp, tempSubtype subtype);

/*****************************************************************************/

#endif /* __TYPE_PARSER_H__ */
