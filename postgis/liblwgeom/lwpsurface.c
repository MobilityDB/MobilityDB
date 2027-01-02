/**********************************************************************
 *
 * PostGIS - Spatial Types for PostgreSQL
 * http://postgis.net
 *
 * PostGIS is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * PostGIS is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with PostGIS.  If not, see <http://www.gnu.org/licenses/>.
 *
 **********************************************************************
 *
 * Copyright (C) 2001-2006 Refractions Research Inc.
 *
 **********************************************************************/


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "liblwgeom_internal.h"
#include "lwgeom_log.h"


LWPSURFACE* lwpsurface_add_lwpoly(LWPSURFACE *mobj, const LWPOLY *obj)
{
	return (LWPSURFACE*)lwcollection_add_lwgeom((LWCOLLECTION*)mobj, (LWGEOM*)obj);
}


void lwpsurface_free(LWPSURFACE *psurf)
{
	uint32_t i;
	if ( ! psurf ) return;
	if ( psurf->bbox )
		lwfree(psurf->bbox);

	for ( i = 0; i < psurf->ngeoms; i++ )
		if ( psurf->geoms && psurf->geoms[i] )
			lwpoly_free(psurf->geoms[i]);

	if ( psurf->geoms )
		lwfree(psurf->geoms);

	lwfree(psurf);
}


void printLWPSURFACE(LWPSURFACE *psurf)
{
	uint32_t i, j;
	LWPOLY *patch;

	if (psurf->type != POLYHEDRALSURFACETYPE)
	{
		lwerror("printLWPSURFACE called with something else than a POLYHEDRALSURFACE");
		return; /* MEOS */
	}

	lwnotice("LWPSURFACE {");
	lwnotice("    ndims = %i", (int)FLAGS_NDIMS(psurf->flags));
	lwnotice("    SRID = %i", (int)psurf->srid);
	lwnotice("    ngeoms = %i", (int)psurf->ngeoms);

	for (i=0; i<psurf->ngeoms; i++)
	{
		patch = (LWPOLY *) psurf->geoms[i];
		for (j=0; j<patch->nrings; j++)
		{
			lwnotice("    RING # %i :",j);
			printPA(patch->rings[j]);
		}
	}
	lwnotice("}");
}




/* An edge of a face, its lower end point first */
typedef struct
{
	double c[6];
	uint32_t face;
} surface_arc;

/* Order two edges by their end points, 0 where they are the same */
static int
surface_arc_cmp_ends(const surface_arc *a, const surface_arc *b)
{
	for (int i = 0; i < 6; i++)
	{
		if (a->c[i] < b->c[i]) return -1;
		if (a->c[i] > b->c[i]) return 1;
	}
	return 0;
}

static int
surface_arc_cmp(const void *pa, const void *pb)
{
	const surface_arc *a = (const surface_arc *) pa;
	const surface_arc *b = (const surface_arc *) pb;
	int cmp = surface_arc_cmp_ends(a, b);
	return cmp ? cmp : (a->face > b->face) - (a->face < b->face);
}

/**
 * Return true if the faces of a surface in 3D, given by the point arrays of
 * the rings of each one, meet two by two along every edge, those of the holes
 * of a face included. The geometry is supposed to be valid.
 */
static int
surface_rings_are_closed(POINTARRAY **rings, const uint32_t *faces,
	uint32_t nrings, uint32_t nfaces)
{
	size_t narcs = 0, n = 0;
	int result = LW_FALSE;
	surface_arc *arcs;

	/* The maximum number of edges, reached when none is shared */
	for (uint32_t i = 0; i < nrings; i++)
		narcs += rings[i]->npoints;
	if (! narcs) return LW_FALSE;

	arcs = lwalloc(sizeof(surface_arc) * narcs);
	for (uint32_t i = 0; i < nrings; i++)
	{
		for (uint32_t j = 1; j < rings[i]->npoints; j++)
		{
			POINT4D p, q;
			int cmp;
			getPoint4d_p(rings[i], j - 1, &p);
			getPoint4d_p(rings[i], j, &q);
			/* A face through a point that is not finite bounds nothing */
			if (! isfinite(p.x) || ! isfinite(p.y) || ! isfinite(p.z) ||
				! isfinite(q.x) || ! isfinite(q.y) || ! isfinite(q.z))
				goto done;
			cmp = p.x != q.x ? (p.x < q.x ? -1 : 1) :
				p.y != q.y ? (p.y < q.y ? -1 : 1) :
				p.z != q.z ? (p.z < q.z ? -1 : 1) : 0;
			/* remove redundant points if any */
			if (! cmp) continue;
			if (cmp > 0)
			{
				POINT4D tmp = p;
				p = q;
				q = tmp;
			}
			arcs[n].c[0] = p.x; arcs[n].c[1] = p.y; arcs[n].c[2] = p.z;
			arcs[n].c[3] = q.x; arcs[n].c[4] = q.y; arcs[n].c[5] = q.z;
			arcs[n++].face = faces[i];
		}
	}

	/* The surface is closed if each edge is shared by exactly 2 faces, so the
	 * sorted edges are equal two by two, and different from one pair to the next */
	if (! n || n % 2 || n / 2 < nfaces) goto done;
	qsort(arcs, n, sizeof(surface_arc), surface_arc_cmp);
	for (size_t i = 0; i < n; i += 2)
	{
		const surface_arc *a = &arcs[i];
		if (surface_arc_cmp_ends(&a[0], &a[1]) || a[0].face == a[1].face)
			goto done;
		if (i + 2 < n && ! surface_arc_cmp_ends(&a[1], &a[2])) goto done;
	}
	result = LW_TRUE;

done:
	lwfree(arcs);
	return result;
}

int lwpsurface_is_closed(const LWPSURFACE *psurface)
{
	uint32_t nrings = 0, n = 0;
	POINTARRAY **rings;
	uint32_t *faces;
	int result;

	/* If surface is not 3D, it's can't be closed */
	if (!FLAGS_GET_Z(psurface->flags)) return 0;

	/* If surface is less than 4 faces hard to be closed too */
	if (psurface->ngeoms < 4) return 0;

	for (uint32_t i = 0; i < psurface->ngeoms; i++)
	{
		/* A face with no ring bounds nothing */
		if (lwpoly_is_empty(psurface->geoms[i])) return 0;
		nrings += psurface->geoms[i]->nrings;
	}

	rings = lwalloc(sizeof(POINTARRAY *) * nrings);
	faces = lwalloc(sizeof(uint32_t) * nrings);
	for (uint32_t i = 0; i < psurface->ngeoms; i++)
	{
		for (uint32_t j = 0; j < psurface->geoms[i]->nrings; j++)
		{
			rings[n] = psurface->geoms[i]->rings[j];
			faces[n++] = i;
		}
	}
	result = surface_rings_are_closed(rings, faces, nrings, psurface->ngeoms);
	lwfree(rings);
	lwfree(faces);
	return result;
}

int lwtin_is_closed(const LWTIN *tin)
{
	POINTARRAY **rings;
	uint32_t *faces;
	int result;

	/* If surface is not 3D, it's can't be closed */
	if (!FLAGS_GET_Z(tin->flags) || ! tin->ngeoms) return 0;

	rings = lwalloc(sizeof(POINTARRAY *) * tin->ngeoms);
	faces = lwalloc(sizeof(uint32_t) * tin->ngeoms);
	for (uint32_t i = 0; i < tin->ngeoms; i++)
	{
		/* A face with no ring bounds nothing */
		if (lwtriangle_is_empty(tin->geoms[i]))
		{
			lwfree(rings);
			lwfree(faces);
			return 0;
		}
		rings[i] = tin->geoms[i]->points;
		faces[i] = i;
	}
	result = surface_rings_are_closed(rings, faces, tin->ngeoms, tin->ngeoms);
	lwfree(rings);
	lwfree(faces);
	return result;
}
