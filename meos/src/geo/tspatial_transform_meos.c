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
 * @brief Cache of the PROJ transformations of MEOS, kept per thread, the systems read
 * from the file spatial_ref_sys.csv
 */

#include "geo/meos_transform.h"

/* C */
#include <string.h>
#include <stdio.h>
/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include "temporal/temporal.h"
#include "geo/tspatial_transform_cache.h"

/* Global variable to hold the Proj object cache */
static MEOS_TLS MEOSPROJSRSCache *MEOS_PROJ_CACHE = NULL;
/* File the systems of the Proj object cache were read from */
static MEOS_TLS char *MEOS_PROJ_CACHE_PATH = NULL;

/*****************************************************************************
 * Definitions for reading the spatial_ref_sys.csv file
 *****************************************************************************/

/* Maximum length in characters of a header record in the input CSV file */
#define MAX_LEN_HEADER 1024
/* Maximum length in characters of a geometry in the input data */
#define MAX_LEN_SRS_RECORD 5120
/* Location of the spatial_ref_sys.csv file, the one the build installs */
char *SPATIAL_REF_SYS_CSV = MEOS_DATAROOTDIR "/spatial_ref_sys.csv";
/* Copy of the path given to the last call of
 * `meos_set_spatial_ref_sys_csv()` */
static char *SPATIAL_REF_SYS_CSV_COPY = NULL;

/**
 * @ingroup meos_setup
 * @brief Set the location of the SPATIAL_REF_SYS_CSV files
 * @details The function keeps a copy of the path and frees the copy it kept
 * for an earlier call, as #meos_set_ways_csv does. A null path is refused and
 * the path kept before stays in use.
 * @param[in] path Full path to the spatial reference systems CSV file
 */
void
meos_set_spatial_ref_sys_csv(const char* path)
{
  /* Ensure the validity of the arguments */
  if (! ensure_not_null(path))
    return;
  char *copy = malloc(strlen(path) + 1);
  if (! copy)
  {
    meos_error(ERROR, MEOS_ERR_MEMORY_ALLOC_ERROR,
      "Cannot allocate the path of the spatial reference systems file");
    return;
  }
  strcpy(copy, path);
  free(SPATIAL_REF_SYS_CSV_COPY);
  SPATIAL_REF_SYS_CSV_COPY = copy;
  SPATIAL_REF_SYS_CSV = copy;
}

/**
 * @brief Get the Proj cache entry from the global variable if one exists
 * @details If it doesn't exist, or holds the systems of a file other than
 * the one #meos_set_spatial_ref_sys_csv names last, make a new blank one and
 * return it, as GetWaysCache of ways_meos.c makes its cache anew: the systems
 * of a file answer for that file alone. The path of the file is held per
 * thread with the cache, so each thread's cache follows the file it reads.
 */
MEOSPROJSRSCache *
GetMEOSPROJSRSCache(void)
{
  if (MEOS_PROJ_CACHE && MEOS_PROJ_CACHE_PATH &&
      strcmp(MEOS_PROJ_CACHE_PATH, SPATIAL_REF_SYS_CSV) == 0)
    return MEOS_PROJ_CACHE;
  char *path = malloc(strlen(SPATIAL_REF_SYS_CSV) + 1);
  if (! path)
  {
    meos_error(ERROR, MEOS_ERR_MEMORY_ALLOC_ERROR,
      "Cannot allocate the path of the Proj object cache");
    return NULL;
  }
  strcpy(path, SPATIAL_REF_SYS_CSV);
  /* Free the systems and the path of another file */
  meos_finalize_projsrs();
  MEOS_PROJ_CACHE_PATH = path;
  MEOSPROJSRSCache* cache = MEOS_PROJ_CACHE;
  if (! cache)
  {
    /* Allocate memory */
    cache = palloc(sizeof(MEOSPROJSRSCache));
    if (! cache)
    {
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "Unable to allocate space for MEOSPROJSRSCache");
      return NULL;
    }
    cache->PROJSRSCacheCount = 0;
    MEOS_PROJ_CACHE = cache;
  }
  return cache;
}
/**
 * @ingroup meos_setup
 * @brief Destroy all the malloc'ed PROJ objects stored in the PROJSRSCache
 */
void
meos_finalize_projsrs(void)
{
  /* Idempotency: only destroy a live cache, and null the slot so a
   * second finalize call does not double-free the cache and its
   * stored projections. */
  free(MEOS_PROJ_CACHE_PATH);
  MEOS_PROJ_CACHE_PATH = NULL;
  MEOSPROJSRSCache *cache = MEOS_PROJ_CACHE;
  if (! cache)
    return;
  for (uint32_t i = 0; i < cache->PROJSRSCacheCount; i++)
  {
    if (cache->MEOSPROJSRSCache[i].projection)
      PROJSRSDestroyPJ(cache->MEOSPROJSRSCache[i].projection);
    if (cache->MEOSPROJSRSCache[i].authtext)
      pfree(cache->MEOSPROJSRSCache[i].authtext);
    if (cache->MEOSPROJSRSCache[i].urn)
      pfree(cache->MEOSPROJSRSCache[i].urn);
    pfree(cache->MEOSPROJSRSCache[i].from_def);
    pfree(cache->MEOSPROJSRSCache[i].to_def);
    pj_region_destroy(cache->MEOSPROJSRSCache[i].region);
  }
  pfree(cache);
  MEOS_PROJ_CACHE = NULL;
  return;
}

/**
 * @brief Make the entries of the Proj object cache, which MEOS allocates
 * where it allocates any value
 */
void *
proj_cache_enter(void)
{
  return NULL;
}

/**
 * @brief Go back after #proj_cache_enter, which MEOS needs not
 */
void
proj_cache_leave(void *state)
{
  (void) state;
  return;
}

/**
 * @brief Read one comma-separated field into a buffer and advance past it
 * @details A field carrying a comma is quoted and a quote inside such a field
 * is written twice, so a reader that stops at the next comma delivers part of
 * a field: a proj4 string states a datum shift as @p +towgs84=dx,dy,dz and
 * carries three commas of its own.
 * @param[in,out] pos Position in the row, left after the field's separator
 * @param[out] buf Buffer receiving the field, unquoted and terminated
 * @param[in] bufsize Size of @p buf
 * @return True if the field is read, false where it does not fit
 */
static bool
csv_read_field(char **pos, char *buf, size_t bufsize)
{
  char *p = *pos;
  size_t n = 0;
  bool quoted = (*p == '"');
  if (quoted)
    p++;
  while (*p)
  {
    if (quoted && *p == '"')
    {
      /* A doubled quote stands for one quote, a single one closes the field */
      if (*(p + 1) != '"')
      {
        p++;
        break;
      }
      p++;
    }
    else if (! quoted && (*p == ',' || *p == '\n' || *p == '\r'))
      break;
    if (n + 1 >= bufsize)
      return false;
    buf[n++] = *p++;
  }
  buf[n] = '\0';
  /* Leave the position after the comma that closes the field */
  while (*p == '\r')
    p++;
  if (*p == ',')
    p++;
  *pos = p;
  return true;
}

/**
 * @brief A row of the file `spatial_ref_sys.csv`, its four fields read
 */
typedef struct
{
  char auth_name[256];
  char auth_srid[256];
  char proj4text[2048];
  char srtext[2048];
} SrsRow;

/**
 * @brief Return the file `spatial_ref_sys.csv` opened past its header line,
 * or @p NULL where it cannot be opened
 */
static FILE *
srs_csv_open(void)
{
  FILE *file = fopen(SPATIAL_REF_SYS_CSV, "r");
  if (! file)
    return NULL;
  /* Read and discard the first line of the file with the headers */
  char header_buffer[MAX_LEN_HEADER];
  int nread = fscanf(file, "%1023s\n", header_buffer);
  (void) nread;
  return file;
}

/**
 * @brief Read the next row of the file `spatial_ref_sys.csv` into the last
 * argument, return false at the end of the file
 * @details A record longer than the buffer would be read as two, and its
 * halves parsed as two malformed records, so the remainder of its line is
 * discarded; a record whose fields do not fit is skipped. The rows of
 * #GetProjStringsSPI and #GetSridSPI, each fields read by #csv_read_field
 * @param[in] file File, as #srs_csv_open opens it
 * @param[out] row Row read
 */
static bool
srs_csv_next(FILE *file, SrsRow *row)
{
  char line[MAX_LEN_SRS_RECORD];
  while (fgets(line, sizeof(line), file))
  {
    size_t linelen = strlen(line);
    if (linelen == sizeof(line) - 1 && line[linelen - 1] != '\n')
    {
      int c;
      while ((c = fgetc(file)) != '\n' && c != EOF)
        ;
      continue;
    }
    /* Read each line from the file as the four fields of a record */
    char *pos = line;
    if (csv_read_field(&pos, row->auth_name, sizeof(row->auth_name)) &&
        csv_read_field(&pos, row->auth_srid, sizeof(row->auth_srid)) &&
        csv_read_field(&pos, row->proj4text, sizeof(row->proj4text)) &&
        csv_read_field(&pos, row->srtext, sizeof(row->srtext)))
      return true;
  }
  return false;
}

PjStrs
GetProjStringsSPI(int32_t srid)
{
  PjStrs strs;
  memset(&strs, 0, sizeof(strs));

  FILE *file = srs_csv_open();
  if (! file)
  {
    printf("Cannot open the spatial_ref_sys.csv file (reading from %s)\n", SPATIAL_REF_SYS_CSV);
    return strs;
  }

  /* Continue reading the file */
  bool found = false;
  SrsRow row;
  while (srs_csv_next(file, &row))
  {
    int32_t auth_srid = atoi(row.auth_srid);
    if (auth_srid == srid)
    {
      char tmp[MAX_PROJ_LEN];
      snprintf(tmp, MAX_PROJ_LEN, "%s:%d", row.auth_name, auth_srid);
      /* Copied as PostGIS copies them (SPI_pstrdup), since pjstrs_pfree and
       * the projection cache free them with pfree */
      strs.authtext = pstrdup(tmp);
      strs.proj4text = pstrdup(row.proj4text);
      strs.srtext = pstrdup(row.srtext);
      found = true;
      break;
    }
  }

  if (ferror(file))
  {
    printf("Error reading the spatial_ref_sys.csv file");
    fclose(file);
    return strs;
  }

  if (! found)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Cannot find SRID (%d) in spatial_ref_sys", srid);
  }
  fclose(file);
  return strs;
}

/**
 * @brief Return the SRID of an authority and its code read from the file
 * `spatial_ref_sys.csv`, or @p SRID_INVALID where the file has no such row
 * @details The reverse of #GetProjStringsSPI over the same rows. The file
 * states no SRID of its own: the SRID of a row is its code, as
 * #GetProjStringsSPI reads it
 * @param[in] auth_name Authority, as `EPSG`
 * @param[in] auth_srid Code of the system in the authority
 */
int32_t
GetSridSPI(const char *auth_name, int32_t auth_srid)
{
  FILE *file = srs_csv_open();
  if (! file)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Cannot open the spatial_ref_sys.csv file (reading from %s)",
      SPATIAL_REF_SYS_CSV);
    return SRID_INVALID;
  }
  int32_t result = SRID_INVALID;
  SrsRow row;
  while (srs_csv_next(file, &row))
  {
    if (atoi(row.auth_srid) == auth_srid &&
        strcmp(row.auth_name, auth_name) == 0)
    {
      result = auth_srid;
      break;
    }
  }
  /* A failed read is no answer, as for #GetProjStringsSPI */
  if (ferror(file))
  {
    fclose(file);
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Error reading the spatial_ref_sys.csv file");
    return SRID_INVALID;
  }
  fclose(file);
  return result;
}
