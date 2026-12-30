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
 * @brief Check the DE-9IM matrix of the WKT geometry pairs read on the
 * standard input, one `wkt1|wkt2` or `wkt1|wkt2|expected` record per line
 * @details A record without an expected matrix prints the nine-character
 * matrix #geom_relate answers, or the word `UNSUPPORTED` where it answers
 * none. A record with an expected matrix is checked against it and counted,
 * the exit status reporting whether every record passed. A pair left
 * unanswered counts as a failure, so a coverage gap shows up as a red run
 * rather than as a silently skipped record. The expected matrix follows the
 * DE-9IM pattern alphabet, so `T` accepts any non-empty intersection and `*`
 * accepts anything.
 *
 * The engine under test is the native one, reached through #geom_relate, so
 * the answers are its own. The corpus
 * of expected matrices comes from the GEOS suite through
 * `relate_harvest_geos.py`, so the two answer the same question about the
 * same records.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

/**
 * @brief Return true if a matrix satisfies an expected DE-9IM pattern
 */
static bool
matrix_matches(const char *matrix, const char *pattern)
{
  for (int i = 0; i < 9; i++)
  {
    if (pattern[i] == '*')
      continue;
    if (pattern[i] == 'T')
    {
      if (matrix[i] == 'F')
        return false;
      continue;
    }
    if (pattern[i] != matrix[i])
      return false;
  }
  return true;
}

int
main(int argc, char **argv)
{
  size_t size_out;
  (void) argc; (void) argv;
  meos_initialize();
  /* A record the engine cannot answer must not end the run, so the handler
   * returns instead of exiting */
  meos_initialize_noexit_error_handler();
  /* The corpus holds geometries of any size, and a truncated line would be
   * reported as a parse failure of the engine rather than of the reader */
  char *line = NULL;
  size_t linesize = 0;
  int checked = 0, passed = 0, uncovered = 0;
  while (getline(&line, &linesize, stdin) > 0)
  {
    char *nl = strchr(line, '\n');
    if (nl)
      *nl = '\0';
    /* A corpus file carries its provenance in leading comment lines */
    if (line[0] == '#')
      continue;
    char *sep = strchr(line, '|');
    if (! sep)
      continue;
    *sep = '\0';
    char *second = sep + 1;
    char *expected = strchr(second, '|');
    if (expected)
      *expected++ = '\0';

    GSERIALIZED *gs1 = geom_in(line, -1);
    GSERIALIZED *gs2 = geom_in(second, -1);
    if (! gs1 || ! gs2)
    {
      printf("PARSE-ERROR\n");
      if (gs1) meos_free(gs1);
      if (gs2) meos_free(gs2);
      continue;
    }
    char *matrix = geom_relate(gs1, gs2, &size_out);
    bool covered = (matrix != NULL);
    meos_free(gs1); meos_free(gs2);

    if (! expected)
      printf("%s\n", covered ? matrix : "UNSUPPORTED");
    else if (! covered)
    {
      uncovered++;
      printf("UNANSWERED expected=%s  %s|%s\n", expected, line, second);
    }
    else
    {
      checked++;
      if (matrix_matches(matrix, expected))
        passed++;
      else
        printf("FAIL got=%s expected=%s  %s|%s\n", matrix, expected, line,
          second);
    }
    if (matrix)
      meos_free(matrix);
  }
  meos_free(line);
  meos_finalize();
  if (checked || uncovered)
  {
    printf("%d of %d checked records pass, %d unanswered\n", passed, checked,
      uncovered);
    return (passed == checked && uncovered == 0) ? 0 : 1;
  }
  return 0;
}
