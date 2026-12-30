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
 * @brief Process-global pgPointCloud schema cache, owned by MEOS
 * @details MEOS-layer code (e.g. tpcbox bbox computation, pcpoint accessor
 * helpers) needs the parsed @c PCSCHEMA for a given @c pcid to read
 * coordinates from a pcpoint blob.  The schema XML lives in
 * pgpointcloud's @c pointcloud_formats catalog table — only the PG
 * backend can scan it.  This module gives MEOS its own cache so that
 * standalone C programs (with no backend at all) can populate it
 * manually before calling MEOS helpers, and so that PG-backed code
 * pays the catalog-scan cost at most once per pcid per backend.
 *
 * The two entry points:
 *
 * - @ref meos_pc_schema_register — populate the cache by hand
 * (standalone use case).  The PG-side @c mobilitydb_pc_schema
 * hook impl also calls it after a catalog scan.
 *
 * - @ref meos_pc_schema — fast lookup with hook fallback.  On miss,
 * defers to @c meos_pc_schema_fn (installed by the PG extension's
 * @c mobilitydb_init) which does the catalog scan; the result is
 * then registered automatically.
 *
 * The cache implementation is a small dynamic array (linear scan).
 * Real-world workloads rarely have more than a handful of pcids
 * loaded simultaneously, so a hash table would be over-engineering.
 */

#ifndef __MEOS_SCHEMA_HOOK_H__
#define __MEOS_SCHEMA_HOOK_H__

#include <stdbool.h>
#include <stdint.h>
/* Forward decl — full PCSCHEMA layout lives in libpc.a's pc_api.h.
 * Keeping this header pc_api-free lets it be safely included from
 * MEOS TUs (e.g. type_in.c, type_out.c) that aren't on the libpc
 * include path. */
typedef struct PCSCHEMA PCSCHEMA;

/** @brief Hook signature: resolve a PCSCHEMA by pcid via an external
 *    facility (typically a PG catalog scan).  Returns @p NULL on
 *    not-found; raises an error directly on hard failures. */
typedef PCSCHEMA *(*meos_pc_schema_fn_t)(uint32_t pcid);

/** @brief Process-global hook pointer.  Initially NULL.  The PG
 *    extension's @c mobilitydb_init installs an impl that does the
 *    @c pointcloud_formats catalog scan; standalone MEOS programs
 *    can leave it NULL and pre-populate via @ref meos_pc_schema_register. */
extern meos_pc_schema_fn_t meos_pc_schema_fn;

/** @brief Hook signature: answer whether the schemas the cache holds may no
 *    longer be the ones the host's catalog states.
 *    On @p true the cache drops and frees every schema except those a value
 *    carried in with its embedded document, which no catalog states, so the
 *    next lookup of each other pcid fetches it again through
 *    @ref meos_pc_schema_fn. */
typedef bool (*meos_pc_schema_expired_fn_t)(void);

/** @brief Process-global hook pointer.  Initially NULL, which keeps every
 *    schema for the life of the process.  The PG extension's
 *    @c mobilitydb_init installs an impl answering @p true at the first
 *    lookup of each statement, so a statement reads the schemas its
 *    catalog states when it starts, as pgPointCloud reads them. */
extern meos_pc_schema_expired_fn_t meos_pc_schema_expired_fn;

/** @brief Hook signature: parse a pgPointCloud schema XML string into
 *    a long-lived @c PCSCHEMA* and stamp it with the given pcid (the
 *    upstream parser doesn't populate the pcid field).  Returns @p NULL
 *    on parse failure. */
typedef PCSCHEMA *(*meos_pc_parse_xml_fn_t)(uint32_t pcid, const char *xml);

/** @brief Process-global hook pointer for XML parsing.  Installed by
 *    the PG extension's @c mobilitydb_init.  Used by the WKB decoder
 *    when an incoming WKB blob carries an embedded schema XML for a
 *    pcid not yet registered in this backend. */
extern meos_pc_parse_xml_fn_t meos_pc_parse_xml_fn;

/**
 * @brief Resolve a parsed PCSCHEMA by pcid.
 *
 * Lookup order: (1) MEOS-layer cache, (2) installed hook (which may
 * lazily register on hit).  Returns @p NULL only if both miss, and
 * raises an error when no hook is installed at all — a caller reaching
 * here needs the schema, and with no facility to resolve one there is
 * nothing to report but the absence.
 */
extern PCSCHEMA *meos_pc_schema(uint32 pcid);

/**
 * @brief Resolve a parsed PCSCHEMA by pcid, answering @p NULL on a miss
 *   whatever the reason.
 *
 * The same lookup as @ref meos_pc_schema, without its error: this is what
 * a caller asks when it can answer without the schema, and reads the miss
 * itself.  A value's dimensions live in its schema, so a property derived
 * from them stays at its default where none resolves, while every question
 * that must decode a coordinate keeps asking through @ref meos_pc_schema.
 */
extern PCSCHEMA *meos_pc_schema_lookup(uint32_t pcid);

/**
 * @brief Register a parsed PCSCHEMA against a pcid in the MEOS cache.
 *
 * The cache owns the schema it takes.  A second call with the same pcid
 * replaces the entry and frees the previous schema, unless it passes the
 * very schema the entry holds.  A schema held under one pcid is refused
 * under another, which takes a schema of its own.
 *
 * Standalone C programs call this once at startup for every pcid
 * they intend to use; PG backends typically don't need to call it
 * directly — the hook impl handles registration.
 */
extern void meos_pc_schema_register(uint32 pcid, PCSCHEMA *schema);

/**
 * @brief Variant of @ref meos_pc_schema_register that also caches the
 *   source XML text alongside the parsed schema.
 *
 * Required when the cache feeds the WKB encoder, which embeds schema
 * XML in cross-cluster-portable WKB blobs. @p xml_text is copied
 * (palloc'd in @c TopMemoryContext on PG, malloc'd in standalone
 * MEOS) so the caller may free it after the call. Pass @p NULL for
 * @p xml_text to register a parse-only entry — equivalent to
 * @ref meos_pc_schema_register.
 */
extern void meos_pc_schema_register_xml(uint32 pcid, PCSCHEMA *schema,
  const char *xml_text);

/**
 * @brief Register a parsed @c PCSCHEMA together with the document a value
 * carried it in, as @ref meos_pc_schema_register_xml does.
 *
 * No catalog states such a schema, so an expiry answered by
 * @ref meos_pc_schema_expired_fn leaves it in the cache.
 */
extern void meos_pc_schema_register_embedded(uint32_t pcid, PCSCHEMA *schema,
  const char *xml_text);

/**
 * @brief Return the cached XML text for a registered pcid, or @p NULL
 *   if no XML was registered with this pcid (cache miss, or registered
 *   without XML via the older @ref meos_pc_schema_register).
 *
 * Callers must NOT free the returned pointer — it is owned by the
 * cache.
 */
extern const char *meos_pc_schema_xml(uint32 pcid);

/**
 * @brief Drop every schema the program registered as its dimensions and
 * free every entry of the schema cache of this thread, the cache owning the
 * PCSCHEMA values it holds. Every other thread drops the schemas registered
 * as their dimensions at its next lookup.
 */
extern void meos_pc_schema_clear(void);

/**
 * @brief Free every entry of the schema cache of this thread, which
 * #meos_finalize calls; the schemas registered as their dimensions stay for
 * every thread.
 */
extern void pcschema_destroy_cache(void);

#endif /* __MEOS_SCHEMA_HOOK_H__ */
