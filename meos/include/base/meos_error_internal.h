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
 * @brief Functions of the error handling that only MEOS and the libraries
 * vendored in it call. The public ones are in meos_error.h
 */

#ifndef __MEOS_ERROR_INTERNAL_H__
#define __MEOS_ERROR_INTERNAL_H__

/* C */
#include <stdbool.h>

/*
 * Saving the errors of a parse instead of raising them, the twin of the
 * ErrorSaveContext of PostgreSQL: a caller that asks whether a string is a
 * value of a type, as the item methods of a jsonpath do, parses it with its
 * errors saved and reads whether one occurred, rather than having the parser
 * raise its own error.
 */
extern bool *meos_error_save_begin(bool *occurred);
extern void meos_error_save_end(bool *previous);

/* Let a long computation be stopped between two of its steps */
extern void meos_check_for_interrupts(void);

#endif /* __MEOS_ERROR_INTERNAL_H__ */
