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
 * @brief MEOS-owned cache of parsed pgPointCloud PCSCHEMA values, keyed by
 * pcid
 * @details See @c meos/include/pointcloud/meos_schema_hook.h
 * for the design rationale.
 */

/* PostgreSQL */
#include <postgres.h>
/* pgPointcloud */
#include "pc_api.h"
#include "pc_api_internal.h"
/* libxml2 — the pointcloud family already links it for pc_schema_from_xml */
#include <libxml/parser.h>
#include <libxml/tree.h>
#include "stringbuffer.h"
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_pointcloud.h>
#include "base/meos_alloc_internal.h"
#include "temporal/temporal.h"
#include "pointcloud/meos_schema_hook.h"

/*****************************************************************************
 * Cache state
 *****************************************************************************/

/**
 * @brief Point cloud schema held in the cache, keyed by the pcid it belongs to
 */
typedef struct schema_entry {
  uint32_t pcid;
  PCSCHEMA *schema;
  int32_t srid;      /* cached so callers need not dereference PCSCHEMA */
  char *xml_text;    /* NULL if registered without XML */
  bool embedded;     /* carried in by a value, which no catalog states */
  bool recorded;     /* stated as its dimensions, in the record of them */
} schema_entry;

/* Small dynamic array; linear scan.  Workloads rarely exceed a handful
 * of pcids loaded at once, so a hash table is over-engineering.  Each thread
 * holds its own cache, as it holds its own timezone, PROJ and ways caches,
 * and #meos_finalize frees it */
static MEOS_TLS schema_entry *cache_buf = NULL;
static MEOS_TLS int cache_count = 0;
static MEOS_TLS int cache_cap = 0;
/* The place where the cache and its schemas live */
static MEOS_TLS MeosMemory *cache_memory = NULL;
/* True once the point cloud schemas document has been read into the cache of
 * this thread, so a miss on a pcid it does not state does not re-read it on
 * every lookup */
static MEOS_TLS bool schemas_xml_read = false;

/**
 * @brief Schema stated as its dimensions, which the program keeps for every
 *   thread
 * @details A schema registered through #meos_pc_schema_register_dims comes
 *   from one call on one thread, so no other thread can fetch it the way it
 *   reads the schemas document or the catalog of a host. The program keeps
 *   every such schema in the order of the calls, and each thread registers in
 *   its own cache the ones it has not yet taken, as every thread takes the
 *   zone the program names last (#meos_initialize_timezone) and reads the ways
 *   file #meos_set_ways_csv names last. #meos_pc_schema_clear empties the
 *   record, and every thread drops the schemas it took from it at its next
 *   lookup. The record is changed and read under a lock, the lock-free idiom
 *   of the zone of the program, and its generation, which counts the
 *   changes, is read with one atomic load, so a thread holding the record as
 *   it stands takes no lock.
 */
typedef struct pcschema_record
{
  uint32_t pcid;
  int32_t srid;
  char *compression;      /* NULL for none */
  PCDimensionSpec *dims;
  int ndims;
} pcschema_record;

static pcschema_record *record_buf = NULL;  /* MEOS: shared by every thread */
static int record_cap = 0;
static int record_count = 0;
static unsigned int record_clears = 0;      /* the times the record emptied */
static unsigned int record_gen = 1;         /* read with __atomic_load_n */
static int32 record_lock = 0;               /* 0 free / 1 held */
/* The record as the cache of this thread holds it: its generation, the times
 * it was emptied and the number of its schemas registered here */
static MEOS_TLS unsigned int record_gen_taken = 0;
static MEOS_TLS unsigned int record_clears_taken = 0;
static MEOS_TLS int record_taken = 0;

meos_pc_schema_fn_t meos_pc_schema_fn = NULL;
meos_pc_schema_expired_fn_t meos_pc_schema_expired_fn = NULL;
meos_pc_parse_xml_fn_t meos_pc_parse_xml_fn = NULL;

/* Registration, answering whether the cache took the schema; the public
 * entries below answer nothing, so a caller that must know reads this */
static bool schema_register(uint32_t pcid, PCSCHEMA *schema,
  const char *xml_text);
static bool schema_register_dims(uint32_t pcid, PCSCHEMA *schema);
static void cache_expire(void);
static void cache_drop(bool recorded_only);

/*****************************************************************************
 * Public API
 *****************************************************************************/

/**
 * @brief Internal helper — return the place where the cache lives
 */
static MeosMemory *
schema_memory(void)
{
  if (! cache_memory)
    cache_memory = meos_memory_create("point cloud schemas");
  return cache_memory;
}

/**
 * @brief Internal helper — copy @p xml into long-lived memory
 * @return palloc'd cstring that lives as long as the session
 * or NULL when @p xml is NULL.
 */
static char *
copy_xml_long_lived(const char *xml)
{
  if (! xml)
    return NULL;
  size_t len = strlen(xml);
  MeosMemory *previous = meos_memory_switch(schema_memory());
  char *out = palloc(len + 1);
  memcpy(out, xml, len + 1);
  meos_memory_switch(previous);
  return out;
}

/**
 * @brief Internal helper — allocate @p size bytes in long-lived memory
 * @return palloc'd memory that lives as long as the session
 */
static void *
alloc_long_lived(size_t size)
{
  MeosMemory *previous = meos_memory_switch(schema_memory());
  void *out = palloc(size);
  meos_memory_switch(previous);
  return out;
}

/* Acquire the lock of the record, as #program_tz_lock_acquire in pgtz.c */
static void
record_lock_acquire(void)
{
  int32 expected = 0;
  while (! __atomic_compare_exchange_n(&record_lock, &expected, 1,
      false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
    expected = 0;
}

/* Release the lock of the record, as #program_tz_lock_release in pgtz.c */
static void
record_lock_release(void)
{
  __atomic_store_n(&record_lock, 0, __ATOMIC_RELEASE);
}

/* Count a change of the record, as #meos_initialize_timezone counts the
 * namings of the zone of the program; the caller holds the lock */
static void
record_changed(void)
{
  /* The generation is odd, wrapping included, so it is never the 0 of a
   * thread holding nothing */
  __atomic_store_n(&record_gen, record_gen + 2, __ATOMIC_RELEASE);
}

/**
 * @brief Internal helper — append a schema stated as its dimensions to the
 *   record every thread reads
 * @details The calling thread holds the schema already, so it counts the
 *   appended one as taken when it holds the record as it stood
 */
static void
record_append(uint32_t pcid, int32_t srid, const char *compression,
  const PCDimensionSpec *dims, int ndims)
{
  PCDimensionSpec *copy = alloc_long_lived(sizeof(PCDimensionSpec) * ndims);
  for (int i = 0; i < ndims; i++)
  {
    copy[i] = dims[i];
    copy[i].name = copy_xml_long_lived(dims[i].name);
    copy[i].description = copy_xml_long_lived(dims[i].description);
    copy[i].interpretation = copy_xml_long_lived(dims[i].interpretation);
  }
  char *comp = copy_xml_long_lived(compression);

  record_lock_acquire();
  if (record_count == record_cap)
  {
    int new_cap = record_cap ? record_cap * 2 : 8;
    pcschema_record *new_buf = alloc_long_lived(sizeof(pcschema_record) *
      new_cap);
    if (record_buf)
    {
      memcpy(new_buf, record_buf, sizeof(pcschema_record) * record_count);
      pfree(record_buf);
    }
    record_buf = new_buf;
    record_cap = new_cap;
  }
  pcschema_record *rec = &record_buf[record_count];
  rec->pcid = pcid;
  rec->srid = srid;
  rec->compression = comp;
  rec->dims = copy;
  rec->ndims = ndims;
  bool held = record_gen_taken == record_gen;
  record_count++;
  record_changed();
  if (held)
  {
    record_taken = record_count;
    record_gen_taken = record_gen;
  }
  record_lock_release();
}

/* Free the schemas of the record, as #meos_pc_schema_clear frees those of
 * the cache; the caller holds the lock */
static void
record_empty(void)
{
  for (int i = 0; i < record_count; i++)
  {
    pcschema_record *rec = &record_buf[i];
    for (int j = 0; j < rec->ndims; j++)
    {
      pfree((char *) rec->dims[j].name);
      if (rec->dims[j].description)
        pfree((char *) rec->dims[j].description);
      pfree((char *) rec->dims[j].interpretation);
    }
    pfree(rec->dims);
    if (rec->compression)
      pfree(rec->compression);
  }
  record_count = 0;
  record_clears++;
  record_changed();
}

/**
 * @brief Internal helper — make room for one more cache entry
 */
static void
ensure_cache_capacity(void)
{
  if (cache_count < cache_cap)
    return;
  int new_cap = cache_cap ? cache_cap * 2 : 8;
  MeosMemory *previous = meos_memory_switch(schema_memory());
  schema_entry *new_buf = palloc(sizeof(schema_entry) * new_cap);
  if (cache_buf)
  {
    memcpy(new_buf, cache_buf, sizeof(schema_entry) * cache_count);
    pfree(cache_buf);
  }
  cache_buf = new_buf;
  cache_cap = new_cap;
  meos_memory_switch(previous);
}

/**
 * @brief Return true if a schema is one the point cloud library accepts
 * @details The library states what a schema must hold — an X and a Y
 *   dimension, at least one dimension, and a dimension at every position of
 *   its layout — and every reader of the cache takes those for granted. The
 *   document parser applies this test itself, so a schema reaching the cache
 *   any other way is the one that would otherwise arrive unchecked.
 */
static bool
pcschema_registrable(uint32_t pcid, const PCSCHEMA *schema)
{
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The schema of pcid %u is null", pcid);
    return false;
  }
  if (! pc_schema_is_valid(schema))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The schema of pcid %u is not one the point cloud library accepts: it "
      "states an X and a Y dimension and a dimension at every position of its "
      "layout", pcid);
    return false;
  }
  return true;
}

/**
 * @brief Return true if the cache does not hold a schema under another pcid
 * @details The cache owns each schema it holds and frees it once for each
 *   entry, so one schema held by two entries would be freed twice
 */
static bool
pcschema_not_held(uint32_t pcid, const PCSCHEMA *schema)
{
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].schema == schema && cache_buf[i].pcid != pcid)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The schema of pcid %u is already registered under pcid %u: each pcid "
        "takes a schema of its own", pcid, cache_buf[i].pcid);
      return false;
    }
  }
  return true;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Register a parsed PCSCHEMA in the MEOS-owned cache
 * @param[in] pcid Identifier the schema is registered under
 * @param[in] schema Schema
 * @note The cache owns the schema it takes: it frees the schema when another
 *   one is registered under the same pcid and when #meos_pc_schema_clear
 *   empties it. A schema registered under one pcid is refused under another.
 */
void
meos_pc_schema_register(uint32 pcid, PCSCHEMA *schema)
{
  meos_pc_schema_register_xml(pcid, schema, NULL);
}

/**
 * @brief Return a copy of a string allocated by the point cloud library, so
 * that freeing the schema releases it
 */
static char *
pcschema_string_copy(const char *str)
{
  size_t size = strlen(str) + 1;
  char *result = pcalloc(size);
  memcpy(result, str, size);
  return result;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Register the schema that a point cloud identifier names, stated as
 *   its dimensions
 * @param[in] pcid Identifier the schema is registered under
 * @param[in] srid Spatial reference identifier every value of the schema
 *   carries
 * @param[in] compression Name of the compression applied to the data, read
 *   in any case among the names of the point cloud library, `none`,
 *   `dimensional` and `laz`, or @p NULL for none @nullable
 * @param[in] dims Array of the dimensions the schema states, in any order
 * @param[in] ndims Number of elements in the array
 * @return A newly allocated schema
 * @errval NULL
 * @note The schema is built through the constructor of the point cloud
 *   library, so the size of a dimension, the offset of a dimension within a
 *   point and the width of a point are the ones that library computes
 */
PCSCHEMA *
meos_pc_schema_from_dims(uint32 pcid, int32 srid,
  const char *compression, const PCDimensionSpec *dims, int ndims)
{
  /* Ensure the validity of the arguments */
  if (! ensure_not_null((void *) dims))
    return NULL;
  if (ndims < 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The point cloud schema of pcid %u must state at least one dimension",
      pcid);
    return NULL;
  }

  /* A name is one of the library's when it reads back as itself */
  int comp = pc_compression_number(compression);
  if (compression && pg_strcasecmp(compression, pc_compression_name(comp)) != 0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Unknown point cloud compression: %s", compression);
    return NULL;
  }
  PCSCHEMA *schema = pc_schema_new((uint32_t) ndims);
  schema->pcid = pcid;
  schema->srid = (uint32_t) srid;
  schema->compression = (uint32_t) comp;

  for (int i = 0; i < ndims; i++)
  {
    const PCDimensionSpec *spec = &dims[i];
    /* A position is stated from 1 while the schema holds it from 0 */
    if (spec->position < 1 || spec->position > ndims)
    {
      pc_schema_free(schema);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The point cloud schema of pcid %u states position %d, which is "
        "outside the %d dimensions it declares", pcid, spec->position, ndims);
      return NULL;
    }
    if (! spec->name || ! *spec->name)
    {
      pc_schema_free(schema);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The point cloud schema of pcid %u states a dimension with no name "
        "at position %d", pcid, spec->position);
      return NULL;
    }
    int interp = pc_interpretation_number(spec->interpretation);
    if (interp == PC_UNKNOWN)
    {
      pc_schema_free(schema);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The point cloud schema of pcid %u states the unknown interpretation "
        "\"%s\" for dimension \"%s\"", pcid,
        spec->interpretation ? spec->interpretation : "", spec->name);
      return NULL;
    }
    if (schema->dims[spec->position - 1])
    {
      pc_schema_free(schema);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The point cloud schema of pcid %u states position %d twice",
        pcid, spec->position);
      return NULL;
    }

    PCDIMENSION *dim = pcalloc(sizeof(PCDIMENSION));
    dim->position = (uint32_t) spec->position - 1;
    dim->name = pcschema_string_copy(spec->name);
    dim->description = spec->description ?
      pcschema_string_copy(spec->description) : NULL;
    dim->interpretation = (uint32_t) interp;
    dim->scale = spec->scale;
    dim->offset = spec->offset;
    dim->active = spec->active ? 1 : 0;
    /* Sets the dimension, its name in the hash table of the schema, and the
     * size and the byte offset of every dimension */
    pc_schema_set_dimension(schema, dim);
  }

  /* Resolve the X, Y, Z and M dimensions from the names */
  pc_schema_check_xyzm(schema);
  return schema;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Register the schema that a point cloud identifier names, stated as
 *   its dimensions
 * @param[in] pcid Identifier the schema is registered under
 * @param[in] srid Spatial reference identifier every value of the schema
 *   carries
 * @param[in] compression Name of the compression applied to the data,
 *   @p NULL for none, read as #meos_pc_schema_from_dims reads it
 * @param[in] dims Array of the dimensions the schema states, in any order
 * @param[in] ndims Number of elements in the array
 * @return True when the schema is registered
 * @errval false
 * @note Every thread of the program reads the schema from its next lookup
 *   on, and a later registration of the pcid on any thread replaces it, as
 *   every thread reads the ways file #meos_set_ways_csv names last
 * @sqlfn pointCloudSchemaRegister()
 */
bool
meos_pc_schema_register_dims(uint32 pcid, int32 srid,
  const char *compression, const PCDimensionSpec *dims, int ndims)
{
  PCSCHEMA *schema = meos_pc_schema_from_dims(pcid, srid, compression, dims,
    ndims);
  if (! schema)
    return false;
  /* The schemas registered earlier on other threads come first, so this one
   * stays the last registration of its pcid */
  cache_expire();
  /* Registration refuses a schema the library does not accept, and nothing
   * else owns one it refused */
  if (! schema_register_dims(pcid, schema))
  {
    pc_schema_free(schema);
    return false;
  }
  record_append(pcid, srid, compression, dims, ndims);
  return true;
}

/**
 * @brief Register a schema, answering whether the cache took it
 * @details The two public entries answer nothing, so this is what a caller
 *   that must know reads — the registration entry stating its own outcome and
 *   the lookup deciding what to answer for a schema a hook supplied.
 */
static bool
schema_register(uint32_t pcid, PCSCHEMA *schema, const char *xml_text)
{
  /* If already present, replace; preserve previously-cached XML when
   * the new call passes NULL for xml_text (so a parse-only re-register
   * doesn't accidentally drop a prior XML registration). */
  if (! pcschema_registrable(pcid, schema) ||
      ! pcschema_not_held(pcid, schema))
    return false;
  int32_t srid = (int32_t) schema->srid;
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].pcid == pcid)
    {
      /* The cache owns the schema it replaces, as #cache_drop frees those it
       * drops; a lookup registering the schema it holds passes the same one */
      if (cache_buf[i].schema && cache_buf[i].schema != schema)
        pc_schema_free(cache_buf[i].schema);
      cache_buf[i].schema = schema;
      cache_buf[i].srid = srid;
      cache_buf[i].recorded = false;
      if (xml_text)
      {
        if (cache_buf[i].xml_text)
          pfree(cache_buf[i].xml_text);
        cache_buf[i].xml_text = copy_xml_long_lived(xml_text);
      }
      return true;
    }
  }
  ensure_cache_capacity();
  cache_buf[cache_count].pcid = pcid;
  cache_buf[cache_count].schema = schema;
  cache_buf[cache_count].srid = srid;
  cache_buf[cache_count].xml_text = copy_xml_long_lived(xml_text);
  cache_buf[cache_count].embedded = false;
  cache_buf[cache_count].recorded = false;
  cache_count++;
  return true;
}

/**
 * @brief Register a schema stated as its dimensions, answering whether the
 *   cache took it
 * @details A schema stated as its dimensions has no document, so the one an
 *   earlier registration of its pcid kept leaves with that registration and
 *   #meos_pc_schema_xml renders one from the dimensions
 */
static bool
schema_register_dims(uint32_t pcid, PCSCHEMA *schema)
{
  if (! schema_register(pcid, schema, NULL))
    return false;
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].pcid != pcid)
      continue;
    if (cache_buf[i].xml_text)
    {
      pfree(cache_buf[i].xml_text);
      cache_buf[i].xml_text = NULL;
    }
    cache_buf[i].recorded = true;
  }
  return true;
}

/**
 * @brief Register in the cache of this thread the schemas of the record it
 *   has not yet taken
 * @details One atomic load finds that the thread holds the record as it
 *   stands, as #meos_ensure_timezone finds the zone of the program unchanged.
 *   Once the record was emptied, the thread drops what it took from it with
 *   every schema it can fetch again. Each schema of the record was accepted
 *   when it was registered, so building it again answers the same schema
 */
static void
cache_take_records(void)
{
  if (record_gen_taken == __atomic_load_n(&record_gen, __ATOMIC_ACQUIRE))
    return;
  record_lock_acquire();
  if (record_clears_taken != record_clears)
  {
    cache_drop(true);
    record_taken = 0;
    record_clears_taken = record_clears;
  }
  for (int i = record_taken; i < record_count; i++)
  {
    const pcschema_record *rec = &record_buf[i];
    PCSCHEMA *schema = meos_pc_schema_from_dims(rec->pcid, rec->srid,
      rec->compression, rec->dims, rec->ndims);
    if (schema && ! schema_register_dims(rec->pcid, schema))
      pc_schema_free(schema);
  }
  record_taken = record_count;
  record_gen_taken = record_gen;
  record_lock_release();
}

/**
 * @brief Bring the cache of this thread up to the schemas the program states
 * @details Once the host answers that the schemas its catalog states may no
 *   longer be the ones it states, every schema is dropped and freed but those
 *   a value carried in, no catalog stating them to fetch them from again. The
 *   others are fetched again at their next lookup, so a schema whose rows
 *   change reaches the values read after the change. The schemas registered
 *   as their dimensions on any thread are then registered again from the
 *   record the program keeps
 */
static void
cache_expire(void)
{
  if (meos_pc_schema_expired_fn && meos_pc_schema_expired_fn())
  {
    cache_drop(false);
    /* The record is taken again from its first schema */
    record_taken = 0;
    record_gen_taken = 0;
  }
  cache_take_records();
}

/**
 * @brief Drop and free the schemas of the cache of this thread that the
 *   record states, or with @p recorded_only false every one but those a value
 *   carried in
 */
static void
cache_drop(bool recorded_only)
{
  int kept = 0;
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].embedded || (recorded_only && ! cache_buf[i].recorded))
    {
      cache_buf[kept++] = cache_buf[i];
      continue;
    }
    if (cache_buf[i].schema)
      pc_schema_free(cache_buf[i].schema);
    if (cache_buf[i].xml_text)
      pfree(cache_buf[i].xml_text);
  }
  cache_count = kept;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Variant of @ref meos_pc_schema_register that also caches the document
 *   a schema is stated by
 */
void
meos_pc_schema_register_xml(uint32 pcid, PCSCHEMA *schema,
  const char *xml_text)
{
  /* The schemas registered earlier as their dimensions come first, so this
   * one stays the last registration of its pcid */
  cache_expire();
  (void) schema_register(pcid, schema, xml_text);
}

/**
 * @brief Variant of @ref meos_pc_schema_register_xml for a schema a value
 *   carried in with its embedded document, which an expiry of the cache keeps
 */
void
meos_pc_schema_register_embedded(uint32_t pcid, PCSCHEMA *schema,
  const char *xml_text)
{
  /* As #meos_pc_schema_register_xml */
  cache_expire();
  if (! schema_register(pcid, schema, xml_text))
    return;
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].pcid == pcid)
      cache_buf[i].embedded = true;
  }
}

/**
 * @brief Append an element of a dimension holding a text, its special
 * characters written as the entities the parser reads back
 */
static void
pc_schema_append_text(stringbuffer_t *sb, const char *element,
  const char *text)
{
  xmlChar *encoded = xmlEncodeSpecialChars(NULL, (const xmlChar *) text);
  stringbuffer_aprintf(sb, "    <pc:%s>%s</pc:%s>\n", element,
    (const char *) encoded, element);
  xmlFree(encoded);
  return;
}

/**
 * @brief Return the pgPointCloud document describing a schema
 * @details The element set is the one @c pc_schema_from_xml reads and the
 *   layout is the one the library's own documents carry: a @c pc:dimension
 *   per dimension holding its position, size, description when it states one,
 *   name, interpretation, scale, offset and active flag, and a
 *   @c pc:metadata naming the compression.
 *   @c pc_interpretation_string and @c pc_compression_number are the
 *   library's, so the spelling of an interpretation and of a compression is
 *   the library's too.
 * @note The document is what the library parses, so the only proof that it is
 *   right is the library reading it back: the test registers a schema as rows
 *   and compares the schema this document parses to the schema the rows build.
 */
static char *
pc_schema_as_xml(const PCSCHEMA *schema)
{
  assert(schema);
  const char *comp = "none";
  if (schema->compression == PC_DIMENSIONAL)
    comp = "dimensional";
  else if (schema->compression == PC_LAZPERF)
    comp = "laz";

  stringbuffer_t *sb = stringbuffer_create();
  stringbuffer_append(sb,
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<pc:PointCloudSchema xmlns:pc=\"http://pointcloud.org/schemas/PC/1.1\"\n"
    "    xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">\n");
  for (int i = 0; i < (int) schema->ndims; i++)
  {
    const PCDIMENSION *d = schema->dims[i];
    if (! d)
      continue;
    stringbuffer_append(sb, "  <pc:dimension>\n");
    /* The parser reads a position counting from one and subtracts one */
    stringbuffer_aprintf(sb, "    <pc:position>%u</pc:position>\n",
      d->position + 1);
    stringbuffer_aprintf(sb, "    <pc:size>%u</pc:size>\n", d->size);
    if (d->description)
      pc_schema_append_text(sb, "description", d->description);
    pc_schema_append_text(sb, "name", d->name);
    stringbuffer_aprintf(sb,
      "    <pc:interpretation>%s</pc:interpretation>\n",
      pc_interpretation_string(d->interpretation));
    stringbuffer_aprintf(sb, "    <pc:scale>%.17g</pc:scale>\n", d->scale);
    stringbuffer_aprintf(sb, "    <pc:offset>%.17g</pc:offset>\n", d->offset);
    /* The parser reads the flag with atoi, so it is a number, not a word */
    stringbuffer_aprintf(sb, "    <pc:active>%u</pc:active>\n",
      (uint32_t) d->active);
    stringbuffer_append(sb, "  </pc:dimension>\n");
  }
  stringbuffer_append(sb, "  <pc:metadata>\n");
  stringbuffer_aprintf(sb,
    "    <Metadata name=\"compression\">%s</Metadata>\n", comp);
  stringbuffer_append(sb, "  </pc:metadata>\n"
    "</pc:PointCloudSchema>\n");
  char *result = stringbuffer_getstringcopy(sb);
  stringbuffer_destroy(sb);
  return result;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Return the pgPointCloud document of a registered pcid
 * @details A schema parsed from a document keeps the document it came from. A
 *   schema stated as dimensions has none, so one describing it is rendered on
 *   the first call and kept, which is what lets a schema stated either way
 *   reach a reader that takes a document.
 * @return On a pcid no schema is registered for return @p NULL
 */
const char *
meos_pc_schema_xml(uint32 pcid)
{
  cache_expire();
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].pcid != pcid)
      continue;
    if (! cache_buf[i].xml_text && cache_buf[i].schema)
    {
      char *rendered = pc_schema_as_xml(cache_buf[i].schema);
      /* The cache outlives the call, so the document is copied the way a
       * parsed one is. ⛔ The stringbuffer symbols the link resolves are
       * PostGIS's, not pgPointCloud's (see pointcloud-pg/lib/stringbuffer.c),
       * so the buffer comes from lwalloc and is released with pfree, never
       * free */
      cache_buf[i].xml_text = copy_xml_long_lived(rendered);
      pfree(rendered);
    }
    return cache_buf[i].xml_text;
  }
  return NULL;
}

/**
 * @brief Free every schema the cache of this thread holds, as
 *   #formatting_destroy_cache frees the format pictures of this thread
 * @details The schemas of the record stay for the other threads, and this
 *   thread takes them again at its next lookup
 */
void
pcschema_destroy_cache(void)
{
  if (cache_buf)
  {
    for (int i = 0; i < cache_count; i++)
    {
      /* The cache owns the schemas it stores, as cache_expire frees them */
      if (cache_buf[i].schema)
        pc_schema_free(cache_buf[i].schema);
      if (cache_buf[i].xml_text)
        pfree(cache_buf[i].xml_text);
    }
    pfree(cache_buf);
    cache_buf = NULL;
  }
  cache_count = 0;
  cache_cap = 0;
  /* The schemas the document states left with the cache, so a later miss
   * reads it again */
  schemas_xml_read = false;
  /* So did the schemas of the record, which the next lookup takes again */
  record_taken = 0;
  record_gen_taken = 0;
  record_clears_taken = 0;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Drop every schema the program registered as its dimensions and
 *   every entry of the schema cache of this thread
 * @details Every other thread drops the schemas registered as their
 *   dimensions at its next lookup, as every thread takes the ways file
 *   #meos_set_ways_csv names last
 */
void
meos_pc_schema_clear(void)
{
  pcschema_destroy_cache();
  record_lock_acquire();
  record_empty();
  /* This thread holds the record as it stands, empty */
  record_clears_taken = record_clears;
  record_gen_taken = record_gen;
  record_lock_release();
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Return the cached SRID for a pcid, a miss being an error
 * @details The SRID is extracted from the PCSCHEMA at registration time so
 * callers (e.g. spatial_srid in tspatial_srid.c) do not need the full PCSCHEMA
 * struct definition.
 * @sqlfn pointCloudSchemaSRID()
 * @errval SRID_INVALID
 * @csqlfn #Pointcloud_schema_srid()
 */
int32
meos_pc_schema_srid(uint32 pcid)
{
  cache_expire();
  /* Cache hit */
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].pcid == pcid)
      return cache_buf[i].srid;
  }
  /* Trigger hook so the schema is registered; then retry.  The quiet
   * resolution is what states a miss as SRID_INVALID, which is the answer
   * this function documents. */
  const PCSCHEMA *s = meos_pc_schema_lookup(pcid);
  if (s)
  {
    for (int i = 0; i < cache_count; i++)
    {
      if (cache_buf[i].pcid == pcid)
        return cache_buf[i].srid;
    }
  }
  return SRID_INVALID;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Return the compression a point cloud schema states
 * @param[in] pcid Identifier of the schema
 * @return On a pcid no schema is registered for return @p NULL
 * @details The name the catalog states is answered — @p none, @p dimensional
 *   or @p laz — which is what the SQL function of the same name answers. The
 *   compression field of the schema is an enumerator of the point cloud
 *   library, declared in its own header, so a number leaves a caller of this
 *   surface nothing to decode it with
 * @note The result is a string constant owned by that library, so a caller
 *   reads it and never frees it
 * @sqlfn pointCloudSchemaCompression()
 * @csqlfn #Pointcloud_schema_compression()
 */
const char *
meos_pc_schema_compression(uint32 pcid)
{
  const PCSCHEMA *s = meos_pc_schema_lookup(pcid);
  return s ? pc_compression_name((int) s->compression) : NULL;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Return the number of active dimensions a point cloud schema states
 * @param[in] pcid Identifier of the schema
 * @note A pcid no schema is registered for is an error
 * @errval -1
 * @details The ACTIVE dimensions are counted, which is what the SQL function
 *   of the same name answers. The @p ndims field of the schema is the width
 *   of its layout: an inactive dimension still occupies a slot and still
 *   contributes to the width of a point, so the byte offsets are indexed by
 *   it and it is a different quantity, not this one under another name
 * @sqlfn pointCloudSchemaNDims()
 * @csqlfn #Pointcloud_schema_ndims()
 */
int32
meos_pc_schema_ndims(uint32 pcid)
{
  const PCSCHEMA *s = meos_pc_schema_lookup(pcid);
  if (! s)
    return -1;
  int32_t result = 0;
  for (uint32_t i = 0; i < s->ndims; i++)
    if (s->dims[i] && s->dims[i]->active)
      result++;
  return result;
}

/*****************************************************************************
 * The document a host with no SQL states its schemas in
 *
 * A host with SQL states a schema as rows of pointcloud_schemas and
 * pointcloud_dimensions and installs the hook above, which reads them. A host
 * with no SQL has no table to write into, so it states the same schemas in a
 * pgPointCloud document, exactly as spatial reference systems reach a
 * standalone MEOS through a CSV that meos_set_spatial_ref_sys_csv names and
 * the road network through the one meos_set_ways_csv names.
 *
 * ⛔ The file is never a prerequisite: meos_pc_schema_register_dims alone
 * registers a schema, so a host without a filesystem is not blocked.
 *****************************************************************************/

/* Location of the point cloud schemas document, which a host states before a
 * schema is looked up. ⛔ There is NO default read, unlike the spatial
 * reference systems a standalone MEOS reads from a vendored CSV without being
 * asked: an EPSG code means the same thing everywhere, while a pcid names one
 * user's instrument, so a bundled schema answering pcid 1 would decode a value
 * of somebody else's pcid 1 into silently wrong coordinates rather than
 * reporting that no schema is registered. The document beside this file is a
 * starting point to copy, and a host names it like any other. */
char *POINTCLOUD_SCHEMAS_XML = NULL;

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Set the file the point cloud schemas are read from
 * @details The function keeps a copy of the path and frees the copy it kept
 * for an earlier call, as #meos_set_spatial_ref_sys_csv does.
 * @param[in] path Location of the document @nullable
 */
void
meos_set_pointcloud_schemas_xml(const char *path)
{
  if (! path)
    return;
  char *copy = malloc(strlen(path) + 1);
  if (! copy)
    return;
  strcpy(copy, path);
  free(POINTCLOUD_SCHEMAS_XML);
  POINTCLOUD_SCHEMAS_XML = copy;
  /* A path named after a lookup already missed is still read */
  schemas_xml_read = false;
}

/**
 * @brief Register every schema the document states
 * @details The enclosing element carries the identifier and the reference
 *   system of each schema, which a pgPointCloud document states nowhere: it
 *   holds the dimensions of one schema, carries no identifier, and its parser
 *   reads only the compression out of the metadata, so a document stating
 *   `spatialreference` still parses to srid 0. Each schema element is handed
 *   to the library's own parser verbatim, so the dimensions are read by
 *   pgPointCloud and by nothing of ours.
 */
static void
read_pointcloud_schemas_xml(void)
{
  schemas_xml_read = true;
  if (! POINTCLOUD_SCHEMAS_XML)
    return;
  xmlDoc *doc = xmlReadFile(POINTCLOUD_SCHEMAS_XML, NULL, XML_PARSE_NOERROR |
    XML_PARSE_NOWARNING);
  if (! doc)
    return;
  xmlNode *root = xmlDocGetRootElement(doc);
  for (xmlNode *cur = root ? root->children : NULL; cur; cur = cur->next)
  {
    if (cur->type != XML_ELEMENT_NODE ||
        strcmp((const char *) cur->name, "PointCloudSchema") != 0)
      continue;
    /* A schema element states nothing without the identifier a value carries */
    xmlChar *pcid_str = xmlGetProp(cur, (const xmlChar *) "pcid");
    if (! pcid_str)
      continue;
    xmlChar *srid_str = xmlGetProp(cur, (const xmlChar *) "srid");
    {
      /* Serialise the schema element back out so the library's parser reads
       * the document it defines, not a tree of ours.
       * ⛔ The element is copied into a document of its own and its namespaces
       * reconciled first: the `pc` prefix is declared on the ENCLOSING
       * element, so dumping the subtree alone yields prefixes bound to
       * nothing, and the library's parser answers `Namespace prefix pc on
       * PointCloudSchema is not defined` followed by an undefined-prefix XPath
       * error. */
      xmlDoc *one = xmlNewDoc((const xmlChar *) "1.0");
      xmlNode *copy = one ? xmlDocCopyNode(cur, one, 1) : NULL;
      if (copy)
      {
        xmlDocSetRootElement(one, copy);
        xmlReconciliateNs(one, copy);
        xmlChar *text = NULL;
        int len = 0;
        xmlDocDumpMemory(one, &text, &len);
        if (text)
        {
          PCSCHEMA *schema = pc_schema_from_xml((const char *) text);
          if (schema)
          {
            schema->pcid = (uint32_t) atoi((const char *) pcid_str);
            schema->srid = srid_str ?
              (uint32) atoi((const char *) srid_str) : 0;
            meos_pc_schema_register(schema->pcid, schema);
          }
          xmlFree(text);
        }
      }
      if (one)
        xmlFreeDoc(one);
    }
    xmlFree(pcid_str);
    if (srid_str)
      xmlFree(srid_str);
  }
  xmlFreeDoc(doc);
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Resolve a parsed PCSCHEMA by pcid, with hook fallback, answering
 *   @p NULL where neither the cache nor a hook holds one.
 *
 * A caller that cannot answer without the schema asks through
 * @ref meos_pc_schema, which states the miss as an error; a caller reading a
 * property it can answer without one asks here and reads the miss itself.
 */
PCSCHEMA *
meos_pc_schema_lookup(uint32_t pcid)
{
  cache_expire();
  /* (1) Cache hit */
  for (int i = 0; i < cache_count; i++)
  {
    if (cache_buf[i].pcid == pcid)
      return cache_buf[i].schema;
  }
  /* (2) Hook fallback (e.g. PG catalog scan).  Registers on success
   * so subsequent lookups hit the cache directly. */
  if (meos_pc_schema_fn)
  {
    PCSCHEMA *s = meos_pc_schema_fn(pcid);
    if (! s)
      return NULL;
    /* Registration refuses a schema the library does not accept, and a schema
     * the cache would not take is not one to answer with either */
    if (! schema_register(pcid, s, NULL))
      return NULL;
    return s;
  }
  /* (3) A host that installs no hook states its schemas in a document */
  if (! schemas_xml_read)
  {
    read_pointcloud_schemas_xml();
    for (int i = 0; i < cache_count; i++)
    {
      if (cache_buf[i].pcid == pcid)
        return cache_buf[i].schema;
    }
  }
  return NULL;
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Resolve a parsed PCSCHEMA by pcid, with hook fallback
 * @details The absence of any facility that could resolve one is stated as an
 * error. A hook that answers @p NULL has looked the pcid up and not found it,
 * which the caller reads as the miss it is; no hook at all means the pcid
 * could not be looked up at all, and a caller needing the schema is stuck.
 * @param[in] pcid Identifier the schema is registered under
 * @return The schema, which the cache of the schemas keeps @borrowed
 */
PCSCHEMA *
meos_pc_schema(uint32 pcid)
{
  PCSCHEMA *result = meos_pc_schema_lookup(pcid);
  if (! result && ! meos_pc_schema_fn)
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "PCSCHEMA for pcid %u not registered and no fallback hook "
      "installed — pre-populate via meos_pc_schema_register, or "
      "(in a PG backend) ensure mobilitydb_init has run", pcid);
  return result;
}

/* The handlers reporting an error and a notice of liblwgeom through the MEOS
 * error channel (meos/src/temporal/meos.c), whose signature the point cloud
 * library's handlers share */
extern void meos_lwerror_handler(const char *fmt, va_list ap);
extern void meos_lwnotice_handler(const char *fmt, va_list ap);

/* Bound for a formatted information message of the point cloud library, the
 * bound of the shared handlers */
#define MEOS_PC_MSG_MAXLEN 256

/**
 * @brief Report an information message of the point cloud library at level
 * @p INFO, as the PG backend's @c pg_info reports it
 */
static void
meos_pcinfo_handler(const char *fmt, va_list ap)
{
  char msg[MEOS_PC_MSG_MAXLEN + 1];
  vsnprintf(msg, sizeof(msg), fmt, ap);
  msg[MEOS_PC_MSG_MAXLEN] = '\0';
  meos_error(INFO, MEOS_SUCCESS, "%s", msg);
}

/**
 * @ingroup meos_pointcloud_schema_cache
 * @brief Install the pgPointCloud library handlers for standalone MEOS
 * @details The bundled libpc.a leaves its allocator, deallocator and
 *   message handlers as NULL function pointers until a host installs
 *   them. The PG backend does this in @c mobilitydb_init via
 *   @c pc_set_handlers (palloc-based). A standalone MEOS program has no
 *   such entry point, so the first libpc call that allocates or reports
 *   (@c pc_schema_from_xml, @c pc_point_get_x, …) dereferences a NULL
 *   handler and crashes. The library allocates with palloc, repalloc and
 *   pfree, as liblwgeom does (#meos_initialize) and as @c mobilitydb_init
 *   installs them in a backend, so the blocks it builds and the blocks MEOS
 *   hands it come from the allocator of the program; its messages reach the
 *   MEOS error channel, as #meos_initialize_raster
 *   routes those of the raster core: errors and warnings through
 *   #meos_lwerror_handler and #meos_lwnotice_handler, the handlers MEOS
 *   installs for liblwgeom, and information messages at level INFO. The
 *   library answers its failure value after an error report where a site
 *   would otherwise go on, the sites marked MEOS in pointcloud-pg/lib.
 *   Called from @c meos_initialize under @c #if POINTCLOUD.
 */
void
meos_initialize_pointcloud(void)
{
  pc_install_default_handlers();
  pc_set_handlers((pc_allocator) palloc, (pc_reallocator) repalloc,
    (pc_deallocator) pfree, meos_lwerror_handler, meos_pcinfo_handler,
    meos_lwnotice_handler);
}

/*****************************************************************************/
