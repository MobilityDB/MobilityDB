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
 * @brief Opaque byte-level helpers for the pgpointcloud `pcpatch` base type
 * @details Mirrors pcpoint.c — see that file for the design rationale.
 */

#include "pointcloud/pcpatch.h"

/* C */
#include <assert.h>
#include <limits.h>
#include <math.h>            /* isfinite */
#include <string.h>
#include <stddef.h>          /* offsetof */
#include <zlib.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <common/hashfn.h>
/* PostGIS */
#include <liblwgeom.h>       /* deparse_hex */
/* pgPointCloud */
#include "pc_api.h"
#include "pc_api_internal.h"   /* machine_endian, wkb_get_int32 */
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_pointcloud.h>
#include "temporal/temporal.h"
#include "temporal/type_inout.h"
#include "temporal/type_util.h"   /* pfree_array */
#include "pointcloud/pcpoint.h"
#include "pointcloud/meos_schema_hook.h"
#include "pointcloud/pgsql_compat.h"

/*****************************************************************************
 * Reserved tail
 *
 * Same phenomenon as pcpoint.c, but the amount reserved is NOT the tail
 * padding of the structure. A serialized patch is sized as
 *
 *   BUFFERALIGN(sizeof(SERIALIZED_PATCH)) - 1 + pc_stats_size + <data size>
 *
 * (upstream @c pc_patch_serialize, mirrored by @c meos_pc_patch_serialize in
 * pgsql_compat.c), and the statistics and packed points are written from
 * @c offsetof(SERIALIZED_PATCH, data) onwards. For SERIALIZED_PATCH:
 *
 *   { uint32_t size; uint32_t pcid; uint32_t compression;
 *     uint32_t npoints; PCBOUNDS bounds; uint8_t data[1]; }
 *
 * PCBOUNDS is 4 doubles (alignment 8), so @c data[1] sits at offset 48 and
 * the structure rounds to 56. BUFFERALIGN rounds that up to 64, so the bytes
 * that are reserved but never written are
 *
 *   BUFFERALIGN(sizeof) - 1 - offsetof(data)
 *
 * which is 15, not the 7 the structure alone accounts for. The buffer comes
 * from @c palloc, so those bytes hold whatever the heap held before; deriving
 * the amount from the structure leaves 8 of them inside the compared prefix
 * and makes @c pcpatch_cmp and @c pcpatch_hash depend on uninitialized
 * memory. Truncate @c VARSIZE by the reserved amount for cmp/hash.
 *
 * The point counterpart needs no such rounding: a serialized point is sized
 * as @c sizeof(SERIALIZED_POINT) - 1 + schema->size, with no BUFFERALIGN, so
 * pcpoint.c measures its reserve from the structure alone.
 *****************************************************************************/

/**
 * @brief Serialized point cloud patch, laid out as the upstream library writes it
 */
typedef struct
{
  int32 vl_len_;
  uint32_t pcid;
  uint32_t compression;
  uint32_t npoints;
  double bounds[4];  /* matches upstream PCBOUNDS */
  uint8_t data[1];
} PcpatchLayoutShadow;

#define PCPATCH_TAIL_PADDING \
  (BUFFERALIGN(sizeof(PcpatchLayoutShadow)) - 1 - \
   offsetof(PcpatchLayoutShadow, data))

/**
 * @brief Return the comparable byte length of a pcpatch
 * @details Strips the trailing bytes that pgpointcloud's varlena layout
 * reserves past the statistics and packed points, so that
 * @c pcpatch_cmp / @c pcpatch_hash do not depend on them.
 */
static inline size_t
pcpatch_meaningful_size(const Pcpatch *pa)
{
  size_t sz = VARSIZE(pa);
  /* header + pcid + compression + npoints + 4 bounds doubles */
  size_t hdr = VARHDRSZ + 3 * sizeof(uint32_t) + 4 * sizeof(double);
  return (sz > hdr + PCPATCH_TAIL_PADDING) ? (sz - PCPATCH_TAIL_PADDING) : sz;
}

/*****************************************************************************
 * Validity functions
 *****************************************************************************/

/**
 * @brief Ensure that every coordinate of every point of a pgpointcloud patch
 * is finite, as #meos_pc_point_ensure_finite tests the ones of a point
 * @param[in] pa Patch
 */
static bool
pc_patch_ensure_finite(const PCPATCH *pa)
{
  PCPOINTLIST *pl = pc_pointlist_from_patch(pa);
  if (! pl)
    return false;
  bool result = true;
  for (uint32_t i = 0; result && i < pl->npoints; i++)
    result = meos_pc_point_ensure_finite(pc_pointlist_get_point(pl, i));
  pc_pointlist_free(pl);
  return result;
}

/**
 * @brief Ensure that every coordinate of a pcpatch is finite
 * @details A NaN or an infinite coordinate has no position, so the patch
 * holding it cannot be bounded, compared exactly or indexed, as
 * #ensure_finite_geo refuses it in a geometry. The points are read in the
 * schema of the pcid of the patch; a patch of a pcid no schema states, whose
 * points cannot be read, has the X and Y extent of its header tested
 * @param[in] pa Patch
 */
bool
ensure_finite_pcpatch(const Pcpatch *pa)
{
  assert(pa);
  const PCSCHEMA *schema = meos_pc_schema_lookup(pa->pcid);
  if (! schema)
  {
    if (isfinite(pa->bounds[0]) && isfinite(pa->bounds[1]) &&
        isfinite(pa->bounds[2]) && isfinite(pa->bounds[3]))
      return true;
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The coordinates of a point cloud value must be finite");
    return false;
  }
  /* Pcpatch is byte-compatible with SERIALIZED_PATCH (see pcpatch.h) */
  PCPATCH *patch = MEOS_PC_PATCH_DESERIALIZE(
    (const SERIALIZED_PATCH *) pa, schema);
  if (! patch)
    return false;
  bool result = pc_patch_ensure_finite(patch);
  pc_patch_free(patch);
  return result;
}

/**
 * @brief Return true if two pcpatch values share the same schema (pcid)
 */
bool
ensure_same_pcid_pcpatch(const Pcpatch *pa1, const Pcpatch *pa2)
{
  assert(pa1); assert(pa2);
  if (pa1->pcid != pa2->pcid)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Operation on pcpatch values with different schemas: %u vs %u",
      pa1->pcid, pa2->pcid);
    return false;
  }
  return true;
}

/*****************************************************************************
 * Input/output
 *****************************************************************************/

/* The number of bytes a zlib dimension of a WKB inflates at a time while
 * #pcpatch_wkb_dim_valid counts them, the chunk of zlib's own zpipe.c */
#define PCPATCH_WKB_INFLATE_CHUNK 16384

/**
 * @brief Read an unsigned integer of @p size bytes in the byte order of a WKB
 */
static uint64_t
pcpatch_wkb_word(const uint8_t *bytes, size_t size, int flip)
{
  uint64_t result = 0;
  bool little = (machine_endian() == PC_NDR) != (flip != 0);
  for (size_t i = 0; i < size; i++)
  {
    size_t j = little ? size - 1 - i : i;
    result = (result << 8) | bytes[j];
  }
  return result;
}

/**
 * @brief Test the bytes of a dimension of a dimensional pcpatch WKB against
 * the bytes its compression reads for the points of the patch
 * @details An uncompressed dimension holds a value per point. A run-length
 * one holds runs of a count byte and a value, which together cover the
 * points. A significant-bits one holds two words of the size of the value,
 * the number of unique bits, at most the bits of a word, and the common
 * bits, then the unique bits of the points packed in words, the first of
 * which is read even when no bit is unique. A zlib one holds a stream that
 * inflates to a value per point.
 * @param[in] bytes Bytes of the dimension
 * @param[in] dimsize Number of bytes of the dimension
 * @param[in] dimcomp Compression of the dimension
 * @param[in] valsize Size of a value of the dimension
 * @param[in] npoints Number of points of the patch
 * @param[in] flip True when the WKB is in the other byte order
 */
static bool
pcpatch_wkb_dim_valid(const uint8_t *bytes, size_t dimsize, uint8_t dimcomp,
  size_t valsize, uint32_t npoints, int flip)
{
  switch (dimcomp)
  {
    case PC_DIM_NONE:
      return dimsize == (size_t) npoints * valsize;
    case PC_DIM_RLE:
    {
      size_t run = 1 + valsize;
      if (dimsize % run != 0)
        return false;
      size_t covered = 0;
      for (size_t r = 0; r < dimsize; r += run)
        covered += bytes[r];
      return covered == npoints;
    }
    case PC_DIM_SIGBITS:
    {
      if (valsize != 1 && valsize != 2 && valsize != 4 && valsize != 8)
        return false;
      if (dimsize < 2 * valsize)
        return false;
      size_t wordbits = 8 * valsize;
      uint64_t nbits = pcpatch_wkb_word(bytes, valsize, flip);
      if (nbits > wordbits)
        return false;
      size_t words = npoints == 0 ? 0 :
        ((size_t) npoints * nbits + wordbits - 1) / wordbits;
      if (npoints > 0 && words == 0)
        words = 1;
      return dimsize >= (2 + words) * valsize;
    }
    case PC_DIM_ZLIB:
    {
      /* The stream inflates into a buffer of fixed size while its bytes are
       * counted, as zlib's own zpipe.c reads one, so that the number of
       * points the WKB states sizes no allocation; the reading stops at the
       * first byte beyond the values, which tells a stream holding more */
      size_t expected = (size_t) npoints * valsize;
      uint8_t out[PCPATCH_WKB_INFLATE_CHUNK];
      z_stream strm;
      memset(&strm, 0, sizeof(z_stream));
      if (inflateInit(&strm) != Z_OK)
        return false;
      strm.next_in = (Bytef *) bytes;
      strm.avail_in = (uInt) dimsize;
      size_t total = 0;
      int ret;
      do
      {
        strm.next_out = out;
        strm.avail_out = (uInt) sizeof(out);
        ret = inflate(&strm, Z_NO_FLUSH);
        total += sizeof(out) - strm.avail_out;
      } while (ret == Z_OK && total <= expected);
      inflateEnd(&strm);
      return ret == Z_STREAM_END && total == expected;
    }
    default:
      return false;
  }
}

/**
 * @brief Test the pgPointCloud Well-Known Binary (WKB) of a pcpatch against
 * the schema of its pcid before the library reads it
 * @details The WKB is the endian flag, the pcid, the compression, the number
 * of points and the data. An uncompressed patch holds the points one after
 * another; a dimensional one holds per dimension its compression byte, its
 * size and its bytes, which #pcpatch_wkb_dim_valid tests against what the
 * compression reads for the points of the patch. The library reads a
 * dimensional patch without testing its size, so each size is tested here,
 * and an invalid WKB is reported with the error code of the entry before the
 * library reads it. LazPerf is not in the bundled library.
 * @param[in] wkb WKB bytes
 * @param[in] size Number of bytes
 * @param[in] schema Schema of the pcid
 * @param[in] errcode Error code of the entry reading the WKB
 */
static bool
pcpatch_wkb_valid(const uint8_t *wkb, size_t size, const PCSCHEMA *schema,
  int errcode)
{
  const size_t hdrsz = 1 + 3 * sizeof(uint32_t);
  int flip = wkb[0] != machine_endian();
  uint32_t compression = (uint32_t) wkb_get_int32(wkb + 5, flip);
  uint32_t npoints = (uint32_t) wkb_get_int32(wkb + 9, flip);
  if (compression == PC_NONE)
  {
    if ((size - hdrsz) / schema->size != npoints ||
        (size - hdrsz) % schema->size != 0)
    {
      meos_error(ERROR, errcode,
        "Could not parse pcpatch value: %zu bytes of data for %u points of "
        "%zu bytes", size - hdrsz, npoints, schema->size);
      return false;
    }
    return true;
  }
  if (compression == PC_DIMENSIONAL)
  {
    size_t off = hdrsz;
    for (uint32_t i = 0; i < schema->ndims; i++)
    {
      if (size - off < 1 + sizeof(uint32_t))
      {
        meos_error(ERROR, errcode,
          "Could not parse pcpatch value: dimension %u is truncated", i);
        return false;
      }
      uint8_t dimcomp = wkb[off];
      size_t dimsize = (uint32_t) wkb_get_int32(wkb + off + 1, flip);
      if (dimsize > size - off - 1 - sizeof(uint32_t) ||
          ! pcpatch_wkb_dim_valid(wkb + off + 1 + sizeof(uint32_t), dimsize,
            dimcomp, schema->dims[i]->size, npoints, flip))
      {
        meos_error(ERROR, errcode,
          "Could not parse pcpatch value: invalid dimension %u", i);
        return false;
      }
      off += 1 + sizeof(uint32_t) + dimsize;
    }
    if (off != size)
    {
      meos_error(ERROR, errcode,
        "Could not parse pcpatch value: trailing bytes after the dimensions");
      return false;
    }
    return true;
  }
  meos_error(ERROR, errcode,
    "Could not parse pcpatch value: unsupported compression %u", compression);
  return false;
}

/**
 * @brief Return a pcpatch from its pgPointCloud Well-Known Binary (WKB)
 * representation, as pgPointCloud's @c pc_patch_from_hexwkb reads it
 * @param[in] wkb WKB bytes
 * @param[in] size Number of bytes
 * @param[in] errcode Error code of the entry reading the WKB, the text input
 * error for the text input of the type and the WKB input error for the
 * constructors from (Hex)WKB, as #temporal_from_wkb and #raster_from_wkb
 * raise it
 */
static Pcpatch *
pcpatch_wkb_read(const uint8_t *wkb, size_t size, int errcode)
{
  /* Endian flag, pcid, compression and number of points */
  if (size < 1 + 3 * sizeof(uint32_t))
  {
    meos_error(ERROR, errcode,
      "Could not parse pcpatch value: too short");
    return NULL;
  }
  if (wkb[0] > 1)
  {
    meos_error(ERROR, errcode,
      "Could not parse pcpatch value: invalid endian flag %d", wkb[0]);
    return NULL;
  }
  uint32_t pcid = pc_wkb_get_pcid(wkb);
  const PCSCHEMA *schema = meos_pc_schema(pcid);
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pcid);
    return NULL;
  }
  if (! pcpatch_wkb_valid(wkb, size, schema, errcode))
    return NULL;
  PCPATCH *pa = pc_patch_from_wkb(schema, (uint8_t *) wkb, size);
  if (! pa)
    return NULL;
  if (! pc_patch_ensure_finite(pa))
  {
    pc_patch_free(pa);
    return NULL;
  }
  Pcpatch *result = (Pcpatch *) meos_pc_patch_serialize(pa, NULL);
  pc_patch_free(pa);
  if (! result)
    return NULL;
  /* Zero the reserved tail, as #pcpatch_make does */
  size_t meaningful = pcpatch_meaningful_size(result);
  memset(((uint8_t *) result) + meaningful, 0, VARSIZE(result) - meaningful);
  return result;
}

/**
 * @brief Return a pcpatch from its pgPointCloud Well-Known Binary (WKB)
 * representation, refusing an invalid one as a WKB input error, as
 * #pcpatch_wkb_read reads it for the constructors from WKB
 * @param[in] wkb WKB bytes
 * @param[in] size Number of bytes
 */
static Pcpatch *
pcpatch_from_wkb_bytes(const uint8_t *wkb, size_t size)
{
  return pcpatch_wkb_read(wkb, size, MEOS_ERR_WKB_INPUT);
}

/**
 * @brief Parse a pcpatch from its hex-encoded representation in a cursor,
 * reporting an invalid value with the error code of the entry
 */
static Pcpatch *
pcpatch_parse_hex(const char **str, bool end, int errcode)
{
  size_t size;
  uint8_t *wkb = pc_hexwkb_scan(str, "pcpatch", errcode, &size);
  if (! wkb)
    return NULL;
  Pcpatch *result = pcpatch_wkb_read(wkb, size, errcode);
  pfree(wkb);
  if (result && end && ! pc_hexwkb_end(str, "pcpatch", errcode))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @brief Parse a pcpatch from its hex-encoded representation in a cursor
 */
Pcpatch *
pcpatch_parse(const char **str, bool end)
{
  return pcpatch_parse_hex(str, end, MEOS_ERR_TEXT_INPUT);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return a pcpatch from its textual (hex-WKB) representation
 * @details The text is the one the type input function of pgPointCloud reads
 * @param[in] str String
 */
Pcpatch *
pcpatch_hex_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return pcpatch_parse(&str, true);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return the textual (hex-WKB) representation of a pcpatch
 * @details The text is the one the type output function of pgPointCloud
 * writes, in the compression of the patch and the byte order of the machine
 * @param[in] pa Patch
 * @param[in] maxdd Unused (kept for API uniformity with set_out)
 * @param[out] size_out Size of the result, the terminating null character
 * included
 */
char *
pcpatch_hex_out(const Pcpatch *pa, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(pa, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  size_t size;
  uint8_t *wkb = pcpatch_to_wkb_bytes(pa, 0, &size);
  if (! wkb)
    return NULL;
  char *result = palloc(2 * size + 1);
  for (size_t i = 0; i < size; i++)
    deparse_hex(wkb[i], result + 2 * i);
  result[2 * size] = '\0';
  *size_out = 2 * size + 1;
  pfree(wkb);
  return result;
}

/**
 * @brief Return the pgPointCloud Well-Known Binary (WKB) of a patch in the
 * byte order of the machine flipped to the other byte order
 * @details The endian flag, the pcid, the compression and the number of
 * points are flipped, then the data: each value of an uncompressed patch, and
 * the size and the bytes of each dimension of a dimensional one, whose bytes
 * keep their compression, a zlib dimension being compressed again
 * @param[in] wkb WKB in the byte order of the machine
 * @param[in] size Size of the WKB
 * @param[in] schema Schema of the pcid
 * @param[out] size_out Size of the result
 */
static uint8_t *
pcpatch_wkb_flip(const uint8_t *wkb, size_t size, const PCSCHEMA *schema,
  size_t *size_out)
{
  const size_t hdrsz = 1 + 3 * sizeof(uint32_t);
  uint32_t compression, npoints;
  memcpy(&compression, wkb + 1 + sizeof(uint32_t), sizeof(uint32_t));
  memcpy(&npoints, wkb + 1 + 2 * sizeof(uint32_t), sizeof(uint32_t));
  uint8_t *result;
  if (compression == PC_NONE)
  {
    result = palloc(size);
    memcpy(result, wkb, hdrsz);
    uint8_t *data = uncompressed_bytes_flip_endian(wkb + hdrsz, schema,
      npoints);
    memcpy(result + hdrsz, data, size - hdrsz);
    pcfree(data);
    *size_out = size;
  }
  else if (compression == PC_DIMENSIONAL)
  {
    /* Flip the bytes of each dimension, whose size may change */
    PCBYTES *dims = palloc(sizeof(PCBYTES) * schema->ndims);
    size_t off = hdrsz, total = hdrsz;
    for (uint32_t i = 0; i < schema->ndims; i++)
    {
      uint32_t dimsize;
      memcpy(&dimsize, wkb + off + 1, sizeof(uint32_t));
      dims[i].compression = wkb[off];
      dims[i].size = dimsize;
      dims[i].npoints = npoints;
      dims[i].interpretation = schema->dims[i]->interpretation;
      dims[i].readonly = PC_FALSE;
      dims[i].bytes = pcalloc(dimsize);
      memcpy(dims[i].bytes, wkb + off + 1 + sizeof(uint32_t), dimsize);
      dims[i] = pc_bytes_flip_endian(dims[i]);
      off += 1 + sizeof(uint32_t) + dimsize;
      total += 1 + sizeof(uint32_t) + dims[i].size;
    }
    result = palloc(total);
    memcpy(result, wkb, hdrsz);
    uint8_t *ptr = result + hdrsz;
    for (uint32_t i = 0; i < schema->ndims; i++)
    {
      *ptr = (uint8_t) dims[i].compression;
      int32_t dimsize = int32_flip_endian((int32_t) dims[i].size);
      memcpy(ptr + 1, &dimsize, sizeof(int32_t));
      memcpy(ptr + 1 + sizeof(int32_t), dims[i].bytes, dims[i].size);
      ptr += 1 + sizeof(int32_t) + dims[i].size;
      pc_bytes_free(dims[i]);
    }
    pfree(dims);
    *size_out = total;
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_WKB_OUTPUT,
      "Cannot write a pcpatch of compression %u in the other byte order",
      compression);
    return NULL;
  }
  /* Endian flag, pcid, compression and number of points */
  result[0] = wkb[0] ? 0 : 1;
  for (int i = 0; i < 3; i++)
    pc_wkb_int32_flip(result + 1 + i * sizeof(uint32_t));
  return result;
}

/**
 * @brief Return the pgPointCloud Well-Known Binary (WKB) representation of a
 * pcpatch in the byte order the variant states
 * @details The WKB is the one pgPointCloud's @c pc_patch_to_wkb writes in the
 * byte order of the machine, in the compression of the patch; the other byte
 * order is written by #pcpatch_wkb_flip
 * @param[in] pa Patch
 * @param[in] variant Output variant, of which only the byte order is read
 * @param[out] size_out Size of the result
 */
uint8_t *
pcpatch_to_wkb_bytes(const Pcpatch *pa, uint8_t variant, size_t *size_out)
{
  uint32_t pcid = pcpatch_get_pcid(pa);
  const PCSCHEMA *schema = meos_pc_schema(pcid);
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pcid);
    return NULL;
  }
  PCPATCH *patch = meos_pc_patch_deserialize((const SERIALIZED_PATCH *) pa,
    schema);
  if (! patch)
    return NULL;
  size_t size;
  uint8_t *wkb = pc_patch_to_wkb(patch, &size);
  pc_patch_free(patch);
  if (! wkb)
    return NULL;
  uint8_t *result;
  if (wkb[0] == pc_wkb_endian(variant))
  {
    result = palloc(size);
    memcpy(result, wkb, size);
  }
  else
    result = pcpatch_wkb_flip(wkb, size, schema, &size);
  pcfree(wkb);
  if (result)
    *size_out = size;
  return result;
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return a pcpatch from its Well-Known Binary (WKB) representation
 * @details The WKB is the one of pgPointCloud, in either byte order
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Pcpatch_from_wkb()
 */
Pcpatch *
pcpatch_from_wkb(const uint8 *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  return pcpatch_from_wkb_bytes(wkb, size);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return a pcpatch from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Pcpatch_from_hexwkb()
 */
Pcpatch *
pcpatch_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  return pcpatch_parse_hex(&hexwkb, true, MEOS_ERR_WKB_INPUT);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return the Well-Known Binary (WKB) representation of a pcpatch
 * @details The WKB is the one of pgPointCloud, in the byte order the variant
 * states and the compression of the patch
 * @param[in] pa Patch
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Pcpatch_as_wkb()
 */
uint8 *
pcpatch_as_wkb(const Pcpatch *pa, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(pa), T_PCPATCH, variant, size_out);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a pcpatch
 * @details The WKB is the one of pgPointCloud, in the byte order the variant
 * states and the compression of the patch
 * @param[in] pa Patch
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output, the terminating null character
 * included
 * @csqlfn #Pcpatch_as_hexwkb()
 */
char *
pcpatch_as_hexwkb(const Pcpatch *pa, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(pa), T_PCPATCH,
    variant | (uint8_t) WKB_HEX, size_out);
}

/*****************************************************************************
 * Constructor + accessors
 *****************************************************************************/

/**
 * @ingroup meos_pointcloud_base_constructor
 * @brief Return a pcpatch from the coordinates of its points
 * @param[in] pcid Point cloud identifier naming the schema
 * @param[in] values Coordinate of each dimension of each point, one point
 *   after another, in the order the schema states the dimensions
 * @param[in] count Number of coordinates, a whole number of points
 * @errval NULL
 * @note The schema is resolved through the MEOS cache, so a schema stated in
 *   SQL and one parsed from an XML document build a value alike.
 * @csqlfn #Pcpatch_make_coords()
 */
Pcpatch *
pcpatch_make_coords(uint32 pcid, const double *values, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_positive(count))
    return NULL;
  for (int i = 0; i < count; i++)
    if (! ensure_finite(values[i]))
      return NULL;
  const PCSCHEMA *schema = meos_pc_schema(pcid);
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pcid);
    return NULL;
  }
  int ndims = (int) schema->ndims;
  /* A schema states at least one dimension, so a caller reaching this with
   * none has built one outside the registration entries, which validate it.
   * The count below divides by this, and a zero divisor is undefined */
  if (ndims < 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The schema %u states no dimensions", pcid);
    return NULL;
  }
  if (count % ndims != 0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The number of coordinates must be a whole number of points of the "
      "schema %u: %d is not a multiple of %d", pcid, count, ndims);
    return NULL;
  }

  int npoints = count / ndims;
  PCPOINTLIST *pl = pc_pointlist_make(npoints);
  for (int i = 0; i < npoints; i++)
  {
    PCPOINT *pt = pc_point_from_double_array(schema, (double *) values,
      (uint32_t) (i * ndims), (uint32_t) ndims);
    /* A coordinate is stored with the scale of its dimension, so a finite
     * one may read back beyond the doubles */
    if (! pt || ! meos_pc_point_ensure_finite(pt))
    {
      if (pt)
        pc_point_free(pt);
      pc_pointlist_free(pl);
      return NULL;
    }
    pc_pointlist_add_point(pl, pt);
  }
  PCPATCH *pa = pc_patch_from_pointlist(pl);
  pc_pointlist_free(pl);
  if (! pa)
    return NULL;
  Pcpatch *result = (Pcpatch *) meos_pc_patch_serialize(pa, NULL);
  pc_patch_free(pa);
  if (! result)
    return NULL;
  /* Zero the reserved tail described at the top of this file so that two
   * patches holding the same points hold the same bytes */
  size_t meaningful = pcpatch_meaningful_size(result);
  memset(((uint8_t *) result) + meaningful, 0, VARSIZE(result) - meaningful);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_constructor
 * @brief Return a pcpatch from an array of pcpoints
 * @param[in] points Array of points, all of the same schema
 * @param[in] count Number of points
 * @errval NULL
 * @note The schema is resolved through the MEOS cache, so a schema stated in
 *   SQL and one parsed from an XML document build a value alike.
 * @csqlfn #Pcpatch_make()
 */
Pcpatch *
pcpatch_make(const Pcpoint **points, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(points, NULL);
  if (! ensure_positive(count))
    return NULL;
  for (int i = 0; i < count; i++)
    VALIDATE_NOT_NULL(points[i], NULL);
  for (int i = 1; i < count; i++)
    if (! ensure_same_pcid_pcpoint(points[0], points[i]))
      return NULL;
  for (int i = 0; i < count; i++)
    if (! ensure_finite_pcpoint(points[i]))
      return NULL;
  uint32_t pcid = pcpoint_get_pcid(points[0]);
  const PCSCHEMA *schema = meos_pc_schema(pcid);
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pcid);
    return NULL;
  }

  PCPOINTLIST *pl = pc_pointlist_make(count);
  for (int i = 0; i < count; i++)
  {
    PCPOINT *pt = meos_pc_point_deserialize(
      (const SERIALIZED_POINT *) points[i], schema);
    if (! pt)
    {
      pc_pointlist_free(pl);
      return NULL;
    }
    pc_pointlist_add_point(pl, pt);
  }
  PCPATCH *pa = pc_patch_from_pointlist(pl);
  pc_pointlist_free(pl);
  if (! pa)
    return NULL;
  Pcpatch *result = (Pcpatch *) meos_pc_patch_serialize(pa, NULL);
  pc_patch_free(pa);
  if (! result)
    return NULL;
  /* Zero the reserved tail described at the top of this file so that two
   * patches holding the same points hold the same bytes, which the
   * comparison and the hash read */
  size_t meaningful = pcpatch_meaningful_size(result);
  memset(((uint8_t *) result) + meaningful, 0, VARSIZE(result) - meaningful);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_constructor
 * @brief Return a palloc'd copy of a pcpatch
 */
Pcpatch *
pcpatch_copy(const Pcpatch *pa)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, NULL);
  size_t sz = VARSIZE(pa);
  Pcpatch *result = palloc(sz);
  memcpy(result, pa, sz);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the size in bytes of a pcpatch
 * @details The size is the number of bytes of the flat memory image of the
 * value, which #pcpatch_copy duplicates
 * @param[in] pa Pcpatch
 * @errval INT_MAX
 */
int
pcpatch_mem_size(const Pcpatch *pa)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, INT_MAX);
  return (int) VARSIZE(pa);
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the pcid (schema id) of a pcpatch
 * @errval UINT32_MAX
 * @csqlfn #Pcpatch_pcid()
 */
uint32
pcpatch_get_pcid(const Pcpatch *pa)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, UINT32_MAX);
  return pa->pcid;
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the number of points stored in a pcpatch
 * @errval UINT32_MAX
 * @csqlfn #Pcpatch_num_points()
 */
uint32
pcpatch_num_points(const Pcpatch *pa)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, UINT32_MAX);
  return pa->npoints;
}

/**
 * @brief Return a serialized copy of a point
 * @details The bytes past the meaningful prefix are pgpointcloud's struct-tail
 * padding, which the serialization leaves uninitialized. They are zeroed so
 * that two pcpoints holding the same point hold the same bytes, which the
 * comparison and the hash read
 */
static Pcpoint *
pcpoint_serialize(const PCPOINT *pcpt)
{
  Pcpoint *result = (Pcpoint *) meos_pc_point_serialize(pcpt);
  if (! result)
    return NULL;
  size_t meaningful = pcpoint_meaningful_size(result);
  memset(((uint8_t *) result) + meaningful, 0, VARSIZE(result) - meaningful);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return a copy of the n-th point of a pcpatch
 * @param[in] pa Point cloud patch
 * @param[in] n Number of the point, one-based: 1 is the first point and the
 * number of points of the patch the last one. A negative @p n counts from the
 * end, so that -1 is the last point and minus the number of points the first
 * @csqlfn #Pcpatch_point_n()
 * @note A @p n that addresses no point of the patch has no point to copy, so
 * the answer is NULL
 * @errval NULL
 * @details The indexing is the one pgPointCloud defines for @c PC_PointN,
 * which owns the type
 * @see #pcpatch_points() to obtain every point in a single call
 */
Pcpoint *
pcpatch_point_n(const Pcpatch *pa, int n)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, NULL);
  const PCSCHEMA *schema = meos_pc_schema(pa->pcid);
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pa->pcid);
    return NULL;
  }

  /* Pcpatch is byte-compatible with SERIALIZED_PATCH (see pcpatch.h) */
  PCPATCH *patch = MEOS_PC_PATCH_DESERIALIZE((const SERIALIZED_PATCH *) pa,
    schema);
  if (! patch)
    return NULL;

  /* pc_patch_pointn applies the one-based and the negative convention, and
   * answers NULL for an index addressing no point of the patch */
  PCPOINT *pcpt = pc_patch_pointn(patch, n);
  Pcpoint *result = NULL;
  if (pcpt)
  {
    result = pcpoint_serialize(pcpt);
    pc_point_free(pcpt);
  }
  pc_patch_free(patch);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the array of points of a pcpatch
 * @param[in] pa Point cloud patch
 * @param[out] count Number of elements of the output array
 * @errval NULL
 * @details Every point carries the schema of the patch it comes from, and the
 * points are returned in the order the patch stores them, which is the order
 * #pcpatch_point_n() indexes
 */
Pcpoint **
pcpatch_points(const Pcpatch *pa, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, NULL);
  const PCSCHEMA *schema = meos_pc_schema(pa->pcid);
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pa->pcid);
    return NULL;
  }

  PCPATCH *patch = MEOS_PC_PATCH_DESERIALIZE((const SERIALIZED_PATCH *) pa,
    schema);
  PCPOINTLIST *pl = patch ? pc_pointlist_from_patch(patch) : NULL;
  if (! pl)
  {
    if (patch)
      pc_patch_free(patch);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Could not read the points of the point cloud patch");
    return NULL;
  }

  Pcpoint **result = palloc(sizeof(Pcpoint *) * pl->npoints);
  for (uint32_t i = 0; i < pl->npoints; i++)
    /* The list owns its points, so each one is serialized into a copy */
    result[i] = pcpoint_serialize(pc_pointlist_get_point(pl, (int) i));
  *count = (int) pl->npoints;

  pc_pointlist_free(pl);
  pc_patch_free(patch);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_srid
 * @brief Return the SRID of a pcpatch, the one the schema of its pcid states
 * @param[in] pa Point cloud patch
 * @errval SRID_INVALID
 * @csqlfn #Pcpatch_srid()
 */
int32
pcpatch_srid(const Pcpatch *pa)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, SRID_INVALID);
  return meos_pc_schema_srid(pa->pcid);
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return the 32-bit hash of a pcpatch
 * @errval UINT32_MAX
 * @csqlfn #Pcpatch_hash()
 */
uint32
pcpatch_hash(const Pcpatch *pa)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, UINT32_MAX);
  return hash_any((const unsigned char *) pa,
    (int) pcpatch_meaningful_size(pa));
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return the 64-bit hash of a pcpatch with a seed
 * @csqlfn #Pcpatch_hash_extended()
 * @errval UINT64_MAX
 */
uint64
pcpatch_hash_extended(const Pcpatch *pa, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, UINT64_MAX);
  return hash_any_extended((const unsigned char *) pa,
    (int) pcpatch_meaningful_size(pa), seed);
}

/*****************************************************************************
 * Comparison and sort key, which #pointcloud_bytes_cmp and
 * #pointcloud_sortkey_put state for a point and a patch alike
 *****************************************************************************/

/**
 * @brief Return the number of bytes of the sort key of a pcpatch
 * @param[in] pa Patch
 */
size_t
pcpatch_sortkey_size(const Pcpatch *pa)
{
  assert(pa);
  return pointcloud_sortkey_size((const uint8_t *) pa + PC_BYTES_OFFSET,
    pcpatch_meaningful_size(pa) - PC_BYTES_OFFSET);
}

/**
 * @brief Write the sort key of a pcpatch, which #pointcloud_sortkey_put
 * states
 * @param[in] pa Patch
 * @param[out] out Buffer of #pcpatch_sortkey_size bytes
 * @return The first byte after the key
 */
uint8_t *
pcpatch_sortkey_put(const Pcpatch *pa, uint8_t *out)
{
  assert(pa); assert(out);
  return pointcloud_sortkey_put(pcpatch_get_pcid(pa),
    (const uint8_t *) pa + PC_BYTES_OFFSET,
    pcpatch_meaningful_size(pa) - PC_BYTES_OFFSET, out);
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Compare two pcpatch values, first by their pcid as a number, then by
 * the bytes stored after it
 * @return -1 / 0 / 1
 * @errval INT_MAX
 * @note Reads only the meaningful bytes, pgPointCloud's struct-tail padding
 * being skipped, so that two patches that differ only on those bytes compare
 * equal
 * @csqlfn #Pcpatch_cmp()
 */
int
pcpatch_cmp(const Pcpatch *pa1, const Pcpatch *pa2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa1, INT_MAX); VALIDATE_NOT_NULL(pa2, INT_MAX);
  return pointcloud_bytes_cmp(pcpatch_get_pcid(pa1),
    (const uint8_t *) pa1 + PC_BYTES_OFFSET,
    pcpatch_meaningful_size(pa1) - PC_BYTES_OFFSET, pcpatch_get_pcid(pa2),
    (const uint8_t *) pa2 + PC_BYTES_OFFSET,
    pcpatch_meaningful_size(pa2) - PC_BYTES_OFFSET);
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if two pcpatch values are equal
 * @csqlfn #Pcpatch_eq()
 */
bool
pcpatch_eq(const Pcpatch *pa1, const Pcpatch *pa2)
{
  return pcpatch_cmp(pa1, pa2) == 0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if two pcpatch values differ
 * @csqlfn #Pcpatch_ne()
 */
bool
pcpatch_ne(const Pcpatch *pa1, const Pcpatch *pa2)
{
  return pcpatch_cmp(pa1, pa2) != 0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpatch precedes the second in total order
 * @csqlfn #Pcpatch_lt()
 */
bool
pcpatch_lt(const Pcpatch *pa1, const Pcpatch *pa2)
{
  return pcpatch_cmp(pa1, pa2) <  0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpatch precedes or equals the second
 *   in total order
 * @csqlfn #Pcpatch_le()
 */
bool
pcpatch_le(const Pcpatch *pa1, const Pcpatch *pa2)
{
  return pcpatch_cmp(pa1, pa2) <= 0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpatch follows the second in total order
 * @csqlfn #Pcpatch_gt()
 */
bool
pcpatch_gt(const Pcpatch *pa1, const Pcpatch *pa2)
{ return pcpatch_cmp(pa1, pa2) >  0; }

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpatch follows or equals the second
 *   in total order
 * @csqlfn #Pcpatch_ge()
 */
bool
pcpatch_ge(const Pcpatch *pa1, const Pcpatch *pa2)
{
  return pcpatch_cmp(pa1, pa2) >= 0;
}

/*****************************************************************************/

/*****************************************************************************
 * Transformation into the schema of another pcid
 *****************************************************************************/

/**
 * @brief Return a pcpatch transformed into the schema of another pcid
 * @details Each point of the patch is transformed by #pcpoint_transf_pj, in
 * the order the patch stores them
 * @param[in] pa Patch
 * @param[in] pcid_to Target pcid
 * @param[in] to Schema of the target pcid
 * @param[in] pj Transformation, @p NULL when the SRIDs are equal
 * @errval NULL
 */
Pcpatch *
pcpatch_transf_pj(const Pcpatch *pa, uint32_t pcid_to, const PCSCHEMA *to,
  const LWPROJ *pj)
{
  assert(pa); assert(to);
  int count;
  Pcpoint **points = pcpatch_points(pa, &count);
  if (! points)
    return NULL;
  Pcpoint **result_points = palloc(sizeof(Pcpoint *) * count);
  for (int i = 0; i < count; i++)
  {
    result_points[i] = pcpoint_transf_pj(points[i], pcid_to, to, pj);
    if (! result_points[i])
    {
      pfree_array((void **) result_points, i);
      pfree_array((void **) points, count);
      return NULL;
    }
  }
  Pcpatch *result = pcpatch_make((const Pcpoint **) result_points, count);
  pfree_array((void **) result_points, count);
  pfree_array((void **) points, count);
  return result;
}

/**
 * @brief Return a pcpatch transformed into the schema of another pcid, which
 * states the target SRID
 * @details The function is named with the prefix pg_ since pgPointCloud names
 * pcpatch_transform the C function of its PC_Transform, which the PostgreSQL
 * extension would otherwise call in its place. MEOS states it as
 * #pcpatch_transform.
 * @param[in] pa Patch
 * @param[in] pcid Target pcid
 */
Pcpatch *
pg_pcpatch_transform(const Pcpatch *pa, uint32_t pcid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pa, NULL);
  const PCSCHEMA *to;
  LWPROJ *pj;
  if (! pc_transform_lookup(pcpatch_get_pcid(pa), pcid, &to, &pj))
    return NULL;
  return pcpatch_transf_pj(pa, pcid, to, pj);
}
