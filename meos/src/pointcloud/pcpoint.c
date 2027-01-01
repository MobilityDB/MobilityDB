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
 * @brief Opaque byte-level helpers for the pgpointcloud `pcpoint` base type
 * @details MEOS treats `pcpoint` values as opaque varlena byte blobs that
 * share a
 * fixed layout (`SERIALIZED_POINT`) with pgpointcloud. The only field
 * interpreted here is `pcid` (schema id) at its fixed offset — enough for
 * same-schema equality checks. Dimension-level extraction (X, Y, intensity,
 * …) requires loading the XML schema keyed by `pcid` from the PG
 * `pointcloud_formats` table and is handled by the PG wrapper layer.
 */

#include "pointcloud/pcpoint.h"

/* C */
#include <assert.h>
#include <float.h>           /* FLT_MAX */
#include <limits.h>
#include <math.h>            /* fabs, isfinite */
#include <stddef.h>          /* offsetof */
#include <stdint.h>          /* INT8_MIN and the other bounds */
#include <string.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <common/hashfn.h>
/* PostGIS */
#include <liblwgeom.h>       /* parse_hex, deparse_hex (PostGIS) */
/* pgPointCloud */
#include "pc_api.h"
#include "pc_api_internal.h"   /* machine_endian, int32_flip_endian */
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_pointcloud.h>
#include "temporal/temporal.h"
#include "temporal/tsequence.h"     /* float_collinear, floatsegm_interpolate,
                                       tnumbersegm_crossing */
#include "temporal/type_inout.h"
#include "temporal/type_parser.h"   /* p_whitespace */
#include "pointcloud/meos_schema_hook.h"
#include "pointcloud/pgsql_compat.h"
#include "pointcloud/tpcbox.h"
#include "geo/geo_funcs.h"          /* ensure_srid_known */
#include "geo/tgeo_spatialfuncs.h"  /* pointsegm_meet_coord */
#include "geo/meos_transform.h"     /* lwproj_lookup */
#include "geo/tspatial.h"           /* point4d_transf_pj */

/*****************************************************************************
 * Struct-tail padding
 *
 * pgpointcloud's `pc_point_serialize` in pointcloud-pg/pgsql/pc_pgsql.c
 * allocates the on-disk SERIALIZED_POINT using the formula
 *
 *   palloc(sizeof(SERIALIZED_POINT) - 1 + schema->size)
 *
 * and sets VARSIZE to the same value. Because the C struct
 *
 *   typedef struct { uint32_t size; uint32_t pcid; uint8_t data[1]; }
 *     SERIALIZED_POINT;
 *
 * rounds up to @c sizeof = 12 on typical 64-bit targets (data[1] at
 * offset 8, struct padded to 4-byte alignment), the formula over-
 * allocates by @c sizeof(SERIALIZED_POINT) - offsetof(..., data) - 1
 * bytes past the last meaningful byte. Those bytes come from @c palloc
 * (not @c palloc0) and are therefore uninitialized heap memory — two
 * otherwise-identical @c PC_MakePoint calls yield pcpoints that
 * disagree on the trailing padding.
 *
 * That non-determinism is only a problem for code that interprets
 * pcpoints at the byte level: @c pcpoint_cmp, @c pcpoint_hash, the
 * derived Set dedup / B-tree / hash operator-class paths. We fix it
 * here by truncating @c VARSIZE down to the meaningful prefix via a
 * compile-time-constant padding measurement. The shadow-struct idiom
 * below mirrors pgpointcloud's struct layout exactly so that our
 * compiler's padding calculation agrees with pgpointcloud's (both
 * builds target the same ABI — libpc.a is linked in, so any ABI skew
 * would already fail at link time).
 *****************************************************************************/

/**
 * @brief Serialized point cloud point, laid out as the upstream library writes it
 */
typedef struct
{
  int32 vl_len_;
  uint32_t pcid;
  uint8_t data[1];  /* matches upstream SERIALIZED_POINT; flex-array
                     * sugar `data[FLEXIBLE_ARRAY_MEMBER]` would give
                     * a different sizeof and defeat the measurement. */
} PcpointLayoutShadow;

#define PCPOINT_TAIL_PADDING \
  (sizeof(PcpointLayoutShadow) - offsetof(PcpointLayoutShadow, data) - 1)

/**
 * @brief Return the meaningful byte length of a pcpoint
 * @details The length is VARSIZE minus pgpointcloud's struct-tail padding.
 * @note Guards against degenerate tiny values: if the computed length
 *   would dip below the header + pcid (8 bytes), fall back to VARSIZE.
 *   In practice any well-formed pcpoint has VARSIZE >= 12 (header +
 *   pcid + at least 1 data byte from the data[1] placeholder) so the
 *   guard only protects against malformed input, not valid values.
 * @note Exported (not `static`) so that pcpatch.c zeroes the same padding
 *   of the points it builds.
 */
size_t
pcpoint_meaningful_size(const Pcpoint *pt)
{
  size_t sz = VARSIZE(pt);
  size_t hdr = VARHDRSZ + sizeof(uint32_t); /* varlena + pcid */
  return (sz > hdr + PCPOINT_TAIL_PADDING) ? (sz - PCPOINT_TAIL_PADDING) : sz;
}

/*****************************************************************************
 * Validity helpers
 *****************************************************************************/

/**
 * @brief Return true if two pcpoints share the same schema (pcid)
 */
bool
ensure_same_pcid_pcpoint(const Pcpoint *pt1, const Pcpoint *pt2)
{
  assert(pt1); assert(pt2);
  if (pt1->pcid != pt2->pcid)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Operation on pcpoint values with different schemas: %u vs %u",
      pt1->pcid, pt2->pcid);
    return false;
  }
  return true;
}

/*****************************************************************************
 * Input/output functions
 *
 * The text of a pcpoint is the hex encoding of its pgPointCloud Well-Known
 * Binary (WKB), the text the type input and output functions of pgPointCloud
 * read and write: the endian flag, the pcid and the data of the point under
 * the schema of the pcid. Reading and writing it resolve that schema.
 *****************************************************************************/

/**
 * @brief Ensure that every dimension of a pgpointcloud point is finite
 * @details A float or a double dimension may store a NaN or an infinity,
 * which is refused as an invalid value. A finite stored value is read with
 * the scale and the offset of its dimension, and one that a scale takes
 * beyond the doubles is refused as out of range (#ensure_finite_result), so
 * every coordinate of a point cloud value is a finite double
 * @param[in] pcpt Point
 */
bool
meos_pc_point_ensure_finite(const PCPOINT *pcpt)
{
  assert(pcpt);
  for (uint32_t i = 0; i < pcpt->schema->ndims; i++)
  {
    const PCDIMENSION *dim = pcpt->schema->dims[i];
    if ((dim->interpretation == PC_FLOAT || dim->interpretation == PC_DOUBLE) &&
        ! isfinite(pc_double_from_ptr(pcpt->data + dim->byteoffset,
          dim->interpretation)))
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The coordinates of a point cloud value must be finite");
      return false;
    }
  }
  for (uint32_t i = 0; i < pcpt->schema->ndims; i++)
  {
    double value;
    if (pc_point_get_double_by_index(pcpt, i, &value) &&
        ! ensure_finite_result(value))
      return false;
  }
  return true;
}

/**
 * @brief Write in place every dimension -0.0 of a pcpoint as 0.0, as
 * #geo_zero_canon writes the coordinates of a geometry
 * @details A float and a double dimension alone store a zero of negative sign.
 * A point whose schema is not known, or states more bytes than the point
 * holds, is left as it is, without the error of #pcpoint_schema: the
 * comparison and the hash of a point, which read it here, ask nothing of its
 * schema
 * @param[in,out] pt Point, which the caller owns
 */
void
pcpoint_zero_canon(Pcpoint *pt)
{
  assert(pt);
  const PCSCHEMA *schema = meos_pc_schema_lookup(pt->pcid);
  if (! schema || offsetof(Pcpoint, data) + schema->size > VARSIZE(pt))
    return;
  for (uint32_t i = 0; i < schema->ndims; i++)
  {
    const PCDIMENSION *dim = schema->dims[i];
    uint8_t *ptr = pt->data + dim->byteoffset;
    if ((dim->interpretation == PC_FLOAT || dim->interpretation == PC_DOUBLE) &&
        pc_double_from_ptr(ptr, dim->interpretation) == 0.0)
      memset(ptr, 0, dim->size);
  }
  return;
}

/**
 * @brief Return the point whose stored bytes are compared and hashed: the
 * argument, or a copy holding 0.0 where the argument holds -0.0
 * (#pcpoint_zero_canon)
 * @details A point of pgPointCloud keeps the sign of its zeros, while the
 * point a MEOS value stores has none, and the two are equal. The sign bit
 * alone is set in a -0.0, whose bytes hold 0x80 and zeros, so that a point
 * without a byte 0x80 is read as it is
 * @param[in] pt Point
 * @note The caller frees the result when it is not the argument
 */
static const Pcpoint *
pcpoint_zero_read(const Pcpoint *pt)
{
  assert(pt);
  if (! memchr(pt->data, 0x80,
      pcpoint_meaningful_size(pt) - offsetof(Pcpoint, data)))
    return pt;
  Pcpoint *result = pcpoint_copy(pt);
  pcpoint_zero_canon(result);
  /* A byte 0x80 of another number leaves the point as it is */
  if (memcmp(result, pt, pcpoint_meaningful_size(pt)) == 0)
  {
    pfree(result);
    return pt;
  }
  return result;
}

/**
 * @brief Return a pcpoint from its pgPointCloud Well-Known Binary (WKB)
 * representation, as pgPointCloud's @c pc_point_from_hexwkb reads it
 * @details The header and the size are tested here, so that an invalid WKB
 * is reported with the error code of the entry before the library reads it
 * @param[in] wkb WKB bytes
 * @param[in] size Number of bytes
 * @param[in] errcode Error code of the entry reading the WKB, the text input
 * error for the text input of the type and the WKB input error for the
 * constructors from (Hex)WKB, as #temporal_from_wkb and #raster_from_wkb
 * raise it
 */
static Pcpoint *
pcpoint_wkb_read(const uint8_t *wkb, size_t size, int errcode)
{
  /* Endian flag and pcid */
  if (size < 1 + sizeof(uint32_t))
  {
    meos_error(ERROR, errcode,
      "Could not parse pcpoint value: too short");
    return NULL;
  }
  if (wkb[0] > 1)
  {
    meos_error(ERROR, errcode,
      "Could not parse pcpoint value: invalid endian flag %d", wkb[0]);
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
  if (size - 1 - sizeof(uint32_t) != schema->size)
  {
    meos_error(ERROR, errcode,
      "Could not parse pcpoint value: %zu bytes of data where the schema %u "
      "states %zu", size - 1 - sizeof(uint32), pcid, schema->size);
    return NULL;
  }
  PCPOINT *pcpt = pc_point_from_wkb(schema, (uint8_t *) wkb, size);
  if (! pcpt)
    return NULL;
  if (! meos_pc_point_ensure_finite(pcpt))
  {
    pc_point_free(pcpt);
    return NULL;
  }
  Pcpoint *result = (Pcpoint *) meos_pc_point_serialize(pcpt);
  pc_point_free(pcpt);
  /* Zero the struct-tail padding, as #pcpoint_make does */
  size_t meaningful = pcpoint_meaningful_size(result);
  memset(((uint8_t *) result) + meaningful, 0, VARSIZE(result) - meaningful);
  pcpoint_zero_canon(result);
  return result;
}

/**
 * @brief Return a pcpoint from its pgPointCloud Well-Known Binary (WKB)
 * representation, refusing an invalid one as a WKB input error, as
 * #pcpoint_wkb_read reads it for the constructors from WKB
 * @param[in] wkb WKB bytes
 * @param[in] size Number of bytes
 */
static Pcpoint *
pcpoint_from_wkb_bytes(const uint8_t *wkb, size_t size)
{
  return pcpoint_wkb_read(wkb, size, MEOS_ERR_WKB_INPUT);
}

/**
 * @brief Return the bytes of the hex-encoded Well-Known Binary (WKB) of a
 * point cloud value read from a cursor, advancing the cursor past the hex
 * @details Leading whitespace is skipped, as #p_whitespace skips it; an empty
 * or odd-length run of hexadecimal digits is reported with the error code of
 * the entry, as #pcpoint_parse_hex and #pcpatch_parse_hex pass it
 * @param[in,out] str Cursor
 * @param[in] type_str Name of the type, for the message
 * @param[in] errcode Error code of the entry reading the value
 * @param[out] size Number of bytes
 */
uint8_t *
pc_hexwkb_scan(const char **str, const char *type_str, int errcode,
  size_t *size)
{
  p_whitespace(str);
  const char *hex_start = *str;
  const char *p = *str;
  while ((*p >= '0' && *p <= '9') ||
         (*p >= 'a' && *p <= 'f') ||
         (*p >= 'A' && *p <= 'F'))
    p++;
  size_t hex_len = p - hex_start;
  if (hex_len == 0 || (hex_len % 2) != 0)
  {
    meos_error(ERROR, errcode,
      "Could not parse %s value: empty or odd-length hex", type_str);
    return NULL;
  }
  *size = hex_len / 2;
  uint8_t *result = palloc(*size);
  /* The scan above admits hexadecimal digits alone, so each pair decodes */
  for (size_t i = 0; i < *size; i++)
    result[i] = parse_hex((char *) hex_start + 2 * i);
  *str = p;
  return result;
}

/**
 * @brief Return true when only whitespace follows a point cloud value in a
 * cursor, reporting trailing data with the error code of the entry
 * @param[in,out] str Cursor
 * @param[in] type_str Name of the type, for the message
 * @param[in] errcode Error code of the entry reading the value
 */
bool
pc_hexwkb_end(const char **str, const char *type_str, int errcode)
{
  p_whitespace(str);
  if (**str != '\0')
  {
    meos_error(ERROR, errcode,
      "Could not parse %s value: trailing data", type_str);
    return false;
  }
  return true;
}

/**
 * @brief Parse a pcpoint from its hex-encoded representation in a cursor,
 * reporting an invalid value with the error code of the entry
 */
static Pcpoint *
pcpoint_parse_hex(const char **str, bool end, int errcode)
{
  size_t size;
  uint8_t *wkb = pc_hexwkb_scan(str, "pcpoint", errcode, &size);
  if (! wkb)
    return NULL;
  Pcpoint *result = pcpoint_wkb_read(wkb, size, errcode);
  pfree(wkb);
  if (result && end && ! pc_hexwkb_end(str, "pcpoint", errcode))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @brief Parse a pcpoint from its hex-encoded representation in a cursor
 */
Pcpoint *
pcpoint_parse(const char **str, bool end)
{
  return pcpoint_parse_hex(str, end, MEOS_ERR_TEXT_INPUT);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return a pcpoint from its textual (hex-WKB) representation
 * @details The text is the one the type input function of pgPointCloud reads
 * @param[in] str String
 */
Pcpoint *
pcpoint_hex_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return pcpoint_parse(&str, true);
}

/**
 * @brief Return the endian flag of pgPointCloud, 1 for little endian and 0
 * for big endian, that a Well-Known Binary (WKB) output variant states
 * @details A variant stating neither byte order or both states the one of
 * the machine, as #datum_as_wkb reads it
 */
uint8_t
pc_wkb_endian(uint8_t variant)
{
  bool ndr = (variant & WKB_NDR) != 0, xdr = (variant & WKB_XDR) != 0;
  if (ndr && ! xdr)
    return 1;
  if (xdr && ! ndr)
    return 0;
  return (uint8_t) machine_endian();
}

/**
 * @brief Flip the int32 at the address
 */
void
pc_wkb_int32_flip(uint8_t *ptr)
{
  int32_t val;
  memcpy(&val, ptr, sizeof(int32_t));
  val = int32_flip_endian(val);
  memcpy(ptr, &val, sizeof(int32_t));
}

/**
 * @brief Return the pgPointCloud Well-Known Binary (WKB) representation of a
 * pcpoint in the byte order the variant states
 * @details The WKB is the endian flag, the pcid and the data of the point
 * under the schema of the pcid, as pgPointCloud's @c pc_point_to_wkb writes
 * it in the byte order of the machine; the other byte order flips the pcid
 * and each value of the data
 * @param[in] pt Point
 * @param[in] variant Output variant, of which only the byte order is read
 * @param[out] size_out Size of the result
 */
uint8_t *
pcpoint_to_wkb_bytes(const Pcpoint *pt, uint8_t variant, size_t *size_out)
{
  uint32_t pcid = pcpoint_get_pcid(pt);
  const PCSCHEMA *schema = meos_pc_schema(pcid);
  if (! schema)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pcid);
    return NULL;
  }
  PCPOINT *pcpt = meos_pc_point_deserialize((const SERIALIZED_POINT *) pt,
    schema);
  if (! pcpt)
    return NULL;
  size_t size;
  uint8_t *wkb = pc_point_to_wkb(pcpt, &size);
  pc_point_free(pcpt);
  uint8_t *result = palloc(size);
  memcpy(result, wkb, size);
  pcfree(wkb);
  uint8_t endian = pc_wkb_endian(variant);
  if (result[0] != endian)
  {
    /* Endian flag, pcid and data */
    result[0] = endian;
    pc_wkb_int32_flip(result + 1);
    uint8_t *data = uncompressed_bytes_flip_endian(result + 1 +
      sizeof(uint32_t), schema, 1);
    memcpy(result + 1 + sizeof(uint32_t), data, schema->size);
    pcfree(data);
  }
  *size_out = size;
  return result;
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return the textual (hex-WKB) representation of a pcpoint
 * @details The text is the one the type output function of pgPointCloud
 * writes, in the byte order of the machine
 * @param[in] pt Point
 * @param[in] maxdd Unused (kept for API uniformity with set_out)
 * @param[out] size_out Size of the result, the terminating null character
 * included
 */
char *
pcpoint_hex_out(const Pcpoint *pt, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(pt, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  size_t size;
  uint8_t *wkb = pcpoint_to_wkb_bytes(pt, 0, &size);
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
 * @ingroup meos_pointcloud_base_inout
 * @brief Return a pcpoint from its Well-Known Binary (WKB) representation
 * @details The WKB is the one of pgPointCloud, in either byte order
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Pcpoint_from_wkb()
 */
Pcpoint *
pcpoint_from_wkb(const uint8 *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  return pcpoint_from_wkb_bytes(wkb, size);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return a pcpoint from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Pcpoint_from_hexwkb()
 */
Pcpoint *
pcpoint_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  return pcpoint_parse_hex(&hexwkb, true, MEOS_ERR_WKB_INPUT);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return the Well-Known Binary (WKB) representation of a pcpoint
 * @details The WKB is the one of pgPointCloud, in the byte order the variant
 * states
 * @param[in] pt Point
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Pcpoint_as_wkb()
 */
uint8 *
pcpoint_as_wkb(const Pcpoint *pt, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(pt), T_PCPOINT, variant, size_out);
}

/**
 * @ingroup meos_pointcloud_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a pcpoint
 * @details The WKB is the one of pgPointCloud, in the byte order the variant
 * states
 * @param[in] pt Point
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output, the terminating null character
 * included
 * @csqlfn #Pcpoint_as_hexwkb()
 */
char *
pcpoint_as_hexwkb(const Pcpoint *pt, uint8 variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(pt), T_PCPOINT,
    variant | (uint8_t) WKB_HEX, size_out);
}

/*****************************************************************************
 * Constructor
 *****************************************************************************/

/**
 * @ingroup meos_pointcloud_base_constructor
 * @brief Return a pcpoint from the coordinates of the dimensions of the
 *   schema a point cloud identifier names
 * @param[in] pcid Point cloud identifier naming the schema
 * @param[in] values Coordinate of each dimension, in the order the schema
 *   states the dimensions
 * @param[in] count Number of coordinates
 * @errval NULL
 * @note The schema is resolved through the MEOS cache, so a schema stated in
 *   SQL and one parsed from an XML document build a value alike.
 * @csqlfn #Pcpoint_make(), #Pcpoint_make_coords()
 */
Pcpoint *
pcpoint_make(uint32 pcid, const double *values, int count)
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
  if (count != (int) schema->ndims)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The number of coordinates must be the number of dimensions of the "
      "schema %u: %d vs %u", pcid, count, schema->ndims);
    return NULL;
  }

  PCPOINT *pcpt = pc_point_from_double_array(schema, (double *) values, 0,
    (uint32_t) count);
  if (! pcpt)
    return NULL;
  /* A coordinate is stored with the scale of its dimension, so a finite one
   * may read back beyond the doubles */
  if (! meos_pc_point_ensure_finite(pcpt))
  {
    pc_point_free(pcpt);
    return NULL;
  }
  Pcpoint *result = (Pcpoint *) meos_pc_point_serialize(pcpt);
  pc_point_free(pcpt);
  /* The bytes past the meaningful prefix are pgpointcloud's struct-tail
   * padding, which the serialization leaves uninitialized. They are zeroed
   * so that two pcpoints holding the same point hold the same bytes, which
   * the comparison and the hash read (see the file header) */
  size_t meaningful = pcpoint_meaningful_size(result);
  memset(((uint8_t *) result) + meaningful, 0, VARSIZE(result) - meaningful);
  pcpoint_zero_canon(result);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_constructor
 * @brief Return a palloc'd copy of a pcpoint
 */
Pcpoint *
pcpoint_copy(const Pcpoint *pt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, NULL);
  size_t sz = VARSIZE(pt);
  Pcpoint *result = palloc(sz);
  memcpy(result, pt, sz);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the size in bytes of a pcpoint
 * @details The size is the number of bytes of the flat memory image of the
 * value, which #pcpoint_copy duplicates
 * @param[in] pt Pcpoint
 * @errval INT_MAX
 */
int
pcpoint_mem_size(const Pcpoint *pt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, INT_MAX);
  return (int) VARSIZE(pt);
}

/*****************************************************************************
 * Accessors
 *****************************************************************************/

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the pcid (schema id) of a pcpoint
 * @errval UINT32_MAX
 * @csqlfn #Pcpoint_pcid()
 */
uint32
pcpoint_get_pcid(const Pcpoint *pt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, UINT32_MAX);
  return pt->pcid;
}

/**
 * @ingroup meos_pointcloud_base_srid
 * @brief Return the SRID of a pcpoint, the one the schema of its pcid states
 * @param[in] pt Point cloud point
 * @errval SRID_INVALID
 * @csqlfn #Pcpoint_srid()
 */
int32
pcpoint_srid(const Pcpoint *pt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, SRID_INVALID);
  return meos_pc_schema_srid(pt->pcid);
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return the 32-bit hash of a pcpoint
 * @note Hashes only the meaningful-prefix bytes — pgpointcloud's
 *   struct-tail padding is skipped because it holds uninitialized heap
 *   bytes that differ between otherwise-identical values.
 * @errval UINT32_MAX
 * @csqlfn #Pcpoint_hash()
 */
uint32
pcpoint_hash(const Pcpoint *pt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, UINT32_MAX);
  const Pcpoint *read = pcpoint_zero_read(pt);
  uint32 result = hash_any((const unsigned char *) read,
    (int) pcpoint_meaningful_size(read));
  if (read != pt)
    pfree((void *) read);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return the 64-bit seeded hash of a pcpoint
 * @csqlfn #Pcpoint_hash_extended()
 * @errval UINT64_MAX
 */
uint64
pcpoint_hash_extended(const Pcpoint *pt, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, UINT64_MAX);
  const Pcpoint *read = pcpoint_zero_read(pt);
  uint64 result = hash_any_extended((const unsigned char *) read,
    (int) pcpoint_meaningful_size(read), seed);
  if (read != pt)
    pfree((void *) read);
  return result;
}

/*****************************************************************************
 * Comparison and sort key
 *
 * pgPointCloud defines no order on a point or a patch, and the one order it
 * states, along the decoded dimensions (PC_Sort), needs the schema of the
 * pcid, which a comparison does not read: a value is read and compared with
 * no catalog, only a question that decodes a coordinate reports a missing
 * schema. A point cloud value is therefore ordered first by its pcid as a
 * number, then by the bytes stored after the pcid as unsigned bytes, a value
 * whose bytes prefix those of another sorting first, so that two values are
 * equal exactly when their meaningful bytes are, which their hash reads.
 *****************************************************************************/

/**
 * @brief Compare two point cloud values given their pcid and the bytes
 * stored after it
 * @details Ordered by the pcid as a number, then by the bytes as unsigned
 * bytes, a prefix sorting first
 * @param[in] pcid1,pcid2 Pcids of the values
 * @param[in] b1,b2 Bytes stored after the pcid
 * @param[in] n1,n2 Number of meaningful bytes after the pcid
 * @return -1 / 0 / 1
 */
int
pointcloud_bytes_cmp(uint32_t pcid1, const uint8_t *b1, size_t n1,
  uint32_t pcid2, const uint8_t *b2, size_t n2)
{
  assert(b1); assert(b2);
  if (pcid1 != pcid2)
    return (pcid1 < pcid2) ? -1 : 1;
  int c = memcmp(b1, b2, Min(n1, n2));
  if (c != 0)
    return (c < 0) ? -1 : 1;
  return (n1 > n2) - (n1 < n2);
}

/**
 * @brief Return the number of bytes of the sort key of a point cloud value
 * given the bytes stored after its pcid
 * @param[in] b Bytes stored after the pcid
 * @param[in] n Number of meaningful bytes after the pcid
 */
size_t
pointcloud_sortkey_size(const uint8_t *b, size_t n)
{
  assert(b);
  size_t result = sizeof(uint32_t) + n + 2;
  for (size_t i = 0; i < n; i++)
    if (b[i] == 0)
      result++;
  return result;
}

/**
 * @brief Write the sort key of a point cloud value given its pcid and the
 * bytes stored after it
 * @details The key holds the pcid as a 4-byte integer, most significant byte
 * first, then the bytes as #datum_sortkey_put writes the bytes of a text: a
 * zero byte as a zero byte followed by 0xFF, ended by two zero bytes, which
 * sort below every byte that continues a longer value, so that comparing two
 * keys byte by byte as unsigned values orders the values as
 * #pointcloud_bytes_cmp does, also when other keys follow. Its length is
 * #pointcloud_sortkey_size
 * @param[in] pcid Pcid of the value
 * @param[in] b Bytes stored after the pcid
 * @param[in] n Number of meaningful bytes after the pcid
 * @param[out] out Buffer of #pointcloud_sortkey_size bytes
 * @return The first byte after the key
 */
uint8_t *
pointcloud_sortkey_put(uint32_t pcid, const uint8_t *b, size_t n,
  uint8_t *out)
{
  assert(b); assert(out);
  for (int i = 3; i >= 0; i--)
  {
    out[i] = pcid & 0xFF;
    pcid >>= 8;
  }
  out += sizeof(uint32_t);
  for (size_t i = 0; i < n; i++)
  {
    *out++ = b[i];
    if (b[i] == 0)
      *out++ = 0xFF;
  }
  *out++ = 0;
  *out++ = 0;
  return out;
}

/**
 * @brief Return the number of bytes of the sort key of a pcpoint
 * @param[in] pt Point
 */
size_t
pcpoint_sortkey_size(const Pcpoint *pt)
{
  assert(pt);
  const Pcpoint *read = pcpoint_zero_read(pt);
  if (read != pt)
  {
    size_t result = pcpoint_sortkey_size(read);
    pfree((void *) read);
    return result;
  }
  return pointcloud_sortkey_size((const uint8_t *) pt + PC_BYTES_OFFSET,
    pcpoint_meaningful_size(pt) - PC_BYTES_OFFSET);
}

/**
 * @brief Write the sort key of a pcpoint, which #pointcloud_sortkey_put
 * states
 * @param[in] pt Point
 * @param[out] out Buffer of #pcpoint_sortkey_size bytes
 * @return The first byte after the key
 */
uint8_t *
pcpoint_sortkey_put(const Pcpoint *pt, uint8_t *out)
{
  assert(pt); assert(out);
  const Pcpoint *read = pcpoint_zero_read(pt);
  if (read != pt)
  {
    uint8_t *result = pcpoint_sortkey_put(read, out);
    pfree((void *) read);
    return result;
  }
  return pointcloud_sortkey_put(pcpoint_get_pcid(pt),
    (const uint8_t *) pt + PC_BYTES_OFFSET,
    pcpoint_meaningful_size(pt) - PC_BYTES_OFFSET, out);
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Compare two pcpoints, first by their pcid as a number, then by the
 * bytes stored after it, a zero of either sign being 0
 * @return -1 / 0 / 1
 * @errval INT_MAX
 * @note Reads only the meaningful bytes, pgPointCloud's struct-tail padding
 * being skipped (see the padding comment above), so that Set dedup and B-tree
 * equality are deterministic
 * @csqlfn #Pcpoint_cmp()
 */
int
pcpoint_cmp(const Pcpoint *pt1, const Pcpoint *pt2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt1, INT_MAX); VALIDATE_NOT_NULL(pt2, INT_MAX);
  const Pcpoint *read1 = pcpoint_zero_read(pt1);
  const Pcpoint *read2 = pcpoint_zero_read(pt2);
  if (read1 != pt1 || read2 != pt2)
  {
    int result = pcpoint_cmp(read1, read2);
    if (read1 != pt1)
      pfree((void *) read1);
    if (read2 != pt2)
      pfree((void *) read2);
    return result;
  }
  return pointcloud_bytes_cmp(pcpoint_get_pcid(pt1),
    (const uint8_t *) pt1 + PC_BYTES_OFFSET,
    pcpoint_meaningful_size(pt1) - PC_BYTES_OFFSET, pcpoint_get_pcid(pt2),
    (const uint8_t *) pt2 + PC_BYTES_OFFSET,
    pcpoint_meaningful_size(pt2) - PC_BYTES_OFFSET);
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if two pcpoints are equal
 * @csqlfn #Pcpoint_eq()
 */
bool
pcpoint_eq(const Pcpoint *pt1, const Pcpoint *pt2)
{
  return pcpoint_cmp(pt1, pt2) == 0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if two pcpoints differ
 * @csqlfn #Pcpoint_ne()
 */
bool
pcpoint_ne(const Pcpoint *pt1, const Pcpoint *pt2)
{
  return pcpoint_cmp(pt1, pt2) != 0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpoint precedes the second one
 * @csqlfn #Pcpoint_lt()
 */
bool
pcpoint_lt(const Pcpoint *pt1, const Pcpoint *pt2)
{
  return pcpoint_cmp(pt1, pt2) <  0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpoint precedes or equals the second one
 * @csqlfn #Pcpoint_le()
 */
bool
pcpoint_le(const Pcpoint *pt1, const Pcpoint *pt2)
{
  return pcpoint_cmp(pt1, pt2) <= 0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpoint follows the second in total order
 * @csqlfn #Pcpoint_gt()
 */
bool
pcpoint_gt(const Pcpoint *pt1, const Pcpoint *pt2)
{
  return pcpoint_cmp(pt1, pt2) >  0;
}

/**
 * @ingroup meos_pointcloud_base_comp
 * @brief Return true if the first pcpoint follows or equals the second one
 * @csqlfn #Pcpoint_ge()
 */
bool
pcpoint_ge(const Pcpoint *pt1, const Pcpoint *pt2)
{
  return pcpoint_cmp(pt1, pt2) >= 0;
}

/*****************************************************************************
 * Schema-aware accessors
 *
 * Wrap a varlena Pcpoint as a transient PCPOINT (libpc.a's
 * uncompressed struct) so we can reuse pgpointcloud's own dimension
 * readers — pc_point_get_x/y/z, pc_point_get_double_by_name. That keeps
 * scale/offset/interpretation handling in one place (pgpointcloud).
 *****************************************************************************/

/**
 * @brief Shim a varlena Pcpoint into a read-only libpc.a PCPOINT
 * @note Shares the underlying dimension-byte pointer; the caller's
 *   Pcpoint is NOT copied.
 */
static inline void
pcpoint_as_pcpt(const Pcpoint *pt, const PCSCHEMA *schema, PCPOINT *out)
{
  out->readonly = 1;
  out->schema = schema;
  /* Cast away const — libpc.a uses a non-const pointer but never writes
   * to the buffer when readonly=1. */
  out->data = (uint8_t *) ((const Pcpoint *) pt)->data;
}

/**
 * @ingroup meos_internal_pointcloud_base_accessor
 * @brief Return the X coordinate of a pcpoint read in a schema
 * @param[in] pt Point
 * @param[in] schema Point cloud schema
 * @param[out] out Result
 * @return @p true on success; @p false if the schema lacks an X dimension
 *   or the byte read fails
 */
bool
pcpoint_schema_get_x(const Pcpoint *pt, PCSCHEMA *schema, double *out)
{
  assert(pt); assert(schema); assert(out);
  if (! schema->xdim)
    return false;
  PCPOINT pcpt;
  pcpoint_as_pcpt(pt, schema, &pcpt);
  return pc_point_get_x(&pcpt, out);
}

/**
 * @ingroup meos_internal_pointcloud_base_accessor
 * @brief Return the Y coordinate of a pcpoint read in a schema
 * @param[in] pt Point
 * @param[in] schema Point cloud schema
 * @param[out] out Result
 */
bool
pcpoint_schema_get_y(const Pcpoint *pt, PCSCHEMA *schema, double *out)
{
  assert(pt); assert(schema); assert(out);
  if (! schema->ydim)
    return false;
  PCPOINT pcpt;
  pcpoint_as_pcpt(pt, schema, &pcpt);
  return pc_point_get_y(&pcpt, out);
}

/**
 * @ingroup meos_internal_pointcloud_base_accessor
 * @brief Return the Z coordinate of a pcpoint read in a schema
 * @param[in] pt Point
 * @param[in] schema Point cloud schema
 * @param[out] out Result
 */
bool
pcpoint_schema_get_z(const Pcpoint *pt, PCSCHEMA *schema, double *out)
{
  assert(pt); assert(schema); assert(out);
  if (! schema->zdim)
    return false;
  PCPOINT pcpt;
  pcpoint_as_pcpt(pt, schema, &pcpt);
  return pc_point_get_z(&pcpt, out);
}

/**
 * @ingroup meos_internal_pointcloud_base_accessor
 * @brief Return any named dimension of a pcpoint read in a schema
 * @param[in] pt Point
 * @param[in] schema Point cloud schema
 * @param[in] name Dimension name
 * @param[out] out Result
 */
bool
pcpoint_schema_get_dim(const Pcpoint *pt, PCSCHEMA *schema,
  const char *name, double *out)
{
  assert(pt); assert(schema); assert(name); assert(out);
  PCPOINT pcpt;
  pcpoint_as_pcpt(pt, schema, &pcpt);
  return pc_point_get_double_by_name(&pcpt, name, out) != 0;
}

/**
 * @brief Return the schema the pcid of a pcpoint names
 * @details A point stores its dimensions as the bytes of a layout its schema
 * states, so reading any of them needs that schema; a pcid naming no
 * registered schema is an error, as pgpointcloud answers it
 * @param[in] pt Point
 * @errval NULL
 */
PCSCHEMA *
pcpoint_schema(const Pcpoint *pt)
{
  assert(pt);
  PCSCHEMA *result = meos_pc_schema_lookup(pt->pcid);
  if (! result)
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", pt->pcid);
  return result;
}

/**
 * @brief Return every dimension of a pcpoint, in the order its schema states
 * them, the array #pcpoint_make takes
 * @details The values are read as #pcpoint_schema_get_dim reads one, through
 * pgpointcloud's own reader, so each carries its scale and offset, and setting
 * them back recovers the stored bytes of the point. Every dimension of the
 * layout of the schema is read, which is what pgpointcloud's text form writes
 * @param[in] pt Point
 * @param[out] count Number of dimensions
 * @errval NULL
 */
double *
pcpoint_dims(const Pcpoint *pt, int *count)
{
  assert(pt); assert(count);
  PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return NULL;
  PCPOINT pcpt;
  pcpoint_as_pcpt(pt, schema, &pcpt);
  double *result = palloc(sizeof(double) * (schema->ndims ? schema->ndims : 1));
  for (uint32_t i = 0; i < schema->ndims; i++)
  {
    if (! pc_point_get_double_by_index(&pcpt, i, &result[i]))
    {
      pfree(result);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Could not read the dimensions of a point of pcid %u", pt->pcid);
      return NULL;
    }
  }
  *count = (int) schema->ndims;
  return result;
}

/**
 * @brief Ensure that every coordinate of a pcpoint is finite
 * @details A NaN or an infinite coordinate has no position, so the point
 * holding it cannot be bounded, compared exactly or indexed, as
 * #ensure_finite_geo refuses it in a geometry. Each coordinate is tested as
 * stored and as read with its scale (#meos_pc_point_ensure_finite)
 * @param[in] pt Point
 */
bool
ensure_finite_pcpoint(const Pcpoint *pt)
{
  assert(pt);
  const PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return false;
  PCPOINT pcpt;
  pcpoint_as_pcpt(pt, schema, &pcpt);
  return meos_pc_point_ensure_finite(&pcpt);
}

/**
 * @ingroup meos_internal_pointcloud_box_conversion
 * @brief Convert a pcpoint read in a schema to a degenerate single-point
 * TPCBox
 * @param[in] pt Point
 * @param[in] schema Point cloud schema
 * @return Newly-palloc'd TPCBox, or @p NULL if the schema lacks the
 *   required X/Y dimensions.
 */
TPCBox *
pcpoint_schema_to_tpcbox(const Pcpoint *pt, PCSCHEMA *schema)
{
  assert(pt); assert(schema);
  if (! schema->xdim || ! schema->ydim)
    return NULL;
  PCPOINT pcpt;
  pcpoint_as_pcpt(pt, schema, &pcpt);
  double x, y, z = 0.0;
  bool has_z = (schema->zdim != NULL);
  if (! pc_point_get_x(&pcpt, &x) || ! pc_point_get_y(&pcpt, &y) ||
      (has_z && ! pc_point_get_z(&pcpt, &z)))
    return NULL;
  return tpcbox_srid_make(/* hasx */ true, /* hasz */ has_z,
    /* hast */ false, /* geodetic */ false,
    (int32_t) schema->srid, pt->pcid, x, x, y, y, z, z, NULL);
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the X coordinate of a pcpoint
 * @param[in] pt Point
 * @param[out] output Result
 * @return @p true on success; @p false if the schema lacks an X dimension
 *   or the byte read fails
 * @csqlfn #Pcpoint_get_x()
 */
bool
pcpoint_get_x(const Pcpoint *pt, double *output)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, false); VALIDATE_NOT_NULL(output, false);
  PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return false;
  return pcpoint_schema_get_x(pt, schema, output);
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the Y coordinate of a pcpoint
 * @param[in] pt Point
 * @param[out] output Result
 * @return @p true on success; @p false if the schema lacks a Y dimension
 *   or the byte read fails
 * @csqlfn #Pcpoint_get_y()
 */
bool
pcpoint_get_y(const Pcpoint *pt, double *output)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, false); VALIDATE_NOT_NULL(output, false);
  PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return false;
  return pcpoint_schema_get_y(pt, schema, output);
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return the Z coordinate of a pcpoint
 * @param[in] pt Point
 * @param[out] output Result
 * @return @p true on success; @p false if the schema lacks a Z dimension
 *   or the byte read fails
 * @csqlfn #Pcpoint_get_z()
 */
bool
pcpoint_get_z(const Pcpoint *pt, double *output)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, false); VALIDATE_NOT_NULL(output, false);
  PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return false;
  return pcpoint_schema_get_z(pt, schema, output);
}

/**
 * @ingroup meos_pointcloud_base_accessor
 * @brief Return any named dimension of a pcpoint
 * @param[in] pt Point
 * @param[in] name Dimension name
 * @param[out] output Result
 * @return @p true on success; @p false if the byte read fails
 * @note A name the schema does not state is an error, as pgPointCloud's
 * `PC_Get` raises it
 * @csqlfn #Pcpoint_get_dim()
 */
bool
pcpoint_get_dim(const Pcpoint *pt, const char *name, double *output)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, false); VALIDATE_NOT_NULL(name, false);
  VALIDATE_NOT_NULL(output, false);
  PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return false;
  if (! pc_schema_get_dimension_by_name(schema, name))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "dimension \"%s\" does not exist in schema", name);
    return false;
  }
  return pcpoint_schema_get_dim(pt, schema, name, output);
}

/**
 * @ingroup meos_pointcloud_box_constructor
 * @brief Convert a pcpoint to a degenerate single-point TPCBox
 * @details The SRID of the box is the one the schema of the pcid of the
 * point states
 * @param[in] pt Point
 * @return Newly-palloc'd TPCBox, or @p NULL if the schema lacks the
 *   required X/Y dimensions
 * @csqlfn #Pcpoint_to_tpcbox()
 */
TPCBox *
pcpoint_to_tpcbox(const Pcpoint *pt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, NULL);
  if (! ensure_finite_pcpoint(pt))
    return NULL;
  PCSCHEMA *schema = pcpoint_schema(pt);
  if (! schema)
    return NULL;
  return pcpoint_schema_to_tpcbox(pt, schema);
}

/*****************************************************************************/

/*****************************************************************************
 * Transformation into the schema of another pcid
 *****************************************************************************/

/**
 * @brief Return true if a coordinate fits a dimension of a schema
 * @details A dimension stores a coordinate as `(value - offset) / scale` in
 * its interpretation, which pgpointcloud's @c pc_double_to_ptr clamps into the
 * range of that interpretation, so a coordinate beyond it would be stored as
 * another one; the transformation refuses it instead
 * @param[in] dim Dimension
 * @param[in] value Coordinate
 */
static bool
pc_dimension_holds(const PCDIMENSION *dim, double value)
{
  double raw = (value - dim->offset) / dim->scale;
  switch (dim->interpretation)
  {
    case PC_INT8:   return raw >= INT8_MIN && raw <= INT8_MAX;
    case PC_UINT8:  return raw >= 0 && raw <= UINT8_MAX;
    case PC_INT16:  return raw >= INT16_MIN && raw <= INT16_MAX;
    case PC_UINT16: return raw >= 0 && raw <= UINT16_MAX;
    case PC_INT32:  return raw >= INT32_MIN && raw <= INT32_MAX;
    case PC_UINT32: return raw >= 0 && raw <= UINT32_MAX;
    case PC_INT64:  return raw >= (double) INT64_MIN &&
                      raw <= (double) INT64_MAX;
    case PC_UINT64: return raw >= 0 && raw <= (double) UINT64_MAX;
    case PC_FLOAT:  return fabs(raw) <= FLT_MAX;
    case PC_DOUBLE: return isfinite(raw);
    default:        return false;
  }
}

/**
 * @brief Return in the last arguments the schema of the target pcid of a
 * point cloud transformation and the transformation between the SRIDs of the
 * two schemas, @p NULL when they state the same SRID
 * @details A point cloud value takes its SRID from the schema its pcid names,
 * so it is transformed into another schema, which states the target SRID and
 * how the transformed coordinates are stored. Both schemas must be registered
 * and state an SRID, and the target one must have an X and a Y dimension
 * @param[in] pcid_from pcid of the value
 * @param[in] pcid_to Target pcid
 * @param[out] schema_to Schema of the target pcid
 * @param[out] pj Transformation, @p NULL when the SRIDs are equal
 */
bool
pc_transform_lookup(uint32_t pcid_from, uint32_t pcid_to,
  const PCSCHEMA **schema_to, LWPROJ **pj)
{
  *pj = NULL;
  const PCSCHEMA *from = meos_pc_schema(pcid_from);
  const PCSCHEMA *to = meos_pc_schema(pcid_to);
  if (! from || ! to)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "No schema registered for pcid %u", from ? pcid_to : pcid_from);
    return false;
  }
  if (! ensure_srid_known((int32_t) from->srid) ||
      ! ensure_srid_known((int32_t) to->srid))
    return false;
  if (! to->xdim || ! to->ydim)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The schema of pcid %u has no X and Y dimensions", pcid_to);
    return false;
  }
  *schema_to = to;
  if (from->srid == to->srid)
    return true;
  return lwproj_lookup((int32_t) from->srid, (int32_t) to->srid, pj) != 0;
}

/**
 * @brief Return a pcpoint transformed into the schema of another pcid
 * @details Each dimension of the target schema takes the coordinate of the
 * dimension of the same name of the point, or 0 where the point has none, as
 * pgpointcloud's @c PC_Transform fills it. The X, Y and Z coordinates are
 * then transformed between the SRIDs of the two schemas, and a coordinate
 * that does not fit its target dimension is refused
 * @param[in] pt Point
 * @param[in] pcid_to Target pcid
 * @param[in] to Schema of the target pcid
 * @param[in] pj Transformation, @p NULL when the SRIDs are equal
 * @errval NULL
 */
Pcpoint *
pcpoint_transf_pj(const Pcpoint *pt, uint32_t pcid_to, const PCSCHEMA *to,
  const LWPROJ *pj)
{
  assert(pt); assert(to);
  PCSCHEMA *from = pcpoint_schema(pt);
  if (! from)
    return NULL;
  double *values = palloc(sizeof(double) * to->ndims);
  for (uint32_t i = 0; i < to->ndims; i++)
  {
    values[i] = 0.0;
    const char *name = to->dims[i]->name;
    if (pc_schema_get_dimension_by_name(from, name))
      (void) pcpoint_schema_get_dim(pt, from, name, &values[i]);
  }
  if (pj)
  {
    POINT4D p = {0.0, 0.0, 0.0, 0.0};
    bool hasz = from->zdim && to->zdim;
    if (! pcpoint_schema_get_x(pt, from, &p.x) ||
        ! pcpoint_schema_get_y(pt, from, &p.y) ||
        (hasz && ! pcpoint_schema_get_z(pt, from, &p.z)))
    {
      pfree(values);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "The schema of pcid %u has no X and Y dimensions",
        pcpoint_get_pcid(pt));
      return NULL;
    }
    if (! point4d_transf_pj(&p, hasz, pj))
    {
      pfree(values);
      return NULL;
    }
    values[to->xdim->position] = p.x;
    values[to->ydim->position] = p.y;
    if (hasz)
      values[to->zdim->position] = p.z;
  }
  for (uint32_t i = 0; i < to->ndims; i++)
  {
    if (! pc_dimension_holds(to->dims[i], values[i]))
    {
      meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
        "The coordinate %g of dimension %s does not fit the schema of pcid %u",
        values[i], to->dims[i]->name, pcid_to);
      pfree(values);
      return NULL;
    }
  }
  Pcpoint *result = pcpoint_make(pcid_to, values, (int) to->ndims);
  pfree(values);
  return result;
}

/**
 * @ingroup meos_pointcloud_base_srid
 * @brief Return a pcpoint transformed into the schema of another pcid, which
 * states the target SRID
 * @param[in] pt Point
 * @param[in] pcid Target pcid
 * @csqlfn #Pcpoint_transform()
 */
Pcpoint *
pcpoint_transform(const Pcpoint *pt, uint32 pcid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pt, NULL);
  const PCSCHEMA *to;
  LWPROJ *pj;
  if (! pc_transform_lookup(pcpoint_get_pcid(pt), pcid, &to, &pj))
    return NULL;
  return pcpoint_transf_pj(pt, pcid, to, pj);
}

/*****************************************************************************
 * Linear interpolation
 *
 * A pcpoint is a point whose coordinates are the dimensions of its schema, so
 * a temporal pcpoint with linear interpolation moves every dimension linearly
 * between two instants, as a temporal geometry point moves each coordinate.
 * The dimensions are read through the schema of the pcid when a value is
 * evaluated, never when it is parsed
 *****************************************************************************/

/**
 * @brief Return true if three pcpoints of one pcid are collinear in time,
 * every dimension of their schema being collinear (#float_collinear)
 * @param[in] pt1,pt2,pt3 Points
 * @param[in] t1,t2,t3 Timestamps of the points, in increasing order
 */
bool
pcpoint_collinear(const Pcpoint *pt1, const Pcpoint *pt2, const Pcpoint *pt3,
  TimestampTz t1, TimestampTz t2, TimestampTz t3)
{
  assert(pt1); assert(pt2); assert(pt3);
  if (pt1->pcid != pt2->pcid || pt1->pcid != pt3->pcid)
    return false;
  int n1, n2, n3;
  double *v1 = pcpoint_dims(pt1, &n1);
  double *v2 = v1 ? pcpoint_dims(pt2, &n2) : NULL;
  double *v3 = v2 ? pcpoint_dims(pt3, &n3) : NULL;
  bool result = (v3 != NULL);
  for (int i = 0; result && i < n1; i++)
    result = float_collinear(v1[i], v2[i], v3[i], t1, t2, t3);
  if (v1) pfree(v1);
  if (v2) pfree(v2);
  if (v3) pfree(v3);
  return result;
}

/**
 * @brief Return a pcpoint interpolated from a pcpoint segment with respect to
 * a fraction of its total length
 * @details Every dimension of the schema moves linearly from its value at the
 * start to its value at the end, and the result is stored in the schema of
 * the segment, so each dimension keeps the precision its scale states
 * @param[in] start,end Points defining the segment, of one pcid
 * @param[in] ratio Float between 0 and 1 representing the fraction of the
 * total length of the segment where the interpolated point is located
 * @errval NULL
 */
Pcpoint *
pcpointsegm_interpolate(const Pcpoint *start, const Pcpoint *end,
  long double ratio)
{
  assert(start); assert(end); assert(ratio >= 0.0 && ratio <= 1.0);
  assert(start->pcid == end->pcid);
  int n1, n2;
  double *v1 = pcpoint_dims(start, &n1);
  if (! v1)
    return NULL;
  double *v2 = pcpoint_dims(end, &n2);
  if (! v2)
  {
    pfree(v1);
    return NULL;
  }
  assert(n1 == n2);
  for (int i = 0; i < n1; i++)
    v1[i] = floatsegm_interpolate(v1[i], v2[i], ratio);
  Pcpoint *result = pcpoint_make(start->pcid, v1, n1);
  pfree(v1); pfree(v2);
  return result;
}

/**
 * @brief Free the dimensions of the ends of two segments
 */
static void
tpcpointsegm_dims_free(double *v[4])
{
  for (int i = 0; i < 4; i++)
    if (v[i])
      pfree(v[i]);
  return;
}

/**
 * @brief Set the output array to the dimensions of the ends of two temporal
 * pcpoint segments and return their number, or 0 where the ends are of several
 * pcids or are not decoded
 * @param[in] values Start and end of the first segment, and of the second
 * @param[out] v Dimensions of the ends, freed by #tpcpointsegm_dims_free
 */
static int
tpcpointsegm_dims(const Datum values[4], double *v[4])
{
  int n = 0;
  for (int i = 0; i < 4; i++)
    v[i] = NULL;
  for (int i = 1; i < 4; i++)
    if (DatumGetPcpointP(values[i])->pcid != DatumGetPcpointP(values[0])->pcid)
      return 0;
  for (int i = 0; i < 4; i++)
  {
    v[i] = pcpoint_dims(DatumGetPcpointP(values[i]), &n);
    if (! v[i])
      return 0;
  }
  return n;
}

/**
 * @brief Return true if two temporal pcpoint segments meet strictly inside
 * their period, dated in the output argument by the microsecond nearest to the
 * meeting
 * @details The point cloud twin of #tgeompointsegm_crossing over every
 * dimension of the schema: the meeting is decided exactly on the doubles of
 * the dimensions of the ends (#pointsegm_meet_coord), and a dimension of the
 * difference of the two points that changes sign dates it
 * (#tnumbersegm_crossing). Points of two pcids never meet
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the meeting
 * @pre The segments are synchronized
 */
bool
tpcpointsegm_crossing(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  assert(lower < upper); assert(t);
  const Datum values[4] = { start1, end1, start2, end2 };
  double *v[4];
  int n = tpcpointsegm_dims(values, v);
  int k = (n > 0) ? pointsegm_meet_coord(v[0], v[1], v[2], v[3], n) : -1;
  bool result = (k >= 0) && tnumbersegm_crossing(v[0][k], v[1][k], v[2][k],
    v[3][k], lower, upper, t);
  tpcpointsegm_dims_free(v);
  return result;
}

/**
 * @brief Return 1 if two temporal pcpoint segments over periods of their own
 * meet strictly inside a period both hold, 0 if they do not, and -1 where their
 * dimensions do not tell, the ends being of several pcids or not decoded
 * (#pointsegms_meet)
 * @param[in] values Start and end of the first segment, and of the second
 * @param[in] t Timestamps of these ends
 * @param[in] lower,upper Period, one instant where they are equal
 * @param[out] slower,supper,at Set as #pointsegms_meet does
 */
int
tpcpointsegms_meet(const Datum values[4], const TimestampTz t[4],
  TimestampTz lower, TimestampTz upper, int *slower, int *supper,
  TimestampTz *at)
{
  double *dims[4];
  int result = -1, n = tpcpointsegm_dims(values, dims);
  if (n > 0)
  {
    const double *const v[4] = { dims[0], dims[1], dims[2], dims[3] };
    result = pointsegms_meet(v, t, n, lower, upper, slower, supper, at) ?
      1 : 0;
  }
  tpcpointsegm_dims_free(dims);
  return result;
}
