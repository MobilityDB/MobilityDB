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
 * @brief Ever/always spatial relationships for temporal geos
 * @details These relationships compute the ever/always spatial relationship
 * between the arguments and return a Boolean. These functions may be used for
 * filtering purposes before applying the corresponding spatiotemporal
 * relationship.
 *
 * The following relationships are supported for geometries: `contains`,
 * `covers`, `disjoint`, `intersects`, `touches`, and `dwithin`.
 *
 * The following relationships are supported for geographies: `disjoint`,
 * `intersects`, `dwithin`.
 *
 * Only `disjoint`, `dwithin`, and `intersects` are supported for 3D geometries.
 */

#include "geo/tgeo_spatialrels.h"

/* C */
#include <assert.h>
#include <math.h>
/* MEOS */
#include <liblwgeom.h>
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/lifting.h"
#include "temporal/temporal_compops.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_restrict.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tgeo_tempspatialrels.h"

/*****************************************************************************
 * Spatial relationship functions
 * disjoint and intersects are inverse to each other
 *****************************************************************************/

/**
 * @brief Return a Datum true if the first geometry covers the second one
 */
Datum
datum_geom_contains(Datum geom1, Datum geom2)
{
  return BoolGetDatum(geom_spatialrel(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), CONTAINS));
}

/**
 * @brief Return a Datum true if the first geometry covers the second one
 */
Datum
datum_geom_covers(Datum geom1, Datum geom2)
{
  return BoolGetDatum(geom_spatialrel(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), COVERS));
}

/**
 * @brief Return a Datum true if two geometries are disjoint in 2D
 */
Datum
datum_geom_disjoint2d(Datum geom1, Datum geom2)
{
  return BoolGetDatum(! geom_spatialrel(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), INTERSECTS));
}

/**
 * @brief Return a Datum true if two geometries are disjoint in 3D
 */
Datum
datum_geom_disjoint3d(Datum geom1, Datum geom2)
{
  return BoolGetDatum(! geom_intersects3d_intl(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2)));
}

/**
 * @brief Return a Datum true if two geographies are disjoint
 * @details The geographic intersects predicate uses a `0.0` distance ε to match
 * PostGIS's `geography_intersects` semantics and MEOS's own static
 * `geog_intersects` wrapper. lwgeom's internal convergence epsilon
 * (`PGIS_FP_TOLERANCE`, 1e-12) remains the implementation detail of
 * `geog_dwithin`.
 */
Datum
datum_geog_disjoint(Datum geog1, Datum geog2)
{
  return BoolGetDatum(! geog_dwithin(DatumGetGserializedP(geog1),
    DatumGetGserializedP(geog2), 0.0, true));
}

/**
 * @brief Return a Datum true if two geometries intersect in 2D
 */
Datum
datum_geom_intersects2d(Datum geom1, Datum geom2)
{
  return BoolGetDatum(geom_spatialrel(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), INTERSECTS));
}

/**
 * @brief Return a Datum true if two geometries intersect in 3D
 */
Datum
datum_geom_intersects3d(Datum geom1, Datum geom2)
{
  return BoolGetDatum(geom_intersects3d_intl(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2)));
}

/**
 * @brief Return a Datum true if two geographies intersect
 * @details Uses a `0.0` distance ε to match PostGIS's `geography_intersects`
 * semantics and MEOS's own static `geog_intersects` wrapper. lwgeom's internal
 * convergence epsilon (`PGIS_FP_TOLERANCE`, 1e-12) remains the implementation
 * detail of `geog_dwithin`.
 */
Datum
datum_geog_intersects(Datum geog1, Datum geog2)
{
  return BoolGetDatum(geog_dwithin(DatumGetGserializedP(geog1),
    DatumGetGserializedP(geog2), 0.0, true));
}

/**
 * @brief Return a Datum true if two 2D geometries are within a distance
 */
Datum
datum_geom_dwithin2d(Datum geom1, Datum geom2, Datum dist)
{
  return BoolGetDatum(geom_dwithin2d_intl(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), DatumGetFloat8(dist)));
}

/**
 * @brief Return a Datum true if two 2D points are within a distance
 * @details A point has neither interior nor boundary, so whether two of them
 * are within a distance is a question about their four coordinates and that
 * distance, which #point_within_distance_sign answers EXACTLY: it compares the
 * squared distance against the square of the distance and never constructs the
 * distance between the points, a square root being a rounded value that may
 * not decide an answer. The generic entry #datum_geom_dwithin2d reaches the
 * same four coordinates through #geom_dwithin2d, which borrows a kept `LWGEOM`
 * for each operand, walks liblwgeom's recursive distance and then compares a
 * rounded square root.
 * @note The relationship holds AT the distance, so the sign 0 -- the points
 * exactly that far apart -- answers true with -1
 */
Datum
datum_pt_dwithin2d(Datum point1, Datum point2, Datum dist)
{
  const POINT2D *p1 = DATUM_POINT2D_P(point1);
  const POINT2D *p2 = DATUM_POINT2D_P(point2);
  return BoolGetDatum(point_within_distance_sign(p1->x, p1->y, p2->x, p2->y,
    DatumGetFloat8(dist)) <= 0);
}

/**
 * @brief Return a Datum true if two 3D geometries are within a distance
 */
Datum
datum_geom_dwithin3d(Datum geom1, Datum geom2, Datum dist)
{
  return BoolGetDatum(geom_dwithin3d_intl(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), DatumGetFloat8(dist)));
}

/**
 * @brief Return a Datum true if two geographies are within a distance on the
 * spheroid or on the sphere
 * @details The geography twin of #datum_geom_dwithin2d, which takes the model
 * of the earth as the parameter of the lift that follows the distance
 */
Datum
datum_geog_dwithin(Datum geog1, Datum geog2, Datum dist, Datum spheroid)
{
  return BoolGetDatum(geog_dwithin(DatumGetGserializedP(geog1),
    DatumGetGserializedP(geog2), DatumGetFloat8(dist), DatumGetBool(spheroid)));
}

/**
 * @brief Return a Datum true if two 2D geometries are within a distance
 */
Datum
datum_geom_relate_pattern(Datum geom1, Datum geom2, Datum p)
{
  return BoolGetDatum(geom_relate_pattern(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), (const char *) DatumGetPointer(p)));
}

/**
 * @brief Return a Datum true if the first geometry covers the second one
 */
Datum
datum_geom_touches(Datum geom1, Datum geom2)
{
  return BoolGetDatum(geom_spatialrel(DatumGetGserializedP(geom1),
    DatumGetGserializedP(geom2), TOUCHES));
}

/*****************************************************************************/

/**
 * @brief Select the appropriate disjoint function depending on the flags
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
datum_func2
geo_disjoint_fn(int16 flags1, int16 flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return &datum_geog_disjoint;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && MEOS_FLAGS_GET_Z(flags2) ?
      &datum_geom_disjoint3d : &datum_geom_disjoint2d;
}

/**
 * @brief Select the appropriate disjoint function depending on the flags
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
datum_func2
geo_disjoint_fn_geo(int16 flags1, uint8_t flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return &datum_geog_disjoint;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && FLAGS_GET_Z(flags2) ?
      &datum_geom_disjoint3d : &datum_geom_disjoint2d;
}

/**
 * @brief Select the appropriate intersects function depending on the flags
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
datum_func2
geo_intersects_fn(int16 flags1, int16 flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return &datum_geog_intersects;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && MEOS_FLAGS_GET_Z(flags2) ?
      &datum_geom_intersects3d : &datum_geom_intersects2d;
}

/**
 * @brief Select the appropriate intersects function depending on the flags
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
datum_func2
geo_intersects_fn_geo(int16 flags1, uint8_t flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return &datum_geog_intersects;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && FLAGS_GET_Z(flags2) ?
      &datum_geom_intersects3d : &datum_geom_intersects2d;
}

/**
 * @brief Select the appropriate dwithin function depending on the flags
 * @details The dwithin of two geographies takes the model of the earth as a
 * parameter after the distance, which the dwithin of two geometries does not,
 * so the function is applied through #geo_dwithin_lfinfo
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
varfunc
geo_dwithin_fn(int16 flags1, int16 flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return (varfunc) &datum_geog_dwithin;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && MEOS_FLAGS_GET_Z(flags2) ?
      (varfunc) &datum_geom_dwithin3d : (varfunc) &datum_geom_dwithin2d;
}

/**
 * @brief Select the appropriate dwithin function for two temporal points
 * @details Mirrors #pt_distance_fn, which makes the same choice for the
 * distance itself: a planar 2D point pair is answered by the exact sign of
 * #point_within_distance_sign on the two coordinates, while a geodetic pair
 * keeps the spheroid function and a 3D pair the generic entry, neither having
 * a point twin here
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
varfunc
pt_dwithin_fn(int16 flags1, int16 flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return (varfunc) &datum_geog_dwithin;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && MEOS_FLAGS_GET_Z(flags2) ?
      (varfunc) &datum_geom_dwithin3d : (varfunc) &datum_pt_dwithin2d;
}

/**
 * @brief Select the appropriate dwithin function depending on the flags of a
 * spatiotemporal value and of a geometry, as #geo_dwithin_fn does
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
varfunc
geo_dwithin_fn_geo(int16 flags1, uint8_t flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return (varfunc) &datum_geog_dwithin;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && FLAGS_GET_Z(flags2) ?
      (varfunc) &datum_geom_dwithin3d : (varfunc) &datum_geom_dwithin2d;
}

/**
 * @brief Set in a lifted structure the dwithin function selected by
 * #geo_dwithin_fn and its parameters: the distance, and the model of the
 * earth for two geographies
 * @param[in] flags1,flags2 Flags of the spatiotemporal values
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @param[out] lfinfo Lifted structure
 */
void
geo_dwithin_lfinfo(int16 flags1, int16 flags2, double dist, bool spheroid,
  LiftedFunctionInfo *lfinfo)
{
  lfinfo->func = geo_dwithin_fn(flags1, flags2);
  lfinfo->numparam = MEOS_FLAGS_GET_GEODETIC(flags1) ? 2 : 1;
  lfinfo->param[0] = Float8GetDatum(dist);
  lfinfo->param[1] = BoolGetDatum(spheroid);
}

/**
 * @brief Set in a lifted structure the dwithin function selected by
 * #geo_dwithin_fn_geo and its parameters, as #geo_dwithin_lfinfo does
 */
void
geo_dwithin_lfinfo_geo(int16 flags1, uint8_t flags2, double dist,
  bool spheroid, LiftedFunctionInfo *lfinfo)
{
  lfinfo->func = geo_dwithin_fn_geo(flags1, flags2);
  lfinfo->numparam = MEOS_FLAGS_GET_GEODETIC(flags1) ? 2 : 1;
  lfinfo->param[0] = Float8GetDatum(dist);
  lfinfo->param[1] = BoolGetDatum(spheroid);
}

/**
 * @brief Select the appropriate dwithin function for a temporal point and a
 * point
 * @details The twin of #pt_dwithin_fn for a base point carried by a geometry
 * rather than by a second temporal point. The choice is the same one: a planar
 * 2D pair is answered from the four coordinates, while a geodetic pair keeps
 * the spheroid function and a 3D pair the generic entry, neither having a
 * point twin here
 * @note We need two parameters to cope with mixed 2D/3D arguments
 */
varfunc
pt_dwithin_fn_geo(int16 flags1, uint8_t flags2)
{
  if (MEOS_FLAGS_GET_GEODETIC(flags1))
    return (varfunc) &datum_geog_dwithin;
  else
    /* 3D only if both arguments are 3D */
    return MEOS_FLAGS_GET_Z(flags1) && FLAGS_GET_Z(flags2) ?
      (varfunc) &datum_geom_dwithin3d : (varfunc) &datum_pt_dwithin2d;
}

/*****************************************************************************
 * Generic ever/always spatial relationship functions
 *****************************************************************************/

/**
 * @brief Relationship a walk over a trajectory or traversed area asks for
 * @details The walk names the relationship rather than carrying a function of
 * it. A name is what the walk can read: it holds one geometry fixed across
 * every element it visits, so naming the relationship lets it read that
 * geometry once where a function pointer leaves every element to read it again
 */
typedef enum
{
  SREL_INTERSECTS,     /**< The two share a point */
  SREL_COVERS,         /**< The first leaves no point of the second outside */
  SREL_DWITHIN,        /**< The two lie within a distance of one another */
} SpatialRelOp;

/**
 * @brief Return whether two geometries stand in a relationship
 * @param[in] d1,d2 Geometries, in the order the relationship reads them
 * @param[in] op Relationship asked for
 * @param[in] dist Distance, read by @p SREL_DWITHIN alone
 * @param[in] spheroid True when measuring on the spheroid, read by
 * @p SREL_DWITHIN over geographies alone
 * @param[in] flags1,flags2 Flags of the temporal value and of the geometry
 * @details The dimension a relationship is read in follows from the operands
 * rather than from the caller, and three dimensions require BOTH of them to
 * carry a third
 */
static Datum
spatialrel_datum_geo_geo(Datum d1, Datum d2, SpatialRelOp op, double dist,
  bool spheroid, int16 flags1, uint8_t flags2)
{
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(flags1);
  bool has_z = MEOS_FLAGS_GET_Z(flags1) && FLAGS_GET_Z(flags2);
  switch (op)
  {
    case SREL_INTERSECTS:
      return geodetic ? datum_geog_intersects(d1, d2) :
        (has_z ? datum_geom_intersects3d(d1, d2) :
          datum_geom_intersects2d(d1, d2));
    case SREL_COVERS:
      return datum_geom_covers(d1, d2);
    default: /* SREL_DWITHIN */
      return geodetic ?
        datum_geog_dwithin(d1, d2, Float8GetDatum(dist),
          BoolGetDatum(spheroid)) :
        (has_z ? datum_geom_dwithin3d(d1, d2, Float8GetDatum(dist)) :
          datum_geom_dwithin2d(d1, d2, Float8GetDatum(dist)));
  }
}

/**
 * @brief Return false if the boxes of a temporal geo and of a geometry show
 * that the two cannot stand in a relationship, true if they may
 * @details Two geometries that meet have boxes that overlap, and a geometry
 * that contains or covers another has a box that contains the box of the
 * other. The box of a temporal geo holds its trajectory or traversed area, so
 * the test answers for the geometry the relationship reads without building
 * it. The ever form of a containment of the traversed area, which asks it of
 * one element of a collection, only needs the boxes to overlap, as does any
 * containment where a box may not be exact: the box of a circular arc is
 * padded past its extent (#lw_arc_calculate_gbox_cartesian_2d), so only the
 * box of a temporal point and that of a geometry that cannot carry an arc
 * (#gserialized_may_have_arc) are compared for containment. The boxes
 * are compared on the dimensions the relationship reads: the intersection and
 * the distance read Z where both operands carry it, and the containments and
 * the meeting of the interiors are read in the plane, so a separation in Z
 * rejects nothing there (#spatialrel_datum_geo_geo). A geodetic value and an
 * empty geometry are left to the relationship itself
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance, read by @p SREL_DWITHIN alone
 * @param[in] op Relationship asked for
 * @param[in] invert True if the geometry is the first operand
 * @param[in] ever True for the ever semantics
 */
static bool
spatialrel_tgeo_geo_box(const Temporal *temp, const GSERIALIZED *gs,
  double dist, SpatialRelOp op, bool invert, bool ever)
{
  STBox box1, box2;
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags) || ! geo_set_stbox(gs, &box2))
    return true;
  tspatial_set_stbox(temp, &box1);
  if (op != SREL_INTERSECTS && op != SREL_DWITHIN)
  {
    MEOS_FLAGS_SET_Z(box1.flags, false);
    MEOS_FLAGS_SET_Z(box2.flags, false);
  }
  if (op == SREL_DWITHIN)
  {
    STBox box;
    stbox_expand_space_set(&box1, dist, &box);
    return overlaps_stbox_stbox(&box, &box2);
  }
  if (op == SREL_COVERS)
  {
    bool exact = tpoint_type(temp->temptype) &&
      ! gserialized_may_have_arc(gs);
    if (exact && ! (invert && ever))
      return invert ? contains_stbox_stbox(&box2, &box1) :
        contains_stbox_stbox(&box1, &box2);
  }
  return overlaps_stbox_stbox(&box1, &box2);
}

/**
 * @brief Generic spatial relationship for the trajectory or traversed area
 * of a temporal geo and a geometry
 * @details The function reads the relationship between the trajectory or the
 * traversed area of the temporal geometry and the geometry.
 * When the traversed area is a geometry collection the function iterates over
 * each composing geometry; the ever flag selects whether the iteration
 * short-circuits on the first true element (EVER) or on the first false
 * element (ALWAYS).
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance, read by @p SREL_DWITHIN alone
 * @param[in] spheroid True when measuring on the spheroid, read by
 * @p SREL_DWITHIN over geographies alone
 * @param[in] op Relationship asked for
 * @param[in] invert True if the arguments should be inverted
 * @param[in] ever True for the ever semantics (any element satisfies),
 *  false for the always semantics (every element satisfies)
 * @errval -1
 */
static int
spatialrel_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist,
  bool spheroid, SpatialRelOp op, bool invert, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs) )
    return -1;

  /* The boxes are tested before the trajectory or the traversed area is
   * built, so that a pair they reject does not pay for it */
  if (! spatialrel_tgeo_geo_box(temp, gs, dist, op, invert, ever))
    return 0;

  int16 flags1 = temp->flags;
  uint8_t flags2 = gs->gflags;
  Datum geo = PointerGetDatum(gs);
  GSERIALIZED *trav = tpoint_type(temp->temptype) ?
    tpoint_trajectory(temp, UNARY_UNION_NO) :
    tgeo_traversed_area(temp, UNARY_UNION_NO);
  Datum dtrav, result;

  /* Read the relationship whole where the traversed area is not a collection */
  if (gserialized_get_type(trav) != COLLECTIONTYPE)
  {
    dtrav = PointerGetDatum(trav);
    result = invert ?
      spatialrel_datum_geo_geo(geo, dtrav, op, dist, spheroid, flags1, flags2) :
      spatialrel_datum_geo_geo(dtrav, geo, op, dist, spheroid, flags1, flags2);
    pfree(DatumGetPointer(dtrav));
    return result ? 1 : 0;
  }

  /* Iterate over the composing geometries; the empty collection case is
   * caught by the vacuous default (false for EVER, true for ALWAYS). */
  LWCOLLECTION *coll = lwgeom_as_lwcollection(lwgeom_from_gserialized(trav));
  result = ever ? (Datum) 0 : (Datum) 1;
  for (uint32_t i = 0; i < coll->ngeoms; i++)
  {
    const LWGEOM *elem = lwcollection_getsubgeom((LWCOLLECTION *) coll, i);
    dtrav = PointerGetDatum(geo_serialize(elem));
    result = invert ?
      spatialrel_datum_geo_geo(geo, dtrav, op, dist, spheroid, flags1, flags2) :
      spatialrel_datum_geo_geo(dtrav, geo, op, dist, spheroid, flags1, flags2);
    /* We cannot lwgeom_free((LWGEOM *) coll); */
    pfree(DatumGetPointer(dtrav));
    if ((ever && result) || (! ever && ! result))
      break;
  }
  lwcollection_free(coll);
  pfree(trav);
  return result ? 1 : 0;
}

/*****************************************************************************/

/*****************************************************************************/

/**
 * @brief Return the relationship of one composing value against the geometry
 */
static int
ea_spatialrel_inst(const TInstant *inst, const GSERIALIZED *gs,
  datum_func2 func, bool invert)
{
  Datum v = tinstant_value_p(inst);
  return invert ? func(PointerGetDatum(gs), v) : func(v, PointerGetDatum(gs));
}

/**
 * @brief Walk a sequence, stopping at the first instant that decides the
 * ever/always question; return true when it decided
 */
static bool
ea_spatialrel_seq(const TSequence *seq, const GSERIALIZED *gs,
  datum_func2 func, bool ever, bool invert, int *result)
{
  for (int i = 0; i < seq->count; i++)
  {
    *result = ea_spatialrel_inst(TSEQUENCE_INST_N(seq, i), gs, func, invert);
    if ((*result && ever) || (! *result && ! ever))
      return true;
  }
  return false;
}

/**
 * @brief Return true if two temporal geos ever/always satisfy a spatial
 * relationship
 * @details The function applies function `func` to every composing geometry
 * of the temporal geometry
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] func Spatial relationship
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True if the arguments should be inverted
 * @note Mixed 2D/3D allowed
 * @note The function assumes that all validity tests have been previously done
 * @pre The geometry is not empty, as #ea_contains_tgeo_geo_common,
 * #ea_covers_tgeo_geo_common, #ea_intersects_tgeo_geo_intl and
 * #ea_touches_tgeo_geo_intl ensure
 */
int
ea_spatialrel_tspatial_geo(const Temporal *temp, const GSERIALIZED *gs,
  datum_func2 func, bool ever, bool invert)
{
  /* Ensure the validity of the arguments */
  assert(temp); assert(gs); assert(func);
  assert(! gserialized_is_empty(gs));
  /* Walk the instants and stop at the first decisive one, so the work is
   * bounded by the answer rather than by the size of the temporal value */
  int result = 0;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return ea_spatialrel_inst((TInstant *) temp, gs, func, invert);
    case TSEQUENCE:
      ea_spatialrel_seq((TSequence *) temp, gs, func, ever, invert, &result);
      return result;
    default: /* TSEQUENCESET */
    {
      const TSequenceSet *ss = (TSequenceSet *) temp;
      for (int i = 0; i < ss->count; i++)
        if (ea_spatialrel_seq(TSEQUENCESET_SEQ_N(ss, i), gs, func, ever,
            invert, &result))
          return result;
      return result;
    }
  }
}

/*****************************************************************************/

/**
 * @brief Return true if two temporal geometries ever/always satisfy a spatial
 * relationship
 * @details The function uses the lifting infrastructure to account for
 * synchronization and interpolation and applies function `func` to every
 * instant of of the temporal geometries
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] func Spatial relationship
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_spatialrel_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2,
  datum_func2 func, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tspatial_tspatial(temp1, temp2) ||
      ! ensure_same_dimensionality(temp1->flags, temp2->flags))
    return -1;

  /* Fill the lifted structure */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) func;
  lfinfo.argtype[0] = lfinfo.argtype[1] = temp1->temptype;
  lfinfo.restype = T_TBOOL;
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = MEOS_FLAGS_LINEAR_INTERP(temp1->flags) ||
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
  lfinfo.ever = ever;
  return eafunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return 1 if a temporal point with linear interpolation and a
 * temporal geometry with step interpolation ever/always satisfy a spatial
 * relationship, 0 if not, and -1 if they share no instant
 * @details The relationship is read from its temporal Boolean, computed on
 * each stretch where the temporal geometry keeps its value
 * (#tspatialrel_tgeo_tpoint_stretch), so the instants of the moving point
 * between those of the two values are read too
 * @param[in] temp1,temp2 Temporal geos (#tgeo_tgeo_moving_point)
 * @param[in] rel Relationship of @p temp1 and @p temp2, in this order
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
static int
ea_tgeo_tpoint_stretch(const Temporal *temp1, const Temporal *temp2,
  tgeoRel rel, bool ever)
{
  Temporal *res = tspatialrel_tgeo_tpoint_stretch(temp1, temp2, rel);
  if (! res)
    return -1;
  int result = ever ? ever_eq_tbool_bool(res, true) :
    always_eq_tbool_bool(res, true);
  pfree(res);
  return result;
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if two temporal geometries ever/always satisfy a spatial
 * relationship, 0 if not, and -1 on error
 * @details
 * - Two temporal geometries *ever* satisfy the relationship if they satisfy
 *   it at an instant of the time they share.
 * - Two temporal geometries *always* satisfy the relationship if they satisfy
 *   it at every instant of the time they share.
 * @param[in] temp1,temp2 Temporal geometries
 * @param[in] func Spatial relationship function to apply
 * @param[in] rel Relationship that @p func computes, applied on the stretches
 * of a temporal point that moves against a temporal geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_spatialrel_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2,
  datum_func2 func, tgeoRel rel, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_tgeo(temp1, temp2) ||
      ! ensure_not_geodetic(temp1->flags) ||
      ! ensure_has_not_Z(temp1->temptype, temp1->flags) ||
      ! ensure_has_not_Z(temp2->temptype, temp2->flags))
    return -1;

  /* Common-time gate: two temporal geometries sharing no instant are compared nowhere,
   * so the relationship has no answer, as #ea_dwithin_tgeo_tgeo also states */
  if (! temporal_time_overlaps(temp1, temp2))
    return -1;

  if (tgeo_tgeo_moving_point(temp1, temp2))
    return ea_tgeo_tpoint_stretch(temp1, temp2, rel, ever);
  /* A temporal point covers and contains another exactly where they are
   * equal */
  if ((rel == TGEOREL_COVERS || rel == TGEOREL_CONTAINS) &&
      tpoint_type(temp1->temptype) && tpoint_type(temp2->temptype))
    return eacomp_temporal_temporal(temp1, temp2, &datum2_eq, ever);
  return ea_spatialrel_tspatial_tspatial(temp1, temp2, func, ever);
}

/*****************************************************************************
 * Ever/always contains
 *****************************************************************************/

/**
 * @brief Return true if the relate pattern holds for a geometry and each part
 * of a trajectory (always), or for one of them (ever)
 * @details The trajectory of a temporal point with instants and sequences is
 * a collection of points and lines, which is read part by part, as
 * #spatialrel_tgeo_geo reads the composing values of a traversed area
 * @param[in] gs Geometry
 * @param[in] traj Trajectory of a temporal point
 * @param[in] patt Relate pattern of the geometry and the trajectory
 * @param[in] ever True for one part, false for every part
 */
static bool
geo_traj_relate(const GSERIALIZED *gs, const GSERIALIZED *traj,
  const char *patt, bool ever)
{
  if (gserialized_get_type(traj) != COLLECTIONTYPE)
    return geom_relate_pattern(gs, traj, patt);
  LWCOLLECTION *coll = lwgeom_as_lwcollection(lwgeom_from_gserialized(traj));
  bool result = ! ever;
  for (uint32_t i = 0; i < coll->ngeoms; i++)
  {
    GSERIALIZED *part = geo_serialize(lwcollection_getsubgeom(coll, i));
    bool res = geom_relate_pattern(gs, part, patt);
    pfree(part);
    if (ever == res)
    {
      result = res;
      break;
    }
  }
  lwcollection_free(coll);
  return result;
}

/**
 * @brief Return true if the boundary of a geometry meets a trajectory
 * @details The relationship reads the boundary of the geometry as the one of
 * the union of its members, so that an edge of a member within another one is
 * not on it, as the one of the static touches is
 * @param[in] gs Geometry
 * @param[in] traj Trajectory of a temporal point
 * @param[in] ends True for the ends of the trajectory as well, false for the
 * points strictly between them
 */
static bool
geo_boundary_meets_traj(const GSERIALIZED *gs, const GSERIALIZED *traj,
  bool ends)
{
  return geo_traj_relate(gs, traj, "***T*****", EVER) ||
    (ends && geo_traj_relate(gs, traj, "****T****", EVER));
}

/**
 * @brief Return true if a trajectory meets lines at a point that is not in the
 * interior of areas
 * @details What the two have in common (#geom_intersection2d) is read part by
 * part against the areas
 * @param[in] area,line Areas and lines
 * @param[in] traj Trajectory of a temporal point
 * @param[in] ends True for the ends of the trajectory as well, false for the
 * points strictly between them, where the trajectory is one segment
 */
static bool
geo_line_off_area_meets_traj(const GSERIALIZED *area, const GSERIALIZED *line,
  const GSERIALIZED *traj, bool ends)
{
  GSERIALIZED *met = geom_intersection2d(traj, line);
  if (! met)
    return false;
  LWGEOM *common = lwgeom_from_gserialized(met);
  LWCOLLECTION *coll = lwgeom_is_collection(common) ?
    lwgeom_as_lwcollection(common) : NULL;
  int count = coll ? (int) coll->ngeoms : 1;
  bool result = false;
  for (int i = 0; i < count && ! result; i++)
  {
    const LWGEOM *part = coll ? coll->geoms[i] : common;
    if (lwgeom_is_empty(part))
      continue;
    GSERIALIZED *gs = geo_serialize(part);
    if (part->type != POINTTYPE)
      result = ! geom_relate_pattern(area, gs, ends ? "T**FF*FF*" :
        "T**F**F**");
    else
      /* A meeting rounded to an end that is off the lines is not there */
      result = ! geom_relate_pattern(area, gs, "T********") &&
        (ends || ! geom_relate_pattern(traj, gs, "***T*****") ||
         ! geom_intersects2d(line, gs));
    pfree(gs);
  }
  lwgeom_free(common); pfree(met);
  return result;
}

/**
 * @brief Return true if a trajectory meets the boundary of a geometry or,
 * where lines are given, these lines off the interior of the geometry
 */
static bool
geo_touch_meets_traj(const GSERIALIZED *gs, const GSERIALIZED *line,
  const GSERIALIZED *traj, bool ends)
{
  return line ? geo_line_off_area_meets_traj(gs, line, traj, ends) :
    geo_boundary_meets_traj(gs, traj, ends);
}

/**
 * @brief Return true if a linear sequence holds an instant at which the point
 * is on the boundary of a geometry, given that its trajectory meets it
 * @details An excluded bound is no instant of the sequence, although its
 * position is an end of the trajectory. The segment ending there is read
 * without its ends, and the instants between the excluded bounds with theirs
 * @param[in] seq Temporal point
 * @param[in] gs Geometry
 * @param[in] line Lines read instead of the boundary, may be NULL
 * (#geo_touch_meets_traj)
 */
static bool
tpointseq_held_touches_geo(const TSequence *seq, const GSERIALIZED *gs,
  const GSERIALIZED *line)
{
  bool lower = seq->period.lower_inc, upper = seq->period.upper_inc;
  int from[3], to[3];
  bool ends[3];
  int nparts = 0;
  if (! lower)
  {
    from[nparts] = 0; to[nparts] = 1; ends[nparts++] = false;
  }
  if (! upper && (lower || seq->count > 2))
  {
    from[nparts] = seq->count - 2; to[nparts] = seq->count - 1;
    ends[nparts++] = false;
  }
  int first = lower ? 0 : 1, last = seq->count - (upper ? 1 : 2);
  if (first <= last)
  {
    from[nparts] = first; to[nparts] = last; ends[nparts++] = true;
  }
  bool result = false;
  for (int i = 0; i < nparts && ! result; i++)
  {
    TSequence *part = tsequence_subseq(seq, from[i], to[i], true, true);
    GSERIALIZED *traj = tpointseq_linear_trajectory(part, UNARY_UNION_NO);
    result = geo_touch_meets_traj(gs, line, traj, ends[i]);
    pfree(traj); pfree(part);
  }
  return result;
}

/**
 * @brief Return 1 if a temporal point is ever/always on the boundary of a
 * geometry, 0 if not, and -1 where that boundary is not the one
 * #geom_boundary returns (#geom_boundary_own), nor a few points as the one of
 * a collection of lines is (#geom_union_boundary_edges)
 * @details A geometry whose boundary is empty, such as a point, holds no point
 * on it. A polygon enclosing no area is its own boundary
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @param[in] lines True to answer -1 for areas as well
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
static int
tpoint_ea_on_own_boundary(const Temporal *temp, const GSERIALIZED *gs,
  bool lines, bool ever)
{
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  int dim = lwgeom_dimension(geom);
  GSERIALIZED *bound = NULL;
  bool read = ! (lines && dim > 1 && (geom->type == COLLECTIONTYPE ||
    geom_every_part_bounds_area(geom)));
  if (read && geom_boundary_own(geom))
    bound = geom_boundary(gs);
  else if (read && dim == 1)
  {
    MeosArray *ends = geom_union_boundary_edges(geom, NULL);
    LWMPOINT *points = lwmpoint_construct_empty(geom->srid, 0, 0);
    for (int i = 0; ends && i < (int) ends->count; i++)
    {
      const Edge *e = (const Edge *) meos_array_get_intl(ends, i);
      lwmpoint_add_lwpoint(points, lwpoint_make2d(geom->srid, e->x1, e->y1));
    }
    bound = geo_serialize((LWGEOM *) points);
    lwmpoint_free(points);
    if (ends)
      edge_array_destroy(ends);
  }
  else
    read = false;
  lwgeom_free(geom);
  if (! read)
    return -1;
  int result = (bound && ! gserialized_is_empty(bound)) ?
    ea_intersects_tgeo_geo_intl(temp, bound, ever) : 0;
  if (bound)
    pfree(bound);
  return result;
}

/**
 * @brief Return true if a temporal point always touches a geometry at the
 * instants #ttouches_tgeo_geo states
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 */
static bool
tpoint_always_ttouches_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  Temporal *touch = ttouches_tgeo_geo(temp, gs);
  if (! touch)
    return false;
  int result = always_eq_tbool_bool(touch, true);
  pfree(touch);
  return result == 1;
}

/**
 * @brief Return true if a temporal point holds an instant at which it is on
 * the boundary of a geometry
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @param[in] line Lines read instead of the boundary, may be NULL
 * (#geo_touch_meets_traj)
 */
static bool
tpoint_held_touches_geo(const Temporal *temp, const GSERIALIZED *gs,
  const GSERIALIZED *line)
{
  GSERIALIZED *traj = tpoint_trajectory(temp, UNARY_UNION_NO);
  bool result = geo_touch_meets_traj(gs, line, traj, true);
  pfree(traj);
  if (! result || temp->subtype == TINSTANT ||
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return result;
  /* The bounds a sequence excludes are not among its instants */
  int count = (temp->subtype == TSEQUENCE) ? 1 :
    ((const TSequenceSet *) temp)->count;
  const TSequence **seqs = palloc(sizeof(TSequence *) * count);
  for (int i = 0; i < count; i++)
  {
    seqs[i] = (temp->subtype == TSEQUENCE) ? (const TSequence *) temp :
      TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, i);
  }
  if (temporal_open_bound(temp))
  {
    result = false;
    for (int i = 0; i < count && ! result; i++)
      result = tpointseq_held_touches_geo(seqs[i], gs, line);
  }
  pfree(seqs);
  return result;
}

/**
 * @brief Return true if a temporal point is ever on the boundary of a geometry
 * @details The matrix of two geometries leaves out the members of a
 * multipolygon that enclose no area, which are on its boundary where no area
 * holds them, so the two are read apart (#geom_area_line_strata)
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 */
static bool
tpoint_ever_touches_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  int own = tpoint_ea_on_own_boundary(temp, gs, false, EVER);
  if (own >= 0)
    return own == 1;
  GSERIALIZED *area, *line;
  if (gserialized_get_type(gs) != COLLECTIONTYPE &&
      geom_area_line_strata(gs, &area, &line))
  {
    bool touches = tpoint_ever_touches_geo(temp, area) ||
      (ea_intersects_tgeo_geo_intl(temp, line, EVER) == 1 &&
       (geom_relate_pattern(area, line, "F********") ||
        tpoint_held_touches_geo(temp, area, line)));
    pfree(area); pfree(line);
    return touches;
  }
  return tpoint_held_touches_geo(temp, gs, NULL);
}

/**
 * @brief Return true if a temporal point is always on the boundary of a
 * geometry
 * @details The boundary of areas or of lines is closed, so it holds the
 * position of an excluded bound where it holds those of the instants before or
 * after it. That of the two together is not, where a line crosses the boundary
 * of an area: the point is read at its instants and, between them, is always on
 * the geometry and never in the interior of either
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 */
static bool
tpoint_always_touches_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* The boundary of a line is a few points, whatever its length */
  int own = tpoint_ea_on_own_boundary(temp, gs, true, ALWAYS);
  if (own >= 0)
    return own == 1;
  GSERIALIZED *traj = tpoint_trajectory(temp, UNARY_UNION_NO);
  bool result = geo_traj_relate(gs, traj, "FF****FF*", ALWAYS);
  GSERIALIZED *area, *line;
  if (! result && geom_area_line_strata(gs, &area, &line))
  {
    /* A member that encloses no area has no interior */
    bool lines = line && gserialized_get_type(gs) == COLLECTIONTYPE;
    result = geo_traj_relate(area, traj, "F********", ALWAYS) &&
      (! lines || geo_traj_relate(line, traj, "F********", ALWAYS)) &&
      ea_intersects_tgeo_geo_intl(temp, gs, ALWAYS) == 1 &&
      tpoint_always_ttouches_geo(temp, gs);
    pfree(area);
    if (line)
      pfree(line);
  }
  pfree(traj);
  return result;
}

/**
 * @brief Return 1 if a temporal point ever/always contains, or covers, a
 * geometry, 0 if not, and -1 on error
 * @details The ever and always twin of #tpoint_contains_geo: a point contains
 * and covers a geometry exactly where the geometry is one point
 * (#geo_is_one_point) and the point is at it, which is where the point
 * intersects it, and any other geometry nowhere
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
static int
ea_tpoint_contains_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  int one = geo_is_one_point(gs);
  if (one < 0)
    return -1;
  return one ? ea_intersects_tgeo_geo_intl(temp, gs, ever) : 0;
}

/**
 * @brief Return 1 if a polygonal geography ever/always covers, contains or
 * touches a temporal geography point, 0 if not, and -1 on error
 * @details The periods of the relationship over continuous time, decided
 * exactly on the degrees (#tgeogpoint_geog_periods): it holds ever where they
 * hold an instant, whether or not a whole microsecond does, and always where
 * they hold every instant of the point
 * @param[in] temp Temporal geography point
 * @param[in] gs Geography, not empty
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] rel Relationship: #COVERS, #CONTAINS or #TOUCHES
 * @pre The arguments are valid
 */
static int
ea_relate_geog_tgeogpoint(const Temporal *temp, const GSERIALIZED *gs,
  bool ever, spatialRel rel)
{
  int last_errno = meos_errno_reset();
  SpanSet *periods;
  if (! tgeogpoint_geog_periods(temp, gs, rel, &periods))
    return lifting_result_int(-1, last_errno);
  int result;
  if (! periods)
    result = 0;
  else if (ever)
    result = 1;
  else
  {
    SpanSet *time = temporal_time(temp);
    result = contains_spanset_spanset(periods, time) ? 1 : 0;
    pfree(time);
  }
  if (periods)
    pfree(periods);
  return lifting_result_int(result, last_errno);
}

/**
 * @brief Return 1 if a polygonal geography and a temporal geography point
 * ever/always satisfy a spatial relationship, 0 if not, and -1 on error,
 * the arguments validated as those of a temporal geometry and a geometry
 * @details A temporal geography that is not a point is refused by
 * #tgeogpoint_geog_periods
 * @param[in] temp Temporal geography
 * @param[in] gs Geography
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the temporal point is the first argument
 * @param[in] rel Spatial relationship, COVERS, CONTAINS or TOUCHES
 * @param[in] relname Name of the relationship, for the error message
 */
static int
ea_relate_geog_tgeogpoint_valid(const Temporal *temp, const GSERIALIZED *gs,
  bool ever, bool invert, spatialRel rel, const char *relname)
{
  /* Ensure the validity of the arguments: a temporal geography point covers
   * or contains a geography only where the geography is its position */
  if (! ensure_valid_tgeo_geo(temp, gs) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags) ||
      (rel != TOUCHES && ! ensure_geog_rel_tgeo(invert, relname)))
    return -1;
  /* An empty geography relates to nothing */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_relate_geog_tgeogpoint(temp, gs, ever, rel);
}

/* Whether a linear temporal point sequence is in the interior of a geometry at
 * an instant it holds, or, where @p segms is set, strictly between two of its
 * instants: an interior of a segment of the trajectory is held whatever the
 * bounds of the sequence, and an end of one where the instant is */
static bool
tpointseq_ever_inside_geo(const TSequence *seq, const GSERIALIZED *gs,
  bool segms)
{
  for (int i = 0; i < seq->count; i++)
  {
    Datum value = tinstant_value_p(TSEQUENCE_INST_N(seq, i));
    bool held = (i > 0 || seq->period.lower_inc) &&
      (i < seq->count - 1 || seq->period.upper_inc);
    if (held && geom_contains(gs, DatumGetGserializedP(value)))
      return true;
    if (! segms || i == 0)
      continue;
    LWGEOM *line = (LWGEOM *) lwline_make(
      tinstant_value_p(TSEQUENCE_INST_N(seq, i - 1)), value);
    GSERIALIZED *segm = geo_serialize(line);
    lwgeom_free(line);
    bool result = geom_relate_pattern(gs, segm, "T********");
    pfree(segm);
    if (result)
      return true;
  }
  return false;
}

/* Whether a temporal point is in the interior of a geometry at an instant it
 * holds, where @p meets states whether the interior of its trajectory meets
 * that interior. An end of the trajectory in the interior of a line may be
 * its one point there, which the two interiors do not tell, and the point of
 * the trajectory they share may be a bound a sequence excludes */
static bool
tpoint_ever_inside_geo(const Temporal *temp, const GSERIALIZED *gs,
  const GSERIALIZED *traj, bool meets)
{
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags) ||
      (meets ? ! temporal_open_bound(temp) :
        ! geo_traj_relate(gs, traj, "*T*******", EVER)))
    return meets;
  if (temp->subtype == TSEQUENCE)
    return tpointseq_ever_inside_geo((const TSequence *) temp, gs, meets);
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  for (int i = 0; i < ss->count; i++)
    if (tpointseq_ever_inside_geo(TSEQUENCESET_SEQ_N(ss, i), gs, meets))
      return true;
  return false;
}

/**
 * @brief Return 1 if a temporal geo and a geometry ever/always satisfy the
 * contains relationship, 0 if not, and -1 on error
 * @details The relationship holds at an instant where it holds for the value
 * of the temporal geo at that instant and the geometry.
 * - The positions of a temporal point are its trajectory. A geometry contains
 *   the point at an instant if the trajectory meets the interior of the
 *   geometry, that is, they satisfy the relate pattern `"T********"`, or an
 *   end of it the point holds lies there (#tpoint_ever_inside_geo), and at
 *   every instant if the trajectory lies in the interior of the geometry, the
 *   relate pattern `"T**FF*FF*"`. A point contains a geometry where the
 *   geometry is that point, that is, where they intersect if the geometry is
 *   one point, and nowhere otherwise.
 * - A temporal geometry keeps its value from one of its instants to the next,
 *   so the relationship is read at its instants.
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the geometry is the first argument
 * @note Please refer to the documentation of the `ST_Contains` and `ST_Covers`
 * functions
 * https://postgis.net/docs/ST_Contains.html
 * https://postgis.net/docs/ST_Covers.html
 * for detailed explanations about the difference between both functions.
 */
int
ea_contains_tgeo_geo_common(const Temporal *temp, const GSERIALIZED *gs, bool ever,
  bool invert)
{
  /* A geography contains a temporal geography point exactly on the degrees */
  if (! ensure_not_null((void *) temp))
    return -1;
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      tpoint_type(temp->temptype))
    return ea_relate_geog_tgeogpoint_valid(temp, gs, ever, invert, CONTAINS,
      "contains");
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs) ||
      ! ensure_not_geodetic_geo(gs) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return -1;
  /* An empty geometry contains nothing and nothing contains it */
  if (gserialized_is_empty(gs))
    return 0;

  if (tpoint_type(temp->temptype))
  {
    if (! invert)
      return ea_tpoint_contains_geo(temp, gs, ever);
    GSERIALIZED *traj = tpoint_trajectory(temp, UNARY_UNION_NO);
    bool result = geo_traj_relate(gs, traj,
      ever ? "T********" : "T**FF*FF*", ever);
    if (ever)
      result = tpoint_ever_inside_geo(temp, gs, traj, result);
    /* The geometry contains a point leaving its boundary at a bound the
     * sequence excludes: it covers the trajectory, and no instant of the
     * sequence is on the boundary */
    if (! ever && ! result && temp->subtype != TINSTANT &&
        MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
        geo_traj_relate(gs, traj, "******FF*", ALWAYS))
      result = ! tpoint_ever_touches_geo(temp, gs);
    pfree(traj);
    return result ? 1 : 0;
  }
  return ea_spatialrel_tspatial_geo(temp, gs, &datum_geom_contains, ever,
    invert);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always contains a geo, 0 if not,
 * and -1 on error
 */
inline int
ea_contains_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, bool ever)
{
  return ea_contains_tgeo_geo_common(temp, gs, ever, INVERT);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always contains a geo, 0 if not,
 * and -1 on error
 */
inline int
ea_contains_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  return ea_contains_tgeo_geo_common(temp, gs, ever, INVERT_NO);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry ever contains a temporal geo, 0 if not, and
 * -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal geo
 * @csqlfn #Econtains_geo_tgeo()
 */
int
econtains_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_contains_tgeo_geo_common(temp, gs, EVER, INVERT);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry always contains a temporal geo,
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal geo
 * @csqlfn #Acontains_geo_tgeo()
 */
int
acontains_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_contains_tgeo_geo_common(temp, gs, ALWAYS, INVERT);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever contains a geo, 0 if not, and
 * -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Econtains_tgeo_geo()
 */
int
econtains_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_contains_tgeo_geo_common(temp, gs, EVER, INVERT_NO);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry always contains a temporal geo,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Acontains_tgeo_geo()
 */
int
acontains_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_contains_tgeo_geo_common(temp, gs, ALWAYS, INVERT_NO);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever contains another temporal
 * geometry, 0 if not, and -1 on error
 * @details
 * - A temporal geometry *ever* contains another one if there is an instant in
 *   which the two temporal geometries satisfy the relationship.
 * - A temporal geometry *always* contains another one if the two temporal
 *   geometries satisfy the relationship at every instant they share.
 * @param[in] temp1,temp2 Temporal geometries
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @note Please refer to the documentation of the `ST_Contains` and `ST_Covers`
 * functions
 * https://postgis.net/docs/ST_Contains.html
 * https://postgis.net/docs/ST_Convers.html
 * for detailed explanations about the difference between both functions.
 */
int
ea_contains_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool ever)
{
  return ea_spatialrel_tgeo_tgeo(temp1, temp2, &datum_geom_contains,
    TGEOREL_CONTAINS, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever contains another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Econtains_tgeo_tgeo()
 */
int
econtains_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_contains_tgeo_tgeo(temp1, temp2, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry always contains another one, 0 if
 * not, and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Acontains_tgeo_tgeo()
 */
int
acontains_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_contains_tgeo_tgeo(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always covers
 *****************************************************************************/

/**
 * @brief Ensure that a temporal geography value covering or containing a
 * geography is not asked for: it does so only where the geography is its
 * position, a meeting of a moving position that MEOS decides only where its
 * inputs prove it
 * @details A geography covering or containing the value is answered through
 * the restriction of the value to it (#tgeo_at_geom), which states the reason
 * for every other case it refuses
 * @param[in] invert True when the geography is the first argument
 * @param[in] relname Name of the relationship, `covers` or `contains`
 */
bool
ensure_geog_rel_tgeo(bool invert, const char *relname)
{
  if (invert)
    return true;
  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "Whether a temporal geography value %s a geography is not provided: it "
    "%s one only where the geography is its position, a meeting of a moving "
    "position that MEOS decides only where its inputs prove it", relname,
    relname);
  return false;
}

/**
 * @brief Return 1 if a temporal geo and a geometry ever/always satisfy the
 * covers relationship, 0 if not, and -1 on error
 * @details The relationship holds at an instant where it holds for the value
 * of the temporal geo at that instant and the geometry.
 * - The positions of a temporal point are its trajectory. A geometry covers
 *   the point at an instant if they intersect, and at every instant if the
 *   geometry covers the trajectory. A point covers a geometry where the
 *   geometry is that point, that is, where they intersect if the geometry is
 *   one point, and nowhere otherwise.
 * - A temporal geometry keeps its value from one of its instants to the next,
 *   so the relationship is read at its instants.
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] invert True when the geometry is the first argument
 * @note Please refer to the documentation of the `ST_Contains` and `ST_Covers`
 * functions
 * https://postgis.net/docs/ST_Contains.html
 * https://postgis.net/docs/ST_Covers.html
 * for detailed explanations about the difference between both functions.
 */
int
ea_covers_tgeo_geo_common(const Temporal *temp, const GSERIALIZED *gs, bool ever,
  bool invert)
{
  /* A geography covers a temporal geography point exactly on the degrees,
   * and a temporal geography of another type is refused */
  if (! ensure_not_null((void *) temp))
    return -1;
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
    return ea_relate_geog_tgeogpoint_valid(temp, gs, ever, invert, COVERS,
      "covers");
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return -1;
  /* An empty geometry covers nothing and nothing covers it */
  if (gserialized_is_empty(gs))
    return 0;

  if (tpoint_type(temp->temptype))
  {
    if (! invert)
      return ea_tpoint_contains_geo(temp, gs, ever);
    /* A geometry covers a point exactly when it intersects it, both placing
     * the point in the closure of the geometry, so the ever and always
     * semantics are those of the ever and always intersects */
    if (ever)
      return ea_intersects_tgeo_geo_intl(temp, gs, EVER);
    return ea_intersects_tgeo_geo_intl(temp, gs, ALWAYS);
  }
  return ea_spatialrel_tspatial_geo(temp, gs, &datum_geom_covers, ever,
    invert);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always covers a geo, 0 if not,
 * and -1 on error
 */
inline int
ea_covers_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, bool ever)
{
  return ea_covers_tgeo_geo_common(temp, gs, ever, INVERT);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always covers a geo, 0 if not,
 * and -1 on error
 */
inline int
ea_covers_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  return ea_covers_tgeo_geo_common(temp, gs, ever, INVERT_NO);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry ever covers a temporal geo, 0 if not, and
 * -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal geo
 * @csqlfn #Ecovers_geo_tgeo()
 */
int
ecovers_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_covers_tgeo_geo_common(temp, gs, EVER, INVERT);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry always covers a temporal geo,
 * 0 if not, and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal geo
 * @csqlfn #Acovers_geo_tgeo()
 */
int
acovers_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return ea_covers_tgeo_geo_common(temp, gs, ALWAYS, INVERT);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever covers a geo, 0 if not, and
 * -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Ecovers_tgeo_geo()
 */
int
ecovers_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_covers_tgeo_geo_common(temp, gs, EVER, INVERT_NO);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry always covers a temporal geo,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Acovers_tgeo_geo()
 */
int
acovers_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_covers_tgeo_geo_common(temp, gs, ALWAYS, INVERT_NO);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever covers another one, 0 if not,
 * and -1 on error
 * @details
 * - A temporal geometry *ever* covers another one if there is an instant in
 *   which the two temporal geometries satisfy the relationship.
 * - A temporal geometry *always* covers another one if the two temporal
 *   geometries satisfy the relationship at every instant they share.
 * @param[in] temp1,temp2 Temporal geometries
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @note Please refer to the documentation of the `ST_Covers` and `ST_Covers`
 * functions
 * https://postgis.net/docs/ST_Covers.html
 * https://postgis.net/docs/ST_Convers.html
 * for detailed explanations about the difference between both functions.
 */
int
ea_covers_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool ever)
{
  return ea_spatialrel_tgeo_tgeo(temp1, temp2, &datum_geom_covers,
    TGEOREL_COVERS, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever covers another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Ecovers_tgeo_tgeo()
 */
int
ecovers_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_covers_tgeo_tgeo(temp1, temp2, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry always covers another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Acovers_tgeo_tgeo()
 */
int
acovers_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_covers_tgeo_tgeo(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always disjoint (work for both geometry and geography)
 *****************************************************************************/

/**
 * @brief Return true if one composing value is disjoint from the geometry
 */
static bool
ea_disjoint_inst(const TInstant *inst, const GSERIALIZED *gs,
  datum_func2 func)
{
  return DatumGetBool(func(tinstant_value_p(inst), PointerGetDatum(gs)));
}

/**
 * @brief Walk a sequence, stopping at the first instant disjoint from the
 * geometry; return true when one was found
 */
static bool
ea_disjoint_seq(const TSequence *seq, const GSERIALIZED *gs,
  datum_func2 func)
{
  for (int i = 0; i < seq->count; i++)
    if (ea_disjoint_inst(TSEQUENCE_INST_N(seq, i), gs, func))
      return true;
  return false;
}

/* Whether a temporal geometry point with linear interpolation is ever, or
 * always, within a distance of a geometry, both in 3D, read over continuous time
 * (#tpoint_linear_ea_dwithin_geom3d), and -1 for any other pair and for a
 * geometry it does not read, one with an arc or a solid inside a collection */
static int
tpoint_ea_dwithin_space(const Temporal *temp, const GSERIALIZED *gs,
  double dist, bool ever)
{
  if (temp->temptype != T_TGEOMPOINT || temp->subtype == TINSTANT ||
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags) ||
      ! MEOS_FLAGS_GET_Z(temp->flags) || ! FLAGS_GET_Z(gs->gflags))
    return -1;
  return tpoint_linear_ea_dwithin_geom3d(temp, gs, dist, ever);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry and a geometry are ever disjoint,
 * 0 if not, and -1 on error
 * @details
 * - A temporal point is *ever* disjoint with a geometry if the trajectory
 *   of the temporal point is NOT covered by the geometry
 * - A temporal geometry is *ever* disjoint with a geometry if one of its
 *   component geometries is disjoint with the geometry
 * - A temporal geometry and a geometry are *always* disjoint if the traversed
 *   area of the temporal geometry DO NOT ever intersects the geometry,
 *   that is, aDisjoint(a, b) is equivalent to NOT eIntersects(a, b)
 * @param[in] temp Temporal geometry
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_disjoint_tgeo_geo ensures
 * @pre The geometry is not empty, as #ea_disjoint_tgeo_geo ensures
 */
int
ea_disjoint_tgeo_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  assert(ensure_valid_tgeo_geo(temp, gs));
  assert(! gserialized_is_empty(gs));

  /* tdisjoint is the negation of tintersects = tdwithin with zero
   * distance, with the ever/always quantifier swapped (cf. static
   * geog_disjoint = ! geog_dwithin(., ., 0.0); #1088 temporal-result
   * pattern). For geodetic coordinates route through the
   * geodetic-capable dwithin kernel; the planar trajectory machinery
   * below is not applicable. */
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
    return INVERT_RESULT(ea_dwithin_tgeo_geo_intl(temp, gs, 0.0, true, ! ever));

  int result;

  /* ALWAYS */
  if (! ever)
  {
    return INVERT_RESULT(ea_intersects_tgeo_geo_intl(temp, gs, EVER));
  }

  /* EVER */

  /* A temporal geo whose bounding box does not overlap that of the geometry
   * never meets it, so it is ever disjoint with it. Answering that from the
   * boxes keeps the pairs the boxes separate off the paths below, which is
   * what a join over a geometry column pays on most of its pairs, and is the
   * prefilter #ea_dwithin_tgeo_geo carries before its own native path.
   * Restricted to planar 2D operands on both sides, as the box comparison
   * runs on every dimension the two boxes share. */
  if (! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! MEOS_FLAGS_GET_Z(temp->flags) && ! FLAGS_GET_Z(gs->gflags))
  {
    STBox box_temp, box_geom;
    tspatial_set_stbox(temp, &box_temp);
    if (geo_set_stbox(gs, &box_geom) &&
        ! overlaps_stbox_stbox(&box_geom, &box_temp))
      return 1;
  }

  /* Temporal point case in 3D: the covers of the case below is in 2D, so a
   * point with linear interpolation is ever disjoint where it is not always
   * within a distance of 0, and the intersection at each instant is read
   * for another one */
  if (tpoint_type(temp->temptype) && MEOS_FLAGS_GET_Z(temp->flags) &&
      FLAGS_GET_Z(gs->gflags))
  {
    result = tpoint_ea_dwithin_space(temp, gs, 0.0, ALWAYS);
    if (result >= 0)
      return INVERT_RESULT(result);
    Temporal *inter = tinterrel_tgeo_geo(temp, gs, TINTERSECTS);
    if (! inter)
      return -1;
    result = ever_eq_temporal_base(inter, BoolGetDatum(false));
    pfree(inter);
    return result;
  }

  /* A temporal point with linear interpolation is ever disjoint where it is
   * not always within a distance of 0, which the walk over its segments
   * decides exactly against each face of the geometry */
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
      gserialized_get_type(gs) != POINTTYPE && geo_meos_coverage(gs) == 1)
  {
    result = tpoint_linear_ea_dwithin_geom(temp, gs, 0.0, ALWAYS);
    if (result >= 0)
      return INVERT_RESULT(result);
  }

  /* Temporal point case: "ever disjoint" reduces to "not always covered". */
  if (tpoint_type(temp->temptype))
  {
    result = spatialrel_tgeo_geo(temp, gs, 0.0, true, SREL_COVERS, INVERT,
      ALWAYS);
    return INVERT_RESULT(result);
  }

  /* Temporal geometry case */
  result = 0;
  datum_func2 func = geo_disjoint_fn_geo(temp->flags, gs->gflags);
  /* Walk the instants and stop at the first disjoint one, so the work is bounded
   * by the answer rather than by the size of the temporal value */
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      result = ea_disjoint_inst((TInstant *) temp, gs, func) ? 1 : 0;
      break;
    case TSEQUENCE:
      result = ea_disjoint_seq((TSequence *) temp, gs, func) ? 1 : 0;
      break;
    default: /* TSEQUENCESET */
    {
      const TSequenceSet *ss = (TSequenceSet *) temp;
      for (int i = 0; i < ss->count; i++)
        if (ea_disjoint_seq(TSEQUENCESET_SEQ_N(ss, i), gs, func))
        {
          result = 1;
          break;
        }
    }
  }
  return result;
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry and a geometry are ever disjoint,
 * 0 if not, and -1 on error
 * @details
 * - A temporal point is *ever* disjoint with a geometry if the trajectory
 *   of the temporal point is NOT covered by the geometry
 * - A temporal geometry is *ever* disjoint with a geometry if one of its
 *   component geometries is disjoint with the geometry
 * - A temporal geometry and a geometry are *always* disjoint if the traversed
 *   area of the temporal geometry DO NOT ever intersects the geometry,
 *   that is, aDisjoint(a, b) is equivalent to NOT eIntersects(a, b)
 * @param[in] temp Temporal geometry
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Edisjoint_tgeo_geo()
 */
int
ea_disjoint_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs) )
    return -1;
  /* An empty geometry is disjoint from every value, answered here as
   * #ea_touches_tgeo_geo answers it */
  if (gserialized_is_empty(gs))
    return 1;
  return ea_disjoint_tgeo_geo_intl(temp, gs, ever);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry and a geometry are ever disjoint,
 * 0 if not, and -1 on error
 */
inline int
ea_disjoint_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, bool ever)
{
  return ea_disjoint_tgeo_geo(temp, gs, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry and a geometry are ever disjoint,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Edisjoint_tgeo_geo()
 */
int
edisjoint_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_disjoint_tgeo_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry and a geometry are always disjoint,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Adisjoint_tgeo_geo()
 */
int
adisjoint_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_disjoint_tgeo_geo(temp, gs, ALWAYS);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geometry are ever disjoint,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Edisjoint_geo_tgeo()
 */
int
edisjoint_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return edisjoint_tgeo_geo(temp, gs);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geometry are always disjoint,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Adisjoint_geo_tgeo()
 */
int
adisjoint_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return adisjoint_tgeo_geo(temp, gs);
}

/*****************************************************************************/

/**
 * @brief Return -1 if two temporal geos share no time, 0 if they share time
 * and their boxes show they never meet, and 1 if they may meet
 * @details The time is tested first, since the box carries time as a
 * dimension and two values sharing no instant have boxes that do not overlap,
 * while the relationship has no answer for them. A temporal geo never leaves
 * its box, so two planar values sharing time whose boxes do not overlap are
 * apart at every common instant, as #ea_touches_tgeo_tgeo and
 * #ea_dwithin_tgeo_tgeo read it. A geodetic value keeps the lifted path
 */
static int
ea_intersects_tgeo_tgeo_box(const Temporal *temp1, const Temporal *temp2)
{
  if (! temporal_time_overlaps(temp1, temp2))
    return -1;
  if (MEOS_FLAGS_GET_GEODETIC(temp1->flags))
    return 1;
  STBox box1, box2;
  tspatial_set_stbox(temp1, &box1);
  tspatial_set_stbox(temp2, &box2);
  return overlaps_stbox_stbox(&box1, &box2) ? 1 : 0;
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if the temporal geos ever/always intersect, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @details Two temporal geometries are ever/always disjoint if there is an
 * instant in which the two geometries satisfy the relationship
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_disjoint_tgeo_tgeo ensures
 */
int
ea_disjoint_tgeo_tgeo_intl(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  assert(ensure_valid_tgeo_tgeo(temp1, temp2));

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t1, *t2;
  Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
  if (! t1 || ! t2)
    return -1;
  if (flat)
  {
    int result = ea_disjoint_tgeo_tgeo_intl(t1, t2, ever);
    pfree(flat);
    return result;
  }
  /* Two temporal geos sharing time whose boxes do not meet are apart at every
   * common instant, so they are ever and always disjoint
   * (#ea_intersects_tgeo_tgeo) */
  int box = ea_intersects_tgeo_tgeo_box(temp1, temp2);
  if (box <= 0)
    return box < 0 ? -1 : 1;
  if (tgeo_tgeo_moving_point(temp1, temp2))
    return ea_tgeo_tpoint_stretch(temp1, temp2, TGEOREL_DISJOINT, ever);
  /* Two temporal points intersect exactly where they are equal
   * (#tinterrel_tspatial_tspatial) */
  if (tpoint_type(temp1->temptype) && tpoint_type(temp2->temptype) &&
      ! MEOS_FLAGS_GET_GEODETIC(temp1->flags))
    return eacomp_temporal_temporal(temp1, temp2, &datum2_ne, ever);
  datum_func2 func = geo_disjoint_fn(temp1->flags, temp2->flags);
  return ea_spatialrel_tspatial_tspatial(temp1, temp2, func, ever);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if the temporal geos ever/always intersect, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @details Two temporal geometries are ever/always disjoint if there is an
 * instant in which the two geometries satisfy the relationship
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_tgeo_tgeo(), #Aintersects_tgeo_tgeo()
 */
int
ea_disjoint_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_tgeo(temp1, temp2))
    return -1;
  return ea_disjoint_tgeo_tgeo_intl(temp1, temp2, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if the temporal geos are ever disjoint, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Edisjoint_tgeo_tgeo()
 */
int
edisjoint_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_disjoint_tgeo_tgeo(temp1, temp2, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if the temporal geos are always disjoint, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Adisjoint_tgeo_tgeo()
 */
int
adisjoint_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_disjoint_tgeo_tgeo(temp1, temp2, ALWAYS);
}

/* Whether a temporal geometry point whose trajectory is within a distance of a
 * geometry is within it at an instant it holds: 1, or 0 where it is so at an
 * excluded bound alone, which a trajectory, a closed set, holds. The segments
 * of a point with linear interpolation are then read over continuous time on
 * the two dimensions they share (#tpoint_linear_ea_dwithin_geom), those of a
 * pair in 3D being read before the trajectory (#tpoint_ea_dwithin_space). A
 * geometry that is not read keeps the answer of the trajectory: in 3D one with
 * an arc or a solid inside a collection, and in 2D one the clip engine does not
 * support. Where @p decided is not set, the distance of the
 * trajectory is the double @p dist, the exact one lying on either side of it,
 * and the segments are read whatever the bounds */
static int
tpoint_ever_dwithin_held(const Temporal *temp, const GSERIALIZED *gs,
  double dist, bool decided)
{
  if (temp->temptype != T_TGEOMPOINT || temp->subtype == TINSTANT ||
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags) ||
      (MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags)) ||
      (decided && ! temporal_open_bound(temp)))
    return 1;
  int result = -1;
  GSERIALIZED *flat = FLAGS_GET_Z(gs->gflags) ? geo_force2d_intl(gs) : NULL;
  const GSERIALIZED *gs2d = flat ? flat : gs;
  if (geo_meos_coverage(gs2d) == 1)
    result = tpoint_linear_ea_dwithin_geom(temp, gs2d, dist, EVER);
  if (flat)
    pfree(flat);
  return (result < 0) ? 1 : result;
}

/* Return 1 if a geography point moving from @p p[0] to @p p[1] is on the edge
 * from @p e[0] to @p e[1], a point being an edge of two equal ends, elsewhere
 * than at an excluded end of its segment, 0 if not, and -1 where an exact sign
 * is undecided, @p held stating of each end whether it is held as in
 * #tpointseq_ever_inside_geo, and @p vp, @p ve being the unit vectors of the
 * ends (#lonlat_vector_bounded) */
static int
geogsegm_edge_meet_held(const POINT2D *p[2], double vp[2][4],
  const bool held[2], const POINT2D *e[2], double ve[2][4])
{
  /* The two arcs do not meet where the ends of one are on one side of the
   * other */
  int s[2] = {0, 0}, t[2] = {0, 0};
  if (! lonlat_same_position(e[0], e[1], false))
  {
    for (int i = 0; i < 2; i++)
      s[i] = geodetic_side(e[0], e[1], p[i], ve[0], ve[1], vp[i]);
    if (s[0] == s[1] && abs(s[0]) == 1)
      return 0;
  }
  bool still = lonlat_same_position(p[0], p[1], false);
  if (! still)
  {
    for (int i = 0; i < 2; i++)
      t[i] = geodetic_side(p[0], p[1], e[i], vp[0], vp[1], ve[i]);
    if (t[0] == t[1] && abs(t[0]) == 1)
      return 0;
  }
  int on[2];
  for (int i = 0; i < 2; i++)
  {
    on[i] = geog_edge_holds_lonlat(e[0], e[1], p[i]);
    if (on[i] == 2)
      return -1;
  }
  if ((on[0] && on[1]) || (on[0] && held[0]) || (on[1] && held[1]))
    return 1;
  if (still)
    return 0;
  /* Two arcs shorter than half a great circle that share two points share the
   * arc between them, so beside an excluded end on the edge they share another
   * point where another end of the edge is on the segment */
  for (int i = 0; i < 2; i++)
  {
    if ((on[0] && lonlat_same_position(e[i], p[0], false)) ||
        (on[1] && lonlat_same_position(e[i], p[1], false)))
      continue;
    int vertex = geog_edge_holds_lonlat(p[0], p[1], e[i]);
    if (vertex != 0)
      return (vertex == 2) ? -1 : 1;
  }
  if (on[0] || on[1])
    return 0;
  /* No end of one is on the other: they meet where the ends of each are on
   * opposite sides of the other, in the orientation of a crossing and not of
   * its antipode (#geog_motion_segm_meet_period), at whatever instant */
  if (s[0] == 2 || s[1] == 2 || t[0] == 2 || t[1] == 2)
    return -1;
  return s[0] != 0 && s[1] == - s[0] && t[0] == - s[0] && t[1] == s[0];
}

/* Return 1 if a linear temporal geography point sequence is on an edge of a
 * point array at an instant it holds, 0 if not, and -1 on error */
static int
tgeogpointseq_ever_on_held(const TSequence *seq, const POINTARRAY *pa)
{
  int result = 0;
  uint32_t npoints = pa->npoints;
  double (*vec)[4] = palloc(sizeof(double[4]) * (npoints + 1));
  for (uint32_t j = 0; j <= npoints; j++)
  {
    const POINT2D *e = getPoint2d_cp(pa, Min(j, npoints - 1));
    lonlat_vector_bounded(e->x, e->y, vec[j]);
  }
  /* A sequence of one instant is a segment of two equal ends, both held */
  int nsegs = (seq->count == 1) ? 1 : seq->count - 1;
  for (int i = 0; i < nsegs && result == 0; i++)
  {
    const POINT2D *p[2];
    double vp[2][4];
    for (int k = 0; k < 2; k++)
    {
      p[k] = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq,
        Min(i + k, seq->count - 1))));
      lonlat_vector_bounded(p[k]->x, p[k]->y, vp[k]);
    }
    const bool held[2] = {i > 0 || seq->period.lower_inc,
      i < nsegs - 1 || seq->period.upper_inc};
    uint32_t j = 0;
    do
    {
      const POINT2D *e[2] = {getPoint2d_cp(pa, j),
        getPoint2d_cp(pa, Min(j + 1, npoints - 1))};
      result = geogsegm_edge_meet_held(p, vp, held, e, &vec[j]);
    } while (result == 0 && ++j + 1 < npoints);
  }
  pfree(vec);
  if (result < 0)
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Whether a geography point is on a geography is undecided");
  return result;
}

/* Return 1 if a linear temporal geography point is on a geography at an
 * instant it holds, 0 if not, and -1 on error: a collection is met where one
 * of its members is, and a polygon where one of its rings is or, the point
 * being on none of them, where it covers the point */
static int
tgeogpoint_ever_on_held(const Temporal *temp, const LWGEOM *geom)
{
  if (lwgeom_is_empty(geom))
    return 0;
  int result = 0;
  if (geom->type != POINTTYPE && geom->type != LINETYPE &&
      geom->type != POLYGONTYPE)
  {
    const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
    for (uint32_t i = 0; i < coll->ngeoms && result == 0; i++)
      result = tgeogpoint_ever_on_held(temp, coll->geoms[i]);
    return result;
  }
  const LWPOLY *poly = (geom->type == POLYGONTYPE) ?
    (const LWPOLY *) geom : NULL;
  uint32_t narrays = poly ? poly->nrings : 1;
  bool single = (temp->subtype == TSEQUENCE);
  int count = single ? 1 : ((const TSequenceSet *) temp)->count;
  for (uint32_t i = 0; i < narrays && result == 0; i++)
  {
    const POINTARRAY *pa = poly ? poly->rings[i] :
      (geom->type == POINTTYPE) ? ((const LWPOINT *) geom)->point :
      ((const LWLINE *) geom)->points;
    for (int j = 0; j < count && result == 0; j++)
      result = tgeogpointseq_ever_on_held(single ? (const TSequence *) temp :
        TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, j), pa);
  }
  if (! poly || result != 0)
    return result;
  GSERIALIZED *gs = geo_serialize(geom);
  result = ea_relate_geog_tgeogpoint(temp, gs, EVER, COVERS);
  pfree(gs);
  return result;
}

/* Whether a bound that a linear temporal geography point excludes, as
 * #temporal_open_bound tells of them, is on a geography, a collection being
 * read member by member as in #tgeogpoint_ever_on_held */
static bool
tgeogpoint_open_bound_meets(const Temporal *temp, const LWGEOM *geom)
{
  if (lwgeom_is_empty(geom))
    return false;
  bool result = false;
  if (geom->type != POINTTYPE && geom->type != LINETYPE &&
      geom->type != POLYGONTYPE)
  {
    const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
    for (uint32_t i = 0; i < coll->ngeoms && ! result; i++)
      result = tgeogpoint_open_bound_meets(temp, coll->geoms[i]);
    return result;
  }
  GSERIALIZED *gs = geo_serialize(geom);
  bool single = (temp->subtype == TSEQUENCE);
  int count = single ? 1 : ((const TSequenceSet *) temp)->count;
  for (int i = 0; i < count && ! result; i++)
  {
    const TSequence *seq = single ? (const TSequence *) temp :
      TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, i);
    result = (! seq->period.lower_inc && geog_intersects(DatumGetGserializedP(
        tinstant_value_p(TSEQUENCE_INST_N(seq, 0))), gs, true)) ||
      (! seq->period.upper_inc && geog_intersects(DatumGetGserializedP(
        tinstant_value_p(TSEQUENCE_INST_N(seq, seq->count - 1))), gs, true));
  }
  pfree(gs);
  return result;
}

/* Whether a temporal geography point whose trajectory meets a geography meets
 * it at an instant it holds: 1, 0 where it does so at an excluded bound alone,
 * as #tpoint_ever_dwithin_held tells of a geometry, and -1 on error. The
 * segments are read, exactly, only where an excluded bound is on the geography
 * to the rounding of a distance */
static int
tgeogpoint_ever_intersects_held(const Temporal *temp, const GSERIALIZED *gs)
{
  if (! tpoint_type(temp->temptype) ||
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags) || ! temporal_open_bound(temp) ||
      MEOS_FLAGS_GET_Z(temp->flags) || FLAGS_GET_Z(gs->gflags))
    return 1;
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  int result = tgeogpoint_open_bound_meets(temp, geom) ?
    tgeogpoint_ever_on_held(temp, geom) : 1;
  lwgeom_free(geom);
  return result;
}

/*****************************************************************************
 * Ever/always intersects (for both geometry and geography)
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always intersects a geometry,
 * 0 if not, and -1 on error
 * @details
 * - A temporal geometry *ever* intersects a geometry if the traversed area or
 *   the trajectory of the temporal geometry and the geometry intersect
 * - A temporal geometry *always* intersects a geometry if the traversed area
 *   or the trajectory of the temporal geometry and the geometry are NOT ever
 *   disjoint
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_intersects_tgeo_geo ensures
 * @pre The geometry is not empty, as #ea_intersects_tgeo_geo ensures
 */
int
ea_intersects_tgeo_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  assert(ensure_valid_tgeo_geo(temp, gs));
  assert(! gserialized_is_empty(gs));

  /* tintersects is tdwithin with zero distance (cf. static
   * geog_intersects = geog_dwithin(., ., 0.0); same definitional
   * equivalence used at the temporal-result layer in
   * tinterrel_tgeo_geo per #1088). For geodetic coordinates route
   * through the geodetic-capable dwithin kernel instead of the planar
   * spatialrel_tgeo_geo trajectory. */
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
    return ea_dwithin_tgeo_geo_intl(temp, gs, 0.0, true, ever);

  /* ALWAYS */
  if (! ever)
    return INVERT_RESULT(ea_disjoint_tgeo_geo_intl(temp, gs, EVER));

  /* EVER */

  /* A temporal geo whose bounding box does not overlap that of the geometry
   * never meets it. Answering that from the boxes keeps the pairs the boxes
   * separate off the paths below, which is what a join over a geometry column
   * pays on most of its pairs, and is the prefilter #ea_dwithin_tgeo_geo
   * carries before its own native path. Restricted to planar 2D operands on
   * both sides, as the box comparison runs on every dimension the two boxes
   * share while the relationship below resolves a 3D pair in 3D. */
  if (! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! MEOS_FLAGS_GET_Z(temp->flags) && ! FLAGS_GET_Z(gs->gflags))
  {
    STBox box_temp, box_geom;
    tspatial_set_stbox(temp, &box_temp);
    if (geo_set_stbox(gs, &box_geom) &&
        ! overlaps_stbox_stbox(&box_geom, &box_temp))
      return 0;
  }

  /* Native fast path for a temporal geometry point with linear interpolation
   * against a 2D geometry the clip engine supports, read over continuous time
   * and stopping at the first segment that meets the geometry. The temporal
   * Boolean of #tinterrel_tgeo_geo is not read: it states whole microseconds,
   * and the point may cross the geometry between two of them. A geometry with
   * a Z dimension keeps the path below, whose relationship is the 3D one. */
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT &&
      MEOS_FLAGS_GET_INTERP(temp->flags) == LINEAR &&
      ! FLAGS_GET_Z(gs->gflags))
  {
    LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
    if (! lwgeom)
      return -1;
    bool supported = geom_meos_coverage(lwgeom) == 1;
    lwgeom_free(lwgeom);
    if (supported)
      return tpoint_linear_ea_dwithin_geom(temp, gs, 0.0, EVER);
  }

  /* A temporal geometry keeps its value from one of its instants to the
   * next, so it intersects the geometry where one of its values does */
  if (! tpoint_type(temp->temptype))
    return ea_spatialrel_tspatial_geo(temp, gs,
      geo_intersects_fn_geo(temp->flags, gs->gflags), EVER, INVERT_NO);
  int result = tpoint_ea_dwithin_space(temp, gs, 0.0, EVER);
  if (result >= 0)
    return result;
  result = spatialrel_tgeo_geo(temp, gs, 0.0, true, SREL_INTERSECTS,
    INVERT_NO, EVER);
  return (result == 1) ? tpoint_ever_dwithin_held(temp, gs, 0.0, true) :
    result;
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always intersects a geometry,
 * 0 if not, and -1 on error
 * @details
 * - A temporal geometry *ever* intersects a geometry if the traversed area or
 *   the trajectory of the temporal geometry and the geometry intersect
 * - A temporal geometry *always* intersects a geometry if the traversed area
 *   or the trajectory of the temporal geometry and the geometry are NOT ever
 *   disjoint
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_tgeo_geo()
 */
int
ea_intersects_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs) )
    return -1;
  /* An empty geometry meets nothing, answered here as #ea_touches_tgeo_geo
   * answers it */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_intersects_tgeo_geo_intl(temp, gs, ever);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a geometry intersects a temporal geometry, 0 if not,
 * and -1 on error
 */
inline int
ea_intersects_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, bool ever)
{
  return ea_intersects_tgeo_geo(temp, gs, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever intersects a temporal
 * geometry, 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Eintersects_tgeo_geo(), #Eintersects_tpose_geo(),
 * #Eintersects_tquadbin_geo(), #Eintersects_tnpoint_geo(),
 * #Eintersects_tposechain_geo()
 * #Eintersects_th3index_geo(), #Eintersects_ts2cell_geo()
 */
int
eintersects_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_intersects_tgeo_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry always intersects a temporal
 * geometry, 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Aintersects_tgeo_geo()
 */
int
aintersects_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_intersects_tgeo_geo(temp, gs, ALWAYS);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geometry ever intersect,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Eintersects_geo_tgeo(), #Eintersects_geo_tpose(),
 * #Eintersects_geo_tquadbin(), #Eintersects_geo_tnpoint(),
 * #Eintersects_geo_tposechain()
 * #Eintersects_geo_th3index(), #Eintersects_geo_ts2cell()
 */
int
eintersects_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return eintersects_tgeo_geo(temp, gs);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geometry always intersect,
 * 0 if not, and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Aintersects_geo_tgeo()
 */
int
aintersects_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return aintersects_tgeo_geo(temp, gs);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if the temporal geos ever/always intersect, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @details Two temporal geometries ever/always intersect if there is an
 * instant in which the two geometries satisfy the relationship
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_intersects_tgeo_tgeo ensures
 */
int
ea_intersects_tgeo_tgeo_intl(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  assert(ensure_valid_tgeo_tgeo(temp1, temp2));

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t1, *t2;
  Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
  if (! t1 || ! t2)
    return -1;
  if (flat)
  {
    int result = ea_intersects_tgeo_tgeo_intl(t1, t2, ever);
    pfree(flat);
    return result;
  }
  int box = ea_intersects_tgeo_tgeo_box(temp1, temp2);
  if (box <= 0)
    return box;
  if (tgeo_tgeo_moving_point(temp1, temp2))
    return ea_tgeo_tpoint_stretch(temp1, temp2, TGEOREL_INTERSECTS, ever);
  /* Two temporal points intersect exactly where they are equal
   * (#tinterrel_tspatial_tspatial) */
  if (tpoint_type(temp1->temptype) && tpoint_type(temp2->temptype) &&
      ! MEOS_FLAGS_GET_GEODETIC(temp1->flags))
    return eacomp_temporal_temporal(temp1, temp2, &datum2_eq, ever);
  datum_func2 func = geo_intersects_fn(temp1->flags, temp2->flags);
  return ea_spatialrel_tspatial_tspatial(temp1, temp2, func, ever);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if the temporal geos ever/always intersect, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @details Two temporal geometries ever/always intersect if there is an
 * instant in which the two geometries satisfy the relationship
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Eintersects_tgeo_tgeo(), #Aintersects_tgeo_tgeo()
 */
int
ea_intersects_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_tgeo(temp1, temp2))
    return -1;
  return ea_intersects_tgeo_tgeo_intl(temp1, temp2, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if the temporal geos ever intersect, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Eintersects_tgeo_tgeo(), #Eintersects_tpose_tpose(),
 * #Eintersects_tquadbin_tquadbin(), #Eintersects_tnpoint_tnpoint(),
 * #Eintersects_tposechain_tposechain()
 * #Eintersects_th3index_th3index(), #Eintersects_ts2cell_ts2cell()
 */
int
eintersects_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_intersects_tgeo_tgeo(temp1, temp2, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if the temporal geos always intersect, 0 if not, and
 * -1 on error or if the temporal geos do not intersect in time
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Aintersects_tgeo_tgeo()
 */
int
aintersects_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_intersects_tgeo_tgeo(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always touches
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_spatial_rel_ever
 * @brief Return 1 if a temporal point ever/always touches a geometry,
 * 0 if not, and -1 on error
 * @details
 * A point touches a geometry where it lies on the boundary of the geometry.
 * - A temporal point *ever* touches a geometry if its trajectory intersects
 *   the boundary of the geometry
 * - A temporal point *always* touches a geometry if the restriction of the
 *   temporal point to the complement of the boundary of the geometry (that is,
 *   MINUS) is empty.
 * The position at a bound a sequence excludes is not one of the point, and the
 * boundary of several areas is that of their union, as for the static
 * relationships (#tpoint_ever_touches_geo, #tpoint_always_touches_geo).
 * Note that a geometry whose boundary is empty, such as a point or a
 * multipoint, is touched by no point, and the result is false.
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_touches_tpoint_geo ensures
 * @pre The geometry is not empty, as #ea_touches_tpoint_geo ensures
 */
int
ea_touches_tpoint_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  assert(ensure_valid_tpoint_geo(temp, gs));
  assert(! gserialized_is_empty(gs));
  assert(ensure_not_geodetic(temp->flags));
  assert(ensure_has_not_Z_geo(gs));
  assert(ensure_has_not_Z(temp->temptype, temp->flags));

  /* Bounding box test */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (geo_set_stbox(gs, &box2) && ! overlaps_stbox_stbox(&box1, &box2))
    return 0;

  /* Touching requires the two to reach a distance of exactly zero, so a
   * strictly positive exact nearest approach proves them disjoint and neither
   * quantifier can hold. The paths below build the trajectory of the whole
   * temporal point and the boundary of the geometry once per pair, and resolve
   * the intersection natively, which indexes the boundary edges: a profile of
   * this join spends about three quarters of its samples building that index,
   * in node_insert and get_axis_stbox. The nearest approach reaches the same
   * rejection without the boundary and its index. The box test above leaves
   * the pairs that share an extent, which is where a spatial join spends its
   * time, and this rejects those among them that never make contact. #ea_touches_tcbuffer_geo carries the same reject with the
   * same tolerance, and the guards above have already restricted this to
   * planar 2D operands, which is what the nearest approach requires. */
  double nad = nad_tgeo_geo(temp, gs, true);
  if (nad < 0.0)
    return -1;
  if (nad > 1e-6)
    return 0;

  return (ever ? tpoint_ever_touches_geo(temp, gs) :
    tpoint_always_touches_geo(temp, gs)) ? 1 : 0;
}

/**
 * @ingroup meos_internal_temporal_spatial_rel_ever
 * @brief Return 1 if a temporal point ever/always touches a geometry,
 * 0 if not, and -1 on error
 * @details
 * A point touches a geometry where it lies on the boundary of the geometry.
 * - A temporal point *ever* touches a geometry if its trajectory intersects
 *   the boundary of the geometry
 * - A temporal point *always* touches a geometry if the restriction of the
 *   temporal point to the complement of the boundary of the geometry (that is,
 *   MINUS) is empty.
 * The position at a bound a sequence excludes is not one of the point, and the
 * boundary of several areas is that of their union, as for the static
 * relationships (#tpoint_ever_touches_geo, #tpoint_always_touches_geo).
 * Note that a geometry whose boundary is empty, such as a point or a
 * multipoint, is touched by no point, and the result is false.
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_tpoint_geo()
 */
int
ea_touches_tpoint_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  /* A geography touches a temporal geography point exactly on the degrees */
  if (! ensure_not_null((void *) temp))
    return -1;
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      tpoint_type(temp->temptype))
    return ea_relate_geog_tgeogpoint_valid(temp, gs, ever, false, TOUCHES,
      "touches");
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tpoint_geo(temp, gs) ||
      /* The validity function ensures that both have the same geodetic flag */
      ! ensure_not_geodetic(temp->flags) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return -1;
  /* An empty geometry touches nothing */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_touches_tpoint_geo_intl(temp, gs, ever);
}

/**
 * @ingroup meos_temporal_spatial_rel_ever
 * @brief Return 1 if a temporal point ever touches a geometry, 0 if not,
 * and -1 on error
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @csqlfn #Etouches_tpoint_geo()
 */
int
etouches_tpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_touches_tpoint_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_temporal_spatial_rel_ever
 * @brief Return 1 if a temporal point always touches a geometry, 0 if not,
 * and -1 on error
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @csqlfn #Atouches_tpoint_geo()
 */
int
atouches_tpoint_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_touches_tpoint_geo(temp, gs, ALWAYS);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal point ever touch, 0 if not,
 * and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal point
 * @csqlfn #Etouches_geo_tpoint()
 */
int
etouches_geo_tpoint(const GSERIALIZED *gs, const Temporal *temp)
{
  return etouches_tpoint_geo(temp, gs);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal point always touch, 0 if not,
 * and -1 on error
 * @param[in] gs Geometry
 * @param[in] temp Temporal point
 * @csqlfn #Atouches_geo_tpoint()
 */
int
atouches_geo_tpoint(const GSERIALIZED *gs, const Temporal *temp)
{
  return atouches_tpoint_geo(temp, gs);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always touches a geometry,
 * 0 if not, and -1 on error
 * @details
 * - A temporal geometry *ever* touches a geometry if the there is an instant
 *   in which they satisfy the relationship
 * - A temporal geometry *always* touches  a geometry if they satisfy the
 *   relationship in every instant
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_touches_tgeo_geo ensures
 * @pre The geometry is not empty, as #ea_touches_tgeo_geo ensures
 */
int
ea_touches_tgeo_geo_intl(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  assert(ensure_valid_tgeo_geo(temp, gs));
  assert(! gserialized_is_empty(gs));
  assert(ensure_not_geodetic(temp->flags));
  assert(ensure_has_not_Z_geo(gs));
  assert(ensure_has_not_Z(temp->temptype, temp->flags));

  /* Bounding box test */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (geo_set_stbox(gs, &box2) && ! overlaps_stbox_stbox(&box1, &box2))
    return 0;

  /* A temporal point moves continuously, so it touches the geometry at the
   * instants its trajectory reaches the boundary of the geometry, which
   * #ea_touches_tpoint_geo reads; a temporal geometry keeps its value from one
   * of its instants to the next */
  if (tpoint_type(temp->temptype))
    return ea_touches_tpoint_geo_intl(temp, gs, ever);
  return ea_spatialrel_tspatial_geo(temp, gs, &datum_geom_touches, ever,
    INVERT_NO);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always touches a geometry,
 * 0 if not, and -1 on error
 * @details
 * - A temporal geometry *ever* touches a geometry if the there is an instant
 *   in which they satisfy the relationship
 * - A temporal geometry *always* touches  a geometry if they satisfy the
 *   relationship in every instant
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_tgeo_geo()
 */
int
ea_touches_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool ever)
{
  /* A geography touches a temporal geography point exactly on the degrees */
  if (! ensure_not_null((void *) temp))
    return -1;
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      tpoint_type(temp->temptype))
    return ea_relate_geog_tgeogpoint_valid(temp, gs, ever, false, TOUCHES,
      "touches");
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs) ||
      /* The validity function ensures that both have the same geodetic flag */
      ! ensure_not_geodetic(temp->flags) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return -1;
  /* An empty geometry touches nothing */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_touches_tgeo_geo_intl(temp, gs, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever touches a geometry, 0 if not,
 * and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Etouches_tgeo_geo()
 */
int
etouches_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_touches_tgeo_geo(temp, gs, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry always touches a geometry, 0 if not,
 * and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Atouches_tgeo_geo()
 */
int
atouches_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return ea_touches_tgeo_geo(temp, gs, ALWAYS);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geometry ever touch, 0 if not,
 * and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Etouches_geo_tgeo()
 */
int
etouches_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return etouches_tgeo_geo(temp, gs);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geometry always touch, 0 if not,
 * and -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Atouches_geo_tgeo()
 */
int
atouches_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return atouches_tgeo_geo(temp, gs);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always touches another one,
 * 0 if not, and -1 on error
 * @details
 * - A temporal geometry *ever* touches another one if there is an instant
 *  in which they satisfy the relationship.
 * - A temporal geometry *always* touches another one if there is an instant
 *   in which the boundary of one of the two geometries intersects the
 *   trajectory or traversed area of the other.
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_touches_tgeo_tgeo ensures
 */
int
ea_touches_tgeo_tgeo_intl(const Temporal *temp1, const Temporal *temp2,
  bool ever)
{
  assert(ensure_valid_tgeo_tgeo(temp1, temp2));
  assert(ensure_not_geodetic(temp1->flags));
  assert(ensure_has_not_Z(temp1->temptype, temp1->flags));
  assert(ensure_has_not_Z(temp2->temptype, temp2->flags));

  /* Common-time gate, before the box test: the box carries time as a dimension, so two
   * geometries sharing no instant have boxes that do not overlap, and the test below would
   * answer 0 where the relationship has no answer at all */
  if (! temporal_time_overlaps(temp1, temp2))
    return -1;

  /* Bounding box test */
  STBox box1, box2;
  tspatial_set_stbox(temp1, &box1);
  tspatial_set_stbox(temp2, &box2);
  if (! overlaps_stbox_stbox(&box1, &box2))
    return 0;

  if (tgeo_tgeo_moving_point(temp1, temp2))
    return ea_tgeo_tpoint_stretch(temp1, temp2, TGEOREL_TOUCHES, ever);
  return ea_spatialrel_tspatial_tspatial(temp1, temp2, &datum_geom_touches,
    ever);
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever/always touches another one,
 * 0 if not, and -1 on error
 * @details
 * - A temporal geometry *ever* touches another one if there is an instant
 *  in which they satisfy the relationship.
 * - A temporal geometry *always* touches another one if there is an instant
 *   in which the boundary of one of the two geometries intersects the
 *   trajectory or traversed area of the other.
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @csqlfn #Etouches_tgeo_tgeo()
 */
int
ea_touches_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_tgeo(temp1, temp2) ||
      /* The validity function ensures that both have the same geodetic flag */
      ! ensure_not_geodetic(temp1->flags) ||
      ! ensure_has_not_Z(temp1->temptype, temp1->flags) ||
      ! ensure_has_not_Z(temp2->temptype, temp2->flags))
    return -1;
  return ea_touches_tgeo_tgeo_intl(temp1, temp2, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry ever touches another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Etouches_tgeo_tgeo()
 */
int
etouches_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_touches_tgeo_tgeo(temp1, temp2, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a temporal geometry always touches another one, 0 if not,
 * and -1 on error
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Atouches_tgeo_tgeo()
 */
int
atouches_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return ea_touches_tgeo_tgeo(temp1, temp2, ALWAYS);
}

/*****************************************************************************
 * Ever/always dwithin (for both geometry and geography)
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geo are ever within the
 * given distance, 0 if not, -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_dwithin_tgeo_geo ensures
 * @pre The geometry is not empty, as #ea_dwithin_tgeo_geo ensures
 */
int
ea_dwithin_tgeo_geo_intl(const Temporal *temp, const GSERIALIZED *gs,
  double dist, bool spheroid, bool ever)
{
  assert(ensure_valid_tgeo_geo(temp, gs));
  assert(! gserialized_is_empty(gs));
  assert(ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8));

  /* A geodetic value and a geography are always within the distance when
   * their temporal within-distance is always true, which #tdwithin_tgeo_geo
   * computes at each instant of a value constant between its instants and
   * from the crossings of the geodetic distance for a temporal geography point
   * moving along great circles against a geography point. A temporal
   * geography point moving against another geography it refuses. The ever
   * case reads the trajectory below, whose geodetic distance a segment that
   * enters the geography with both endpoints outside meets. */
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags) && ! ever)
  {
    Temporal *within = tdwithin_tgeo_geo(temp, gs, dist, spheroid);
    if (! within)
      return -1;
    int result = always_eq_tbool_bool(within, true);
    pfree(within);
    return result;
  }

  /* Bounding box prefilter (planar only): the boxes overlap once the box of
   * the geometry is expanded by dist; for ALWAYS a temporal point, which is
   * one point at each instant, also lies in that box at every instant, while
   * a temporal geometry that is not a point is within the distance where one
   * of its points is. Skipped for geodetic inputs since the bbox is in
   * degrees while dist is in metres. */
  if (! MEOS_FLAGS_GET_GEODETIC(temp->flags))
  {
    STBox box_temp, box_geom, box_geom_exp;
    tspatial_set_stbox(temp, &box_temp);
    if (geo_set_stbox(gs, &box_geom))
    {
      stbox_expand_space_set(&box_geom, dist, &box_geom_exp);
      bool pass = (ever || ! tpoint_type(temp->temptype)) ?
        overlaps_stbox_stbox(&box_geom_exp, &box_temp) :
        contains_stbox_stbox(&box_geom_exp, &box_temp);
      if (! pass)
        return 0;
    }
  }

  /* A temporal point against a point is a pair of points at every instant of
   * which the second rests, so the point made constant over the time frame of
   * the temporal point turns the pair into two temporal points, which
   * #ea_dwithin_tgeo_tgeo answers by the exact sign over continuous time. The
   * nearest approach distance of the reduction below is the double nearest the
   * exact one, which decides every distance but itself: where the two are
   * equal the exact distance lies on either side of it */
  if (tpoint_type(temp->temptype) && ! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      gserialized_get_type(gs) == POINTTYPE &&
      MEOS_FLAGS_GET_Z(temp->flags) == (bool) FLAGS_GET_Z(gs->gflags))
  {
    /* A temporal point has no M, so that of the point is not read */
    GSERIALIZED *read = FLAGS_GET_M(gs->gflags) ?
      geo_drop_measure_intl(gs) : (GSERIALIZED *) gs;
    if (! read)
      return -1;
    Temporal *point = temporal_from_base_temp(PointerGetDatum(read),
      temp->temptype, temp);
    int result = ea_dwithin_tgeo_tgeo_intl(temp, point, dist, spheroid, ever);
    pfree(point);
    if (read != gs)
      pfree(read);
    return result;
  }

  /* The ever quantifier is the running minimum of the distance: a temporal geo
   * is ever within @p dist of the geometry exactly when the smallest distance
   * it ever attains is at most @p dist, which is the nearest approach distance.
   * Reducing to it keeps the ever semantics off the temporal Boolean of the
   * native path below, which resolves every within-distance sub-period of every
   * segment only for the projection to discard all but their existence. The
   * nearest approach is a single running minimum, and
   * #nad_tpoint_geo_analytic computes it with the same native analytic
   * engine, so the reduction is cheaper without giving up the native path. A
   * planar zero distance is the intersection relationship below, and geodetic
   * input keeps the trajectory path of its own EVER branch. The
   * reduction is restricted to planar 2D input on both sides, the same
   * condition the native path below carries: the nearest approach requires the
   * two operands to have the same dimensionality, whereas this relationship
   * accepts a 2D operand against a 3D one and answers on their common
   * dimensions. */
  if (ever && dist > 0.0 && ! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! MEOS_FLAGS_GET_Z(temp->flags) && ! FLAGS_GET_Z(gs->gflags))
  {
    double nad = nad_tgeo_geo(temp, gs, true);
    if (nad < 0.0)
      return -1;
    return (nad <= dist) ?
      tpoint_ever_dwithin_held(temp, gs, dist, nad < dist) : 0;
  }

  /* A distance of 0 is the intersection relationship, answered for both
   * quantifiers by #ea_intersects_tgeo_geo_intl, whose walks stop at the
   * first instant or piece that decides */
  if (dist == 0.0 && ! MEOS_FLAGS_GET_GEODETIC(temp->flags))
    return ea_intersects_tgeo_geo_intl(temp, gs, ever);

  /* A value that is constant between its instants takes only the values of
   * its instants, each within the distance or not exactly, so the lifted
   * within distance walks them and stops at the first that decides
   * (#eafunc_temporal_base) */
  if (! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
  {
    LiftedFunctionInfo lfinfo;
    memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
    geo_dwithin_lfinfo_geo(temp->flags, gs->gflags, dist, spheroid, &lfinfo);
    /* A point against a point takes the exact sign, as #tdwithin_tgeo_geo */
    if (tpoint_type(temp->temptype) && gserialized_get_type(gs) == POINTTYPE)
      lfinfo.func = pt_dwithin_fn_geo(temp->flags, gs->gflags);
    lfinfo.argtype[0] = temp->temptype;
    lfinfo.argtype[1] = temptype_basetype(temp->temptype);
    lfinfo.restype = T_BOOL;
    lfinfo.ever = ever;
    return eafunc_temporal_base(temp, PointerGetDatum(gs), &lfinfo);
  }

  /* A temporal geometry point with linear interpolation against a non-point
   * geometry the clip engine supports (planar, 2D, strictly positive
   * distance). The always quantifier reads the value over continuous time,
   * which #tpoint_linear_ea_dwithin_geom decides exactly segment by
   * segment, stopping at the first that leaves the distance, arcs included.
   * It reads the coordinates in the plane, which are the dimensions both have
   * where one of the two alone has Z.
   * A planar zero distance is answered above as
   * the intersection relationship; the POINT-vs-POINT and unsupported cases
   * fall through to the paths below. */
  if (dist > 0.0 &&
      temp->temptype == T_TGEOMPOINT &&
      temp->subtype != TINSTANT && 
      MEOS_FLAGS_GET_INTERP(temp->flags) == LINEAR &&
      ! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      (ever ? ! MEOS_FLAGS_GET_Z(temp->flags) && ! FLAGS_GET_Z(gs->gflags) :
        ! (MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags))) &&
      gserialized_get_type(gs) != POINTTYPE)
  {
    LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
    if (! lwgeom)
      return -1;
    bool supported = geom_meos_coverage(lwgeom) == 1;
    lwgeom_free(lwgeom);
    if (supported && ! ever)
    {
      int result = tpoint_linear_ea_dwithin_geom(temp, gs, dist, ALWAYS);
      if (result >= 0)
        return result;
    }
    if (supported)
    {
      Temporal *dw = tpoint_linear_dwithin_geom(temp, gs, dist);
      /* Use the extension-safe base comparators (the tbool-specific
       * ever_eq_tbool_bool / always_eq_tbool_bool wrappers live in a
       * MEOS-only *_meos.c and are absent from the PostgreSQL extension) */
      int result = ever ? ever_eq_temporal_base(dw, BoolGetDatum(true)) :
        always_eq_temporal_base(dw, BoolGetDatum(true));
      pfree(dw);
      return result;
    }
  }

  /* EVER */
  if (ever)
  {
    int result = tpoint_ea_dwithin_space(temp, gs, dist, EVER);
    if (result >= 0)
      return result;
    result = spatialrel_tgeo_geo(temp, gs, dist, spheroid, SREL_DWITHIN,
      INVERT_NO, EVER);
    if (result == 1 && dist == 0.0 && MEOS_FLAGS_GET_GEODETIC(temp->flags))
      return tgeogpoint_ever_intersects_held(temp, gs);
    return (result == 1) ? tpoint_ever_dwithin_held(temp, gs, dist, true) :
      result;
  }

  /* ALWAYS, for a point moving in 3D against a geometry in 3D, read over
   * continuous time where the geometry is of points, segments and faces */
  if (dist > 0.0 && temp->temptype == T_TGEOMPOINT &&
      temp->subtype != TINSTANT && MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
      MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags))
  {
    int result = tpoint_linear_ea_dwithin_geom3d(temp, gs, dist, ALWAYS);
    if (result < 0)
      meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
        "The distance in 3D to a geometry of type %s is not supported",
        lwtype_name(gserialized_get_type(gs)));
    return result;
  }

  /* ALWAYS */
  GSERIALIZED *buffer = geom_buffer(gs, dist, "");
  if (! buffer)
    return -1;
  int result = spatialrel_tgeo_geo(temp, buffer, 0.0, true, SREL_COVERS,
    INVERT, ALWAYS);
  pfree(buffer);
  return result;
}

/**
 * @ingroup meos_internal_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geo are ever within the
 * given distance, 0 if not, -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_dwithin_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist,
  bool spheroid, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return -1;
  /* An empty geometry is within no distance of a value, answered here as
   * #ea_touches_tgeo_geo answers it */
  if (gserialized_is_empty(gs))
    return 0;
  return ea_dwithin_tgeo_geo_intl(temp, gs, dist, spheroid, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geo are ever within the
 * given distance, 0 if not, -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #stbox_area reads it
 * @csqlfn #Edwithin_tgeo_geo(), #Edwithin_tpose_geo(),
 * #Edwithin_tquadbin_geo(), #Edwithin_tnpoint_geo(),
 * #Edwithin_tposechain_geo()
 * #Edwithin_th3index_geo(), #Edwithin_ts2cell_geo()
 * @errval -1
 */
int
edwithin_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist,
  bool spheroid)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tgeo_geo(temp, gs, dist, spheroid, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geo are always within a
 * distance, 0 if not, -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #stbox_area reads it
 * @csqlfn #Adwithin_tgeo_geo()
 * @errval -1
 */
int
adwithin_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist,
  bool spheroid)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tgeo_geo(temp, gs, dist, spheroid, ALWAYS);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geo are ever within the
 * given distance, 0 if not, -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #stbox_area reads it
 * @csqlfn #Edwithin_geo_tgeo(), #Edwithin_geo_tpose(),
 * #Edwithin_geo_tquadbin(), #Edwithin_geo_tnpoint(),
 * #Edwithin_geo_tposechain()
 * #Edwithin_geo_th3index(), #Edwithin_geo_ts2cell()
 * @errval -1
 */
int
edwithin_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, double dist,
  bool spheroid)
{
  if (! ensure_finite(dist))
    return -1;
  return edwithin_tgeo_geo(temp, gs, dist, spheroid);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if a geometry and a temporal geo are always within a
 * distance, 0 if not, -1 on error
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #stbox_area reads it
 * @csqlfn #Adwithin_geo_tgeo()
 * @errval -1
 */
int
adwithin_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, double dist,
  bool spheroid)
{
  if (! ensure_finite(dist))
    return -1;
  return adwithin_tgeo_geo(temp, gs, dist, spheroid);
}

/*****************************************************************************/

/**
 * @brief Return 1 or 2 if two temporal point segments are within a distance
 * during the period defined by the output timestamps, return 0 otherwise
 * @param[in] start1,end1 Base values defining the first segment
 * @param[in] start2,end2 Base values defining the second segment
 * @param[in] value Base value
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, which this
 * function does not write, NULL
 * @param[in] cap Number of instants @p tps holds
 * @pre The segments are not both constants.
 */
int
tpointsegm_tdwithin_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum value, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values UNUSED, int cap UNUSED)
{
  assert(! values);
  assert(lower < upper); assert(tps); assert(cap >= 2);
  double dist = DatumGetFloat8(value);
  double duration = (double) (upper - lower);
  const GSERIALIZED *gs1 = DatumGetGserializedP(start1);
  const GSERIALIZED *gs2 = DatumGetGserializedP(start2);
  /* The distance of the lift that calls this function, as #geo_dwithin_fn
   * selects it from the flags of the temporal values: 3D only if both
   * arguments are 3D */
  int ndims = (FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags)) ? 3 : 2;
  bool geodetic = FLAGS_GET_GEODETIC(gs1->gflags);
  /* Planar points are discs of radius 0, whose period within the distance
   * is decided exactly over continuous time and dated by truncation */
  if (! geodetic)
  {
    double a0[3], a1[3], b0[3], b1[3];
    point_coords_get(start1, ndims, a0);
    point_coords_get(end1, ndims, a1);
    point_coords_get(start2, ndims, b0);
    point_coords_get(end2, ndims, b1);
    int64 n1, n2;
    int result = point_motion_dwithin_period_exact(a0, a1, b0, b1,
      ndims, 0.0, 0.0, 0.0, 0.0, dist, upper - lower, &n1, &n2);
    /* Within at no whole microsecond: no instant dates it */
    if (result > 0 && n1 > n2)
      return 0;
    if (result > 0)
    {
      tps[0] = lower + n1;
      tps[1] = lower + n2;
    }
    return result;
  }
  long double a, b, c;
  if (ndims == 3) /* 3D */
  {
    const POINT3DZ *p1 = DATUM_POINT3DZ_P(start1);
    const POINT3DZ *p2 = DATUM_POINT3DZ_P(end1);
    const POINT3DZ *p3 = DATUM_POINT3DZ_P(start2);
    const POINT3DZ *p4 = DATUM_POINT3DZ_P(end2);

    /* per1 functions
     * x(t) = a1 * t + c1
     * y(t) = a2 * t + c2
     * z(t) = a3 * t + c3 */
    double a1 = (p2->x - p1->x);
    double c1 = p1->x;
    double a2 = (p2->y - p1->y);
    double c2 = p1->y;
    double a3 = (p2->z - p1->z);
    double c3 = p1->z;

    /* per2 functions
     * x(t) = a4 * t + c4
     * y(t) = a5 * t + c5
     * z(t) = a6 * t + c6 */
    double a4 = (p4->x - p3->x);
    double c4 = p3->x;
    double a5 = (p4->y - p3->y);
    double c5 = p3->y;
    double a6 = (p4->z - p3->z);
    double c6 = p3->z;

    /* compute the distance function */
    double a_x = (a1 - a4) * (a1 - a4);
    double a_y = (a2 - a5) * (a2 - a5);
    double a_z = (a3 - a6) * (a3 - a6);
    double b_x = 2 * (a1 - a4) * (c1 - c4);
    double b_y = 2 * (a2 - a5) * (c2 - c5);
    double b_z = 2 * (a3 - a6) * (c3 - c6);
    double c_x = (c1 - c4) * (c1 - c4);
    double c_y = (c2 - c5) * (c2 - c5);
    double c_z = (c3 - c6) * (c3 - c6);
    /* distance function = dist */
    a = a_x + a_y + a_z;
    b = b_x + b_y + b_z;
    c = c_x + c_y + c_z - (dist * dist);
  }
  else /* 2D */
  {
    const POINT2D *p1 = DATUM_POINT2D_P(start1);
    const POINT2D *p2 = DATUM_POINT2D_P(end1);
    const POINT2D *p3 = DATUM_POINT2D_P(start2);
    const POINT2D *p4 = DATUM_POINT2D_P(end2);
    /* per1 functions
     * x(t) = a1 * t + c1
     * y(t) = a2 * t + c2 */
    double a1 = (p2->x - p1->x);
    double c1 = p1->x;
    double a2 = (p2->y - p1->y);
    double c2 = p1->y;
    /* per2 functions
     * x(t) = a3 * t + c3
     * y(t) = a4 * t + c4 */
    double a3 = (p4->x - p3->x);
    double c3 = p3->x;
    double a4 = (p4->y - p3->y);
    double c4 = p3->y;
    /* compute the distance function */
    double a_x = (a1 - a3) * (a1 - a3);
    double a_y = (a2 - a4) * (a2 - a4);
    double b_x = 2 * (a1 - a3) * (c1 - c3);
    double b_y = 2 * (a2 - a4) * (c2 - c4);
    double c_x = (c1 - c3) * (c1 - c3);
    double c_y = (c2 - c4) * (c2 - c4);
    /* distance function = dist */
    a = a_x + a_y;
    b = b_x + b_y;
    c = c_x + c_y - (dist * dist);
  }
  /* They are parallel, moving in the same direction at the same speed */
  if (a == 0)
  {
    /* Two geographies are read on the spheroid: the function receives the
     * distance alone, and the lift that calls it for geographies, the ever
     * and always dwithin, takes the instants it answers as candidates and
     * evaluates the dwithin at each of them with the model it carries, so
     * the model here selects candidates and never decides a value */
    Datum within = datum_geog_dwithin(start1, start2, Float8GetDatum(dist),
      BoolGetDatum(true));
    if (! DatumGetBool(within))
      return 0;
    tps[0] = lower;
    tps[1] = upper;
    return 2;
  }

  /* Solving the quadratic equation for distance = dist */
  long double discriminant = b * b - 4 * a * c;

  /* One solution */
  if (discriminant == 0)
  {
    long double t5 = (-1 * b) / (2 * a);
    if (t5 < 0.0 || t5 > 1.0)
      return 0;
    tps[0] = lower + (TimestampTz) (t5 * duration);
    return 1;
  }
  /* No solution */
  if (discriminant < 0)
    return 0;
  else
  /* At most two solutions within the time interval */
  {
    /* Apply a mixture of quadratic formula and Viète formula to improve precision */
    long double t5, t6;
    if (b >= 0)
    {
      t5 = (-1 * b - sqrtl(discriminant)) / (2 * a);
      t6 = (2 * c ) / (-1 * b - sqrtl(discriminant));
    }
    else
    {
      t5 = (2 * c ) / (-1 * b + sqrtl(discriminant));
      t6 = (-1 * b + sqrtl(discriminant)) / (2 * a);
    }

    /* If the two intervals do not intersect */
    if (0.0 > t6 || t5 > 1.0)
      return 0;
    /* Compute the intersection of the two intervals */
    long double t7 = Max(0.0, t5);
    long double t8 = Min(1.0, t6);
    if (fabsl(t7 - t8) < MEOS_EPSILON)
    {
      tps[0] = lower + (TimestampTz) (t7 * duration);
      return 1;
    }
    else
    {
      tps[0] = lower + (TimestampTz) (t7 * duration);
      tps[1] = lower + (TimestampTz) (t8 * duration);
      return 2;
    }
  }
}

/**
 * @brief Return true if two temporal point segments are within a distance at
 * an instant of the segments
 * @details The value of #tpointsegm_tdwithin_turnpt at a bound of the period
 * it returns: for planar points, discs of radius 0, decided exactly
 * (#point_motion_dwithin_at_exact), a bound dated by truncation before an
 * instant at which the points come within the distance being an instant at
 * which they are not; for geodetic points, whose period is not decided
 * exactly, the bound is within
 * @param[in] start1,end1 Base values defining the first segment
 * @param[in] start2,end2 Base values defining the second segment
 * @param[in] value Distance
 * @param[in] lower,upper Timestamps defining the segments
 * @param[in] t Timestamp in [lower, upper]
 */
bool
tpointsegm_tdwithin_at(Datum start1, Datum end1, Datum start2, Datum end2,
  Datum value, TimestampTz lower, TimestampTz upper, TimestampTz t)
{
  assert(lower < upper); assert(lower <= t && t <= upper);
  const GSERIALIZED *gs1 = DatumGetGserializedP(start1);
  const GSERIALIZED *gs2 = DatumGetGserializedP(start2);
  if (FLAGS_GET_GEODETIC(gs1->gflags))
    return true;
  int ndims = (FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags)) ? 3 : 2;
  double a0[3], a1[3], b0[3], b1[3];
  point_coords_get(start1, ndims, a0);
  point_coords_get(end1, ndims, a1);
  point_coords_get(start2, ndims, b0);
  point_coords_get(end2, ndims, b1);
  return point_motion_dwithin_at_exact(a0, a1, b0, b1, ndims, 0.0, 0.0,
    0.0, 0.0, DatumGetFloat8(value), upper - lower, t - lower);
}

/**
 * @ingroup meos_internal_geo_spatial_rel_ever
 * @brief Return 1 if two temporal geos are ever/always within a distance,
 * 0 if not, -1 on error or if the temporal geos do not intersect on time
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @pre The arguments are valid, as #ea_dwithin_tgeo_tgeo ensures
 */
int
ea_dwithin_tgeo_tgeo_intl(const Temporal *temp1, const Temporal *temp2,
  double dist, bool spheroid, bool ever)
{
  assert(ensure_valid_tgeo_tgeo(temp1, temp2));
  assert(ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8));

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t1, *t2;
  Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
  if (! t1 || ! t2)
    return -1;
  if (flat)
  {
    int result = ea_dwithin_tgeo_tgeo_intl(t1, t2, dist, spheroid, ever);
    pfree(flat);
    return result;
  }

  /* Common-time gate: return -1 (SQL NULL) when the two temporal geos share
   * no time, matching the lifted evaluation below rather than the 0 of a box
   * that does not meet the other. */
  if (! temporal_time_overlaps(temp1, temp2))
    return -1;

  /* Bounding box test with distance expansion: the two share time, so if the
   * box of the first does not meet the box of the second expanded by the
   * distance, every common instant holds them farther apart than the distance
   * and they are neither ever nor always within it. The reject is exact because
   * a temporal geo never leaves its box, and the expansion grows the second box
   * by the distance along each axis: a coordinate within the distance of the
   * second box is a double no less than the exact lower bound of that box less
   * the distance, hence no less than that bound rounded, rounding to the
   * nearest keeping the order, and likewise for the upper bound. The reject
   * comes before the exact walk of two moving points, which it spares every
   * pair it rejects. This mirrors the constant-time reject the
   * circular buffers carry in #ea_dwithin_tcbuffer_tcbuffer. Geodetic input
   * keeps the lifted path, its box being in degrees where the distance is in
   * metres, as #ea_dwithin_tgeo_geo also leaves it. */
  if (! MEOS_FLAGS_GET_GEODETIC(temp1->flags))
  {
    STBox box1, box2, box2_exp;
    tspatial_set_stbox(temp1, &box1);
    tspatial_set_stbox(temp2, &box2);
    stbox_expand_space_set(&box2, dist, &box2_exp);
    if (! overlaps_stbox_stbox(&box1, &box2_exp))
      return 0;
  }

  /* Two linearly moving geometry points: the exact sign over continuous time */
  if (tpoint_motion_exact_applies(temp1, temp2))
    return ea_dwithin_tpoint_tpoint_exact(temp1, temp2, dist, ever);

  /* Two temporal geography points are within the distance 0 where they are
   * equal, so the ever and always within at the distance 0 are the ever and
   * always equality, which decide a meeting where the doubles of the ends
   * prove it (#tgeogpointsegm_meet) */
  if (dist == 0.0 && temp1->temptype == T_TGEOGPOINT &&
      temp2->temptype == T_TGEOGPOINT)
    return ever ? ever_eq_tgeo_tgeo(temp1, temp2) :
      always_eq_tgeo_tgeo(temp1, temp2);

  /* Fill the lifted structure */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  geo_dwithin_lfinfo(temp1->flags, temp2->flags, dist, spheroid, &lfinfo);
  /* A temporal point carries a point at every instant, #tpointinst_make
   * refusing an empty one and any other type, so the pair is answered by the
   * exact sign of #point_within_distance_sign rather than by the generic
   * any-geometry entry */
  if (tpoint_type(temp1->temptype) && tpoint_type(temp2->temptype))
    lfinfo.func = pt_dwithin_fn(temp1->flags, temp2->flags);
  lfinfo.argtype[0] = lfinfo.argtype[1] = temp1->temptype;
  lfinfo.restype = T_TFLOAT;
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = MEOS_FLAGS_LINEAR_INTERP(temp1->flags) ||
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
  lfinfo.ever = ever;
  lfinfo.tpfn_temp = tpoint_type(temp1->temptype) ?
    &tpointsegm_tdwithin_turnpt : NULL;
  return eafunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/**
 * @ingroup meos_internal_geo_spatial_rel_ever
 * @brief Return 1 if two temporal geos are ever/always within a distance,
 * 0 if not, -1 on error or if the temporal geos do not intersect on time
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_dwithin_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, double dist,
  bool spheroid, bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_tgeo(temp1, temp2) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return -1;
  return ea_dwithin_tgeo_tgeo_intl(temp1, temp2, dist, spheroid, ever);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if two temporal geos are ever within a distance,
 * 0 if not, -1 on error or if they do not intersect on time
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #stbox_area reads it
 * @csqlfn #Edwithin_tgeo_tgeo(), #Edwithin_tpose_tpose(),
 * #Edwithin_tquadbin_tquadbin(), #Edwithin_tnpoint_tnpoint(),
 * #Edwithin_tposechain_tposechain()
 * #Edwithin_th3index_th3index(), #Edwithin_ts2cell_ts2cell()
 * @errval -1
 */
int
edwithin_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, double dist,
  bool spheroid)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tgeo_tgeo(temp1, temp2, dist, spheroid, EVER);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return 1 if two temporal geos are always within a distance,
 * 0 if not, -1 on error or if they do not intersect on time
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #stbox_area reads it
 * @csqlfn #Adwithin_tgeo_tgeo()
 * @errval -1
 */
int
adwithin_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, double dist,
  bool spheroid)
{
  if (! ensure_finite(dist))
    return -1;
  return ea_dwithin_tgeo_tgeo(temp1, temp2, dist, spheroid, ALWAYS);
}

/*****************************************************************************
 * Set-set spatial join
 *
 * Generalisation of the scalar ever/always/temporal spatial relationships to
 * two arrays of temporal geos, resolving the pruned N x M cross product inside
 * a single call.  Every input's STBox is materialised once and used as a cheap
 * bounding-box prefilter (always sound, independent of any index) so that the
 * exact per-pair predicate runs only on the surviving candidate pairs.  The
 * result is the set of qualifying (i, j) indexes into the input arrays,
 * mirroring #Mindistance_tgeoarr_tgeoarr().
 *****************************************************************************/

/**
 * @brief Return true if the spatial extents of two spatiotemporal boxes
 * overlap, ignoring the time dimension
 */
static bool
stbox_overlaps_space(const STBox *box1, const STBox *box2)
{
  if (box1->xmin > box2->xmax || box2->xmin > box1->xmax ||
      box1->ymin > box2->ymax || box2->ymin > box1->ymax)
    return false;
  if (MEOS_FLAGS_GET_Z(box1->flags) && MEOS_FLAGS_GET_Z(box2->flags) &&
      (box1->zmin > box2->zmax || box2->zmin > box1->zmax))
    return false;
  return true;
}

/**
 * @brief Return true if the spatial extents of two spatiotemporal boxes are
 * within a distance, ignoring the time dimension
 * @details Equivalent to expanding the first box by @p dist in every spatial
 * dimension and testing spatial overlap; a sound lower-bound prefilter for the
 * within-distance relationships in the planar (non-geodetic) case.
 */
static bool
stbox_within_dist_space(const STBox *box1, const STBox *box2, double dist)
{
  if (box1->xmin - dist > box2->xmax || box2->xmin - dist > box1->xmax ||
      box1->ymin - dist > box2->ymax || box2->ymin - dist > box1->ymax)
    return false;
  if (MEOS_FLAGS_GET_Z(box1->flags) && MEOS_FLAGS_GET_Z(box2->flags) &&
      (box1->zmin - dist > box2->zmax || box2->zmin - dist > box1->zmax))
    return false;
  return true;
}

/**
 * @brief Comparison function sorting index pairs lexicographically
 */
static int
pair_cmp(const void *a, const void *b)
{
  const int *pa = (const int *) a, *pb = (const int *) b;
  if (pa[0] != pb[0])
    return (pa[0] > pb[0]) - (pa[0] < pb[0]);
  return (pa[1] > pb[1]) - (pa[1] < pb[1]);
}

/**
 * @brief Return the index pairs whose boxes overlap, in lexicographic order
 * @details Indexes both sides and joins the two trees, so the pairs whose
 * boxes are apart are never visited. The pairs are sorted so that the caller
 * reports them in the order the pairwise comparison would.
 * @param[in] bb1,bb2 Bounding boxes of the two sides
 * @param[in] count1,count2 Number of boxes
 * @param[out] npairs Number of pairs found
 * @return Flattened array of @p npairs index pairs, or NULL when none overlap
 */
static int *
setset_box_pairs(const STBox *bb1, int count1, const STBox *bb2, int count2,
  int *npairs)
{
  RTree *rtree1 = rtree_create_stbox();
  RTree *rtree2 = rtree_create_stbox();
  for (int i = 0; i < count1; i++)
    rtree_insert(rtree1, (void *) &bb1[i], i);
  for (int j = 0; j < count2; j++)
    rtree_insert(rtree2, (void *) &bb2[j], j);

  MeosArray *found = index_result_create();
  int n = rtree_join(rtree1, rtree2, INDEX_OVERLAPS, found);
  int *result = NULL;
  if (n > 0)
  {
    result = palloc((size_t) n * 2 * sizeof(int));
    /* The ids are the segment positions inserted above, so they are bounded by
     * count1/count2 and the narrowing back to int is exact */
    for (int k = 0; k < 2 * n; k++)
      result[k] = (int) INDEX_RESULT_ID_N(found, k);
    qsort(result, (size_t) n, 2 * sizeof(int), pair_cmp);
  }
  meos_array_destroy(found);
  rtree_free(rtree1); rtree_free(rtree2);
  *npairs = n;
  return result;
}

/**
 * @brief Validate two arrays of temporal geos and materialise their STBoxes
 * @details Ensures both arrays are non-empty and that every element is a
 * non-NULL temporal geo sharing the SRID, dimensionality, and geodetic flag of
 * the first element of the first array.
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] bb1,bb2 Materialised STBoxes (allocated on success)
 * @return True on success, false on any validation failure
 */
static bool
tgeoarr_tgeoarr_init(const Temporal **arr1, int count1, const Temporal **arr2,
  int count2, STBox **bb1, STBox **bb2)
{
  if (count1 <= 0 || count2 <= 0)
    return false;
  for (int i = 0; i < count1; i++)
    VALIDATE_TGEO(arr1[i], false);
  for (int j = 0; j < count2; j++)
    VALIDATE_TGEO(arr2[j], false);
  int32_t srid = tspatial_srid(arr1[0]);
  int16 flags = arr1[0]->flags;
  for (int i = 1; i < count1; i++)
    if (! ensure_same_srid(tspatial_srid(arr1[i]), srid) ||
        ! ensure_same_dimensionality(arr1[i]->flags, flags) ||
        ! ensure_same_geodetic(arr1[i]->flags, flags))
      return false;
  for (int j = 0; j < count2; j++)
    if (! ensure_same_srid(tspatial_srid(arr2[j]), srid) ||
        ! ensure_same_dimensionality(arr2[j]->flags, arr2[0]->flags) ||
        ! ensure_same_geodetic(arr2[j]->flags, flags))
      return false;
  STBox *boxes1 = palloc(count1 * sizeof(STBox));
  STBox *boxes2 = palloc(count2 * sizeof(STBox));
  for (int i = 0; i < count1; i++) tspatial_set_stbox(arr1[i], &boxes1[i]);
  for (int j = 0; j < count2; j++) tspatial_set_stbox(arr2[j], &boxes2[j]);
  *bb1 = boxes1; *bb2 = boxes2;
  return true;
}

/*
 * The ever/always set-set predicates supported by the generic driver below.
 * The within-distance predicates carry a distance; the disjoint predicates
 * derive from intersection by negation (a pair whose spatial extents are
 * disjoint while their time extents overlap is disjoint and is returned
 * without the exact test).
 */
typedef enum
{
  SS_EDWITHIN, SS_ADWITHIN,
  SS_EINTERSECTS, SS_AINTERSECTS,
  SS_ETOUCHES, SS_ATOUCHES,
  SS_ECONTAINS, SS_ACONTAINS,
  SS_ECOVERS, SS_ACOVERS,
  SS_EDISJOINT, SS_ADISJOINT,
} SetSetEAPred;

/* Least number of pairs for which indexing both sides costs less than
 * comparing every pair of boxes. Building the two trees is linear in the
 * number of boxes while the comparison is quadratic, so the two meet a little
 * over ten thousand pairs; the value sits above that, since below it the
 * comparison is a few milliseconds either way. */
#define SETSET_INDEX_MIN_PAIRS 100000.0

/**
 * @brief Return the exact ever/always relationship of a pair
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] dist Distance, for the within-distance relationships
 * @param[in] spheroid True when measuring on the spheroid, for the
 * within-distance relationships over geographies, as #ea_dwithin_tgeo_tgeo
 * reads it
 * @param[in] pred Relationship to apply
 * @return 1 when the pair satisfies it, 0 when it does not, -1 on error
 */
static int
setset_ea_exact(const Temporal *temp1, const Temporal *temp2, double dist,
  bool spheroid, SetSetEAPred pred)
{
  switch (pred)
  {
    case SS_EDWITHIN:
      return ea_dwithin_tgeo_tgeo_intl(temp1, temp2, dist, spheroid, EVER);
    case SS_ADWITHIN:
      return ea_dwithin_tgeo_tgeo_intl(temp1, temp2, dist, spheroid, ALWAYS);
    case SS_EINTERSECTS:
      return ea_intersects_tgeo_tgeo_intl(temp1, temp2, EVER);
    case SS_AINTERSECTS:
      return ea_intersects_tgeo_tgeo_intl(temp1, temp2, ALWAYS);
    case SS_ETOUCHES:
      return ea_touches_tgeo_tgeo_intl(temp1, temp2, EVER);
    case SS_ATOUCHES:
      return ea_touches_tgeo_tgeo_intl(temp1, temp2, ALWAYS);
    case SS_ECONTAINS:
      return ea_contains_tgeo_tgeo(temp1, temp2, EVER);
    case SS_ACONTAINS:
      return ea_contains_tgeo_tgeo(temp1, temp2, ALWAYS);
    case SS_ECOVERS:
      return ea_covers_tgeo_tgeo(temp1, temp2, EVER);
    case SS_ACOVERS:
      return ea_covers_tgeo_tgeo(temp1, temp2, ALWAYS);
    case SS_EDISJOINT:
      /* Ever disjoint is the negation of always intersects */
      return INVERT_RESULT(ea_intersects_tgeo_tgeo_intl(temp1, temp2, ALWAYS));
    default: /* SS_ADISJOINT: always disjoint is the negation of ever
      intersects */
      return INVERT_RESULT(ea_intersects_tgeo_tgeo_intl(temp1, temp2, EVER));
  }
}

/**
 * @brief Run an ever/always set-set relationship over the pairs an index
 * reports, rather than over every pair
 * @details The relationships divide by what their bounding boxes decide:
 * - the within-distance relationships need the pairs whose boxes are closer
 *   than the distance, which is the overlap of the boxes of the first side
 *   grown by it;
 * - intersects, touches, contains and covers need the pairs whose boxes
 *   overlap, since boxes apart can neither intersect, touch, contain nor
 *   cover;
 * - the disjoint relationships report every pair sharing time whose boxes are
 *   apart in space without an exact test, and test only the pairs whose boxes
 *   overlap, so they need the pairs overlapping in time and the pairs
 *   overlapping in space as a subset of them.
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements
 * @param[in] bb1,bb2 Their bounding boxes
 * @param[in] dist Distance, for the within-distance relationships
 * @param[in] spheroid True when measuring on the spheroid, passed on to
 * #setset_ea_exact
 * @param[in] pred Relationship to apply
 * @param[in] is_dwithin,is_disjoint Class of @p pred
 * @param[out] count Number of pairs reported
 * @return Flattened array of @p count index pairs, or NULL when none qualify
 */
static int *
setset_ea_pairs_indexed(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, const STBox *bb1, const STBox *bb2,
  double dist, bool spheroid, SetSetEAPred pred, bool is_dwithin, int *count)
{
  /* The within-distance relationships compare the boxes of the first side
   * grown by the distance, which is what their prefilter tests */
  STBox *grown = NULL;
  const STBox *probe = bb1;
  if (is_dwithin)
  {
    grown = palloc((size_t) count1 * sizeof(STBox));
    for (int i = 0; i < count1; i++)
    {
      grown[i] = bb1[i];
      grown[i].xmin -= dist; grown[i].xmax += dist;
      grown[i].ymin -= dist; grown[i].ymax += dist;
      if (MEOS_FLAGS_GET_Z(grown[i].flags))
      {
        grown[i].zmin -= dist; grown[i].zmax += dist;
      }
    }
    probe = grown;
  }

  int nbox;
  int *boxpairs = setset_box_pairs(probe, count1, bb2, count2, &nbox);
  if (grown)
    pfree(grown);

  /* Only the pairs whose boxes qualify can satisfy the relationship */
  if (nbox == 0)
  {
    *count = 0;
    return NULL;
  }
  int *result = palloc((size_t) nbox * 2 * sizeof(int));
  int nres = 0;
  for (int k = 0; k < nbox; k++)
  {
    int i = boxpairs[2 * k], j = boxpairs[2 * k + 1];
    if (setset_ea_exact(arr1[i], arr2[j], dist, spheroid, pred) == 1)
    {
      result[2 * nres] = i; result[2 * nres + 1] = j; nres++;
    }
  }
  pfree(boxpairs);

  *count = nres;
  if (nres == 0)
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @brief Generic ever/always set-set spatial join driver
 * @details Runs the exact per-pair predicate selected by @p pred only on the
 * pairs that survive a temporal-overlap prefilter and a predicate-specific
 * spatial bounding-box prefilter (planar case only):
 * - within-distance predicates skip pairs whose boxes are farther than the
 *   distance apart;
 * - intersects, touches, contains and covers predicates skip pairs whose
 *   boxes are spatially disjoint (they can never intersect, touch, contain
 *   or cover);
 * - disjoint predicates return pairs whose boxes are spatially disjoint
 *   without the exact test (they are always disjoint) and run the exact test
 *   only on the pairs whose boxes overlap in space.
 * Pairs whose time extents do not overlap are excluded, matching the scalar
 * predicates. The model of the earth @p spheroid is passed on to
 * #setset_ea_exact.
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 */
static int *
setset_ea_pairs(const Temporal **arr1, int count1, const Temporal **arr2,
  int count2, double dist, bool spheroid, SetSetEAPred pred, int *count)
{
  STBox *bb1, *bb2;
  if (! tgeoarr_tgeoarr_init(arr1, count1, arr2, count2, &bb1, &bb2))
    return NULL;
  /* Operands of different dimensions read the dimensions both have */
  const Temporal **a1, **a2;
  Temporal **flat = tgeoarr_tgeoarr_common_dims(arr1, count1, arr2, count2, &a1,
    &a2);
  if (! a1 || ! a2)
  {
    pfree(bb1); pfree(bb2);
    *count = 0;
    return NULL;
  }
  if (flat)
  {
    pfree(bb1); pfree(bb2);
    int *res = setset_ea_pairs(a1, count1, a2, count2, dist, spheroid, pred, count);
    int nflat = (a1 == (const Temporal **) flat) ? count1 : count2;
    for (int i = 0; i < nflat; i++)
      pfree(flat[i]);
    pfree(flat);
    return res;
  }
  /* Contains and covers are planar and two-dimensional, as their scalar
   * forms are; every element shares the flags of the first, so one test
   * answers for every pair */
  if ((pred == SS_ECONTAINS || pred == SS_ACONTAINS ||
       pred == SS_ECOVERS || pred == SS_ACOVERS) &&
      (! ensure_not_geodetic(arr1[0]->flags) ||
       ! ensure_has_not_Z(arr1[0]->temptype, arr1[0]->flags)))
  {
    pfree(bb1); pfree(bb2);
    return NULL;
  }
  /* Touches is planar and two-dimensional on both sides and the distance is
   * not negative, as their scalar forms ensure; the pairs below are read by
   * the internal twins, which test nothing */
  if (((pred == SS_ETOUCHES || pred == SS_ATOUCHES) &&
       (! ensure_not_geodetic(arr1[0]->flags) ||
        ! ensure_has_not_Z(arr1[0]->temptype, arr1[0]->flags) ||
        ! ensure_has_not_Z(arr2[0]->temptype, arr2[0]->flags))) ||
      ((pred == SS_EDWITHIN || pred == SS_ADWITHIN) &&
       ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8)))
  {
    pfree(bb1); pfree(bb2);
    return NULL;
  }
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(arr1[0]->flags);
  bool is_dwithin = (pred == SS_EDWITHIN || pred == SS_ADWITHIN);
  bool is_disjoint = (pred == SS_EDISJOINT || pred == SS_ADISJOINT);
  /* Above this many pairs, indexing both sides and joining the trees reads
   * fewer boxes than comparing every pair, and the answer is sized from the
   * pairs that survive rather than from the number of pairs there could be.
   *
   * The geodetic case has no spatial prefilter to index. The disjoint
   * relationships keep the comparison as well: they report the pairs sharing
   * time whose boxes are apart, which is most of the pairs sharing time, and
   * ordering that many pairs costs more than the comparison it replaces. */
  if (! geodetic && ! is_disjoint &&
      (double) count1 * (double) count2 >= SETSET_INDEX_MIN_PAIRS)
  {
    int *res = setset_ea_pairs_indexed(arr1, count1, arr2, count2, bb1, bb2,
      dist, spheroid, pred, is_dwithin, count);
    pfree(bb1); pfree(bb2);
    return res;
  }

  int *result = palloc((size_t) count1 * count2 * 2 * sizeof(int));
  int nres = 0;
  for (int i = 0; i < count1; i++)
    for (int j = 0; j < count2; j++)
    {
      /* No common time → the scalar predicate is false or undefined */
      if (! overlaps_span_span(&bb1[i].period, &bb2[j].period))
        continue;
      if (! geodetic)
      {
        if (is_dwithin && ! stbox_within_dist_space(&bb1[i], &bb2[j], dist))
          continue;
        else if (is_disjoint && ! stbox_overlaps_space(&bb1[i], &bb2[j]))
        {
          /* Spatially disjoint while overlapping on time → disjoint */
          result[2 * nres] = i; result[2 * nres + 1] = j; nres++;
          continue;
        }
        else if (! is_dwithin && ! is_disjoint &&
          ! stbox_overlaps_space(&bb1[i], &bb2[j]))
          continue;
      }
      int r = setset_ea_exact(arr1[i], arr2[j], dist, spheroid, pred);
      if (r == 1)
      {
        result[2 * nres] = i; result[2 * nres + 1] = j; nres++;
      }
    }
  pfree(bb1); pfree(bb2);
  *count = nres;
  if (nres == 0) { pfree(result); return NULL; }
  return result;
}

/* The temporal set-set predicates supported by the generic driver below */
typedef enum
{
  SS_TDWITHIN, SS_TINTERSECTS, SS_TTOUCHES, SS_TCONTAINS, SS_TCOVERS,
  SS_TDISJOINT,
} SetSetTPred;

/**
 * @brief Generic temporal set-set spatial join driver
 * @details Runs the exact temporal predicate selected by @p pred only on the
 * pairs that survive a temporal-overlap prefilter and, where sound, a spatial
 * bounding-box prefilter (planar case only); a pair is returned only when the
 * temporal boolean is true at some instant, together with the periods during
 * which it holds.  The disjoint predicate uses only the temporal-overlap
 * prefilter, since spatially disjoint pairs are disjoint and must be tested.
 * The model of the earth @p spheroid is passed on to #tdwithin_tgeo_tgeo.
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 */
static int *
setset_t_pairs(const Temporal **arr1, int count1, const Temporal **arr2,
  int count2, double dist, bool spheroid, SetSetTPred pred, int *count,
  SpanSet ***periods)
{
  STBox *bb1, *bb2;
  if (! tgeoarr_tgeoarr_init(arr1, count1, arr2, count2, &bb1, &bb2))
    return NULL;
  /* Operands of different dimensions read the dimensions both have */
  const Temporal **a1, **a2;
  Temporal **flat = tgeoarr_tgeoarr_common_dims(arr1, count1, arr2, count2, &a1,
    &a2);
  if (! a1 || ! a2)
  {
    pfree(bb1); pfree(bb2);
    *count = 0;
    return NULL;
  }
  if (flat)
  {
    pfree(bb1); pfree(bb2);
    int *res = setset_t_pairs(a1, count1, a2, count2, dist, spheroid, pred, count, periods);
    int nflat = (a1 == (const Temporal **) flat) ? count1 : count2;
    for (int i = 0; i < nflat; i++)
      pfree(flat[i]);
    pfree(flat);
    return res;
  }
  /* Contains and covers are planar and two-dimensional, as their scalar
   * forms are; every element shares the flags of the first, so one test
   * answers for every pair */
  if ((pred == SS_TCONTAINS || pred == SS_TCOVERS) &&
      (! ensure_not_geodetic(arr1[0]->flags) ||
       ! ensure_has_not_Z(arr1[0]->temptype, arr1[0]->flags)))
  {
    pfree(bb1); pfree(bb2);
    return NULL;
  }
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(arr1[0]->flags);
  int *result = palloc((size_t) count1 * count2 * 2 * sizeof(int));
  SpanSet **ss = palloc((size_t) count1 * count2 * sizeof(SpanSet *));
  int nres = 0;
  for (int i = 0; i < count1; i++)
    for (int j = 0; j < count2; j++)
    {
      if (! overlaps_span_span(&bb1[i].period, &bb2[j].period))
        continue;
      if (! geodetic)
      {
        if (pred == SS_TDWITHIN &&
            ! stbox_within_dist_space(&bb1[i], &bb2[j], dist))
          continue;
        else if ((pred == SS_TINTERSECTS || pred == SS_TTOUCHES ||
            pred == SS_TCONTAINS || pred == SS_TCOVERS) &&
          ! stbox_overlaps_space(&bb1[i], &bb2[j]))
          continue;
      }
      Temporal *t;
      switch (pred)
      {
        case SS_TDWITHIN:
          t = tdwithin_tgeo_tgeo(arr1[i], arr2[j], dist, spheroid); break;
        case SS_TINTERSECTS:
          t = tintersects_tgeo_tgeo(arr1[i], arr2[j]); break;
        case SS_TTOUCHES:
          t = ttouches_tgeo_tgeo(arr1[i], arr2[j]); break;
        case SS_TCONTAINS:
          t = tcontains_tgeo_tgeo(arr1[i], arr2[j]); break;
        case SS_TCOVERS:
          t = tcovers_tgeo_tgeo(arr1[i], arr2[j]); break;
        default: /* SS_TDISJOINT */
          t = tdisjoint_tgeo_tgeo(arr1[i], arr2[j]); break;
      }
      if (! t)
        continue;
      SpanSet *when = tbool_when_true(t);
      pfree(t);
      if (! when)
        continue;
      result[2 * nres] = i; result[2 * nres + 1] = j;
      ss[nres] = when; nres++;
    }
  pfree(bb1); pfree(bb2);
  *count = nres;
  if (nres == 0) { pfree(result); pfree(ss); return NULL; }
  *periods = ss;
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that are ever
 * within a distance
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #edwithin_tgeo_tgeo reads it
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Edwithin_tgeoarr_tgeoarr()
 */
int *
edwithin_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, double dist, bool spheroid, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  if (! ensure_finite(dist))
    return NULL;
  return setset_ea_pairs(arr1, count1, arr2, count2, dist, spheroid,
    SS_EDWITHIN, count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that are always
 * within a distance
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #adwithin_tgeo_tgeo reads it
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Adwithin_tgeoarr_tgeoarr()
 */
int *
adwithin_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, double dist, bool spheroid, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  if (! ensure_finite(dist))
    return NULL;
  return setset_ea_pairs(arr1, count1, arr2, count2, dist, spheroid,
    SS_ADWITHIN, count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that ever
 * intersect
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Eintersects_tgeoarr_tgeoarr()
 */
int *
eintersects_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_EINTERSECTS,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that always
 * intersect
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Aintersects_tgeoarr_tgeoarr()
 */
int *
aintersects_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_AINTERSECTS,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that ever touch
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Etouches_tgeoarr_tgeoarr()
 */
int *
etouches_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_ETOUCHES,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that always
 * touch
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Atouches_tgeoarr_tgeoarr()
 */
int *
atouches_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_ATOUCHES,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geometries such
 * that the first element ever contains the second one
 * @details The array form of #econtains_tgeo_tgeo, as
 * #etouches_tgeoarr_tgeoarr is that of #etouches_tgeo_tgeo
 * @param[in] arr1,arr2 Arrays of temporal geometries
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Econtains_tgeoarr_tgeoarr()
 */
int *
econtains_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_ECONTAINS,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geometries such
 * that the first element always contains the second one
 * @details The array form of #acontains_tgeo_tgeo, as
 * #atouches_tgeoarr_tgeoarr is that of #atouches_tgeo_tgeo
 * @param[in] arr1,arr2 Arrays of temporal geometries
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Acontains_tgeoarr_tgeoarr()
 */
int *
acontains_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_ACONTAINS,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geometries such
 * that the first element ever covers the second one
 * @details The array form of #ecovers_tgeo_tgeo, as
 * #etouches_tgeoarr_tgeoarr is that of #etouches_tgeo_tgeo
 * @param[in] arr1,arr2 Arrays of temporal geometries
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Ecovers_tgeoarr_tgeoarr()
 */
int *
ecovers_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_ECOVERS,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geometries such
 * that the first element always covers the second one
 * @details The array form of #acovers_tgeo_tgeo, as
 * #atouches_tgeoarr_tgeoarr is that of #atouches_tgeo_tgeo
 * @param[in] arr1,arr2 Arrays of temporal geometries
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Acovers_tgeoarr_tgeoarr()
 */
int *
acovers_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_ACOVERS,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that are ever
 * disjoint
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Edisjoint_tgeoarr_tgeoarr()
 */
int *
edisjoint_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_EDISJOINT,
    count);
}

/**
 * @ingroup meos_geo_rel_ever
 * @brief Return the index pairs of two arrays of temporal geos that are always
 * disjoint
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Adisjoint_tgeoarr_tgeoarr()
 */
int *
adisjoint_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  return setset_ea_pairs(arr1, count1, arr2, count2, 0.0, true, SS_ADISJOINT,
    count);
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return the index pairs of two arrays of temporal geos that are ever
 * within a distance together with the periods during which they are
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #tdwithin_tgeo_tgeo reads it
 * @param[out] count Number of resulting index pairs
 * @param[out] periods Spansets of the times when each resulting pair holds
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Tdwithin_tgeoarr_tgeoarr()
 */
int *
tdwithin_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, double dist, bool spheroid, int *count,
  SpanSet ***periods)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  VALIDATE_NOT_NULL(periods, NULL);
  if (! ensure_finite(dist))
    return NULL;
  return setset_t_pairs(arr1, count1, arr2, count2, dist, spheroid,
    SS_TDWITHIN, count, periods);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return the index pairs of two arrays of temporal geos that ever
 * intersect together with the periods during which they do
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @param[out] periods Spansets of the times when each resulting pair holds
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Tintersects_tgeoarr_tgeoarr()
 */
int *
tintersects_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count, SpanSet ***periods)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  VALIDATE_NOT_NULL(periods, NULL);
  return setset_t_pairs(arr1, count1, arr2, count2, 0.0, true, SS_TINTERSECTS,
    count, periods);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return the index pairs of two arrays of temporal geos that ever touch
 * together with the periods during which they do
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @param[out] periods Spansets of the times when each resulting pair holds
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Ttouches_tgeoarr_tgeoarr()
 */
int *
ttouches_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count, SpanSet ***periods)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  VALIDATE_NOT_NULL(periods, NULL);
  return setset_t_pairs(arr1, count1, arr2, count2, 0.0, true, SS_TTOUCHES,
    count, periods);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return the index pairs of two arrays of temporal geometries such
 * that the first element ever contains the second one together with the
 * periods during which it does
 * @details The array form of #tcontains_tgeo_tgeo, as
 * #ttouches_tgeoarr_tgeoarr is that of #ttouches_tgeo_tgeo
 * @param[in] arr1,arr2 Arrays of temporal geometries
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @param[out] periods Spansets of the times when each resulting pair holds
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Tcontains_tgeoarr_tgeoarr()
 */
int *
tcontains_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count, SpanSet ***periods)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  VALIDATE_NOT_NULL(periods, NULL);
  return setset_t_pairs(arr1, count1, arr2, count2, 0.0, true, SS_TCONTAINS,
    count, periods);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return the index pairs of two arrays of temporal geometries such
 * that the first element ever covers the second one together with the
 * periods during which it does
 * @details The array form of #tcovers_tgeo_tgeo, as
 * #ttouches_tgeoarr_tgeoarr is that of #ttouches_tgeo_tgeo
 * @param[in] arr1,arr2 Arrays of temporal geometries
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @param[out] periods Spansets of the times when each resulting pair holds
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Tcovers_tgeoarr_tgeoarr()
 */
int *
tcovers_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count, SpanSet ***periods)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  VALIDATE_NOT_NULL(periods, NULL);
  return setset_t_pairs(arr1, count1, arr2, count2, 0.0, true, SS_TCOVERS,
    count, periods);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return the index pairs of two arrays of temporal geos that are ever
 * disjoint together with the periods during which they are
 * @param[in] arr1,arr2 Arrays of temporal geos
 * @param[in] count1,count2 Number of elements in the arrays
 * @param[out] count Number of resulting index pairs
 * @param[out] periods Spansets of the times when each resulting pair holds
 * @return Flattened array of @p count index pairs `[i0, j0, i1, j1, ...]`, or
 * NULL on validation failure or when no pair qualifies
 * @csqlfn #Tdisjoint_tgeoarr_tgeoarr()
 */
int *
tdisjoint_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, int *count, SpanSet ***periods)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(arr1, NULL); VALIDATE_NOT_NULL(arr2, NULL);
  VALIDATE_NOT_NULL(periods, NULL);
  return setset_t_pairs(arr1, count1, arr2, count2, 0.0, true, SS_TDISJOINT,
    count, periods);
}

/*****************************************************************************/
