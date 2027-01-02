-- Oriented envelope and convex hull
-- Both are placed on the vertices of a geometry whose every edge is a segment,
-- which for such a geometry are the whole of it
-------------------------------------------------------------------------------

-- The envelope of a point is that point, of two points the segment they span
SELECT ST_AsText(round(orientedEnvelope(geometry 'Point(1 2)'), 6));
SELECT ST_AsText(round(orientedEnvelope(geometry 'Linestring(0 0,10 0)'), 6));

-- A rectangle is its own envelope, whatever angle it is written at
SELECT ST_AsText(round(orientedEnvelope(geometry 'Polygon((0 0,10 0,10 5,0 5,0 0))'), 6));
SELECT ST_AsText(round(orientedEnvelope(geometry 'Polygon((0 0,3 4,-1 7,-4 3,0 0))'), 6));

-- An arc reaches past the points that define it, and is enclosed by reading
-- how far its circle reaches in each direction. The envelope of a circle of
-- radius 2 is the square of side 4 about it, of area 16; a rectangle placed on
-- the points of that circle has area 8 and leaves a third of it outside
SELECT ST_AsText(orientedEnvelope(geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'));
SELECT round(ST_Area(orientedEnvelope(geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'))::numeric, 6);

-- Each side of the envelope of a circle whose tangents are not doubles lies
-- at or past the double nearest its tangent on the outside, so no point of
-- the circle lies outside it
SELECT ST_XMin(e) <= 0.0036493406780965685::float8 AND
  ST_YMin(e) <= 0.003744340678096568::float8 AND
  ST_XMax(e) >= 0.009836659321903432::float8 AND
  ST_YMax(e) >= 0.009931659321903432::float8
FROM (SELECT orientedEnvelope(geometry
  'Circularstring(0.003765 0.006,0.009721 0.007676,0.003765 0.006)') AS e) t;

-- The hull of a point is that point, and of collinear points their segment
SELECT ST_AsText(round(convexHull(geometry 'Point(1 2)'), 6));
SELECT ST_AsText(round(convexHull(geometry 'Multipoint(0 0,1 1,2 2)'), 6));

-- A point off the line of two others by less than the rounding of their cross
-- product in doubles is a vertex of their hull
SELECT GeometryType(convexHull(geometry
  'Multipoint(0.5 0.5,12.000000000000036 12.000000000000037,24 24)'));

-- A point inside the hull of the others does not reach its boundary
SELECT ST_AsText(round(convexHull(geometry 'Multipoint(0 0,10 0,10 10,0 10,5 5)'), 6));

-- The hull of a concave polygon closes over the notch
SELECT ST_AsText(round(convexHull(geometry 'Polygon((0 0,10 0,10 10,5 5,0 10,0 0))'), 6));

-- The hull of a geometry carrying an arc carries that arc, where a hull placed
-- on the three points defining a semicircular arc leaves the whole arc outside
SELECT ST_AsText(convexHull(geometry 'Circularstring(0 0,2 2,4 0)'));
SELECT ST_AsText(convexHull(geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'));
-- An arc bulging into the rectangle its ends close reaches past no point, so
-- the hull is that rectangle
SELECT ST_AsText(convexHull(geometry 'Curvepolygon(Compoundcurve(Circularstring(0 0,1 1,2 0),(2 0,2 10,0 10,0 0)))'));
-- The two vertices of a degenerate hull keep the order of the geometry, an
-- arc whose points are collinear as a line does
SELECT ST_AsText(convexHull(geometry 'Circularstring(2 0,1 0,0 0)'));
-- A nearly straight arc turns the way its three points do, which their
-- coordinates decide exactly: its hull is the arc and its chord
SELECT ST_AsText(round(convexHull(geometry 'Circularstring('
  '0.918269344974626 -0.03255093347490989,'
  '1.5722791133724234 -0.5984970332108608,'
  '5.161357645272159 -3.7042992626650353)'), 6));

-- Two arcs are joined by their outer common tangent, which touches the
-- circles of radii 1 and 2 eleven apart at (1 - 1/11, sqrt(120)/11) and
-- (12 - 2/11, 2 sqrt(120)/11)
SELECT ST_AsText(round(convexHull(geometry
  'Multicurve(Circularstring(0 0,1 1,2 0),Circularstring(10 0,12 2,14 0))'),
  6));

-- A circle given in five arcs, whose circles lie a rounding apart, is the
-- hull of itself
SELECT GeometryType(h), ST_AsText(h) LIKE '%NaN%'
FROM (SELECT convexHull(geometry 'Curvepolygon(Circularstring('
  '66.56284822756567 -78.56850234445656,63.22639155760828 -68.29994457883014,'
  '54.491434593668544 -61.953626864231325,43.69443400570384 -61.95362686423132,'
  '34.9594770417641 -68.29994457883012,31.62302037180671 -78.56850234445656,'
  '34.9594770417641 -88.83706011008299,43.69443400570384 -95.1833778246818,'
  '54.49143459366854 -95.1833778246818,63.22639155760828 -88.837060110083,'
  '66.56284822756567 -78.56850234445656))') AS h) t;

-------------------------------------------------------------------------------
-- Simple geometries
-- A geometry is simple when it has no point at which it crosses or touches
-- itself, which is read from the segments the geometry is made of
-------------------------------------------------------------------------------

-- A point is always simple, a multipoint is simple when it repeats no point
SELECT isSimple(geometry 'Point(1 2)');
SELECT isSimple(geometry 'Multipoint(0 0,1 1)');
SELECT isSimple(geometry 'Multipoint(0 0,1 1,0 0)');

-- A line that crosses itself is not simple, one that only closes is
SELECT isSimple(geometry 'Linestring(0 0,10 10,10 0,0 10)');
SELECT isSimple(geometry 'Linestring(0 0,10 0,10 10,0 0)');

-- Two lines of a multiline may meet at a point that ends both, not elsewhere
SELECT isSimple(geometry 'Multilinestring((0 0,10 0),(10 0,10 10))');
SELECT isSimple(geometry 'Multilinestring((0 0,10 0),(5 -5,5 5))');

-- An areal geometry is simple when each of its rings is
SELECT isSimple(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))');
SELECT isSimple(geometry 'Polygon((0 0,10 10,10 0,0 10,0 0))');
SELECT isSimple(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0),(2 2,4 2,4 4,2 4,2 2))');

-- A collection is simple when each of its components is
SELECT isSimple(geometry 'Geometrycollection(Point(0 0),Linestring(1 1,2 2))');
SELECT isSimple(geometry 'Geometrycollection(Point(0 0),Linestring(0 0,10 10,10 0,0 10))');

-- An arc meets itself along an arc rather than at a point, and a geometry
-- carrying one is answered natively, as PostGIS answers it
SELECT isSimple(geometry 'Circularstring(0 0,2 2,4 0)') =
  ST_IsSimple(geometry 'Circularstring(0 0,2 2,4 0)');
SELECT isSimple(geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))') =
  ST_IsSimple(geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))');

-- A multi-curve of straight members is the multi-line it is: two members
-- crossing just before ends a unit in the last place apart meet beyond their
-- ends, and are not simple
SELECT ST_AsText(g), want FROM (VALUES
  (geometry 'MULTICURVE((1048576.0 1048576.0,1048577.0 1048577.0),(1048575.0000000002 1048576.0,1048577.0000000002 1048577.0))', false),
  (geometry 'MULTICURVE((1048575.0000000002 1048576.0,1048577.0000000002 1048577.0),(1048576.0 1048576.0,1048577.0 1048577.0))', false),
  (geometry 'MULTICURVE((1048576.0 1048576.0,1048577.0 1048577.0),(1048574.9999999998 1048576.0,1048576.9999999998 1048577.0))', true),
  (geometry 'MULTICURVE((1048574.9999999998 1048576.0,1048576.9999999998 1048577.0),(1048576.0 1048576.0,1048577.0 1048577.0))', true),
  (geometry 'MULTICURVE((1099511627776.0 1099511627776.0,1099511627777.0 1099511627777.0),(1099511627775.0002 1099511627776.0,1099511627777.0002 1099511627777.0))', false),
  (geometry 'MULTICURVE((1099511627775.0002 1099511627776.0,1099511627777.0002 1099511627777.0),(1099511627776.0 1099511627776.0,1099511627777.0 1099511627777.0))', false),
  (geometry 'MULTICURVE((1099511627776.0 1099511627776.0,1099511627777.0 1099511627777.0),(1099511627774.9998 1099511627776.0,1099511627776.9998 1099511627777.0))', true),
  (geometry 'MULTICURVE((1099511627774.9998 1099511627776.0,1099511627776.9998 1099511627777.0),(1099511627776.0 1099511627776.0,1099511627777.0 1099511627777.0))', true)
) t(g, want)
WHERE isSimple(g) <> want;

-- A curve whose edges meet a second time a few units in the last place from
-- a vertex they share is not simple: a segment leaving the end of an arc and
-- crossing it again
SELECT ST_AsText(g), want FROM (VALUES
  (geometry 'COMPOUNDCURVE(CIRCULARSTRING(1048576.0 1048576.0,1048577.0 1048577.0,1048578.0 1048576.0),(1048578.0 1048576.0,1048577.9999999998 1048580.0))', false),
  (geometry 'COMPOUNDCURVE((1048577.9999999998 1048580.0,1048578.0 1048576.0),CIRCULARSTRING(1048578.0 1048576.0,1048577.0 1048577.0,1048576.0 1048576.0))', false),
  (geometry 'COMPOUNDCURVE(CIRCULARSTRING(1048576.0 1048576.0,1048577.0 1048577.0,1048578.0 1048576.0),(1048578.0 1048576.0,1048578.0000000002 1048580.0))', true),
  (geometry 'COMPOUNDCURVE((1048578.0000000002 1048580.0,1048578.0 1048576.0),CIRCULARSTRING(1048578.0 1048576.0,1048577.0 1048577.0,1048576.0 1048576.0))', true),
  (geometry 'COMPOUNDCURVE(CIRCULARSTRING(1099511627776.0 1099511627776.0,1099511627777.0 1099511627777.0,1099511627778.0 1099511627776.0),(1099511627778.0 1099511627776.0,1099511627777.9998 1099511627780.0))', false),
  (geometry 'COMPOUNDCURVE((1099511627777.9998 1099511627780.0,1099511627778.0 1099511627776.0),CIRCULARSTRING(1099511627778.0 1099511627776.0,1099511627777.0 1099511627777.0,1099511627776.0 1099511627776.0))', false),
  (geometry 'COMPOUNDCURVE(CIRCULARSTRING(1099511627776.0 1099511627776.0,1099511627777.0 1099511627777.0,1099511627778.0 1099511627776.0),(1099511627778.0 1099511627776.0,1099511627778.0002 1099511627780.0))', true),
  (geometry 'COMPOUNDCURVE((1099511627778.0002 1099511627780.0,1099511627778.0 1099511627776.0),CIRCULARSTRING(1099511627778.0 1099511627776.0,1099511627777.0 1099511627777.0,1099511627776.0 1099511627776.0))', true)
) t(g, want)
WHERE isSimple(g) <> want;

-- A closed member of a multi-curve has no ends, so another member ending
-- on it, at the point where it closes as at any other, makes the two not
-- simple, with arcs as with straight members; two open members meeting at
-- ends of both are simple
SELECT ST_AsText(g), want FROM (VALUES
  (geometry 'MULTICURVE(CIRCULARSTRING(0 0,1 1,2 0,1 -1,0 0),(0 0,-1 0))', false),
  (geometry 'MULTICURVE((-1 0,0 0),CIRCULARSTRING(0 0,1 1,2 0,1 -1,0 0))', false),
  (geometry 'MULTICURVE(COMPOUNDCURVE(CIRCULARSTRING(0 0,1 1,2 0),(2 0,0 0)),(0 0,-1 0))', false),
  (geometry 'MULTICURVE((0 0,-1 0),COMPOUNDCURVE(CIRCULARSTRING(0 0,1 1,2 0),(2 0,0 0)))', false),
  (geometry 'MULTICURVE((0 0,1 1,2 0,0 0),(0 0,-1 0))', false),
  (geometry 'MULTICURVE(CIRCULARSTRING(0 0,1 1,2 0,1 -1,0 0),(-1 0,-2 0))', true),
  (geometry 'MULTICURVE(CIRCULARSTRING(0 0,1 1,2 0),(0 0,-1 0))', true),
  (geometry 'MULTICURVE((0 0,-1 0),CIRCULARSTRING(0 0,1 1,2 0))', true)
) t(g, want)
WHERE isSimple(g) <> want;

-------------------------------------------------------------------------------
-- buffer
-- A buffer is bounded by the offsets of the geometry and by the joins and caps
-- between them, and a circular arc is kept as an arc rather than sampled
-------------------------------------------------------------------------------

-- The buffer of a point is a disk, of a negative or zero distance nothing
SELECT ST_AsText(round(buffer(geometry 'Point(0 0)', 1), 6));
SELECT ST_AsText(round(buffer(geometry 'Point(0 0)', 0), 6));
SELECT ST_AsText(round(buffer(geometry 'Point(0 0)', -1), 6));
-- The buffer of a multipoint is the union of the disks about its points: two
-- overlapping disks are one surface, a point repeating another adds nothing
SELECT ST_AsText(round(buffer(geometry 'Multipoint(0 0,1 0)', 1), 6));
SELECT ST_AsText(round(buffer(geometry 'Multipoint(0 0,1 0,0 0)', 1), 6));
SELECT contains(buffer(geometry 'Multipoint(0 0,1 0)', 1), geometry 'Point(0.5 0.86)') AS lens,
  contains(buffer(geometry 'Multipoint(0 0,1 0)', 1), geometry 'Point(0.5 0.87)') AS past;

-- The two offsets of a line, closed by a cap at each end: a half disc about
-- each end, nothing past it, or a square stretching the line by the distance
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,10 0)', 1), 6));
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,10 0)', 1, 'endcap=flat'), 6));
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,10 0)', 1, 'endcap=square'), 6));
-- A line turning back on itself keeps the disc about its turn and one ring,
-- whatever its cap
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,10 0,0 0.5)', 1, 'endcap=flat'), 6));
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,10 0,0 0.5)', 1, 'endcap=square'), 6));
-- Past the end of the line under a flat cap, a point within the distance of
-- the vertex before it lies in the buffer
SELECT contains(buffer(geometry 'Linestring(10 10,3 5,3 6)', 1.5, 'endcap=flat'),
  geometry 'Point(3.66 6.24)');

-- A line from far away to a unit square holds, within half the root of two, a
-- point at half that distance from its long edge, and not one a thousand times
-- as far
SELECT contains(b, ST_Point(2 ^ 39, 2 ^ 39)) AS near,
  contains(b, ST_Point(2 ^ 39, 2 ^ 39 + 1024)) AS far
FROM (SELECT buffer(ST_MakeLine(ARRAY[ST_Point(2 ^ 40, 2 ^ 40), ST_Point(1, 0),
  ST_Point(1, 1), ST_Point(0, 1)]), sqrt(0.5)) AS b) AS t;
-- From further away the distance falls below the rounding of the
-- coordinates, no ring written in doubles holds the line, and the buffer is
-- declined
SELECT buffer(ST_MakeLine(ARRAY[ST_Point(2 ^ 60, 2 ^ 60), ST_Point(1, 0),
  ST_Point(1, 1), ST_Point(0, 1)]), sqrt(0.5));
-- A vessel moored in place: written in doubles, two neighbouring arcs of its
-- buffer cross again beside the vertex they share, so no ring written in
-- doubles keeps the shape of the buffer, and it is declined
SELECT buffer(geometry 'Linestring(12.272387 57.059013,12.272383 57.059013,
  12.272383 57.059020,12.272385 57.059018,12.272387 57.059015,
  12.272387 57.059007,12.272385 57.059010,12.272385 57.059012)',
  4.9999999873762135e-07);

-- The outer side of a turn is filled by the join the style names
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,10 0,10 10)', 1, 'join=bevel'), 6));
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,10 0,10 10)', 1, 'join=mitre'), 6));
-- The two strips of the line are of area 20 each and share a unit square; a
-- bevel join adds half the square of the distance and a mitre join all of it,
-- of which the limit 1.2 cuts a right isosceles triangle of height
-- sqrt(2) - 1.2, and a square cap adds 2 at each end
SELECT round(area(buffer(geometry 'Linestring(0 0,10 0,10 10)', 1,
  'endcap=flat join=bevel'))::numeric, 6);
SELECT round(area(buffer(geometry 'Linestring(0 0,10 0,10 10)', 1,
  'endcap=flat join=mitre'))::numeric, 6);
SELECT round(area(buffer(geometry 'Linestring(0 0,10 0,10 10)', 1,
  'endcap=flat join=mitre mitre_limit=1.2'))::numeric, 6);
SELECT round(area(buffer(geometry 'Linestring(0 0,10 0,10 10)', 1,
  'endcap=square join=mitre'))::numeric, 6);
-- The steps of a track recorded on a grid, shorter than the distance
SELECT ST_AsText(round(buffer(geometry 'Linestring(0 0,1 0,1 1,2 1,2 2,3 2)', 2,
  'endcap=flat join=mitre'), 6));
-- A line walking a segment twice and back and running straight on
SELECT round(area(buffer(geometry 'Linestring(0 0,1 0,2 0,3 0,2 0,3 0,3 2)', 1,
  'endcap=flat join=bevel'))::numeric, 6);
SELECT round(area(buffer(geometry 'Linestring(0 0,1 0,2 0,3 0,2 0,3 0,3 2)', 1,
  'endcap=flat join=mitre'))::numeric, 6);
-- A corner between two edges of length sqrt(29): the piece the two strips
-- share is as large as the corner, so the area is 4 sqrt(29); and the same
-- corner on a line crossing itself
SELECT round(area(buffer(geometry 'Linestring(6 0,1 2,6 4)', 1,
  'endcap=flat join=mitre'))::numeric, 6);
SELECT round(area(buffer(geometry 'Linestring(6 0,1 2,6 4,1 0,2 5)', 1,
  'endcap=square join=mitre'))::numeric, 6);
-- Several lines, and the members of a collection, apart: the sum of their
-- buffers, a disc for a point and the grown square for a polygon
SELECT round(area(buffer(geometry
  'Multilinestring((0 0,10 0,10 10),(20 0,30 0,30 10))', 1,
  'endcap=flat join=bevel'))::numeric, 6);
SELECT round((area(buffer(geometry
  'Geometrycollection(Point(20 0),Linestring(0 0,10 0,10 10),
  Polygon((30 0,40 0,40 10,30 10,30 0)))', 1,
  'endcap=flat join=mitre')) - pi())::numeric, 6);
-- A line of one point repeated is that point, its buffer a disc, beside the
-- rectangle of the other line under square caps
SELECT round((area(buffer(geometry 'Multilinestring((1 1,1 1),(5 5,9 5))', 1,
  'endcap=square join=mitre')) - pi())::numeric, 6);
-- A track whose steps along y end at the point furthest along x: a point of
-- the offset of the last step, and the same point a distance past it
SELECT covers(b, geometry 'Point(229388.691001 4983.68)'),
  covers(b, geometry 'Point(229389.691001 4983.68)')
FROM (SELECT buffer(geometry 'Linestring(229387.691 4983.68,229387.567 4983.68,
  229387.567 4984.904,229387.567 4984.348,229387.691 4984.904,
  229387.567 4984.904,229387.691 4984.348,229387.691 4984.904,
  229387.815 4984.904,229387.691 4984.348,229387.815 4984.904,
  229387.815 4984.348,229387.691 4984.348,229387.815 4984.348)', 1,
  'join=mitre mitre_limit=1.2') AS b) t;
-- The offset of an arc, the cap about its end and the offset of a line touch
-- at 0 1.25, where the arc's and the cap's end: the region goes on above the arc
SELECT covers(b, geometry 'Point(0.02781527551588209 1.2496133304673553)'),
  covers(b, geometry 'Point(0.25 1.26)'),
  covers(b, geometry 'Point(-0.3 1.3)')
FROM (SELECT buffer(geometry 'Compoundcurve(Circularstring(0 1.5,0.75 1.25,1 1),
  (1 1,0.75 1,-0.5 1))', 0.25) AS b) t;
-- The offset of an arc and the cap of a line touch at the point of both
-- furthest along -x, where each of the two circles starts
SELECT covers(b, geometry 'Point(-0.24 1.25)'),
  covers(b, geometry 'Point(-0.26 1.25)'),
  covers(b, geometry 'Point(-0.76 1.25)')
FROM (SELECT buffer(geometry 'Multicurve(Compoundcurve((0 1.25,1 2)),
  Circularstring(0 0.25,-0.25 2,1.5 2.25))', 0.25) AS b) t;
-- The offsets of two arcs and the join of a third pass through one point, 4 15
SELECT covers(b, geometry 'Point(4 14.9)'), covers(b, geometry 'Point(4 15.1)'),
  covers(b, geometry 'Point(3 2)')
FROM (SELECT buffer(geometry 'Multicurve(Circularstring(-4 14,0 12,0 6),
  Compoundcurve(Circularstring(8 2,4 10,0 2),Circularstring(0 2,4 4,4 10)))',
  5) AS b) t;
-- Two arcs crossing in a figure of two symmetries, whose buffer has a hole
-- between them, the middles of its sides at the height of the tops of circles
SELECT covers(b, geometry 'Point(6 3.25)'), covers(b, geometry 'Point(6 4)')
FROM (SELECT buffer(geometry 'Multicurve(Circularstring(3 4,11 8,3 12),
  Circularstring(1 0,9 4,9 -4))', 0.5) AS b) t;
-- An arc whose ends nearly meet, 2e-16 apart, and one whose offset inwards
-- starts and ends at points written alike: each buffer is the ring about it
SELECT round(area(b)::numeric, 6), covers(b, geometry 'Point(0.5 1)')
FROM (SELECT buffer(geometry 'Circularstring(0 0,1 2,2e-16 -1e-16)', 1) AS b) t;
SELECT round(area(b)::numeric, 6), covers(b, geometry 'Point(1.5 -0.6)')
FROM (SELECT buffer(geometry 'Circularstring(0.15787456893494323
  -0.6089094533173258,0.9895035266297343 0.6151068566980811,0.15787456893494323
  -0.6089094533173254)', 1) AS b) t;
-- A join or an end cap the parameters do not name is refused
SELECT buffer(geometry 'Linestring(0 0,10 0,10 10)', 1, 'join=pointy');
SELECT buffer(geometry 'Linestring(0 0,10 0,10 10)', 1, 'endcap=pointy');

-- A polygon grows outwards and its holes inwards
SELECT ST_AsText(round(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))', 1, 'join=mitre'), 6));
SELECT ST_AsText(round(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))', -1, 'join=mitre'), 6));
-- Bevel joins: the buffer of a square is of area 142, the square, its
-- perimeter by the distance and four triangles of half the square of the
-- distance; a hole of side 4 is left open as the square of side 2
SELECT round(area(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))', 1, 'join=bevel'))::numeric, 6);
SELECT round(area(buffer(geometry
  'Polygon((0 0,10 0,10 10,0 10,0 0),(3 3,3 7,7 7,7 3,3 3))', 1, 'join=bevel'))::numeric, 6);
-- Mitre joins: the buffer of a square is the square grown by the distance on
-- every side, of area 144; the limit 1.2 cuts each corner by a right isosceles
-- triangle of height sqrt(2) - 1.2, and the limit 0.5, whose cut falls behind
-- the chord, joins by the chord, of area 142
SELECT round(area(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))', 1,
  'join=mitre mitre_limit=1.2'))::numeric, 6);
SELECT round(area(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))', 1,
  'join=mitre mitre_limit=0.5'))::numeric, 6);

-- A negative distance with these joins: an L of area 12 eroded by 0.3 is of area
-- 7.56 with mitre joins, its vertex turning inward losing the square of side 0.3
-- whole, and 7.605 with bevel joins, losing half of it; a square with a hole of
-- side 2 loses that hole grown with its four corners. A triangle grows as the
-- polygon of its ring does, by 19 + 6 sqrt(2)
SELECT round(area(buffer(geometry 'Polygon((0 0,4 0,4 2,2 2,2 4,0 4,0 0))', -0.3, 'join=mitre'))::numeric, 6) AS mitre,
  round(area(buffer(geometry 'Polygon((0 0,4 0,4 2,2 2,2 4,0 4,0 0))', -0.3, 'join=bevel'))::numeric, 6) AS bevel;
SELECT round(area(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,6 4,6 6,4 6,4 4))', -1, 'join=mitre'))::numeric, 6);
SELECT round(area(buffer(geometry 'Triangle((0 0,4 0,0 4,0 0))', 1, 'join=mitre'))::numeric, 6);

-- A hole narrower than twice the distance closes, one exactly that wide
-- shrinks to a point and closes too, a wider one survives
SELECT h, round(ST_Area(buffer(ST_MakePolygon(
    ST_MakeLine(ARRAY[ST_Point(6400000, 6400000), ST_Point(6400010, 6400000),
      ST_Point(6400010, 6400010), ST_Point(6400000, 6400010), ST_Point(6400000, 6400000)]),
    ARRAY[ST_MakeLine(ARRAY[ST_Point(6400005 - h, 6400005 - h), ST_Point(6400005 - h, 6400005 + h),
      ST_Point(6400005 + h, 6400005 + h), ST_Point(6400005 + h, 6400005 - h),
      ST_Point(6400005 - h, 6400005 - h)])]), 0.001))::numeric, 6)
FROM unnest(ARRAY[0.0005, 0.001, 0.002]) AS h;

-- Round joins: the buffer of a square, and of one whose hole as wide as twice
-- the distance shrinks to a point, are of area 140 + pi, read on their arcs
SELECT round(area(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))', 1))::numeric, 6);
SELECT round(area(buffer(geometry
  'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', 1))::numeric, 6);

-- A hole grown by the distance reaches past the exterior contracted by it,
-- and the erosion keeps the four corners the exterior holds beyond the
-- distance of the hole: one lies two and a tenth from the exterior and from
-- the hole's corner further than two, the other within two of the hole
SELECT ST_NumGeometries(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0),
  (3.75 3.75,3.75 6.25,6.25 6.25,6.25 3.75,3.75 3.75))', -2)) AS surfaces;
SELECT contains(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0),
  (3.75 3.75,3.75 6.25,6.25 6.25,6.25 3.75,3.75 3.75))', -2),
  ST_Point(2.1, 2.1)) AS corner;
SELECT contains(buffer(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0),
  (3.75 3.75,3.75 6.25,6.25 6.25,6.25 3.75,3.75 3.75))', -2),
  ST_Point(2.1, 5)) AS side;

-- A circular string keeps its arcs, and so does the buffer of one
SELECT ST_AsText(round(buffer(geometry 'Circularstring(0 0,2 2,4 0)', 1), 6));
SELECT ST_AsText(round(buffer(geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))', 1), 6));
-- The buffer of a full circle by less than its radius is the band between two
-- circles, of area 4 pi R r at every scale and in every direction of the
-- diameter that gives it, the one along x included, where the ends of both
-- circles stand at one height
SELECT round((area(buffer(geometry 'Circularstring(1 0,5 0,1 0)', 1)))::numeric, 6) AS along_x,
  round((area(buffer(geometry 'Circularstring(5 0,1 0,5 0)', 1)))::numeric, 6) AS backwards,
  round((area(buffer(geometry 'Circularstring(1 0,1 4,1 0)', 1)))::numeric, 6) AS along_y;
SELECT round((area(buffer(geometry 'Circularstring(1e-15 0,5e-15 0,1e-15 0)', 1e-15)) * 1e30)::numeric, 6) AS along_x,
  round((area(buffer(geometry 'Circularstring(5e-15 0,1e-15 0,5e-15 0)', 1e-15)) * 1e30)::numeric, 6) AS backwards,
  round((area(buffer(geometry 'Circularstring(1e-15 0,1e-15 4e-15,1e-15 0)', 1e-15)) * 1e30)::numeric, 6) AS along_y;
-- A disc with a circular hole the distance covers whole: the point in the
-- hole lies within the distance of the hole's circle
SELECT contains(buffer(geometry 'Curvepolygon(Circularstring(5.813848 2.813777,
  12.184346 5.166935,5.813848 2.813777),Circularstring(9.168692 2.718545,
  8.696632 5.985608,9.168692 2.718545))', 2.1456446498870543),
  ST_Point(8.599378402370817, 4.328579428763156)) AS in_hole;
-- A hole of arcs the distance covers whole: the hole of two segments and an
-- arc, buffered by 223, lies within the buffer whole, as does the point
-- (777 632) of the polygon, 19.6 outside the arc of the hole
SELECT contains(buffer(geometry 'Curvepolygon(Circularstring(336.67574
  -466.566789,1383.46813 1589.61924,336.67574 -466.566789),
  Compoundcurve((979.934798 774.194819,677.203023 938.042203),
  (677.203023 938.042203,736.308033 618.808792),Circularstring(736.308033
  618.808792,848.170603 712.103492,979.934798 774.194819)))', 223),
  ST_Point(777, 632)) AS in_arc_hole;
-- A ring whose arcs turn both ways turns as it does at its point furthest
-- right: the square of side 4 whose bottom bulges out by 0.5 and whose top
-- dips in by 0.5, the top an arc of radius 4.25 about (2 7.75), holds within
-- 0.5 the points 0.3 above the dip and 0.4 below the bottom, and not 0.6
-- below it
SELECT contains(buffer(geometry 'Curvepolygon(Compoundcurve(Circularstring(0 0,
  2 -0.5,4 0),(4 0,4 4),Circularstring(4 4,2 3.5,0 4),(0 4,0 0)))', 0.5),
  ST_Point(2, 3.8)) AS above_dip;
SELECT contains(buffer(geometry 'Curvepolygon(Compoundcurve(Circularstring(0 0,
  2 -0.5,4 0),(4 0,4 4),Circularstring(4 4,2 3.5,0 4),(0 4,0 0)))', 0.5),
  ST_Point(2, -0.9)) AS below_bulge;
SELECT contains(buffer(geometry 'Curvepolygon(Compoundcurve(Circularstring(0 0,
  2 -0.5,4 0),(4 0,4 4),Circularstring(4 4,2 3.5,0 4),(0 4,0 0)))', 0.5),
  ST_Point(2, -1.1)) AS past_bulge;
-- A hole stays a hole of the shell whose circle holds it although the circle
-- of one of its arcs reaches past that shell: the disc of radius 10 holding
-- the triangle of radius 2 whose arcs bulge out by 0.05 of their chord, of
-- radius 8.75, leaves out the centre of the hole, 1.17 from its ring, and
-- holds the point 0.4 inside the middle of its left arc
SELECT contains(buffer(geometry 'Curvepolygon(Circularstring(10 0,-10 0,
  10 0),Compoundcurve(Circularstring(2 0,0.58660254 1.016025404,
  -1 1.732050808),Circularstring(-1 1.732050808,-1.173205081 0,
  -1 -1.732050808),Circularstring(-1 -1.732050808,0.58660254 -1.016025404,
  2 0)))', 0.5), ST_Point(0, 0)) AS hole_centre;
SELECT contains(buffer(geometry 'Curvepolygon(Circularstring(10 0,-10 0,
  10 0),Compoundcurve(Circularstring(2 0,0.58660254 1.016025404,
  -1 1.732050808),Circularstring(-1 1.732050808,-1.173205081 0,
  -1 -1.732050808),Circularstring(-1 -1.732050808,0.58660254 -1.016025404,
  2 0)))', 0.5), ST_Point(-0.773205081, 0)) AS beside_hole_arc;
-- An arc is offset by an arc about its own centre: a point at 1.4 from the
-- centre of the half circle of radius 1 lies in its buffer by 0.5
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 0.5),
  ST_Point(0, 1.4)) AS beside_arc;
-- A flat cap cuts the strip of an end arc along the line through its end and
-- its centre: the upper half of the ring from 0.5 to 1.5, without the point
-- 0.22 from the end (1 0) below that line, which a round cap holds; a square
-- cap stretches the strip by 0.5 past the end along the tangent there, and
-- holds a point of that square 0.64 from the end
SELECT ST_AsText(round(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 0.5,
  'endcap=flat'), 6));
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 0.5,
  'endcap=flat'), ST_Point(1.2, -0.1)) AS past_flat_cap;
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 0.5,
  'endcap=square'), ST_Point(1.45, -0.45)) AS in_square_cap;
-- The flat cap at (3 -6), the centre of the arc, lies on one line with the
-- flat cap of the arc: the inner circle, of radius 2, meets that line at
-- (1 -6), and (0 -6) is the end of the cap alone
SELECT contains(buffer(geometry 'Compoundcurve((3 -6,3 -11),
  Circularstring(3 -11,0 -2,8 -6))', 3, 'endcap=flat'), ST_Point(0.5, -5.5))
  AS beside_inner_circle;
-- The buffer of a collection is the union of the buffers of its members,
-- each with its own cap: beside the half circle, the point (3 0) holds
-- (2.6 0) at 0.4 from it, the square cap of the half circle holds the point
-- of its square 0.64 from the end, and the flat cap leaves out the point
-- below its cut
SELECT contains(buffer(geometry 'GeometryCollection(Circularstring(-1 0,0 1,
  1 0),Point(3 0))', 0.5, 'endcap=square'), ST_Point(1.45, -0.45))
  AS member_square_cap;
SELECT contains(buffer(geometry 'GeometryCollection(Circularstring(-1 0,0 1,
  1 0),Point(3 0))', 0.5, 'endcap=flat'), ST_Point(1.2, -0.1))
  AS member_flat_cap;
SELECT contains(buffer(geometry 'GeometryCollection(Circularstring(-1 0,0 1,
  1 0),Point(3 0))', 0.5, 'endcap=flat'), ST_Point(2.6, 0)) AS member_point;
-- A line in a multicurve or a collection is walked as a curve of segments:
-- the segment of length 2 buffered by 0.5 is its stadium, two half circles
SELECT ST_AsText(round(buffer(geometry 'MultiCurve((0 0,2 0))', 0.5), 6));
SELECT ST_AsText(round(buffer(geometry 'GeometryCollection(Linestring(0 0,
  2 0),Point(5 0))', 0.5), 6));
-- Buffered by 1.5, more than its radius 1, the normal segment of the half
-- circle runs through its centre: the strip is the upper half disc of radius
-- 2.5 and the lower one of radius 0.5, holding (0 -0.4) and not (0 -0.6); a
-- square cap adds the squares past both ends, which hold (2 -1)
SELECT ST_AsText(round(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 1.5,
  'endcap=flat'), 6));
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 1.5,
  'endcap=flat'), ST_Point(0, -0.4)) AS in_far_lobe;
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 1.5,
  'endcap=flat'), ST_Point(0, -0.6)) AS past_far_lobe;
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 1.5,
  'endcap=square'), ST_Point(2, -1)) AS in_square_past_centre;
-- Where the distance is the radius of the arc, the segment normal to it ends
-- at its centre: the strip of the half circle of radius 1 is the half disc of
-- radius 2, holding no point below its diameter, and a square cap adds the
-- square past the end, whose corner is that centre. One unit in the last
-- place past the radius the strip runs through the centre
SELECT ST_AsText(round(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 1,
  'endcap=flat'), 6));
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 1,
  'endcap=flat'), ST_Point(0, -0.001)) AS below_centre;
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)', 1,
  'endcap=square'), ST_Point(0.001, -0.5)) AS in_square_at_centre;
SELECT contains(buffer(geometry 'Circularstring(-1 0,0 1,1 0)',
  1.0000000000000002, 'endcap=flat'), ST_Point(0, 1.999)) AS in_strip_at_ulp;
-- Two arcs of the circle of radius 5 written with different points: the
-- strips of the two lie on one inner and one outer circle, whose band holds
-- the points at 5.5 from the centre along them and not the centre
SELECT ST_AsText(round(buffer(geometry
  'Circularstring(5 0,4 3,3 4,0 5,-4 3)', 1, 'endcap=square'), 6));
SELECT contains(buffer(geometry 'Circularstring(5 0,4 3,3 4,0 5,-4 3)', 1,
  'endcap=square'), ST_Point(0, 0)) AS centre_of_band;
SELECT contains(buffer(geometry 'Circularstring(5 0,4 3,3 4,0 5,-4 3)', 1),
  ST_Point(0, 5.5)) AS in_band;
-- Buffered by half the radius of an arc from its centre, the inner circle of
-- the arc is the circle of the round cap about that centre
SELECT contains(buffer(geometry 'Compoundcurve((8 -8,28 7),
  Circularstring(28 7,-12 7,-17 -8))', 12.5), ST_Point(-27, -13))
  AS in_end_cap;

-- A geometry and a distance scaled by one power of two buffer to the scaled
-- buffer: the area of the two arcs and, divided by the square of the scale,
-- the same area far from 1, and with it the line whose bevel joins read an
-- absolute tolerance
SELECT e, round((area(buffer(ST_Scale(geometry
  'Curvepolygon(Compoundcurve(Circularstring(23 14,14 -1,9 14),
    Circularstring(9 14,18 17,23 14)))', s, s), 0.25 * s)) / s / s)::numeric, 6) AS arcs,
  round((area(buffer(ST_Scale(geometry 'Linestring(0 0,10 0,10 10)', s, s), s,
  'join=bevel')) / s / s)::numeric, 6) AS bevel
FROM (VALUES (0), (-180), (-60), (60), (180)) t(e), power(2::float8, e) s
ORDER BY e;
/* Errors */
-- A buffer that reaches beyond the largest double
SELECT buffer(geometry 'Point(1.7e308 0)', 1e308);

-- The buffer of a geometry of several components is their union
SELECT ST_GeometryType(buffer(geometry 'Multipoint(0 0,10 0)', 1));
SELECT ST_GeometryType(buffer(geometry 'Multilinestring((0 0,10 0),(0 20,10 20))', 1));
-- The buffers of two polygons that stay apart are a surface each, and a point
-- within the distance of the first lies in their union, the arcs where each
-- buffer turns meeting nothing of the other
SELECT contains(buffer(geometry 'MultiPolygon(((549003.378756243 6088596.943731396,
  548948.5604034535 6088519.939385607,548961.794964137 6088546.243981731,
  548986.1779411763 6088570.599007793,548993.3848006604 6088604.432136278,
  549003.378756243 6088596.943731396)),((550539.9835761178 6089586.122404569,
  550574.5007171528 6089599.619660147,550571.2435751263 6089598.329909987,
  550539.9835761178 6089586.122404569)))', 316.42868675352696),
  ST_Point(549094.7014601384, 6088726.222741437)) AS inside;

-------------------------------------------------------------------------------
-- Intersection matrix
-------------------------------------------------------------------------------

SELECT relate(geometry 'Point(1 1)', geometry 'Point(1 1)');
SELECT relate(geometry 'Point(1 1)', geometry 'Point(2 2)');
SELECT relate(geometry 'Linestring(0 0,2 2)', geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))');
SELECT relate(geometry 'Polygon((0 0,0 1,1 1,1 0,0 0))', geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))');

-- The members of a multipolygon may share a boundary edge, and that edge lies
-- in the interior of what they cover together, as it does when the same region
-- is written as one polygon
SELECT relate(geometry 'Multipolygon(((0 0,0 1,1 1,0 0)),((0 0,1 1,1 0,0 0)))',
  geometry 'Linestring(0 0,2 2)');
SELECT relate(geometry 'Polygon((0 0,0 1,1 1,1 0,0 0))', geometry 'Linestring(0 0,2 2)');
-- Two areas overlap where a thin one runs along the side of the other, however
-- thin the part they share is
SELECT relate(geometry 'Polygon((0 0,6 1,3 5,0 0))',
  geometry 'Polygon((0 0,600000000 100000000,600000000 100000006,0 0))');
SELECT relate(geometry 'Polygon((100 100,100 200,200 200,200 100,100 100))',
  geometry 'Polygon((100 100,1e15 110,1e15 100,100 100))');
-- Two areas whose boundaries cross, without and with a stretch they share
SELECT relate(geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', geometry 'Polygon((1 1,3 1,3 3,1 3,1 1))');
SELECT relate(geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', geometry 'Polygon((1 0,3 0,3 1,1 1,1 0))');
-- The boundary of the second area leaves the first through the points where the
-- hole of the first touches its shell, and never enters its interior
SELECT relate(geometry 'Polygon((0 0,10 0,10 10,0 10,0 0),(3 0,1 6,9 6,7 0,6 3,4 3,3 0))',
  geometry 'Polygon((3 -2,7 -2,7 4.5,3 4.5,3 -2))');
-- The union of two members that overlap covers each of them
SELECT relate(geometry 'GeometryCollection(Polygon((3 1,8 2,2 7,3 1)),CurvePolygon(CircularString(2 0,4 2,2 4,0 2,2 0)))',
  geometry 'Polygon((3 1,8 2,2 7,3 1))');
SELECT covers(geometry 'GeometryCollection(Polygon((3 1,8 2,2 7,3 1)),CurvePolygon(CircularString(2 0,4 2,2 4,0 2,2 0)))',
  geometry 'Polygon((3 1,8 2,2 7,3 1))');
-- Two boundaries that touch without crossing, a segment and an arc, two arcs
-- within both, and two arcs leaving a vertex they share along one tangent
SELECT relate(geometry 'CurvePolygon(CircularString(2 1,4 3,2 5,0 3,2 1))', geometry 'Polygon((4 2,6 2,6 7,4 7,4 2))');
SELECT relate(geometry 'CurvePolygon(CircularString(0 -5,3 4,0 5,-5 0,0 -5))', geometry 'CurvePolygon(CircularString(3 -2,5 0,3 2,1 0,3 -2))');
SELECT relate(geometry 'CurvePolygon(CircularString(5 0,0 5,-5 0,0 -5,5 0))', geometry 'CurvePolygon(CircularString(5 0,3 2,1 0,3 -2,5 0))');
-- The union covers its members where their boundaries touch as well
SELECT covers(geometry 'GeometryCollection(CurvePolygon(CircularString(2 1,4 3,2 5,0 3,2 1)),Polygon((0 2,4 2,4 7,0 7,0 2)))',
  geometry 'Polygon((0 2,4 2,4 7,0 7,0 2))');
SELECT covers(geometry 'GeometryCollection(CurvePolygon(CircularString(3 -3,5 -1,3 1,1 -1,3 -3)),CurvePolygon(CircularString(-2 -1,-1 0,-2 1,-3 0,-2 -1)),CurvePolygon(CircularString(3 -1,8 4,3 9,-2 4,3 -1)))',
  geometry 'CurvePolygon(CircularString(3 -3,5 -1,3 1,1 -1,3 -3))');
-- The crossings of a circle and a segment that both operands hold
SELECT relate(geometry 'GeometryCollection(Polygon((-0.27 0.19,0.17 -0.15,-0.31 -0.01,-0.27 0.19)),CurvePolygon(CircularString(0.01 -0.1,0.04 -0.11,0.08 -0.09,-0.01 -0.06,0.01 -0.1)),Polygon((-0.07 -0.04,-0.01 -0.07,-0.01 -0.04,-0.07 -0.04)))',
  geometry 'GeometryCollection(CurvePolygon(CircularString(0.01 -0.1,0.04 -0.11,0.08 -0.09,-0.01 -0.06,0.01 -0.1)),Polygon((-0.27 0.19,0.17 -0.15,-0.31 -0.01,-0.27 0.19)))');
-- Two circles that cross again beside the point they are built to touch at,
-- the first of which both operands hold
SELECT relate(geometry 'GeometryCollection(CurvePolygon(CircularString(0.4 0,0.2 0.2,0 0,0.2 -0.2,0.4 0)),CurvePolygon(CircularString(0.4 0,0.5 -0.1,0.6 0,0.5 0.1,0.4 0)))',
  geometry 'CurvePolygon(CircularString(0.4 0,0.2 0.2,0 0,0.2 -0.2,0.4 0))');
-- A union covers its members where the rightmost point of an arc lies at the end
-- of it that another disc starts at, and at a crossing with a side of a triangle
SELECT covers(geometry 'GeometryCollection(CurvePolygon(CircularString(0.2 0,0.4 -0.2,0.6 0,0.4 0.2,0.2 0)),CurvePolygon(CircularString(0.2 0,0 0.2,-0.2 0,0 -0.2,0.2 0)))',
  geometry 'CurvePolygon(CircularString(0.2 0,0.4 -0.2,0.6 0,0.4 0.2,0.2 0))');
SELECT covers(geometry 'GeometryCollection(Polygon((1.1 -0.5,1.1 -0.1,-2 -0.5,1.1 -0.5)),CurvePolygon(CircularString(0.8 -0.7,1.1 -0.4,0.8 -0.1,0.5 -0.4,0.8 -0.7)))',
  geometry 'Polygon((1.1 -0.5,1.1 -0.1,-2 -0.5,1.1 -0.5))');
SELECT covers(geometry 'GeometryCollection(Polygon((-1.6 -0.5,1.3 -0.2,1.3 -0.5,-1.6 -0.5)),CurvePolygon(CircularString(0.5 -0.8,1.1 0,0.8 0.1,0.5 0,0.5 -0.8)))',
  geometry 'Polygon((-1.6 -0.5,1.3 -0.2,1.3 -0.5,-1.6 -0.5))');
-- Two discs of one radius whose centres lie a radius apart overlap, their
-- circles crossing at two points, at every size the doubles hold
SELECT relate(geometry 'Curvepolygon(Circularstring(0 0,1e104 1e104,2e104 0,1e104 -1e104,0 0))',
    geometry 'Curvepolygon(Circularstring(1e104 0,2e104 1e104,3e104 0,2e104 -1e104,1e104 0))'),
  ST_GeometryType(geoUnion(ARRAY[
    geometry 'Curvepolygon(Circularstring(0 0,1e104 1e104,2e104 0,1e104 -1e104,0 0))',
    geometry 'Curvepolygon(Circularstring(1e104 0,2e104 1e104,3e104 0,2e104 -1e104,1e104 0))']));
SELECT relate(geometry 'Curvepolygon(Circularstring(0 0,1e155 1e155,2e155 0,1e155 -1e155,0 0))',
    geometry 'Curvepolygon(Circularstring(1e155 0,2e155 1e155,3e155 0,2e155 -1e155,1e155 0))'),
  ST_GeometryType(geoUnion(ARRAY[
    geometry 'Curvepolygon(Circularstring(0 0,1e155 1e155,2e155 0,1e155 -1e155,0 0))',
    geometry 'Curvepolygon(Circularstring(1e155 0,2e155 1e155,3e155 0,2e155 -1e155,1e155 0))']));
-- An area holds the other where both reach furthest right on an arc, the two
-- points about 5e-17 apart along x
SELECT relate(geometry 'CurvePolygon(CompoundCurve(CircularString(-0.4 -0.1,0.8 -0.5,0.2 0.7000000000000001),(0.2 0.7000000000000001,-0.4 -0.1)))',
    geometry 'CurvePolygon(CompoundCurve(CircularString(-0.2 -0.5,1.0 -0.1,0.8 0.5),(0.8 0.5,-0.2 -0.5)))'),
  contains(geometry 'CurvePolygon(CompoundCurve(CircularString(-0.4 -0.1,0.8 -0.5,0.2 0.7000000000000001),(0.2 0.7000000000000001,-0.4 -0.1)))',
    geometry 'CurvePolygon(CompoundCurve(CircularString(-0.2 -0.5,1.0 -0.1,0.8 0.5),(0.8 0.5,-0.2 -0.5)))'),
  covers(geometry 'CurvePolygon(CompoundCurve(CircularString(-0.4 -0.1,0.8 -0.5,0.2 0.7000000000000001),(0.2 0.7000000000000001,-0.4 -0.1)))',
    geometry 'CurvePolygon(CompoundCurve(CircularString(-0.2 -0.5,1.0 -0.1,0.8 0.5),(0.8 0.5,-0.2 -0.5)))');
-- An area holds the other beside a half disc that reaches further right than
-- both by a rounding step
SELECT relate(geometry 'GeometryCollection(Polygon((-37 0,9.999999999999998 0,9.999999999999998 10,-37 10,-37 0)),CurvePolygon(CompoundCurve(CircularString(3 93,10 100,3 107),(3 107,3 93))))',
    geometry 'Polygon((-36 4,9.999999999999996 5,-36 6,-36 4))'),
  contains(geometry 'GeometryCollection(Polygon((-37 0,9.999999999999998 0,9.999999999999998 10,-37 10,-37 0)),CurvePolygon(CompoundCurve(CircularString(3 93,10 100,3 107),(3 107,3 93))))',
    geometry 'Polygon((-36 4,9.999999999999996 5,-36 6,-36 4))');
-- Arcs whose points are decimal roundings of points of the circle of the
-- first lie exactly on other circles: the first crosses it once, inside both,
-- and the second meets it nowhere
SELECT intersects(geometry 'Circularstring(0 2,2 4,4 2)',
    geometry 'Circularstring(0.12061475842818314 1.3159597133486627,0.047407985760133275 2.4328792278762057,0.5857864376269051 3.414213562373095)'),
  touches(geometry 'Circularstring(0 2,2 4,4 2)',
    geometry 'Circularstring(0.12061475842818314 1.3159597133486627,0.047407985760133275 2.4328792278762057,0.5857864376269051 3.414213562373095)');
SELECT intersects(geometry 'Circularstring(0 2000000,2000000 4000000,4000000 2000000)',
  geometry 'Circularstring(0 2000000.0000000002,585786.437626905 3414213.562373095,2000000.0000000002 4000000)');
-- Each arc against an arc of decimal roundings of points of its circle, at
-- sizes 2, 2e6, 2e-6 and 2^41: the pairs whose matrix differs from the one
-- their meetings, placed exactly, give
SELECT n FROM (VALUES
  (1, geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)',
    geometry 'Circularstring(0.0 2.0000000000000004,0.5857864376269051 3.414213562373095,2.0 4.0)', '001FF0102'),
  (2, geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)',
    geometry 'Circularstring(0.03038449397558396 2.3472963553338606,0.5857864376269051 3.414213562373095,1.6527036446661394 3.9696155060244163)', '0F1FF0102'),
  (3, geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)',
    geometry 'Circularstring(0.2679491924311226 3.0,2.0 4.0,3.7320508075688776 3.0)', '0F1FF0102'),
  (4, geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)',
    geometry 'Circularstring(1.0000000000000004 3.7320508075688776,3.0 3.732050807568877,4.0 2.0)', '0F1F00102'),
  (5, geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)',
    geometry 'Circularstring(0.12061475842818314 1.3159597133486627,0.047407985760133275 2.4328792278762057,0.5857864376269051 3.414213562373095)', '0F1FF0102'),
  (6, geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)',
    geometry 'Circularstring(0.0 2000000.0000000002,585786.437626905 3414213.562373095,2000000.0000000002 4000000.0)', 'FF1FF0102'),
  (7, geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)',
    geometry 'Circularstring(30384.49397558393 2347296.3553338605,585786.437626905 3414213.562373095,1652703.6446661395 3969615.506024416)', '0F1FF0102'),
  (8, geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)',
    geometry 'Circularstring(267949.19243112253 3000000.0,2000000.0000000002 4000000.0,3732050.8075688775 3000000.0)', 'FF1FF0102'),
  (9, geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)',
    geometry 'Circularstring(1000000.0000000005 3732050.8075688775,3000000.0 3732050.807568877,4000000.0 2000000.0)', 'FF1F00102'),
  (10, geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)',
    geometry 'Circularstring(120614.75842818315 1315959.7133486627,47407.98576013325 2432879.2278762055,585786.437626905 3414213.562373095)', '0F1FF0102'),
  (11, geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)',
    geometry 'Circularstring(0.0 2.0000000000000003e-06,5.85786437626905e-07 3.4142135623730953e-06,2e-06 4e-06)', 'F01FF0102'),
  (12, geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)',
    geometry 'Circularstring(3.0384493975583886e-08 2.3472963553338605e-06,5.85786437626905e-07 3.4142135623730953e-06,1.6527036446661393e-06 3.969615506024416e-06)', '0F1FF0102'),
  (13, geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)',
    geometry 'Circularstring(2.6794919243112256e-07 2.9999999999999997e-06,2e-06 4e-06,3.7320508075688773e-06 2.9999999999999997e-06)', '0F1FF0102'),
  (14, geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)',
    geometry 'Circularstring(1.0000000000000004e-06 3.7320508075688773e-06,3e-06 3.732050807568877e-06,4e-06 2e-06)', 'FF1F00102'),
  (15, geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)',
    geometry 'Circularstring(1.2061475842818312e-07 1.3159597133486625e-06,4.7407985760133106e-08 2.4328792278762054e-06,5.85786437626905e-07 3.4142135623730953e-06)', 'FF1FF0102'),
  (16, geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)',
    geometry 'Circularstring(0.0 2199023255552.0005,644078999564.2627 3753967511539.7373,2199023255552.0 4398046511104.0)', '001FF0102'),
  (17, geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)',
    geometry 'Circularstring(33408104430.244385 2580879636525.805,644078999564.2627 3753967511539.7373,1817166874578.1948 4364638406673.756)', '0F1FF0102'),
  (18, geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)',
    geometry 'Circularstring(294613252731.20825 3298534883328.0,2199023255552.0 4398046511104.0,4103433258372.792 3298534883328.0)', '0F1FF0102'),
  (19, geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)',
    geometry 'Circularstring(1099511627776.0005 4103433258372.792,3298534883328.0 4103433258372.7915,4398046511104.0 2199023255552.0)', '0F1F00102'),
  (20, geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)',
    geometry 'Circularstring(132617329373.18066 1446913006511.6265,52125631592.70557 2674979000024.585,644078999564.2627 3753967511539.7373)', '0F1FF0102')
) AS t(n, a, b, m)
WHERE relate(a, b) <> m;
-- A segment from each end of an arc of decimal roundings of points of the
-- circle of another, away from its centre, against the area that arc closes
-- with its chord and against the arc alone: the pairs whose matrix differs
-- from the one the end, placed exactly, gives
SELECT n FROM (VALUES
  (1, geometry 'Linestring(2.0 4.0,2.0 6.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2.0,2.0 4.0,4.0 2.0),(4.0 2.0,0.0 2.0)))', 'FF1F00212',
    geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)', 'FF10F0102'),
  (2, geometry 'Linestring(0.03038449397558396 2.3472963553338606,-1.939231012048832 2.694592710667721)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2.0,2.0 4.0,4.0 2.0),(4.0 2.0,0.0 2.0)))', '1010F0212',
    geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)', '0F1FF0102'),
  (3, geometry 'Linestring(1.6527036446661394 3.9696155060244163,1.3054072893322788 5.9392310120488325)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2.0,2.0 4.0,4.0 2.0),(4.0 2.0,0.0 2.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)', 'FF1FF0102'),
  (4, geometry 'Linestring(0.2679491924311226 3.0,-1.4641016151377548 4.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2.0,2.0 4.0,4.0 2.0),(4.0 2.0,0.0 2.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)', 'FF1FF0102'),
  (5, geometry 'Linestring(3.7320508075688776 3.0,5.464101615137755 4.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2.0,2.0 4.0,4.0 2.0),(4.0 2.0,0.0 2.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)', 'FF1FF0102'),
  (6, geometry 'Linestring(1.0000000000000004 3.7320508075688776,8.881784197001252e-16 5.464101615137755)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2.0,2.0 4.0,4.0 2.0),(4.0 2.0,0.0 2.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)', 'FF1FF0102'),
  (7, geometry 'Linestring(0.5857864376269051 3.414213562373095,-0.8284271247461898 4.82842712474619)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2.0,2.0 4.0,4.0 2.0),(4.0 2.0,0.0 2.0)))', '1010F0212',
    geometry 'Circularstring(0.0 2.0,2.0 4.0,4.0 2.0)', '0F1FF0102'),
  (8, geometry 'Linestring(2000000.0000000002 4000000.0,2000000.0000000005 6000000.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0),(4000000.0 2000000.0,0.0 2000000.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)', 'FF1FF0102'),
  (9, geometry 'Linestring(30384.49397558393 2347296.3553338605,-1939231.0120488321 2694592.710667721)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0),(4000000.0 2000000.0,0.0 2000000.0)))', '1010F0212',
    geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)', '0F1FF0102'),
  (10, geometry 'Linestring(1652703.6446661395 3969615.506024416,1305407.289332279 5939231.012048832)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0),(4000000.0 2000000.0,0.0 2000000.0)))', '1010F0212',
    geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)', '0F1FF0102'),
  (11, geometry 'Linestring(267949.19243112253 3000000.0,-1464101.615137755 4000000.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0),(4000000.0 2000000.0,0.0 2000000.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)', 'FF1FF0102'),
  (12, geometry 'Linestring(3732050.8075688775 3000000.0,5464101.615137755 4000000.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0),(4000000.0 2000000.0,0.0 2000000.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)', 'FF1FF0102'),
  (13, geometry 'Linestring(1000000.0000000005 3732050.8075688775,9.313225746154785e-10 5464101.615137755)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0),(4000000.0 2000000.0,0.0 2000000.0)))', '1010F0212',
    geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)', '0F1FF0102'),
  (14, geometry 'Linestring(585786.437626905 3414213.562373095,-828427.1247461899 4828427.12474619)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0),(4000000.0 2000000.0,0.0 2000000.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2000000.0,2000000.0 4000000.0,4000000.0 2000000.0)', 'FF1FF0102'),
  (15, geometry 'Linestring(2e-06 4e-06,2e-06 6e-06)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06),(4e-06 2e-06,0.0 2e-06)))', 'FF1F00212',
    geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)', 'FF10F0102'),
  (16, geometry 'Linestring(3.0384493975583886e-08 2.3472963553338605e-06,-1.939231012048832e-06 2.694592710667721e-06)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06),(4e-06 2e-06,0.0 2e-06)))', '1010F0212',
    geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)', '0F1FF0102'),
  (17, geometry 'Linestring(1.6527036446661393e-06 3.969615506024416e-06,1.3054072893322786e-06 5.939231012048832e-06)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06),(4e-06 2e-06,0.0 2e-06)))', '1010F0212',
    geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)', '0F1FF0102'),
  (18, geometry 'Linestring(2.6794919243112256e-07 2.9999999999999997e-06,-1.4641016151377548e-06 3.999999999999999e-06)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06),(4e-06 2e-06,0.0 2e-06)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)', 'FF1FF0102'),
  (19, geometry 'Linestring(3.7320508075688773e-06 2.9999999999999997e-06,5.464101615137754e-06 3.999999999999999e-06)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06),(4e-06 2e-06,0.0 2e-06)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)', 'FF1FF0102'),
  (20, geometry 'Linestring(1.0000000000000004e-06 3.7320508075688773e-06,8.470329472543003e-22 5.464101615137754e-06)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06),(4e-06 2e-06,0.0 2e-06)))', '1010F0212',
    geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)', '0F1FF0102'),
  (21, geometry 'Linestring(5.85786437626905e-07 3.4142135623730953e-06,-8.2842712474619e-07 4.828427124746191e-06)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06),(4e-06 2e-06,0.0 2e-06)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2e-06,2e-06 4e-06,4e-06 2e-06)', 'FF1FF0102'),
  (22, geometry 'Linestring(2199023255552.0 4398046511104.0,2199023255552.0 6597069766656.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0),(4398046511104.0 2199023255552.0,0.0 2199023255552.0)))', 'FF1F00212',
    geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)', 'FF10F0102'),
  (23, geometry 'Linestring(33408104430.244385 2580879636525.805,-2132207046691.5112 2962736017499.6104)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0),(4398046511104.0 2199023255552.0,0.0 2199023255552.0)))', '1010F0212',
    geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)', '0F1FF0102'),
  (24, geometry 'Linestring(1817166874578.1948 4364638406673.756,1435310493604.3896 6530253557795.512)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0),(4398046511104.0 2199023255552.0,0.0 2199023255552.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)', 'FF1FF0102'),
  (25, geometry 'Linestring(294613252731.20825 3298534883328.0,-1609796750089.5835 4398046511104.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0),(4398046511104.0 2199023255552.0,0.0 2199023255552.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)', 'FF1FF0102'),
  (26, geometry 'Linestring(4103433258372.792 3298534883328.0,6007843261193.584 4398046511104.0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0),(4398046511104.0 2199023255552.0,0.0 2199023255552.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)', 'FF1FF0102'),
  (27, geometry 'Linestring(1099511627776.0005 4103433258372.792,0.0009765625 6007843261193.584)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0),(4398046511104.0 2199023255552.0,0.0 2199023255552.0)))', 'FF1FF0212',
    geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)', 'FF1FF0102'),
  (28, geometry 'Linestring(644078999564.2627 3753967511539.7373,-910865256423.4746 5308911767527.475)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0),(4398046511104.0 2199023255552.0,0.0 2199023255552.0)))', '1010F0212',
    geometry 'Circularstring(0.0 2199023255552.0,2199023255552.0 4398046511104.0,4398046511104.0 2199023255552.0)', '0F1FF0102')
) AS t(n, l, a, ma, c, mc)
WHERE relate(l, a) <> ma OR relate(l, c) <> mc;
-- Two meetings of a long edge 5e-13 of its length apart: a segment across a
-- sliver of an area, straight and closed by an arc, a segment against a line
-- leaving it over a spike, both ways round, and the ring of a square a line
-- runs along but over a gap: the pairs whose matrix differs from the exact one
SELECT n FROM (VALUES
  (1, geometry 'Linestring(0 0,1.0 0)',
    geometry 'Polygon((0.5 -1.0,0.5000000000005 -1.0,0.50000000000025 1.0,0.5 -1.0))', '101FF0212'),
  (2, geometry 'Linestring(0 0,1.0 0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0.5 -1.0,0.50000000000025 -1.1,0.5000000000005 -1.0),(0.5000000000005 -1.0,0.50000000000025 1.0,0.5 -1.0)))', '101FF0212'),
  (3, geometry 'Linestring(0 0,1.0 0)',
    geometry 'Linestring(0 0,0.5 0,0.50000000000025 1.0,0.5000000000005 0,1.0 0)', '1F1F0F1F2'),
  (4, geometry 'Linestring(0 0,0.5 0,0.50000000000025 1.0,0.5000000000005 0,1.0 0)',
    geometry 'Linestring(0 0,1.0 0)', '1F1F0F1F2'),
  (5, geometry 'Multilinestring((0 0,0.5 0),(0.5000000000005 0,1.0 0,1.0 1.0,0 1.0,0 0))',
    geometry 'Polygon((0 0,1.0 0,1.0 1.0,0 1.0,0 0))', 'F1FF0F212'),
  (6, geometry 'Linestring(0 0,1000000.0 0)',
    geometry 'Polygon((500000.0 -1.0,500000.0000005 -1.0,500000.00000025 1.0,500000.0 -1.0))', '101FF0212'),
  (7, geometry 'Linestring(0 0,1000000.0 0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(500000.0 -1.0,500000.00000025 -1.1,500000.0000005 -1.0),(500000.0000005 -1.0,500000.00000025 1.0,500000.0 -1.0)))', '101FF0212'),
  (8, geometry 'Linestring(0 0,1000000.0 0)',
    geometry 'Linestring(0 0,500000.0 0,500000.00000025 1.0,500000.0000005 0,1000000.0 0)', '1F1F0F1F2'),
  (9, geometry 'Linestring(0 0,500000.0 0,500000.00000025 1.0,500000.0000005 0,1000000.0 0)',
    geometry 'Linestring(0 0,1000000.0 0)', '1F1F0F1F2'),
  (10, geometry 'Multilinestring((0 0,500000.0 0),(500000.0000005 0,1000000.0 0,1000000.0 1000000.0,0 1000000.0,0 0))',
    geometry 'Polygon((0 0,1000000.0 0,1000000.0 1000000.0,0 1000000.0,0 0))', 'F1FF0F212'),
  (11, geometry 'Linestring(0 0,1.152921504606847e+18 0)',
    geometry 'Polygon((5.764607523034235e+17 -1152921504606.847,5.76460752304e+17 -1152921504606.847,5.764607523037117e+17 1152921504606.847,5.764607523034235e+17 -1152921504606.847))', '101FF0212'),
  (12, geometry 'Linestring(0 0,1.152921504606847e+18 0)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(5.764607523034235e+17 -1152921504606.847,5.764607523037117e+17 -1268213655067.5317,5.76460752304e+17 -1152921504606.847),(5.76460752304e+17 -1152921504606.847,5.764607523037117e+17 1152921504606.847,5.764607523034235e+17 -1152921504606.847)))', '101FF0212'),
  (13, geometry 'Linestring(0 0,1.152921504606847e+18 0)',
    geometry 'Linestring(0 0,5.764607523034235e+17 0,5.764607523037117e+17 1152921504606.847,5.76460752304e+17 0,1.152921504606847e+18 0)', '1F1F0F1F2'),
  (14, geometry 'Linestring(0 0,5.764607523034235e+17 0,5.764607523037117e+17 1152921504606.847,5.76460752304e+17 0,1.152921504606847e+18 0)',
    geometry 'Linestring(0 0,1.152921504606847e+18 0)', '1F1F0F1F2'),
  (15, geometry 'Multilinestring((0 0,5.764607523034235e+17 0),(5.76460752304e+17 0,1.152921504606847e+18 0,1.152921504606847e+18 1.152921504606847e+18,0 1.152921504606847e+18,0 0))',
    geometry 'Polygon((0 0,1.152921504606847e+18 0,1.152921504606847e+18 1.152921504606847e+18,0 1.152921504606847e+18,0 0))', 'F1FF0F212')
) AS t(n, a, b, m)
WHERE relate(a, b) <> m;
-- Two arcs of one circle sharing a stretch sqrt(250) long on a radius up to
-- 7e13, both ways round: the pairs whose matrix differs from the exact one
SELECT n FROM (VALUES
  (1, geometry 'Circularstring(16492674416650 5497558138875,14293651161099 9895604649982,9895604649982 14293651161099)',
    geometry 'Circularstring(9895604649995 14293651161090,5497558138875 16492674416650,-5497558138890 16492674416645)', '1010F0102'),
  (2, geometry 'Circularstring(9895604649995 14293651161090,5497558138875 16492674416650,-5497558138890 16492674416645)',
    geometry 'Circularstring(16492674416650 5497558138875,14293651161099 9895604649982,9895604649982 14293651161099)', '1010F0102'),
  (3, geometry 'Circularstring(32985348833290 10995116277755,28587302322187 19791209299966,19791209299966 28587302322187)',
    geometry 'Circularstring(19791209299979 28587302322178,10995116277755 32985348833290,-10995116277770 32985348833285)', '1010F0102'),
  (4, geometry 'Circularstring(19791209299979 28587302322178,10995116277755 32985348833290,-10995116277770 32985348833285)',
    geometry 'Circularstring(32985348833290 10995116277755,28587302322187 19791209299966,19791209299966 28587302322187)', '1010F0102'),
  (5, geometry 'Circularstring(65970697666570 21990232555515,57174604644363 39582418599934,39582418599934 57174604644363)',
    geometry 'Circularstring(39582418599947 57174604644354,21990232555515 65970697666570,-21990232555530 65970697666565)', '1010F0102'),
  (6, geometry 'Circularstring(39582418599947 57174604644354,21990232555515 65970697666570,-21990232555530 65970697666565)',
    geometry 'Circularstring(65970697666570 21990232555515,57174604644363 39582418599934,39582418599934 57174604644363)', '1010F0102')
) AS t(n, a, b, m)
WHERE relate(a, b) <> m;
-- A triangle within a box, a vertex of it a rounding step from a side
SELECT relate(geometry 'Polygon((-37 0,10 0,10 10,-37 10,-37 0))',
    geometry 'Polygon((-36 4,9.999999999999998 5,-36 6,-36 4))'),
  contains(geometry 'Polygon((-37 0,10 0,10 10,-37 10,-37 0))',
    geometry 'Polygon((-36 4,9.999999999999998 5,-36 6,-36 4))'),
  covers(geometry 'Polygon((-37 0,10 0,10 10,-37 10,-37 0))',
    geometry 'Polygon((-36 4,9.999999999999998 5,-36 6,-36 4))');
-- A triangle within another, every vertex of it a rounding step from one side
SELECT relate(a, b), relate(b, a), contains(a, b), covers(a, b), touches(a, b)
FROM (VALUES
  (geometry 'Polygon((-6.315414580073416 8.562942557078966,-8 7.9,-5.458270406153698 2.1910945116872593,-6.315414580073416 8.562942557078966))',
    geometry 'Polygon((-7.999999999999998 7.899999999999998,-7.999999999999999 7.899999999999999,-6.8979139108998675 5.424636240656953,-7.999999999999998 7.899999999999998))')
) AS t(a, b);
-- A line that starts a rounding step outside an area and ends on it, one that
-- meets the area at its end alone, one along a side and past it, and one through
-- two vertices, both ways round
SELECT n, relate(a, b), relate(b, a) FROM (VALUES
  (1, geometry 'Linestring(1249999.9999999998 -2499999.999999999,3000000 -1000000)',
    geometry 'Polygon((-4000000 -7000000,4000000 -5000000,3000000 -1000000,-4000000 -7000000))'),
  (2, geometry 'Linestring(100000000000000 100000000000006,100000000000000 100000000000005)',
    geometry 'Polygon((100000000000002 100000000000003,100000000000000 100000000000006,100000000000005 100000000000003,100000000000002 100000000000003))'),
  (3, geometry 'Linestring(1 0,5 0)', geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (4, geometry 'Linestring(-1 -1,5 5)', geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (5, geometry 'Linestring(0 2,4 2)', geometry 'Polygon((0 0,4 0,4 4,2 2,0 4,0 0))')
) AS t(n, a, b);
-- A line and an area with arcs, both ways round: a line that crosses an arc a
-- rounding step from its end, one with an end on an arc, a chord of an area
-- bounded by arcs alone, a line that touches an arc from inside, a tangent that
-- starts at the end of an arc, a chord of a half disc, a diameter of one of two
-- discs from the point where they touch, and a diagonal to a vertex the ring
-- repeats
SELECT n, relate(a, b), relate(b, a) FROM (VALUES
  (1, geometry 'Linestring(-0.1 -0.30000000000000004,0.1 -0.2,0.30000000000000004 -0.1,-0.1 -0.30000000000000004)',
    geometry 'CurvePolygon(CompoundCurve(CircularString(-0.1 -0.30000000000000004,0.10000000000000003 -0.45,0.1 -0.2),(0.1 -0.2,0.30000000000000004 -0.1),CircularString(0.30000000000000004 -0.1,-0.10000000000000002 0.2,-0.1 -0.30000000000000004)))'),
  (2, geometry 'MultiLinestring((500000.1 -500000.5,500000.7 -500000.5,500000.7 -500000.3),(500000.7 -500000.5,500000.2982077367 -500000.5))',
    geometry 'CurvePolygon(CompoundCurve(CircularString(500000.1 -500000.5,500000.4 -500001.10000000003,500000.7 -500000.5),CircularString(500000.7 -500000.5,500000.6 -500000.4,500000.7 -500000.3),CircularString(500000.7 -500000.3,500000.35000000003 -500000.25,500000.1 -500000.5)))'),
  (3, geometry 'Linestring(3 0,4 2)', geometry 'CurvePolygon(CompoundCurve(CircularString(3 0,4.5 0.5,4 2),CircularString(4 2,2.5 1.5,3 0)))'),
  (4, geometry 'Linestring(1 1,3 1)', geometry 'CurvePolygon(CompoundCurve(CircularString(0 0,2 2,4 0),CircularString(4 0,2 1,0 0)))'),
  (5, geometry 'Linestring(5 0,5 -4)', geometry 'CurvePolygon(CompoundCurve(CircularString(5 0,0 5,-5 0),(-5 0,5 0)))'),
  (6, geometry 'Linestring(3 4,-3 4)', geometry 'CurvePolygon(CompoundCurve(CircularString(5 0,0 5,-5 0),(-5 0,5 0)))'),
  (7, geometry 'Linestring(1999999999999996 -2000000000000003,1999999999999988 -2000000000000009)',
    geometry 'MultiSurface(CurvePolygon(CircularString(1999999999999997 -1999999999999996,2000000000000003 -2000000000000004,1999999999999997 -1999999999999996)),CurvePolygon(CircularString(1999999999999988 -2000000000000009,1999999999999996 -2000000000000003,1999999999999988 -2000000000000009)))'),
  (8, geometry 'Linestring(4 4,0 0)', geometry 'Polygon((0 0,0 0,4 0,4 4,0 4,0 0))')
) AS t(n, a, b);
-- An input vertex of the circle of an arc a few units past its end, on a
-- radius up to 7e13, against the arc and the curve polygon it closes with
-- its chord, both ways round: the pairs whose matrix differs from the exact one
SELECT n FROM (VALUES
  (1, geometry 'Point(9895604649982 14293651161099)',
    geometry 'Circularstring(16492674416650 5497558138875,14293651161099 9895604649982,9895604649995 14293651161090)', 'FF0FFF102'),
  (2, geometry 'Circularstring(16492674416650 5497558138875,14293651161099 9895604649982,9895604649995 14293651161090)',
    geometry 'Point(9895604649982 14293651161099)', 'FF1FF00F2'),
  (3, geometry 'Point(9895604649982 14293651161099)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(16492674416650 5497558138875,14293651161099 9895604649982,9895604649995 14293651161090),(9895604649995 14293651161090,16492674416650 5497558138875)))', 'FF0FFF212'),
  (4, geometry 'Curvepolygon(Compoundcurve(Circularstring(16492674416650 5497558138875,14293651161099 9895604649982,9895604649995 14293651161090),(9895604649995 14293651161090,16492674416650 5497558138875)))',
    geometry 'Point(9895604649982 14293651161099)', 'FF2FF10F2'),
  (5, geometry 'Point(19791209299966 28587302322187)',
    geometry 'Circularstring(32985348833290 10995116277755,28587302322187 19791209299966,19791209299979 28587302322178)', 'FF0FFF102'),
  (6, geometry 'Circularstring(32985348833290 10995116277755,28587302322187 19791209299966,19791209299979 28587302322178)',
    geometry 'Point(19791209299966 28587302322187)', 'FF1FF00F2'),
  (7, geometry 'Point(19791209299966 28587302322187)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(32985348833290 10995116277755,28587302322187 19791209299966,19791209299979 28587302322178),(19791209299979 28587302322178,32985348833290 10995116277755)))', 'FF0FFF212'),
  (8, geometry 'Curvepolygon(Compoundcurve(Circularstring(32985348833290 10995116277755,28587302322187 19791209299966,19791209299979 28587302322178),(19791209299979 28587302322178,32985348833290 10995116277755)))',
    geometry 'Point(19791209299966 28587302322187)', 'FF2FF10F2'),
  (9, geometry 'Point(39582418599934 57174604644363)',
    geometry 'Circularstring(65970697666570 21990232555515,57174604644363 39582418599934,39582418599947 57174604644354)', 'FF0FFF102'),
  (10, geometry 'Circularstring(65970697666570 21990232555515,57174604644363 39582418599934,39582418599947 57174604644354)',
    geometry 'Point(39582418599934 57174604644363)', 'FF1FF00F2'),
  (11, geometry 'Point(39582418599934 57174604644363)',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(65970697666570 21990232555515,57174604644363 39582418599934,39582418599947 57174604644354),(39582418599947 57174604644354,65970697666570 21990232555515)))', 'FF0FFF212'),
  (12, geometry 'Curvepolygon(Compoundcurve(Circularstring(65970697666570 21990232555515,57174604644363 39582418599934,39582418599947 57174604644354),(39582418599947 57174604644354,65970697666570 21990232555515)))',
    geometry 'Point(39582418599934 57174604644363)', 'FF2FF10F2')
) AS t(n, a, b, m)
WHERE relate(a, b) <> m;
-- A line of straight edges holds no stretch of a circle, however small
SELECT relate(geometry 'Linestring(0 -1e-13,4e-13 -1e-13)',
    geometry 'Curvepolygon(Circularstring(0 0,2e-13 2e-13,4e-13 0,2e-13 -2e-13,0 0))'),
  relate(geometry 'Linestring(0 -1,4 -1)',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))');
-- and a piece of a circle holds no stretch of a straight side, the square
-- of the extent of a circle pulled in at its bottom by one unit in the last
-- place cutting the circle drawn as a closed curve
SELECT relate(geometry 'Polygon((1021 -514.9999999999999,1027 -514.9999999999999,1027 -509,1021 -509,1021 -514.9999999999999))',
  geometry 'Circularstring(1021 -512,1024 -509,1027 -512,1024 -515,1021 -512)');

-- A TIN covers what its triangles cover written any other way
SELECT relate(geometry 'Tin Z (((0 0 0,0 1 0,1 1 0,0 0 0)),((0 0 0,1 1 0,1 0 0,0 0 0)))',
  geometry 'Linestring(0 0,2 2)');

-- A polyhedral surface covers what its faces cover.  The unit cube is the case
-- that says so about a watertight solid: four of its six faces stand
-- perpendicular to the plane, so each projects to a ring enclosing no area, and
-- what the cube covers is the unit square the row above answers for
SELECT relate(geometry 'Polyhedralsurface Z (
  ((0 0 0,0 1 0,1 1 0,1 0 0,0 0 0)),
  ((0 0 0,0 0 1,0 1 1,0 1 0,0 0 0)),
  ((0 0 0,1 0 0,1 0 1,0 0 1,0 0 0)),
  ((1 1 1,1 0 1,0 0 1,0 1 1,1 1 1)),
  ((1 1 1,1 1 0,1 0 0,1 0 1,1 1 1)),
  ((1 1 1,0 1 1,0 1 0,1 1 0,1 1 1)))',
  geometry 'Linestring(0 0,2 2)');

-- A pattern is matched against that matrix
SELECT relate(geometry 'Point(1 1)', geometry 'Point(1 1)', '0FFFFFFF2');
-- A pattern is read in any case, and is nine symbols among T, F, *, 0, 1 and 2
SELECT relate(geometry 'Point(1 1)', geometry 'Point(1 1)', 't*fff*ff*');
SELECT relate(geometry 'Point(1 1)', geometry 'Point(2 2)', 't*fff*ff*');
SELECT relate(geometry 'Point(1 1)', geometry 'Point(1 1)', 'T*F');
SELECT relate(geometry 'Point(1 1)', geometry 'Point(1 1)', 'T*FFF*FF*F');
SELECT relate(geometry 'Point(1 1)', geometry 'Point(1 1)', 'T*FFF*FFX');
-- The boundary of a surface lies off a line crossing one of its arcs at the
-- middle point the arc is drawn through, beside a square the line crosses
SELECT relate(geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))',
    geometry 'Linestring(2 -3,2 3)'),
  relate(geometry 'Polygon((0 -2,4 -2,4 2,0 2,0 -2))',
    geometry 'Linestring(2 -3,2 3)');

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Spatial relationships
-- Each answers as the PostGIS function of the same name with the prefix ST_ on
-- the same pair, read in both orders: a point inside, on the boundary of and
-- outside a square, a line crossing it, a square inside it, a square sharing an
-- edge, an edge of it, a multipoint across it, a square overlapping it and an
-- empty geometry
-------------------------------------------------------------------------------

WITH g(id, geom) AS (VALUES
  (1, geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (3, geometry 'Point(4 2)'),
  (4, geometry 'Point(5 5)'),
  (5, geometry 'Linestring(2 2,6 2)'),
  (6, geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'),
  (7, geometry 'Polygon((4 0,6 0,6 4,4 4,4 0))'),
  (8, geometry 'Linestring(0 0,4 0)'),
  (9, geometry 'MultiPoint(1 1,5 5)'),
  (10, geometry 'Polygon((2 2,6 2,6 6,2 6,2 2))'),
  (11, geometry 'Point empty')),
pairs AS (SELECT a.geom AS a, b.geom AS b FROM g a, g b)
SELECT count(*) AS pairs,
  count(*) FILTER (WHERE contains(a, b) IS DISTINCT FROM ST_Contains(a, b)) AS contains,
  count(*) FILTER (WHERE covers(a, b) IS DISTINCT FROM ST_Covers(a, b)) AS covers,
  count(*) FILTER (WHERE disjoint(a, b) IS DISTINCT FROM ST_Disjoint(a, b)) AS disjoint,
  count(*) FILTER (WHERE intersects(a, b) IS DISTINCT FROM ST_Intersects(a, b)) AS intersects,
  count(*) FILTER (WHERE touches(a, b) IS DISTINCT FROM ST_Touches(a, b)) AS touches,
  count(*) FILTER (WHERE geoEquals(a, b) IS DISTINCT FROM ST_Equals(a, b)) AS equals,
  count(*) FILTER (WHERE dwithin(a, b, 1.5) IS DISTINCT FROM ST_DWithin(a, b, 1.5)) AS dwithin,
  count(*) FILTER (WHERE relate(a, b, 'T*****FF*') IS DISTINCT FROM ST_Relate(a, b, 'T*****FF*')) AS relate
FROM pairs;

-- How many of the pairs each relationship holds for, so that agreement is not
-- the agreement of two functions answering false throughout
WITH g(id, geom) AS (VALUES
  (1, geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (3, geometry 'Point(4 2)'),
  (4, geometry 'Point(5 5)'),
  (5, geometry 'Linestring(2 2,6 2)'),
  (6, geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'),
  (7, geometry 'Polygon((4 0,6 0,6 4,4 4,4 0))'),
  (8, geometry 'Linestring(0 0,4 0)'),
  (9, geometry 'MultiPoint(1 1,5 5)'),
  (10, geometry 'Polygon((2 2,6 2,6 6,2 6,2 2))'),
  (11, geometry 'Point empty')),
pairs AS (SELECT a.geom AS a, b.geom AS b FROM g a, g b)
SELECT count(*) FILTER (WHERE contains(a, b)) AS contains,
  count(*) FILTER (WHERE covers(a, b)) AS covers,
  count(*) FILTER (WHERE disjoint(a, b)) AS disjoint,
  count(*) FILTER (WHERE intersects(a, b)) AS intersects,
  count(*) FILTER (WHERE touches(a, b)) AS touches,
  count(*) FILTER (WHERE geoEquals(a, b)) AS equals,
  count(*) FILTER (WHERE dwithin(a, b, 1.5)) AS dwithin,
  count(*) FILTER (WHERE relate(a, b, 'T*****FF*')) AS relate
FROM pairs;

-- Equality reads the points, so two lines with different vertices are equal
SELECT geoEquals(geometry 'Linestring(0 0,2 0)', geometry 'Linestring(0 0,1 0,2 0)');
SELECT geoEquals(geometry 'Linestring(0 0,2 0)', geometry 'Linestring(0 0,3 0)');
/* Errors */
SELECT geoEquals(geometry 'Linestring Z(0 0 0,1 1 1)', geometry 'Linestring Z(0 0 1,1 1 0)');

-- A relationship over two geometries with Z is tested in 3D, as the PostGIS
-- functions with the prefix ST_3D; over a geometry with Z and one without, in 2D
SELECT intersects(geometry 'Point(1 1 1)', geometry 'Point(1 1 2)'),
  ST_3DIntersects(geometry 'Point(1 1 1)', geometry 'Point(1 1 2)');
SELECT intersects(geometry 'Point(1 1 1)', geometry 'Point(1 1)'),
  ST_Intersects(geometry 'Point(1 1 1)', geometry 'Point(1 1)');
SELECT disjoint(geometry 'Point(1 1 1)', geometry 'Point(1 1 2)');
SELECT dwithin(geometry 'Point(0 0 0)', geometry 'Point(0 0 2)', 1.5),
  ST_3DDWithin(geometry 'Point(0 0 0)', geometry 'Point(0 0 2)', 1.5);
SELECT dwithin(geometry 'Point(0 0 0)', geometry 'Point(0 0)', 1.5);
-- A distance is compared with the exact one, whatever double that rounds to
SELECT dwithin(geometry 'Point(0 0)', geometry 'Point(2 3)', 3.605551275463989),
  dwithin(geometry 'Point(0 0)', geometry 'Point(2 3)', 3.6055512754639896),
  dwithin(geometry 'Point(0 0)', geometry 'Point(1 2)', 2.23606797749979);
SELECT dwithin(geometry 'Point(0.5 4.9406564584124654e-324)',
    geometry 'Linestring(0 0,1 4.9406564584124654e-324)', 0),
  dwithin(geometry 'Point(0.5 4.9406564584124654e-324)',
    geometry 'Linestring(0 0,1 0)', 0),
  dwithin(geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))', geometry 'Point(2 2)', 0);
SELECT dwithin(geometry 'Point(0 0 0)', geometry 'Point(2 3 0)', 3.605551275463989),
  dwithin(geometry 'Point(0 0 0)', geometry 'Point(2 3 0)', 3.6055512754639896),
  dwithin(geometry 'Point(0 0 0)', geometry 'Point(1 2 2)', 3);
SELECT dwithin(geometry 'Linestring(0 0 0,2 0 0)',
    geometry 'Linestring(1 -1 3,1 1 3)', 3),
  dwithin(geometry 'Linestring(0 0 0,2 0 0)',
    geometry 'Linestring(1 -1 3,1 1 3)', 2.9999999999999996),
  dwithin(geometry 'Linestring(-1 0 -2,1 0 2)',
    geometry 'Linestring(0 -1 4.9406564584124654e-324,0 1 4.9406564584124654e-324)', 0);
SELECT dwithin(geometry 'Point(0 0 0)',
    geometry 'Triangle((1 0 0,0 1 0,0 0 1,1 0 0))', 0.5773502691896257),
  dwithin(geometry 'Point(0 0 0)',
    geometry 'Triangle((1 0 0,0 1 0,0 0 1,1 0 0))', 0.5773502691896258),
  dwithin(geometry 'Polygon((0 0 0,9 0 0,9 9 0,0 9 0,0 0 0))',
    geometry 'Triangle((-1 -1 3,20 -1 3,-1 20 3,-1 -1 3))', 3),
  dwithin(geometry 'Point(4.5 4.5 1)',
    geometry 'Polygon((0 0 0,9 0 0,9 9 0,0 9 0,0 0 0),(3 3 0,6 3 0,6 6 0,3 6 0,3 3 0))',
    1.8027756377319946);
-- A product of the normal of a face below the doubles is read within the bound
-- of the first test in doubles, so a point or a segment far along the face
-- lies on its exact side: the face (0 0 0, 2^1000 2^-74 0, 0 0 2^-1001), whose
-- normal has the product 2^-74 2^-1001, and the points (2^999 +-2^-75 2^-1003)
-- at the distances 0 and 2^-74 of its plane, read at the distance 1.5 2^-75
SELECT dwithin(geometry 'Triangle((0 0 0,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 4.6663180925160944e-302,0 0 0))',
    geometry 'Point(5.357543035931337e+300 2.6469779601696886e-23 1.1665795231290236e-302)', 3.970466940254533e-23),
  dwithin(geometry 'Triangle((0 0 0,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 4.6663180925160944e-302,0 0 0))',
    geometry 'Point(5.357543035931337e+300 -2.6469779601696886e-23 1.1665795231290236e-302)', 3.970466940254533e-23),
  intersects(geometry 'Triangle((0 0 0,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 4.6663180925160944e-302,0 0 0))',
    geometry 'Point(5.357543035931337e+300 2.6469779601696886e-23 1.1665795231290236e-302)'),
  intersects(geometry 'Triangle((0 0 0,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 4.6663180925160944e-302,0 0 0))',
    geometry 'Point(5.357543035931337e+300 -2.6469779601696886e-23 1.1665795231290236e-302)');
SELECT dwithin(geometry 'Triangle((0 0 0,4 1 0,0 0 4,0 0 0))', geometry 'Point(2 0.5 1)', 0.75),
  dwithin(geometry 'Triangle((0 0 0,4 1 0,0 0 4,0 0 0))', geometry 'Point(2 -0.5 1)', 0.75),
  intersects(geometry 'Triangle((0 0 0,4 1 0,0 0 4,0 0 0))', geometry 'Point(2 0.5 1)'),
  intersects(geometry 'Triangle((0 0 0,4 1 0,0 0 4,0 0 0))', geometry 'Point(2 -0.5 1)');
-- A segment with both ends on one side of a face meets it nowhere, the side of
-- each end read on the bound of every product: over the face above; over the
-- face (0 0 0, 2^1000 -2^-50 0, 0 2^-600 2^-50), whose orientation of the end
-- (0.5 0 2^-500) holds the product 2^-600 2^-500; beside two faces at unit
-- scale; and over the face (0 0 0, 2^551 2^-99 0, 0 0 2^-1001), whose normal
-- holds the product 2^-99 2^-1001, which the end (2^450 2^-201 0) of the
-- segment to (2^450 -1 0) scales to 2^-650, twice the other term of its side
SELECT intersects(geometry 'Triangle((0 0 0,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 4.6663180925160944e-302,0 0 0))',
    geometry 'Linestring(5.357543035931337e+300 9.926167350636332e-24 1.1665795231290236e-302,5.357543035931337e+300 -2.6469779601696886e-23 1.1665795231290236e-302)'),
  intersects(geometry 'Triangle((0 0 0,1.0715086071862673e+301 -8.881784197001252e-16 0,0 2.409919865102884e-181 8.881784197001252e-16,0 0 0))',
    geometry 'Linestring(0.5 0 3.054936363499605e-151,0.5 -1 3.054936363499605e-151)'),
  dwithin(geometry 'Triangle((0 0 0,1.0715086071862673e+301 -8.881784197001252e-16 0,0 2.409919865102884e-181 8.881784197001252e-16,0 0 0))',
    geometry 'Linestring(0.5 0 3.054936363499605e-151,0.5 -1 3.054936363499605e-151)', 0),
  intersects(geometry 'Triangle((0 0 0,4 1 0,0 0 4,0 0 0))', geometry 'Linestring(2 0.375 1,2 -0.5 1)'),
  intersects(geometry 'Triangle((0 0 0,4 -1 0,0 1 1,0 0 0))', geometry 'Linestring(0.5 0 0.5,0.5 -1 0.5)'),
  intersects(geometry 'Triangle((0 0 0,7.371020360979573e+165 1.5777218104420236e-30 0,0 0 4.6663180925160944e-302,0 0 0))',
    geometry 'Linestring(2.9073548971824276e+135 3.111507638930571e-61 0,2.9073548971824276e+135 -1 0)');
-- A face of four vertices whose normal holds a product below the doubles is
-- read on the orientation of its vertices: the face above as the polygon
-- (0 0 0, 0 0 2^-1001, 2^1000 2^-74 2^-1001, 2^1000 2^-74 0), beside the same
-- polygon at unit scale
SELECT dwithin(geometry 'Polygon((0 0 0,0 0 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 0))',
    geometry 'Point(5.357543035931337e+300 2.6469779601696886e-23 1.1665795231290236e-302)', 3.970466940254533e-23),
  dwithin(geometry 'Polygon((0 0 0,0 0 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 0))',
    geometry 'Point(5.357543035931337e+300 -2.6469779601696886e-23 1.1665795231290236e-302)', 3.970466940254533e-23),
  intersects(geometry 'Polygon((0 0 0,0 0 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 0))',
    geometry 'Point(5.357543035931337e+300 2.6469779601696886e-23 1.1665795231290236e-302)'),
  intersects(geometry 'Polygon((0 0 0,0 0 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 4.6663180925160944e-302,1.0715086071862673e+301 5.293955920339377e-23 0,0 0 0))',
    geometry 'Point(5.357543035931337e+300 -2.6469779601696886e-23 1.1665795231290236e-302)');
SELECT dwithin(geometry 'Polygon((0 0 0,0 0 4,4 1 4,4 1 0,0 0 0))', geometry 'Point(2 0.5 1)', 0.75),
  dwithin(geometry 'Polygon((0 0 0,0 0 4,4 1 4,4 1 0,0 0 0))', geometry 'Point(2 -0.5 1)', 0.75),
  intersects(geometry 'Polygon((0 0 0,0 0 4,4 1 4,4 1 0,0 0 0))', geometry 'Point(2 0.5 1)'),
  intersects(geometry 'Polygon((0 0 0,0 0 4,4 1 4,4 1 0,0 0 0))', geometry 'Point(2 -0.5 1)');
-- The magnitude of the normal of a face carries the squares of its
-- components below the doubles, so a distance far above them is read on
-- their bound: the face (0 0 0, 2^-270 0 0, 0 2^-270 2^-270), whose normal
-- (0, -2^-540, 2^-540) squares below the doubles, and the point
-- (2^-271, -2^400, 2^400) at the distance 2^400 sqrt(2), asked within
-- (1 + 2^-10) and (1 - 2^-10) of it, beside the same face at unit scale
SELECT dwithin(geometry 'Triangle((0 0 0,5.271098971615262e-82 0 0,0 5.271098971615262e-82 5.271098971615262e-82,0 0 0))',
    geometry 'Point(2.635549485807631e-82 -2.5822498780869086e+120 2.5822498780869086e+120)', 3.655419061525827e+120),
  dwithin(geometry 'Triangle((0 0 0,5.271098971615262e-82 0 0,0 5.271098971615262e-82 5.271098971615262e-82,0 0 0))',
    geometry 'Point(2.635549485807631e-82 -2.5822498780869086e+120 2.5822498780869086e+120)', 3.648286536527728e+120),
  dwithin(geometry 'Triangle((0 0 0,1 0 0,0 1 1,0 0 0))', geometry 'Point(0.5 -1 1)', 1.4155946303051001),
  dwithin(geometry 'Triangle((0 0 0,1 0 0,0 1 1,0 0 0))', geometry 'Point(0.5 -1 1)', 1.4128324944410902);
-- A point at exactly a distance of the plane of a face, its foot strictly
-- inside the face, lies within that distance where the squares of the normal
-- round below the doubles: the face (0 0 0, 2^86 3 2^84 0, 0 0 3 2^-622),
-- whose normal (9 2^-538, -12 2^-538, 0) squares below the doubles, and the
-- point (2^86, -13 2^82, 3 2^-624) at 5 2^84 of it, asked at that distance and
-- at the double below it, beside the same shape at unit scale
SELECT dwithin(geometry 'Triangle((0 0 0,7.737125245533627e+25 5.80284393415022e+25 0,0 0 1.7237090099593764e-187,0 0 0))',
    geometry 'Point(7.737125245533627e+25 -6.286414261996072e+25 4.309272524898441e-188)', 9.671406556917033e+25),
  dwithin(geometry 'Triangle((0 0 0,7.737125245533627e+25 5.80284393415022e+25 0,0 0 1.7237090099593764e-187,0 0 0))',
    geometry 'Point(7.737125245533627e+25 -6.286414261996072e+25 4.309272524898441e-188)', 9.671406556917032e+25),
  dwithin(geometry 'Triangle((0 0 0,4 3 0,0 0 3,0 0 0))', geometry 'Point(4 -3.25 0.75)', 5),
  dwithin(geometry 'Triangle((0 0 0,4 3 0,0 0 3,0 0 0))', geometry 'Point(4 -3.25 0.75)', 4.999999999999999);
-- A point at rest lies within a distance of a segment throughout only where
-- the square of its distance to the segment, read with the bound of a product
-- that underflows, lies below the square of the distance: the origin against
-- the segment from (0x1.8af9e0p-534, 0x1.5922e0p-534) to (1, 1), its first end
-- just past the distance 0x1.064308c165d8ep-533, beside the end (0.75, 1) at
-- 1.25 and at the double below it
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]',
    geometry 'Linestring(2.743551640021856e-161 2.3973580501209758e-161,1 1)', 3.643405168512892e-161),
  tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]',
    geometry 'Linestring(0.75 1,2 2)', 1.25),
  tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]',
    geometry 'Linestring(0.75 1,2 2)', 1.2499999999999998);
-- The circle of an arc is read in doubles only where the squares of its chords
-- from the middle point lie in the doubles, so an arc whose first chord squares
-- below them, nearly on one line, holds its own end: the arc from
-- (-0x1.bd602195f298ep-555, -0x1.f91ccb1b18cd1p-556) through the origin to
-- (0x1.710be45e5df19p-259, 0x1.62e47d877bd45p-259), beside an arc at unit scale
SELECT dwithin(geometry 'CircularString(-1.4751588063925795e-167 -8.365088488082335e-168,0 0,1.556224304705825e-78 1.4965389638906835e-78)',
    geometry 'Point(1.556224304705825e-78 1.4965389638906835e-78)', 0),
  intersects(geometry 'CircularString(-1.4751588063925795e-167 -8.365088488082335e-168,0 0,1.556224304705825e-78 1.4965389638906835e-78)',
    geometry 'Point(1.556224304705825e-78 1.4965389638906835e-78)'),
  dwithin(geometry 'CircularString(-1 -0.5,0 0,4 3)', geometry 'Point(4 3)', 0),
  intersects(geometry 'CircularString(-1 -0.5,0 0,4 3)', geometry 'Point(4 3)');
-- Two segments whose common normal squares below the doubles are read on the
-- bound of the square: the segments (0 0 0, 2^-269 0 0) and
-- (2^-270 -2^-270 2^400, 2^-270 2^-270 2^400), whose nearest points are
-- interior to both at the distance 2^400
SELECT dwithin(geometry 'Linestring(0 0 0,1.0542197943230523e-81 0 0)',
    geometry 'Linestring(5.271098971615262e-82 -5.271098971615262e-82 2.5822498780869086e+120,5.271098971615262e-82 5.271098971615262e-82 2.5822498780869086e+120)', 2.584771606483478e+120),
  dwithin(geometry 'Linestring(0 0 0,1.0542197943230523e-81 0 0)',
    geometry 'Linestring(5.271098971615262e-82 -5.271098971615262e-82 2.5822498780869086e+120,5.271098971615262e-82 5.271098971615262e-82 2.5822498780869086e+120)', 2.5797281496903393e+120),
  dwithin(geometry 'Linestring(0 0 0,2 0 0)', geometry 'Linestring(1 -1 1,1 1 1)', 1.0009765625),
  dwithin(geometry 'Linestring(0 0 0,2 0 0)', geometry 'Linestring(1 -1 1,1 1 1)', 0.9990234375);
SELECT dwithin(geometry 'Point(1 1)', geometry 'CircularString(5 0,3 4,0 5)', 3.5857864376269046),
  dwithin(geometry 'Point(1 1)', geometry 'CircularString(5 0,3 4,0 5)', 3.585786437626905),
  dwithin(geometry 'Point(3.0000000000000004 4)', geometry 'CircularString(5 0,3 4,0 5)', 0);
SELECT dwithin(geometry 'Linestring(0 10,10 0)', geometry 'CircularString(5 0,3 4,0 5)', 2.071067811865475),
  dwithin(geometry 'Linestring(0 10,10 0)', geometry 'CircularString(5 0,3 4,0 5)', 2.0710678118654755),
  dwithin(geometry 'Linestring(0 0,10 10)', geometry 'CircularString(5 0,3 4,0 5)', 0);
SELECT dwithin(geometry 'CircularString(5 0,3 4,0 5)', geometry 'CircularString(5 10,7 6,10 5)', 4.14213562373095),
  dwithin(geometry 'CircularString(5 0,3 4,0 5)', geometry 'CircularString(5 10,7 6,10 5)', 4.142135623730951),
  dwithin(geometry 'CircularString(5 0,3 4,0 5)', geometry 'CircularString(0 0,4 3,0 6)', 0);
SELECT dwithin(geometry 'Point(0 0)', geometry 'CurvePolygon(CircularString(1 0,-1 0,1 0))', 0),
  dwithin(geometry 'Point(1.0000000000000002 0)', geometry 'CurvePolygon(CircularString(1 0,-1 0,1 0))', 0);
SELECT dwithin(geometry 'Point(3 3)', geometry 'Triangle((0 0,4 0,0 3,0 0))', 1.7999999999999998),
  dwithin(geometry 'Point(3 3)', geometry 'Triangle((0 0,4 0,0 3,0 0))', 1.8),
  dwithin(geometry 'Point(1 1)', geometry 'Triangle((0 0,4 0,0 3,0 0))', 0);
SELECT dwithin(geometry 'Point(3 3)', geometry 'Tin(((0 0,4 0,0 3,0 0)),((20 0,24 0,20 3,20 0)))', 1.7999999999999998),
  dwithin(geometry 'Point(3 3)', geometry 'Tin(((0 0,4 0,0 3,0 0)),((20 0,24 0,20 3,20 0)))', 1.8);
SELECT dwithin(geometry 'Point(4.5 4.5)', geometry 'Polyhedralsurface(((0 0,9 0,9 9,0 9,0 0),(3 3,6 3,6 6,3 6,3 3)))', 1.4999999999999998),
  dwithin(geometry 'Point(4.5 4.5)', geometry 'Polyhedralsurface(((0 0,9 0,9 9,0 9,0 0),(3 3,6 3,6 6,3 6,3 3)))', 1.5),
  dwithin(geometry 'Point(4.5 4.5)', geometry 'Polyhedralsurface(((0 0,9 0,9 9,0 9,0 0),(3 3,6 3,6 6,3 6,3 3)),((3 3,6 3,6 6,3 6,3 3)))', 0);
SELECT dwithin(geometry 'Point(3 3)', geometry 'Triangle((0 0 5,4 0 5,0 3 5,0 0 5))', 1.7999999999999998),
  dwithin(geometry 'Point(3 3)', geometry 'GeometryCollection(Point(20 20),Triangle((0 0,4 0,0 3,0 0)))', 1.8);

-- A temporal point within reach of an arc with Z by their boxes reaches the error of its 3D distance
SELECT eDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(1 1 1)@2001-01-02]', geometry 'CircularString(5 0 2,3 4 2,0 5 2)', 100);

-- The containment family has no 3D form, so a geometry with Z is refused
SELECT contains(geometry 'Polygon((0 0 1,4 0 1,4 4 1,0 4 1,0 0 1))', geometry 'Point(2 2 1)');
SELECT covers(geometry 'Point(2 2)', geometry 'Point(2 2 1)');
SELECT touches(geometry 'Point(2 2 1)', geometry 'Point(2 2)');

-- Two geometries in different reference systems are refused
SELECT intersects(geometry 'SRID=3857;Point(1 1)', geometry 'SRID=4326;Point(1 1)');

-- A geography intersects as ST_Intersects, and is within a distance on the
-- spheroid by default and on the sphere when the last argument is false: one
-- degree of meridian at the equator measures 110574 m on the spheroid and
-- 111195 m on the sphere
SELECT intersects(geography 'Linestring(0 0,2 2)', geography 'Linestring(0 2,2 0)'),
  ST_Intersects(geography 'Linestring(0 0,2 2)', geography 'Linestring(0 2,2 0)');
SELECT disjoint(geography 'Point(0 0)', geography 'Point(0 1)');
SELECT dwithin(geography 'Point(0 0)', geography 'Point(0 1)', 110800),
  ST_DWithin(geography 'Point(0 0)', geography 'Point(0 1)', 110800);
SELECT dwithin(geography 'Point(0 0)', geography 'Point(0 1)', 110800, false),
  ST_DWithin(geography 'Point(0 0)', geography 'Point(0 1)', 110800, false);

-- A geography covers a point exactly on the degrees, its edges the
-- great-circle arcs between its vertices. The top edge of the square rises to
-- about 10.0374230459107 at longitude 5: a position one ulp under it is
-- covered and one ulp above it is not, where ST_Covers answers covered for
-- both; a position on the boundary of a hole is covered, where ST_Covers
-- answers not covered
SELECT covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 5)'),
  ST_Covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 5)');
SELECT covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 10.03742304591071)'),
  covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 10.037423045910714)'),
  ST_Covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 10.037423045910714)');
SELECT covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', geography 'Point(4 5)'),
  ST_Covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', geography 'Point(4 5)');
SELECT covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'MultiPoint(1 1,5 5,10 10)'),
  covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'MultiPoint(1 1,20 20)');
-- A line covers the positions on its great-circle arcs, a point its own
SELECT covers(geography 'Linestring(0 0,10 0)', geography 'Point(5 0)'),
  covers(geography 'Linestring(0 10,10 10)', geography 'Point(5 10)'),
  covers(geography 'Point(1 1)', geography 'Point(1 1)');
SELECT covers(geography 'Point empty', geography 'Point(1 1)');
-- A geography contains a point set where none of its points lies outside
-- it and one lies inside it, and touches it where one lies on its boundary
-- and none inside it, exactly on the degrees. The boundary of a polygon is
-- its edges and vertices, those of its holes included; that of a line its
-- two ends, a closed line having none; a point has none
SELECT contains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 5)'),
  contains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 10.03742304591071)'),
  contains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(10 5)'),
  contains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'MultiPoint(5 5,10 5)');
SELECT touches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(10 5)'),
  touches(geography 'Point(10 5)', geography 'Polygon((0 0,10 0,10 10,0 10,0 0))'),
  touches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Point(5 5)'),
  touches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', geography 'Point(4 5)');
SELECT contains(geography 'Linestring(0 0,10 0)', geography 'Point(5 0)'),
  contains(geography 'Linestring(0 0,10 0)', geography 'Point(0 0)'),
  touches(geography 'Linestring(0 0,10 0)', geography 'Point(0 0)'),
  touches(geography 'Linestring(0 0,10 0,10 10,0 0)', geography 'Point(0 0)');
SELECT contains(geography 'Point(1 1)', geography 'Point(1 1)'),
  touches(geography 'Point(1 1)', geography 'Point(1 1)'),
  contains(geography 'Point empty', geography 'Point(1 1)'),
  touches(geography 'Point empty', geography 'Point(1 1)');
-- An arc around a circle of radius 1e300, within the doubles, its middle
-- point beyond an end
SELECT intersects(geometry 'Circularstring(0 0,3 0,1 1e-300)', geometry 'Point(2 0)'),
  intersects(geometry 'Circularstring(0 0,3 0,1 1e-300)', geometry 'Point(3 0)');
/* Errors */
-- An arc around a circle whose radius lies past the largest double, its
-- middle point beyond an end and between its ends
SELECT covers(geometry 'Curvepolygon(Circularstring(-2 -1,1 0,0 3,-3 2,-2 -1))',
  geometry 'Curvepolygon(Compoundcurve((-1.5 0,-1.5 -5e-324),
    Circularstring(-1.5 -5e-324,0 3,-1 1),(-1 1,-1 1.0000000000000004,-1.5 0)))');
SELECT intersects(geometry 'Circularstring(-1 0,0 1e-309,1 0)', geometry 'Point(0.5 6e-310)');
SELECT ST_AsText(centroid(geometry 'Circularstring(-1 0,0 1e-309,1 0)'));
-- A whole circle whose radius does
SELECT intersects(geometry 'Circularstring(-1.7e308 -1.7e308,1.7e308 1.7e308,-1.7e308 -1.7e308)', geometry 'Point(0 0)');
SELECT ST_AsText(centroid(geometry 'Circularstring(-1.7e308 -1.7e308,1.7e308 1.7e308,-1.7e308 -1.7e308)'));
-- Whether a geography covers a line or a polygon needs the meeting of two
-- great-circle arcs decided exactly
SELECT covers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Linestring(1 1,2 2)');
SELECT contains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Linestring(1 1,2 2)');
SELECT touches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', geography 'Linestring(1 1,2 2)');
-- The boundary of a collection of members of several dimensions is not one
-- the DE-9IM states
SELECT contains(geography 'GeometryCollection(Point(1 1),Linestring(0 0,2 2))', geography 'Point(1 1)');

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Measures and distances
-- Each answers as the PostGIS function of the same name with the prefix ST_ on
-- the same geometries as the relationships above, the measures on each and the
-- distances on every ordered pair, compared to nine decimals
-------------------------------------------------------------------------------

WITH g(id, geom) AS (VALUES
  (1, geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (3, geometry 'Point(4 2)'),
  (4, geometry 'Point(5 5)'),
  (5, geometry 'Linestring(2 2,6 2)'),
  (6, geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'),
  (7, geometry 'Polygon((4 0,6 0,6 4,4 4,4 0))'),
  (8, geometry 'Linestring(0 0,4 0)'),
  (9, geometry 'MultiPoint(1 1,5 5)'),
  (10, geometry 'Polygon((2 2,6 2,6 6,2 6,2 2))'),
  (11, geometry 'Point empty')),
pairs AS (SELECT a.geom AS a, b.geom AS b FROM g a, g b)
SELECT
  (SELECT count(*) FROM g WHERE round(area(geom)::numeric, 9) IS DISTINCT FROM round(ST_Area(geom)::numeric, 9)) AS area,
  (SELECT count(*) FROM g WHERE round(perimeter(geom)::numeric, 9) IS DISTINCT FROM round(ST_Perimeter(geom)::numeric, 9)) AS perimeter,
  (SELECT count(*) FROM g WHERE ST_AsText(round(centroid(geom), 9)) IS DISTINCT FROM ST_AsText(round(ST_Centroid(geom), 9))) AS centroid,
  (SELECT count(*) FROM pairs WHERE round(distance(a, b)::numeric, 9) IS DISTINCT FROM round(ST_Distance(a, b)::numeric, 9)) AS distance,
  (SELECT count(*) FROM pairs WHERE round(maxDistance(a, b)::numeric, 9) IS DISTINCT FROM round(ST_MaxDistance(a, b)::numeric, 9)) AS maxdistance,
  (SELECT count(*) FROM pairs WHERE round(ST_Length(shortestLine(a, b))::numeric, 9) IS DISTINCT FROM round(ST_Length(ST_ShortestLine(a, b))::numeric, 9)) AS shortestline;

-- The area, the length and the perimeter are read on the serialized form of
-- every geometry but one holding a curve, and are exactly the PostGIS ones on
-- these coordinates, whose shoelace terms sum exactly in doubles, the area
-- being the double nearest its exact value, the
-- length of a geometry with Z being in 3D and the one of a surface 0; the
-- geometry of a 3D box is a solid, whose serialized form carries extended flags
WITH g(geom) AS (VALUES
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))'),
  (geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1)),((5 5,6 5,6 6,5 5)))'),
  (geometry 'GeometryCollection(Point(1 1),Linestring(0 0,1 1),Polygon((0 0,1 0,1 1,0 0)))'),
  (geometry 'Triangle((0 0,1 0,0 1,0 0))'),
  (geometry 'TIN(((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,0 1 0,1 1 0,0 0 0)))'),
  (geometry 'PolyhedralSurface(((0 0 0,0 0 1,0 1 1,0 1 0,0 0 0)),((0 0 0,0 1 0,1 1 0,1 0 0,0 0 0)))'),
  (stbox 'STBOX Z((1,2,3),(4,5,6))'::geometry),
  (geometry 'CurvePolygon(CircularString(0 0,1 1,2 0,1 -1,0 0))'),
  (geometry 'MultiSurface(CurvePolygon(CircularString(0 0,1 1,2 0,1 -1,0 0)),((5 5,6 5,6 6,5 5)))'),
  (geometry 'Polygon((0 0,1 0,1 1,0 0),(0 0,0 0,0 0,0 0))'),
  (geometry 'Polygon M((0 0 1,4 0 2,4 4 3,0 0 4))'),
  (geometry 'Polygon ZM((0 0 1 2,4 0 2 3,4 4 3 4,0 0 4 5))'),
  (geometry 'Polygon empty'), (geometry 'MultiPolygon empty'),
  (geometry 'Linestring Z(0 0 0,3 4 12)'), (geometry 'MultiLinestring((0 0,3 4),(1 1,1 2))'),
  (geometry 'MultiCurve(CircularString(0 0,1 1,2 0),(2 0,3 0))'))
SELECT count(*) FILTER (WHERE NOT ST_HasArc(geom) AND area(geom) IS DISTINCT FROM ST_Area(geom)) AS area,
  count(*) FILTER (WHERE perimeter(geom) IS DISTINCT FROM ST_Perimeter(geom)) AS perimeter,
  count(*) FILTER (WHERE length(geom) IS DISTINCT FROM CASE WHEN ST_Zmflag(geom) IN (2, 3)
    THEN ST_3DLength(geom) ELSE ST_Length(geom) END) AS length,
  count(*) FILTER (WHERE area(geom) > 0) AS area_positive,
  count(*) FILTER (WHERE perimeter(geom) > 0) AS perimeter_positive,
  count(*) FILTER (WHERE length(geom) > 0) AS length_positive
FROM g;
/* A curve polygon is a surface and has no length, as a polygon */
SELECT length(geometry 'CurvePolygon(CircularString(0 0,1 1,2 0,1 -1,0 0))'),
  ST_Length(geometry 'CurvePolygon(CircularString(0 0,1 1,2 0,1 -1,0 0))');
-- The area of a geometry of straight edges is the double nearest its exact
-- value: a square at projected coordinates less a hole within 1e-9 of it, which
-- a sum of its terms in doubles reads as 3.9272163121495396e-07
SELECT area(geometry 'Polygon((500000.1 6000000.3,500100.8 6000000.3,500100.8 6000101.0,500000.1 6000101.0,500000.1 6000000.3),(500000.10000000097 6000000.300000001,500100.79999999894 6000000.300000001,500100.79999999894 6000100.999999999,500000.10000000097 6000100.999999999,500000.10000000097 6000000.300000001))')
  = 3.927212674136797e-07 AS nearest;

-- A surface bounded by circular arcs is measured on its arcs, against the
-- closed form of each area: a disc, a disc less its concentric half, a half
-- disc and a quarter disc closed by straight sides, a square whose bottom side
-- bulges in and top side out by the same half disc, a disc beside a triangle,
-- and a disc at projected coordinates. ST_Area replaces each quarter circle by
-- 32 segments, and reads less on all but the square, whose two half discs lose
-- the same area
WITH g(name, geom, exact) AS (VALUES
  ('disc', geometry 'CurvePolygon(CircularString(0 0,1 1,2 0,1 -1,0 0))', pi()),
  ('annulus', geometry 'CurvePolygon(CircularString(0 0,1 1,2 0,1 -1,0 0),'
    'CircularString(0.5 0,1 0.5,1.5 0,1 -0.5,0.5 0))', 0.75 * pi()),
  ('half disc', geometry 'CurvePolygon(CompoundCurve(CircularString(-1 0,0 1,1 0),(1 0,-1 0)))',
    pi() / 2),
  ('quarter disc', geometry 'CurvePolygon(CompoundCurve((0 0,2 0),'
    'CircularString(2 0,1.4142135623730951 1.4142135623730951,0 2),(0 2,0 0)))', pi()),
  ('square', geometry 'CurvePolygon(CompoundCurve(CircularString(-1 -1,0 0,1 -1),'
    '(1 -1,1 1),CircularString(1 1,0 2,-1 1),(-1 1,-1 -1)))', 4.0),
  ('multisurface', geometry 'MultiSurface(CurvePolygon(CircularString(0 0,1 1,2 0,1 -1,0 0)),'
    '((3 0,4 0,3 1,3 0)))', pi() + 0.5),
  ('projected disc', geometry 'CurvePolygon(CircularString(627900 6355000,628000 6355100,'
    '628100 6355000,628000 6354900,627900 6355000))', 10000 * pi()))
SELECT name, abs(area(geom) - exact) <= 1e-12 * exact AS area_exact,
  ST_Area(geom) < exact AS st_area_less
FROM g;

-- The measures above are not all zero: the total of each over the same values
WITH g(id, geom) AS (VALUES
  (1, geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (3, geometry 'Point(4 2)'),
  (4, geometry 'Point(5 5)'),
  (5, geometry 'Linestring(2 2,6 2)'),
  (6, geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'),
  (7, geometry 'Polygon((4 0,6 0,6 4,4 4,4 0))'),
  (8, geometry 'Linestring(0 0,4 0)'),
  (9, geometry 'MultiPoint(1 1,5 5)'),
  (10, geometry 'Polygon((2 2,6 2,6 6,2 6,2 2))'),
  (11, geometry 'Point empty')),
pairs AS (SELECT a.geom AS a, b.geom AS b FROM g a, g b)
SELECT
  (SELECT round(sum(area(geom))::numeric, 6) FROM g) AS area,
  (SELECT round(sum(perimeter(geom))::numeric, 6) FROM g) AS perimeter,
  (SELECT round(sum(distance(a, b))::numeric, 6) FROM pairs) AS distance,
  (SELECT round(sum(maxDistance(a, b))::numeric, 6) FROM pairs) AS maxdistance;

-- Two geometries with Z are measured in 3D, as the PostGIS functions with the
-- prefix ST_3D, and a geometry with Z and one without are refused
SELECT distance(geometry 'Point(0 0 0)', geometry 'Point(3 4 12)'),
  ST_3DDistance(geometry 'Point(0 0 0)', geometry 'Point(3 4 12)');
SELECT round(maxDistance(geometry 'Linestring(0 0 0,1 0 0)', geometry 'Point(0 0 2)')::numeric, 6),
  round(ST_3DMaxDistance(geometry 'Linestring(0 0 0,1 0 0)', geometry 'Point(0 0 2)')::numeric, 6);
SELECT ST_AsText(shortestLine(geometry 'Point(0 0 0)', geometry 'Linestring(1 -1 1,1 1 1)'));
SELECT distance(geometry 'Point(0 0 0)', geometry 'Point(3 4)');
SELECT maxDistance(geometry 'Point(0 0 0)', geometry 'Point(3 4)');
-- A triangle, a TIN and a polyhedral surface are the polygons their faces
-- draw: the triangle on the axes is sqrt(2) from the square [3,5]^2
SELECT distance(geometry 'Triangle((0 0,4 0,0 4,0 0))',
    geometry 'Polygon((3 3,5 3,5 5,3 5,3 3))') = sqrt(2),
  distance(geometry 'Tin(((0 0,4 0,0 4,0 0)))',
    geometry 'Polygon((3 3,5 3,5 5,3 5,3 3))') = sqrt(2),
  distance(geometry 'PolyhedralSurface(((0 0,4 0,0 4,0 0)))',
    geometry 'Polygon((3 3,5 3,5 5,3 5,3 3))') = sqrt(2);

-- Faces lying in a plane are measured as the double nearest the exact
-- distance: 1/sqrt(3) to a face, 3 between two parallel faces, and 0 where a
-- segment crosses a face
SELECT distance(geometry 'Point(0 0 0)',
    geometry 'Triangle((1 0 0,0 1 0,0 0 1,1 0 0))') = float8 '0.5773502691896257',
  distance(geometry 'Polygon((0 0 0,9 0 0,9 9 0,0 9 0,0 0 0))',
    geometry 'Triangle((-1 -1 3,20 -1 3,-1 20 3,-1 -1 3))') = 3,
  distance(geometry 'Linestring(1e60 1e60 -1e60,1e60 1e60 4e60)',
    geometry 'Polygon((0 0 0,0 2e60 0,2e60 2e60 0,2e60 0 0,0 0 0))') = 0;

-- A vertex over the inside of a face, nearer than every pair of segments,
-- answers the distance, 3 above the triangle; a segment beyond the face is
-- nearest to its corner, sqrt(2) away, a pair of segments answering
SELECT distance(geometry 'Linestring(1 1 3,1 1 10)',
    geometry 'Triangle((0 0 0,4 0 0,0 3 0,0 0 0))') = 3,
  distance(geometry 'Linestring(5 -1 1,5 4 1)',
    geometry 'Triangle((0 0 0,4 0 0,0 3 0,0 0 0))') = sqrt(2);
-- A vertex over a face whose normal holds a product below the doubles is
-- bounded in doubles on the bound of every product: the face
-- (0 0 0, 2^700 2^-700 2^-374, 2^700 -2^-700 2^-375), whose normal has the
-- product 2^-700 2^-375, holds the point (2^699 0 1.5 2^-376), and the point
-- (2^699 0 1.3125 2^-376) lies 1.5 2^-703 from it; beside it the shape at
-- unit scale
SELECT distance(geometry 'Triangle((0 0 0,5.260135901548374e+210 1.90109156629516e-211 2.598852441411225e-113,5.260135901548374e+210 -1.90109156629516e-211 1.2994262207056124e-113,0 0 0))',
    geometry 'MultiPoint((2.630067950774187e+210 0 9.745696655292093e-114),(2.630067950774187e+210 0 8.527484573380581e-114))') = 0,
  distance(geometry 'Triangle((0 0 0,5.260135901548374e+210 1.90109156629516e-211 2.598852441411225e-113,5.260135901548374e+210 -1.90109156629516e-211 1.2994262207056124e-113,0 0 0))',
    geometry 'Point(2.630067950774187e+210 0 8.527484573380581e-114)') = 3.5645466868034247e-212,
  distance(geometry 'Triangle((0 0 0,4 1 2,4 -1 1,0 0 0))',
    geometry 'MultiPoint((2 0 0.75),(2 0 0.625))') = 0;

-- Points, segments, triangles, polygons, TINs and polyhedral surfaces, each
-- shape at scales from 2^-40 to 2^200, answer the double nearest their exact
-- distance, which CGAL computes
\getenv srcdir MOBILITYDB_SOURCE_DIR
CREATE TEMPORARY TABLE tbl_geom3d_faces_dist (
  k integer,
  g1 geometry,
  g2 geometry,
  d float8
);
\set filename :srcdir '/mobilitydb/test/geo/data/tbl_geom3d_faces_dist.data'
COPY tbl_geom3d_faces_dist (k, g1, g2, d) FROM :'filename';
SELECT count(*), count(*) FILTER (WHERE distance(g1, g2) <> d)
FROM tbl_geom3d_faces_dist;
DROP TABLE tbl_geom3d_faces_dist;

-- A geometry collection of points, lines and polygons, nested ones included,
-- is at the distance of the same members written as a multi-geometry, the
-- double nearest the exact distance
SELECT distance(geometry 'Linestring(-2.083 0.759,-0.097 4.264)',
    geometry 'GeometryCollection(Point(2.579 -3.924),Point(1.665 -1.556))') =
    float8 '4.4053069132581442',
  distance(geometry 'Linestring(-2.083 0.759,-0.097 4.264)',
    geometry 'GeometryCollection(Point(2.579 -3.924),Point(1.665 -1.556))') =
  distance(geometry 'Linestring(-2.083 0.759,-0.097 4.264)',
    geometry 'MultiPoint(2.579 -3.924,1.665 -1.556)');
SELECT distance(geometry 'Point(2.853 -4.856)',
    geometry 'GeometryCollection(MultiPoint((0.718 1.927),(3.782 3.818),(4.257 4.039)),Point(-0.907 4.516))') =
  distance(geometry 'Point(2.853 -4.856)',
    geometry 'MultiPoint(0.718 1.927,3.782 3.818,4.257 4.039,-0.907 4.516)');
SELECT distance(geometry 'Linestring(2.468 1.602,3.627 -0.441)',
    geometry 'GeometryCollection(GeometryCollection(Linestring(-0.313 -3.032,1.431 0.067)),Point(0.561 2.667))') =
  least(distance(geometry 'Linestring(2.468 1.602,3.627 -0.441)',
      geometry 'Linestring(-0.313 -3.032,1.431 0.067)'),
    distance(geometry 'Linestring(2.468 1.602,3.627 -0.441)',
      geometry 'Point(0.561 2.667)'));

-- A geography is measured on the spheroid by default and on the sphere when
-- the last argument is false, as the PostGIS functions over geographies
SELECT round(area(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))')::numeric),
  round(ST_Area(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))')::numeric);
-- On the sphere the area is the one the great circles bound, R^2 times the sum
-- of the angles less (n - 2) pi, 12364031798 square meters for this square
-- and 872084782500 for the one between 40 and 50 degrees north, on the sphere
-- of radius R = (2a + b) / 3 = 6371008.7714 m. ST_Area answers the same since
-- PostGIS 3.6.5; before, it kept the flattening of WGS 84, so it is not compared
SELECT round(area(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))', false)::numeric),
  round(area(geography 'Polygon((0 40,10 40,10 50,0 50,0 40))', false)::numeric);
SELECT round(perimeter(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))')::numeric, 3),
  round(ST_Perimeter(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))')::numeric, 3);
SELECT round(perimeter(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))', false)::numeric, 3),
  round(ST_Perimeter(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))', false)::numeric, 3);
SELECT ST_AsText(round(centroid(geography 'Linestring(0 0,0 10,10 10)')::geometry, 6)),
  ST_AsText(round(ST_Centroid(geography 'Linestring(0 0,0 10,10 10)')::geometry, 6));
SELECT ST_AsText(round(centroid(geography 'Linestring(0 0,0 10,10 10)', false)::geometry, 6)),
  ST_AsText(round(ST_Centroid(geography 'Linestring(0 0,0 10,10 10)', false)::geometry, 6));
SELECT round(distance(geography 'Point(0 0)', geography 'Point(0 1)')::numeric, 3),
  round(ST_Distance(geography 'Point(0 0)', geography 'Point(0 1)')::numeric, 3);
SELECT round(distance(geography 'Point(0 0)', geography 'Point(0 1)', false)::numeric, 3),
  round(ST_Distance(geography 'Point(0 0)', geography 'Point(0 1)', false)::numeric, 3);
SELECT ST_AsText(round(shortestLine(geography 'Point(0 0)', geography 'Linestring(1 -1,1 1)')::geometry, 6)),
  ST_AsText(round(ST_ShortestLine(geography 'Point(0 0)', geography 'Linestring(1 -1,1 1)')::geometry, 6));

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Accessors and lines
-- Each answers as the PostGIS function of the same name with the prefix ST_ on
-- the same geometries as above, the number of points as ST_NPoints, and the
-- line functions on an open line, a closed line and a line repeating a vertex
-------------------------------------------------------------------------------

WITH g(id, geom) AS (VALUES
  (1, geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (3, geometry 'Point(4 2)'),
  (4, geometry 'Point(5 5)'),
  (5, geometry 'Linestring(2 2,6 2)'),
  (6, geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'),
  (7, geometry 'Polygon((4 0,6 0,6 4,4 4,4 0))'),
  (8, geometry 'Linestring(0 0,4 0)'),
  (9, geometry 'MultiPoint(1 1,5 5)'),
  (10, geometry 'Polygon((2 2,6 2,6 6,2 6,2 2))'),
  (11, geometry 'Point empty'))
SELECT
  count(*) FILTER (WHERE ST_AsEWKT(boundary(geom)) IS DISTINCT FROM ST_AsEWKT(ST_Boundary(geom))) AS boundary,
  count(*) FILTER (WHERE ST_AsEWKT(reverse(geom)) IS DISTINCT FROM ST_AsEWKT(ST_Reverse(geom))) AS reverse,
  count(*) FILTER (WHERE numGeometries(geom) IS DISTINCT FROM ST_NumGeometries(geom)) AS numgeometries,
  count(*) FILTER (WHERE ST_AsEWKT(geometryN(geom, 1)) IS DISTINCT FROM ST_AsEWKT(ST_GeometryN(geom, 1))) AS geometryn1,
  count(*) FILTER (WHERE ST_AsEWKT(geometryN(geom, 2)) IS DISTINCT FROM ST_AsEWKT(ST_GeometryN(geom, 2))) AS geometryn2,
  count(*) FILTER (WHERE numPoints(geom) IS DISTINCT FROM ST_NPoints(geom)) AS numpoints
FROM g;

WITH l(line) AS (VALUES
  (geometry 'Linestring(0 0,4 0,4 3)'),
  (geometry 'Linestring(0 0,2 0,2 2,0 2,0 0)'),
  (geometry 'Linestring(0 0,1 1,1 1,3 3)')),
f(x) AS (VALUES (0.0), (0.25), (0.5), (0.8), (1.0)),
p(pt) AS (VALUES (geometry 'Point(1 1)'), (geometry 'Point(4 4)'), (geometry 'Point(-1 0)'))
SELECT
  (SELECT count(*) FROM l, f WHERE ST_AsText(round(lineInterpolatePoint(line, x), 9)) IS DISTINCT FROM
     ST_AsText(round(ST_LineInterpolatePoint(line, x), 9))) AS interpolate,
  (SELECT count(*) FROM l, f a, f b WHERE a.x <= b.x AND ST_AsText(round(lineSubstring(line, a.x, b.x), 9)) IS DISTINCT FROM
     ST_AsText(round(ST_LineSubstring(line, a.x, b.x), 9))) AS substring,
  (SELECT count(*) FROM l, p WHERE round(lineLocatePoint(line, pt)::numeric, 9) IS DISTINCT FROM
     round(ST_LineLocatePoint(line, pt)::numeric, 9)) AS locate;

-- The boundary of an empty geometry is the empty geometry of the dimension of
-- a boundary, as ST_Boundary answers it; ST_Boundary refuses a compound curve
-- and a multisurface, whose boundaries are answered here alone
WITH e(geom) AS (VALUES (geometry 'Point empty'), (geometry 'Linestring empty'),
  (geometry 'Polygon empty'), (geometry 'MultiPolygon empty'))
SELECT ST_AsText(geom), ST_AsText(boundary(geom)), ST_AsText(ST_Boundary(geom)) FROM e;
SELECT ST_AsText(boundary(geometry 'CompoundCurve empty'));
SELECT ST_AsText(boundary(geometry 'MultiSurface empty'));

-- The answers above are not empty: the boundary of the square, the second
-- point of the multipoint, a point at a quarter of the open line and the part
-- of it between a quarter and four fifths of its length
SELECT ST_AsText(boundary(geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'));
SELECT ST_AsText(geometryN(geometry 'MultiPoint(1 1,5 5)', 2));
SELECT numPoints(geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))');
SELECT ST_AsText(lineInterpolatePoint(geometry 'Linestring(0 0,4 0,4 3)', 0.25));
SELECT ST_AsText(lineSubstring(geometry 'Linestring(0 0,4 0,4 3)', 0.25, 0.8));
-- An empty line of a multiline has no part
SELECT ST_AsText(lineSubstring(geometry 'MultiLinestring((0 0,2 0),empty,(5 0,7 0))', 0.25, 0.75));
SELECT ST_AsText(lineSubstring(geography 'MultiLinestring((0 0,1 0),empty,(2 0,3 0))', 0.25, 0.75), 6);
SELECT lineLocatePoint(geometry 'Linestring(0 0,4 0,4 3)', geometry 'Point(4 4)');
-- An empty line or point has no position to locate
SELECT lineLocatePoint(geometry 'Linestring empty', geometry 'Point(4 4)');
SELECT lineLocatePoint(geometry 'Linestring(0 0,4 0,4 3)', geometry 'Point empty');
-- A position on a geography line is on the great circle of its edge, and its
-- length is measured on the spheroid by default and on the sphere when asked
SELECT ST_AsText(lineInterpolatePoint(geography 'Linestring(0 60,90 60)', 0.5), 6);
SELECT ST_AsText(lineInterpolatePoint(geography 'Linestring(0 0,0 60,60 60)', 0.5), 6),
  ST_AsText(lineInterpolatePoint(geography 'Linestring(0 0,0 60,60 60)', 0.5, false), 6);
SELECT ST_AsText(lineInterpolatePoint(geography 'Linestring Z(0 0 10,10 0 20)', 0.5), 6);
SELECT ST_AsText(lineSubstring(geography 'Linestring(0 0,0 60,60 60)', 0.25, 0.75), 6),
  ST_AsText(lineSubstring(geography 'Linestring(0 0,0 60,60 60)', 0.25, 0.75, false), 6);
SELECT ST_AsText(lineSubstring(geography 'Linestring(0 0,0 60,60 60)', 0, 1), 6);
SELECT ST_AsText(lineSubstring(geography 'MultiLinestring((0 0,0 10),(20 0,20 10))', 0.25, 0.75), 6);
SELECT round(lineLocatePoint(geography 'Linestring(0 0,0 60,60 60)', geography 'Point(45 80)')::numeric, 6),
  round(lineLocatePoint(geography 'Linestring(0 0,0 60,60 60)', geography 'Point(45 80)', false)::numeric, 6);
SELECT lineLocatePoint(geography 'Linestring empty', geography 'Point(4 4)');
SELECT lineLocatePoint(geography 'Linestring(180 0,-180 0,-170 0)', geography 'Point(180 0)');
-- The answer is on the line, the part up to a fraction has that share of the
-- length, the fraction of the position at a fraction is that fraction, and the
-- line in the other direction has the same position at the remaining fraction
WITH l(line) AS (VALUES
  (geography 'Linestring(0 60,90 60)'),
  (geography 'Linestring(4.35 50.85,2.35 48.85,-74 40.7)'),
  (geography 'Linestring Z(170 10 0,-170 20 5000,-160 -30 100)')),
f(x) AS (VALUES (0.0), (0.25), (0.5), (0.8), (1.0)), b(sph) AS (VALUES (true), (false))
SELECT
  bool_and(ST_Distance(lineInterpolatePoint(line, x, sph), line, false) < 1e-3) AS on_line,
  bool_and(abs(length(lineSubstring(line, 0, x, sph), sph) - x * length(line, sph)) <= 1e-4 * length(line)) AS part,
  bool_and(abs(lineLocatePoint(line, lineInterpolatePoint(line, x, sph), sph) - x) < 1e-9) AS inverse,
  bool_and(ST_Distance(lineInterpolatePoint(line, x, sph),
    lineInterpolatePoint(ST_Reverse(line::geometry)::geography, 1 - x, sph)) < 1e-3) AS reversed
FROM l, f, b;
-- On the sphere it is where a temporal geography point is
SELECT ST_AsText(lineInterpolatePoint(geography 'Linestring(4.35 50.85,-74 40.7)', 0.25, false), 6) =
  ST_AsText(valueAtTimestamp(tgeogpoint '[Point(4.35 50.85)@2001-01-01, Point(-74 40.7)@2001-01-05]', '2001-01-02'), 6);

-------------------------------------------------------------------------------
-- SRID, size, emptiness, points, azimuth, unions and vertex equality
-- Each answers as the PostGIS function of the same name with the prefix ST_ on
-- the geometries of the accessors, and ST_Union for the union of an array
-------------------------------------------------------------------------------

WITH g(id, geom) AS (VALUES
  (1, geometry 'SRID=3812;Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (3, geometry 'SRID=4326;Point(4 2)'),
  (4, geometry 'Linestring(2 2,6 2,6 5)'),
  (5, geometry 'MultiPoint(1 1,5 5)'),
  (6, geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((1 1,3 1,3 3,1 3,1 1)))'),
  (7, geometry 'Linestring Z(0 0 1,1 1 2)'),
  (8, geometry 'Point empty'),
  (9, geometry 'Polygon empty'))
SELECT count(*) AS geoms,
  count(*) FILTER (WHERE SRID(geom) IS DISTINCT FROM ST_SRID(geom)) AS srid,
  count(*) FILTER (WHERE memSize(geom) IS DISTINCT FROM ST_MemSize(geom)) AS memsize,
  count(*) FILTER (WHERE isEmpty(geom) IS DISTINCT FROM ST_IsEmpty(geom)) AS isempty,
  count(*) FILTER (WHERE ST_AsEWKT(points(geom)) IS DISTINCT FROM ST_AsEWKT(ST_Points(geom))) AS points,
  count(*) FILTER (WHERE ST_AsEWKT(setSRID(geom, 3857)) IS DISTINCT FROM ST_AsEWKT(ST_SetSRID(geom, 3857))) AS setsrid,
  count(*) FILTER (WHERE NOT ST_Equals(unaryUnion(geom), ST_UnaryUnion(geom))) AS unaryunion,
  count(*) FILTER (WHERE ST_AsEWKT(pointN(geom, 2)) IS DISTINCT FROM ST_AsEWKT(ST_PointN(geom, 2))) AS pointn2,
  count(*) FILTER (WHERE ST_AsEWKT(pointN(geom, -1)) IS DISTINCT FROM ST_AsEWKT(ST_PointN(geom, -1))) AS pointnlast
FROM g;

WITH g(id, geom) AS (VALUES
  (1, geometry 'Point(0 0)'), (2, geometry 'Point(0 1)'), (3, geometry 'Point(1 1)'),
  (4, geometry 'Point(1 0)'), (5, geometry 'Point(-1 -1)'), (6, geometry 'Point(0 0)')),
pairs AS (SELECT a.geom AS a, b.geom AS b FROM g a, g b)
SELECT count(*) AS pairs,
  count(*) FILTER (WHERE round(azimuth(a, b)::numeric, 12) IS DISTINCT FROM
    round(ST_Azimuth(a, b)::numeric, 12)) AS azimuth,
  count(*) FILTER (WHERE azimuth(a, b) IS NULL) AS equalpoints
FROM pairs;

WITH g(id, geom) AS (VALUES
  (1, geometry 'Linestring(0 0,1 1)'), (2, geometry 'Linestring(1 1,0 0)'),
  (3, geometry 'Linestring(0 0,0.5 0.5,1 1)'), (4, geometry 'Point(0 0)'),
  (5, geometry 'SRID=3812;Linestring(0 0,1 1)'), (6, geometry 'Linestring(0 0,1 1)')),
pairs AS (SELECT a.geom AS a, b.geom AS b FROM g a, g b WHERE ST_SRID(a.geom) = ST_SRID(b.geom))
SELECT count(*) AS pairs,
  count(*) FILTER (WHERE geoOrderingEquals(a, b) IS DISTINCT FROM ST_OrderingEquals(a, b)) AS orderingequals,
  count(*) FILTER (WHERE geoOrderingEquals(a, b)) AS holds
FROM pairs;

WITH a(arr) AS (VALUES
  (ARRAY[geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', 'Polygon((1 1,3 1,3 3,1 3,1 1))']),
  (ARRAY[geometry 'Linestring(0 0,2 0)', 'Linestring(1 0,3 0)', 'Point(5 5)']),
  (ARRAY[geometry 'Point(1 1)', 'Point(1 1)', 'Point(2 2)']))
SELECT count(*) FILTER (WHERE NOT ST_Equals(geoUnion(arr), ST_Union(arr))) AS geounion
FROM a;

-- The answers above are not empty: the SRID and the size of a polygon, the
-- points of a line, its second point, the azimuth of a diagonal, the union of
-- two squares and of the parts of a multipolygon
SELECT SRID(geometry 'SRID=3812;Polygon((0 0,4 0,4 4,0 4,0 0))');
SELECT memSize(geometry 'Point(1 2)');
SELECT isEmpty(geometry 'Point empty'), isEmpty(geometry 'Point(1 2)');
SELECT ST_AsText(points(geometry 'Linestring(2 2,6 2,6 5)'));
SELECT ST_AsText(pointN(geometry 'Linestring(2 2,6 2,6 5)', 2));
SELECT round(azimuth(geometry 'Point(0 0)', geometry 'Point(1 1)')::numeric, 6);
SELECT ST_AsText(geoUnion(ARRAY[geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))',
  'Polygon((1 1,3 1,3 3,1 3,1 1))']));
SELECT ST_AsText(unaryUnion(geometry
  'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((1 1,3 1,3 3,1 3,1 1)))'));
-- The union of three triangles two sides of which are parallel but for the
-- last places of their coordinates and cross there
SELECT ST_GeometryType(u), ST_NumGeometries(u), ST_NPoints(u),
  round(ST_Area(u)::numeric, 3) AS area
FROM (SELECT geoUnion(ARRAY[
  geometry 'Polygon((-938.3751999593685 -1148.9392296929677,-660.311261897152 -1369.9769668418658,-502.9799014709008 -601.1710345408474,-938.3751999593685 -1148.9392296929677))',
  'Polygon((-1176.7157182984115 -959.4783121367694,-819.2049407898469 -1243.669688471067,-1612.3006627972277 -1507.2839588509526,-1176.7157182984115 -959.4783121367694))',
  'Polygon((-1042.6491767326997 -1066.0500782621311,-729.827246412706 -1314.7175325546411,-781.3088065315418 -737.2721207450779,-1042.6491767326997 -1066.0500782621311))'])) AS t(u);
-- The ordinate a vertex holds is compared with the one a segment holds
-- through it on the bound of every product, so a vertex on a segment with
-- the ordinate the segment holds there keeps it, whose squares round below
-- the doubles: the vertex (7 2^-540, 0, 2^799) on the segment (0 0 0,
-- 7 2^-539 0 2^800), and two segments crossing at the origin, each holding
-- the elevation 0 there, read at the vertex a third line puts at the
-- crossing, beside the same lines at unit scale and a crossing at two
-- elevations
SELECT ST_NDims(geoUnion(ARRAY[geometry 'Linestring(0 0 0,3.8898278115988856e-162 0 6.668014432879854e+240)',
    'Linestring(1.9449139057994428e-162 0 3.334007216439927e+240,1.9449139057994428e-162 1.9449139057994428e-162 0)'])),
  ST_NDims(geoUnion(ARRAY[geometry 'Linestring(-9.724569528997214e-163 1.9449139057994428e-162 -1.6279332111523082e+237,9.724569528997214e-163 -1.9449139057994428e-162 1.6279332111523082e+237)',
    'Linestring(-4.16767265528452e-163 -1.3892242184281734e-163 -8.335018041099818e+239,4.16767265528452e-163 1.3892242184281734e-163 8.335018041099818e+239)',
    'Linestring(0 0 0,0 1.9449139057994428e-162 0)'])),
  ST_NDims(geoUnion(ARRAY[geometry 'Linestring(0 0 0,2 0 2)', 'Linestring(1 0 1,1 1 0)'])),
  ST_NDims(geoUnion(ARRAY[geometry 'Linestring(0 0 0,2 0 2)', 'Linestring(1 0 5,1 1 0)'])),
  ST_NDims(geoUnion(ARRAY[geometry 'Linestring(-1 -1 -1,1 1 1)', 'Linestring(-1 1 -2,1 -1 2)',
    'Linestring(0 0 0,0 1 0)'])),
  ST_NDims(geoUnion(ARRAY[geometry 'Linestring(-1 -1 -1,1 1 1)', 'Linestring(-1 1 -2,1 -1 4)',
    'Linestring(0 0 0,0 1 0)']));
-- A side of a rectangle crossing a circle twice within the rounding of a
-- touch, its half length 1e5 times the radius, and the corner of a square
-- just inside a circle: part of the boundary of each polygon lies in the disc
SELECT relate(geometry 'Polygon((-199998 -1.9999999999999998,200002 -1.9999999999999998,200002 2,-199998 2,-199998 -1.9999999999999998))',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'),
  relate(geometry 'Polygon((2.999999999999943 3.999999999999943,4 3.999999999999943,4 5,2.999999999999943 5,2.999999999999943 3.999999999999943))',
    geometry 'Curvepolygon(Circularstring(5 0,0 5,-5 0,0 -5,5 0))');
-- The orientation of a thin shell whose products round below the doubles is
-- read on the bound of every product, as the members of a collection sharing
-- a vertex are read about it: a line leaving that vertex where neither member
-- lies, beside the same geometries at unit scale
SELECT relate(geometry 'MultiPolygon(((0 0,5.001207186341424e-162 1.9726983901680063e-161,3.8898278115988856e-162 1.5837156090081177e-161,3.334138124227616e-162 1.3336552496910465e-161,0 0)),((0 0,0 -8.89103499794031e-162,-8.89103499794031e-162 -8.89103499794031e-162,-8.89103499794031e-162 0,0 0)))',
    geometry 'Linestring(0 0,-1e-161 1e-161)'),
  relate(geometry 'MultiPolygon(((0 0,2.25 8.875,1.75 7.125,1.5 6,0 0)),((0 0,0 -4,-4 -4,-4 0,0 0)))',
    geometry 'Linestring(0 0,-1 1)');
-- The side of an edge a vertex lies on is read on the bound of the products,
-- so a tip lying below an edge by less than the doubles round its products
-- to is not read as crossing it: the tip (2^-515 (1 - 5 2^-40), 0x1.a7ecp-561)
-- below the edge from (2^-500, 0) to (0, 0x1.a7ef4fde9fbd3p-561), beside a
-- tip below and a tip above an edge at unit scale
SELECT relate(geometry 'Polygon((3.054936363499605e-151 0,0.0 2.1939743627215183e-169,0.0 3.054936363499605e-151,3.054936363499605e-151 0))',
    geometry 'Polygon((9.322925913957863e-156 2.1939074079375e-169,9.031584479145355e-156 -2.913414348125081e-157,9.61426734877037e-156 -2.913414348125081e-157,9.322925913957863e-156 2.1939074079375e-169))'),
  relate(geometry 'Polygon((4 0,0 1,0 4,4 0))', geometry 'Polygon((2 0.4,1 -1,3 -1,2 0.4))'),
  relate(geometry 'Polygon((4 0,0 1,0 4,4 0))', geometry 'Polygon((2 0.6,1 -1,3 -1,2 0.6))');
-- A side crossing an arc twice within the rounding of a touch splits the arc
-- at both crossings: the square pulled in at its bottom by one unit in the
-- last place leaves the bottom of the circle outside, and so does a long
-- side, whose two crossings lie within the rounding of one point of the
-- quadratic in doubles, beside the square the circle touches
SELECT relate(geometry 'Polygon((0 -1.9999999999999998,4 -1.9999999999999998,4 2,0 2,0 -1.9999999999999998))',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'),
  relate(geometry 'Polygon((-1998 -1.9999999999999998,2002 -1.9999999999999998,2002 2,-1998 2,-1998 -1.9999999999999998))',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'),
  relate(geometry 'Polygon((0 -2,4 -2,4 2,0 2,0 -2))',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))');
-- and a line at that height cuts through the disc, beside the line it touches
SELECT relate(geometry 'Linestring(0 -1.9999999999999998,4 -1.9999999999999998)',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'),
  relate(geometry 'Linestring(0 -2,4 -2)',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))');
-- The square of the extent of a circle covers it and contains it, though the
-- box of an arc reaches past its extent, beside the square pulled in at its
-- bottom by one unit in the last place, which does neither
SELECT covers(geometry 'Polygon((0 -2,4 -2,4 2,0 2,0 -2))',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'),
  contains(geometry 'Polygon((0 -2,4 -2,4 2,0 2,0 -2))',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))'),
  covers(geometry 'Polygon((0 -1.9999999999999998,4 -1.9999999999999998,4 2,0 2,0 -1.9999999999999998))',
    geometry 'Curvepolygon(Circularstring(0 0,2 2,4 0,2 -2,0 0))');
-- A point beside an edge by less than a unit in the last place is inside the
-- polygon, whether it comes alone or in a multipoint
SELECT contains(geometry 'Polygon((0 0,1 0,1 5,0 0))', geometry 'Point(0.1 0.5)'),
  contains(geometry 'Polygon((0 0,1 0,1 5,0 0))', geometry 'Multipoint(0.1 0.5)'),
  touches(geometry 'Polygon((0 0,1 0,1 5,0 0))', geometry 'Multipoint(0.1 0.5)');
-- A point on the edge two polygons share is inside their union, and the end of a
-- line along that edge is the one point of it on the boundary
SELECT contains(geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))', geometry 'Point(2 1)'), touches(geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))', geometry 'Point(2 1)');
SELECT contains(geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))', geometry 'Multipoint(2 1,0 0)'), touches(geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))', geometry 'Multipoint(2 1,0 0)');
SELECT contains(geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)),((6 0,7 0,8 0,6 0)))', geometry 'Multipoint(2 1,7 0)'), touches(geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)),((6 0,7 0,8 0,6 0)))', geometry 'Multipoint(2 1,7 0)');
SELECT relate(geometry 'MultiPolygon(((1 2,2 2,2 5,1 5,1 2)),((2 3,3 3,3 5,2 5,2 3)))', geometry 'Linestring(2 5,2 3)');
-- A point at which the arcs of two areas cross is on the boundary of the two
SELECT contains(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(5 -6,9 1,9 2),(9 2,5 -6))),CurvePolygon(CompoundCurve(CircularString(2 2,9 1,2 -6),(2 -6,2 2))))', geometry 'Point(9 1)'), touches(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(5 -6,9 1,9 2),(9 2,5 -6))),CurvePolygon(CompoundCurve(CircularString(2 2,9 1,2 -6),(2 -6,2 2))))', geometry 'Point(9 1)'), relate(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(5 -6,9 1,9 2),(9 2,5 -6))),CurvePolygon(CompoundCurve(CircularString(2 2,9 1,2 -6),(2 -6,2 2))))', geometry 'Point(9 1)');
-- The arcs of two large areas cross, and the point is inside one of the two
SELECT contains(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(3e14 -1.9e15,0 -8e14,3.3e15 1e14),(3.3e15 1e14,3e14 -1.9e15))),CurvePolygon(CompoundCurve(CircularString(1e14 -3e14,2e14 -9e14,-5e14 -9e14),(-5e14 -9e14,1e14 -3e14))))', geometry 'Point(0 -8e14)'), touches(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(3e14 -1.9e15,0 -8e14,3.3e15 1e14),(3.3e15 1e14,3e14 -1.9e15))),CurvePolygon(CompoundCurve(CircularString(1e14 -3e14,2e14 -9e14,-5e14 -9e14),(-5e14 -9e14,1e14 -3e14))))', geometry 'Point(0 -8e14)');
-- A vertex of one area is a rounding step inside the other
SELECT contains(geometry 'GeometryCollection(Polygon((1 5,6.3 6,0.3 3,1 5)),Triangle((2.3 4,2.1 0,6 6,2.3 4)))', geometry 'Point(2.3 4)'), touches(geometry 'GeometryCollection(Polygon((1 5,6.3 6,0.3 3,1 5)),Triangle((2.3 4,2.1 0,6 6,2.3 4)))', geometry 'Point(2.3 4)');
-- An arc of one area ends a rounding step away from the other
SELECT contains(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(499999.4 5999999.9,499999.5 6000000.4,500000.2 5999999.4),(500000.2 5999999.4,499999.4 5999999.9))),CurvePolygon(CompoundCurve(CircularString(499999 5999998.7,499999 6000000.1,499998.2 5999999.5),(499998.2 5999999.5,499999 5999998.7))))', geometry 'Point(499999 6000000.1)'), touches(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(499999.4 5999999.9,499999.5 6000000.4,500000.2 5999999.4),(500000.2 5999999.4,499999.4 5999999.9))),CurvePolygon(CompoundCurve(CircularString(499999 5999998.7,499999 6000000.1,499998.2 5999999.5),(499998.2 5999999.5,499999 5999998.7))))', geometry 'Point(499999 6000000.1)');
-- Two edges cross a rounding step away from the vertex of one of them
SELECT contains(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(1 -0.2,1 -2,0.2 -1.8),CircularString(0.2 -1.8,-0.1 -1.3,1 -0.2))),CurvePolygon(CompoundCurve((0.1 -0.5,-0.7 0.4),(-0.7 0.4,-0.7 -0.9),(-0.7 -0.9,0.1 -0.5))))', geometry 'Point(0.1 -0.5)'), touches(geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(1 -0.2,1 -2,0.2 -1.8),CircularString(0.2 -1.8,-0.1 -1.3,1 -0.2))),CurvePolygon(CompoundCurve((0.1 -0.5,-0.7 0.4),(-0.7 0.4,-0.7 -0.9),(-0.7 -0.9,0.1 -0.5))))', geometry 'Point(0.1 -0.5)');
-- A line on the part of an oblique edge that another polygon leaves on the
-- boundary touches the two
SELECT relate(geometry 'GeometryCollection(Polygon((0 0,6 2,0 6,0 0)),Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1)))', geometry 'Linestring(3 1,6 2)'), touches(geometry 'GeometryCollection(Polygon((0 0,6 2,0 6,0 0)),Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1)))', geometry 'Linestring(3 1,6 2)');
-- Two areas a few units across, 3e15 from the origin: one within an area with
-- arcs, and one that overlaps such an area, alone and as a member of a
-- multisurface
SELECT relate(a, b), relate(b, a), contains(a, b), touches(a, b), relate(a, b, 'T*T***T**') AS overlap
FROM (VALUES
  (geometry 'CurvePolygon(CompoundCurve(CircularString(3000000000000000 -2999999999999997,2999999999999999 -2999999999999996,2999999999999998 -2999999999999996),CircularString(2999999999999998 -2999999999999996,2999999999999998 -2999999999999998.5,3000000000000000 -2999999999999997)))',
    geometry 'Polygon((2999999999999999 -2999999999999997.5,2999999999999999 -2999999999999996.5,2999999999999998.5 -2999999999999996,2999999999999999 -2999999999999997.5))'),
  (geometry 'CurvePolygon(CompoundCurve(CircularString(3000000000000003 -3000000000000005,3000000000000009 -3000000000000000,3000000000000004 -2999999999999994),CircularString(3000000000000004 -2999999999999994,2999999999999999 -2999999999999998,2999999999999993 -2999999999999997),(2999999999999993 -2999999999999997,3000000000000003 -3000000000000005)))',
    geometry 'Polygon((3000000000000000.5 -3000000000000003,2999999999999999 -2999999999999998,2999999999999999.5 -2999999999999995,2999999999999993 -2999999999999997,3000000000000000.5 -3000000000000003))'),
  (geometry 'MultiSurface(CurvePolygon EMPTY,CurvePolygon(CompoundCurve(CircularString(3000000000000003 -3000000000000005,3000000000000009 -3000000000000000,3000000000000004 -2999999999999994),CircularString(3000000000000004 -2999999999999994,2999999999999999 -2999999999999998,2999999999999993 -2999999999999997),(2999999999999993 -2999999999999997,3000000000000003 -3000000000000005))),Polygon((3000000000000020 0,3000000000000030 0,3000000000000030 10,3000000000000020 0)))',
    geometry 'Polygon((3000000000000000.5 -3000000000000003,2999999999999999 -2999999999999998,2999999999999999.5 -2999999999999995,2999999999999993 -2999999999999997,3000000000000000.5 -3000000000000003))')
) AS t(a, b);
-- A line and a multisurface a few units across, 2e15 from the origin: one that
-- starts on the hole of a part and ends within that part, and one that starts
-- where a part ends and runs outside
SELECT relate(a, b), relate(b, a), touches(a, b), intersects(a, b)
FROM (VALUES
  (geometry 'Linestring(1999999999999999.2 -2000000000000003.2,2000000000000009 -1999999999999994)',
    geometry 'MultiSurface(CurvePolygon(CircularString(1999999999999994 -2000000000000008,2000000000000006 -1999999999999992,1999999999999994 -2000000000000008),CircularString(2000000000000001 -2000000000000003,1999999999999999.8 -2000000000000001.8,1999999999999998 -2000000000000002,1999999999999999.2 -2000000000000003.2,2000000000000001 -2000000000000003)),CurvePolygon(CircularString(2000000000000015 -1999999999999995,2000000000000009 -1999999999999987,2000000000000015 -1999999999999995)))'),
  (geometry 'Linestring(2000000000000007 -1999999999999991,2000000000000006.8 -1999999999999991)',
    geometry 'MultiSurface(CurvePolygon(CircularString(1999999999999994 -1999999999999992,2000000000000006 -2000000000000008,1999999999999994 -1999999999999992),CircularString(2000000000000000 -2000000000000002,2000000000000003.5 -2000000000000001.5,2000000000000001 -1999999999999999,1999999999999996 -1999999999999999,2000000000000000 -2000000000000002)),CurvePolygon(CircularString(2000000000000012 -1999999999999986,2000000000000012 -1999999999999996,2000000000000012 -1999999999999986)))')
) AS t(a, b);
-- A line of an arc against the disc of a whole circle: one that enters the disc
-- from a point of the circle and ends within it, one that starts and ends on
-- the circle and runs outside, one that runs beside it, and one that leaves the
-- disc again near the point it enters at, 2e15 from the origin
SELECT relate(a, b), relate(b, a), touches(a, b), intersects(a, b)
FROM (VALUES
  (geometry 'CircularString(0.5 -1.0,-1.1 -0.2,0.1 -0.8)',
    geometry 'CurvePolygon(CircularString(0.5 -1.0,-0.5 1.0,0.5 -1.0))'),
  (geometry 'CircularString(-0.5 0.5,0.7000000000000001 -0.1,0.5 0.5)',
    geometry 'CurvePolygon(CircularString(0.5 -0.5,-0.5 0.5,0.5 -0.5))'),
  (geometry 'CircularString(500001 -500000.39999999997,500000.2 -500001,499999.6 -500000.2)',
    geometry 'CurvePolygon(CircularString(500000.8 -499999.8,499999.8 -500000.8,500000.8 -499999.8))'),
  (geometry 'CircularString(1999999999999988 -2000000000000005,1999999999999992.25 -2000000000000006.75,1999999999999990.5 -2000000000000011)',
    geometry 'CurvePolygon(CircularString(2000000000000012 -1999999999999995,1999999999999988 -2000000000000005,2000000000000012 -1999999999999995))')
) AS t(a, b);
-- The rectangle whose bottom is the top of an arc rising 1e-6 over its chord
-- touches the arc at that one point, its interior apart from the curve
-- polygon's
SELECT relate(geometry 'Polygon((0.5 1e-6,1.5 1e-6,1.5 1,0.5 1,0.5 1e-6))',
  geometry 'Curvepolygon(Compoundcurve(Circularstring(0 0,1 1e-6,2 0),(2 0,0 0)))');
-- The unit circle in three arcs, its first point 3e-16 above the axis, is
-- equal to itself and to the same arcs started one arc later: the second arc
-- runs from above the line through the centre to below it, and its end lies
-- at the last parameter of the arc
SELECT relate(geometry 'Curvepolygon(Circularstring(1 3e-16,0.4999999999999999 0.8660254037844387,-0.5000000000000002 0.8660254037844385,-1 -3.216245299353273e-16,-0.5000000000000004 -0.8660254037844384,0.5000000000000001 -0.8660254037844386,1 3e-16))',
  geometry 'Curvepolygon(Circularstring(1 3e-16,0.4999999999999999 0.8660254037844387,-0.5000000000000002 0.8660254037844385,-1 -3.216245299353273e-16,-0.5000000000000004 -0.8660254037844384,0.5000000000000001 -0.8660254037844386,1 3e-16))'),
  contains(geometry 'Curvepolygon(Circularstring(1 3e-16,0.4999999999999999 0.8660254037844387,-0.5000000000000002 0.8660254037844385,-1 -3.216245299353273e-16,-0.5000000000000004 -0.8660254037844384,0.5000000000000001 -0.8660254037844386,1 3e-16))',
  geometry 'Curvepolygon(Circularstring(-0.5000000000000002 0.8660254037844385,-1 -3.216245299353273e-16,-0.5000000000000004 -0.8660254037844384,0.5000000000000001 -0.8660254037844386,1 3e-16,0.4999999999999999 0.8660254037844387,-0.5000000000000002 0.8660254037844385))');
-- A rectangle across an arc whose height over its chord, 1e-9, lies far below
-- the unit in the last place of the centre of its circle meets it, the arc as
-- a curve polygon and as a line, and the rectangle the next double above the
-- top of the arc does not
SELECT intersects(geometry 'Polygon((0.5 5e-10,1.5 5e-10,1.5 1,0.5 1,0.5 5e-10))',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0 0,1 1e-9,2 0),(2 0,0 0)))'),
  intersects(geometry 'Polygon((0.5 5e-10,1.5 5e-10,1.5 1,0.5 1,0.5 5e-10))',
    geometry 'Circularstring(0 0,1 1e-9,2 0)'),
  intersects(geometry 'Polygon((0.5 1.0000000000000003e-09,1.5 1.0000000000000003e-09,1.5 1,0.5 1,0.5 1.0000000000000003e-09))',
    geometry 'Curvepolygon(Compoundcurve(Circularstring(0 0,1 1e-9,2 0),(2 0,0 0)))');
-- The sense of a ring holding arcs, told at its point furthest right: the arc
-- from (2,-6) to (6,4) turns away from the vertical of its circle, the second
-- area ends in a cusp of an arc and a segment, a ring of the third runs through
-- a vertex at which its arcs are vertical, and two arcs of a ring of the fourth
-- reach one x at two heights
SELECT relate(a, b), relate(b, a), contains(a, b), covers(a, b)
FROM (VALUES
  (geometry 'CurvePolygon(CompoundCurve((-8 -2,2 -6),CircularString(2 -6,1.5 0,6 4),CircularString(6 4,3 7,0 4),(0 4,-8 -2)))',
    geometry 'Polygon((-5.506700864815852 -0.13002564861188937,-8 -2,1.5 0,0 4,-5.506700864815852 -0.13002564861188937))'),
  (geometry 'CurvePolygon(CompoundCurve(CircularString(3000000000000000 -3000000000000001,3000000000000002 -3000000000000001.5,3000000000000004 -3000000000000000),CircularString(3000000000000004 -3000000000000000,3000000000000002 -2999999999999999.5,3000000000000000 -3000000000000001)))',
    geometry 'CurvePolygon(CompoundCurve((3000000000000001 -3000000000000001,3000000000000002.5 -3000000000000000.5),CircularString(3000000000000002.5 -3000000000000000.5,3000000000000002 -3000000000000000,3000000000000002.5 -2999999999999999.5),(3000000000000002.5 -2999999999999999.5,3000000000000002 -2999999999999999.5),(3000000000000002 -2999999999999999.5,3000000000000001 -3000000000000001)))'),
  (geometry 'Polygon((-4 3,2.5 -2.5,-3 -6,-4 3))',
    geometry 'MultiSurface(CurvePolygon(CircularString(0 -5,3 -4,5 0,4 3,-4 3,2 2,0 -5)),CurvePolygon(CompoundCurve((3 -14,4 -7),(4 -7,3 -6),CircularString(3 -6,-3 -6,-4 -7),CircularString(-4 -7,-4 -13,3 -14))))'),
  (geometry 'Polygon((-4 3,2.5 -2.5,-3 -6,-4 3))',
    geometry 'MultiSurface(CurvePolygon(CompoundCurve((0 -5,4 -5),CircularString(4 -5,6 -3,4 -1),CircularString(4 -1,6 1,4 3),CircularString(4 3,0 5,-4 3),CircularString(-4 3,2 2,0 -5))),CurvePolygon(CompoundCurve((3 -14,4 -7),(4 -7,3 -6),CircularString(3 -6,-3 -6,-4 -7),CircularString(-4 -7,-4 -13,3 -14))))')
) AS t(a, b);
-- One arc of the circle of radius 1105 / 2^20 centred at (0, -1071 / 2^20),
-- spelled by its top and by a point near its end, equals itself, and not the
-- arc whose end is moved
SELECT geoEquals(geometry 'Circularstring(-0.0002593994140625 0,0 3.24249267578125e-05,0.0002593994140625 0)',
    geometry 'Circularstring(-0.0002593994140625 0,0.00025177001953125 1.9073486328125e-06,0.0002593994140625 0)'),
  geoEquals(geometry 'Circularstring(-0.0002593994140625 0,0 3.24249267578125e-05,0.0002593994140625 0)',
    geometry 'Circularstring(0.0002593994140625 0,0.00025177001953125 1.9073486328125e-06,-0.0002593994140625 0)'),
  geoEquals(geometry 'Circularstring(-0.0002593994140625 0,0 3.24249267578125e-05,0.0002593994140625 0)',
    geometry 'Circularstring(-0.0002593994140625 0,0.00025177001953125 1.9073486328125e-06,0.000259399414062 0)');
-- Areas a nearly straight arc bounds, whose circle has its centre far beyond
-- them: the second ends at a vertex the arc passes through, holds a hole the
-- arc runs beside, and meets the arc near its end after nearly a whole turn
SELECT relate(a, b), relate(b, a), intersects(a, b), touches(a, b)
FROM (VALUES
  (geometry 'CurvePolygon(CompoundCurve(CircularString(-2 2.6666666666666665,2 -2.6666666666666665,-6 8),(-6 8,-2 2.6666666666666665)))',
    geometry 'CurvePolygon(CircularString(2 -2.6666666666666665,-2 2.6666666666666665,2 -2.6666666666666665))'),
  (geometry 'CurvePolygon(CompoundCurve(CircularString(1.1 0.2,2.0000000000000004 1.5,0.2 -1.1),(0.2 -1.1,1.1 0.2)))',
    geometry 'CurvePolygon(CircularString(0.2 -1.1,-0.2 1.1,0.2 -1.1),CircularString(0.1 0.1,0.2 0.30000000000000004,0 0.4,-0.1 0.2,0.1 0.1))'),
  (geometry 'CurvePolygon(CompoundCurve(CircularString(-0.5 -1.2000000000000002,0 -1.3,-0.125 -1.2750000000000001),(-0.125 -1.2750000000000001,-0.5 -1.2000000000000002)))',
    geometry 'CurvePolygon(CircularString(0 1.3,0 -1.3,0 1.3))')
) AS t(a, b);
SELECT geoOrderingEquals(geometry 'Linestring(0 0,1 1)', geometry 'Linestring(1 1,0 0)');
SELECT geoOrderingEquals(geometry 'Linestring(0 0,1 1)', geometry 'Linestring(-0 0,1 1)');

-- A geography answers its SRID, size and emptiness, and the union of an array
-- of geographies is a geography
SELECT SRID(geography 'Point(4.35 50.85)'), memSize(geography 'Point(4.35 50.85)'),
  isEmpty(geography 'Point(4.35 50.85)');
SELECT SRID(setSRID(geography 'Point(4.35 50.85)', 4258));
SELECT ST_AsText(geoUnion(ARRAY[geography 'Point(1 1)', 'Point(2 2)']));

-- The SRID is set as PostGIS sets it, clamping a negative one to 0, and the
-- invalid SRID is refused
SELECT SRID(setSRID(geometry 'Point(1 1)', -1));
SELECT setSRID(geometry 'Point(1 1)', 1000001);

-- The SRID of a coordinate reference system is read from its authority and
-- its code in spatial_ref_sys, in each form the GeoJSON and MF-JSON
-- representations and the published OGC standards write, of any version
SELECT name, srsSRID(name) FROM (VALUES ('EPSG:3857'),
  ('urn:ogc:def:crs:EPSG::3857'), ('urn:ogc:def:crs:EPSG:9.9.1:3857'),
  ('http://www.opengis.net/def/crs/EPSG/0/3857'),
  ('https://www.opengis.net/def/crs/EPSG/0/3857'),
  ('http://www.opengis.net/def/crs/EPSG/9.9.1/3857'), ('[EPSG:3857]'),
  ('ESRI:102001'), ('[ESRI:102001]'),
  ('http://www.opengis.net/def/crs/ESRI/0/102001'),
  ('OGC:CRS84'), ('[OGC:CRS84]'), ('urn:ogc:def:crs:OGC::CRS84'),
  ('urn:ogc:def:crs:OGC:1.3:CRS84'),
  ('http://www.opengis.net/def/crs/OGC/1.3/CRS84'),
  ('https://www.opengis.net/def/crs/OGC/1.3/CRS84'),
  ('http://www.opengis.net/def/crs/OGC/0/CRS84')) AS t(name);
-- Any other name is refused: another dimension, case or authority, an empty
-- version, a sign, a blank, a leading zero, a code beyond an SRID or absent
-- from spatial_ref_sys, an unclosed CURIE, a URN without its version, and a
-- bare code
SELECT srsSRID('[OGC:CRS84h]');
SELECT srsSRID('http://www.opengis.net/def/crs/OGC/0/CRS84h');
SELECT srsSRID('http://www.opengis.net/def/crs/EPSG//3857');
SELECT srsSRID('HTTP://www.opengis.net/def/crs/EPSG/0/3857');
SELECT srsSRID('http://www.opengis.net/def/crs/epsg/0/3857');
SELECT srsSRID('epsg:3857');
SELECT srsSRID('EPSG:+3857');
SELECT srsSRID('EPSG: 3857');
SELECT srsSRID('EPSG:03857');
SELECT srsSRID('EPSG:0');
SELECT srsSRID('EPSG:2147483648');
SELECT srsSRID('EPSG:999999');
SELECT srsSRID('FOO:3857');
SELECT srsSRID('[EPSG:3857');
SELECT srsSRID('[EPSG:3857]x');
SELECT srsSRID('urn:ogc:def:crs:EPSG:x:3857');
SELECT srsSRID('urn:ogc:def:crs:EPSG:3857');
SELECT srsSRID('3857');
SELECT srsSRID('');
-- The names of the system of an SRID, the short one and the OGC URN, read
-- back as the SRID
SELECT sridSRS(3857, true), sridSRS(3857, false);
SELECT srid, srsSRID(sridSRS(srid, true)) = srid AS short,
  srsSRID(sridSRS(srid, false)) = srid AS long
FROM (VALUES (4326), (3857), (3812), (2154), (4258), (4979), (25831),
  (32631), (102001), (102003), (900913)) AS t(srid);
SELECT sridSRS(123456, true);
-- The union of an empty array is NULL
SELECT geoUnion(ARRAY[]::geometry[]);
-- The union of an empty geometry is that geometry, as ST_UnaryUnion answers it
WITH e(geom) AS (VALUES (geometry 'Point empty'), (geometry 'SRID=3812;Linestring empty'),
  (geometry 'Polygon empty'), (geometry 'MultiPolygon empty'), (geometry 'GeometryCollection empty'))
SELECT ST_AsEWKT(geom), ST_AsEWKT(unaryUnion(geom)), ST_AsEWKT(ST_UnaryUnion(geom)) FROM e;

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Constructors
-- A collection takes its type from the types of the geometries alone, as
-- ST_Collect gives it, a single point included, and a line joins the points
-- and lines of an array, as ST_MakeLine joins them; an empty array answers NULL
-------------------------------------------------------------------------------

WITH a(arr) AS (VALUES
  (ARRAY[geometry 'Point(1 1)']),
  (ARRAY[geometry 'Linestring(0 0,1 1)']),
  (ARRAY[geometry 'Point(1 1)', geometry 'Point(2 2)']),
  (ARRAY[geometry 'Point(1 1)', geometry 'Linestring(0 0,1 1)']),
  (ARRAY[geometry 'MultiPoint(1 1,2 2)']),
  (ARRAY[geometry 'Polygon((0 0,1 0,1 1,0 0))', geometry 'Polygon((2 2,3 2,3 3,2 2))']),
  (ARRAY[geometry 'Point(1 1)', geometry 'Point(2 2)', geometry 'Linestring(2 2,3 0)']))
SELECT ST_AsText(collect(arr)), ST_AsText(ST_Collect(arr)) = ST_AsText(collect(arr)) AS collect_agrees,
  ST_AsText(makeLine(arr)) IS NOT DISTINCT FROM ST_AsText(ST_MakeLine(arr)) AS makeline_agrees
FROM a;
SELECT collect(ARRAY[]::geometry[]) IS NULL, makeLine(ARRAY[]::geometry[]) IS NULL;
SELECT ST_AsEWKT(makePoint(4.35, 50.85, 4326)),
  ST_AsEWKT(makePoint(4.35, 50.85, 4326)) = ST_AsEWKT(ST_Point(4.35, 50.85, 4326)) AS point_agrees,
  ST_AsEWKT(makePoint(1, 2, 3, 3812)),
  ST_AsEWKT(makePoint(1, 2, 3, 3812)) = ST_AsEWKT(ST_PointZ(1, 2, 3, 3812)) AS pointz_agrees,
  ST_AsEWKT(makePoint(1, 2, 0));
SELECT ST_AsEWKT(makePoint(1, 2, 1000000000)) = ST_AsEWKT(ST_Point(1, 2, 1000000000)) AS clamped_srid_agrees;
/* Errors */
SELECT makeLine(ARRAY[geometry 'SRID=4326;Point(1 1)', geometry 'SRID=4326;Point(2 2)', geometry 'SRID=3812;Point(3 3)']);
SELECT collect(ARRAY[geometry 'SRID=4326;Point(1 1)', geometry 'SRID=3812;Point(3 3)']);
SELECT makePoint('NaN', 1, 4326);
SELECT makePoint(1, 2, 'Infinity', 4326);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Output and transformation
-- Each answers as the PostGIS function of the same name with the prefix ST_,
-- the GeoJSON naming the reference system its options ask for, and a
-- geography is transformed only into a lon/lat coordinate system
-------------------------------------------------------------------------------

WITH g(id, geom) AS (VALUES
  (1, geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (3, geometry 'Point(4 2)'),
  (4, geometry 'Point(5 5)'),
  (5, geometry 'Linestring(2 2,6 2)'),
  (6, geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'),
  (7, geometry 'Polygon((4 0,6 0,6 4,4 4,4 0))'),
  (8, geometry 'Linestring(0 0,4 0)'),
  (9, geometry 'MultiPoint(1 1,5 5)'),
  (10, geometry 'Polygon((2 2,6 2,6 6,2 6,2 2))'),
  (11, geometry 'Point empty'),
  (12, geometry 'Linestring Z(1.123456789 2.5 3,4 5.25 6)'),
  (13, geometry 'CircularString(0 0,1 1,2 0)'),
  (14, geometry 'SRID=3857;Point(1.123456789 2)'),
  (15, geometry 'SRID=4326;Linestring(1 1,2 2)'))
SELECT
  count(*) FILTER (WHERE asText(geom) IS DISTINCT FROM ST_AsText(geom)) AS astext,
  count(*) FILTER (WHERE asText(geom, 3) IS DISTINCT FROM ST_AsText(geom, 3)) AS astext3,
  count(*) FILTER (WHERE asEWKT(geom) IS DISTINCT FROM ST_AsEWKT(geom)) AS asewkt,
  count(*) FILTER (WHERE asEWKT(geom, 3) IS DISTINCT FROM ST_AsEWKT(geom, 3)) AS asewkt3,
  count(*) FILTER (WHERE asEWKB(geom) IS DISTINCT FROM ST_AsEWKB(geom)) AS asewkb,
  count(*) FILTER (WHERE asEWKB(geom, 'XDR') IS DISTINCT FROM ST_AsEWKB(geom, 'XDR')) AS asewkbxdr,
  count(*) FILTER (WHERE asEWKB(geom, 'NDR') IS DISTINCT FROM ST_AsEWKB(geom, 'NDR')) AS asewkbndr
FROM g;
/* The byte order is read from the whole text, in either case; any other text is refused */
SELECT asEWKB(geometry 'Point(1 2)', 'xdr') = ST_AsEWKB(geometry 'Point(1 2)', 'XDR'),
  asEWKB(geography 'Point(1 2)', 'ndr') = ST_AsEWKB(geometry 'SRID=4326;Point(1 2)', 'NDR');
SELECT asEWKB(geometry 'Point(1 2)', 'big');
/* The WKB carries the Z and M coordinates, as the one PostGIS writes, and its
 * readers read them */
WITH g(id, geom) AS (VALUES
  (1, geometry 'Point(1 2)'),
  (2, geometry 'Point Z(1 2 3)'),
  (3, geometry 'Point M(1 2 4)'),
  (4, geometry 'Point ZM(1 2 3 4)'),
  (5, geometry 'SRID=3857;Point Z(1 2 3)'),
  (6, geometry 'Linestring ZM(1 2 3 4,5 6 7 8)'),
  (7, geometry 'Polygon Z((0 0 1,4 0 1,4 4 1,0 4 1,0 0 1))'),
  (8, geometry 'CircularString M(0 0 1,1 1 2,2 0 3)'),
  (9, geometry 'GeometryCollection Z(Point Z(1 2 3),Linestring Z(0 0 1,1 1 2))'),
  (10, geometry 'Point Z empty'),
  (11, geometry 'Tin Z(((0 0 1,1 0 1,0 1 1,0 0 1)))'))
SELECT
  count(*) FILTER (WHERE asBinary(geom) IS DISTINCT FROM ST_AsBinary(geom)) AS asbinary,
  count(*) FILTER (WHERE asBinary(geom, 'XDR') IS DISTINCT FROM ST_AsBinary(geom, 'XDR')) AS asbinaryxdr,
  count(*) FILTER (WHERE asHexWKB(geom) IS DISTINCT FROM upper(encode(ST_AsBinary(geom), 'hex'))) AS ashexwkb,
  count(*) FILTER (WHERE asEWKT(geometryFromBinary(asBinary(geom))) IS DISTINCT FROM asEWKT(ST_SetSRID(geom, 0))) AS frombinary,
  count(*) FILTER (WHERE asEWKT(geometryFromHexWKB(asHexWKB(geom))) IS DISTINCT FROM asEWKT(ST_SetSRID(geom, 0))) AS fromhexwkb
FROM g;
SELECT asBinary(geography 'Point Z(1 2 3)') = ST_AsBinary(geography 'Point Z(1 2 3)');
/* The GeoJSON of the same geometries but the arc, which GeoJSON cannot state.
 * With a bounding box it is compared as jsonb, since PostGIS before 3.6.5 writes
 * the numbers of the box with trailing zeros */
WITH g(id, geom) AS (VALUES
  (1, geometry 'Polygon((0 0,4 0,4 4,0 4,0 0))'),
  (2, geometry 'Point(2 2)'),
  (5, geometry 'Linestring(2 2,6 2)'),
  (9, geometry 'MultiPoint(1 1,5 5)'),
  (11, geometry 'Point empty'),
  (12, geometry 'Linestring Z(1.123456789 2.5 3,4 5.25 6)'),
  (14, geometry 'SRID=3857;Point(1.123456789 2)'),
  (15, geometry 'SRID=4326;Linestring(1 1,2 2)'))
SELECT
  count(*) FILTER (WHERE asGeoJSON(geom) IS DISTINCT FROM ST_AsGeoJSON(geom)) AS asgeojson,
  count(*) FILTER (WHERE asGeoJSON(geom, 4, 0) IS DISTINCT FROM ST_AsGeoJSON(geom, 4, 0)) AS asgeojson0,
  count(*) FILTER (WHERE asGeoJSON(geom, 9, 1)::jsonb IS DISTINCT FROM ST_AsGeoJSON(geom, 9, 1)::jsonb) AS asgeojson1,
  count(*) FILTER (WHERE asGeoJSON(geom, 9, 2) IS DISTINCT FROM ST_AsGeoJSON(geom, 9, 2)) AS asgeojson2,
  count(*) FILTER (WHERE asGeoJSON(geom, 9, 4) IS DISTINCT FROM ST_AsGeoJSON(geom, 9, 4)) AS asgeojson4,
  count(*) FILTER (WHERE asGeoJSON(geom, 9, 7)::jsonb IS DISTINCT FROM ST_AsGeoJSON(geom, 9, 7)::jsonb) AS asgeojson7
FROM g;

/* GeoJSON states no polyhedral surface and no collection inside another, as in PostGIS */
SELECT asGeoJSON(geometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)))');
SELECT ST_AsGeoJSON(geometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)))');
SELECT asGeoJSON(geometry 'GeometryCollection(GeometryCollection(Point(1 1)))');
SELECT asMFJSON(tgeometry 'PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)))@2001-01-01');

/* The numbers of the bounding box are written as those of the coordinates */
SELECT asGeoJSON(geometry 'Linestring Z(1 2 3,3.5 4.25 6)', 9, 1);

/* The GeoJSON names the system the options ask for */
SELECT asGeoJSON(geometry 'SRID=3857;Point(1 2)');
SELECT asGeoJSON(geometry 'SRID=3857;Point(1 2)', 9, 4);
SELECT asGeoJSON(geometry 'SRID=4326;Point(1 2)');
SELECT asGeoJSON(geometry 'SRID=4326;Point(1 2)', 9, 2);

/* Geographies */
WITH g(geog) AS (VALUES
  (geography 'Point(4.35 50.85)'),
  (geography 'Linestring(4.35 50.85,2.35 48.85)'),
  (geography 'SRID=4269;Polygon((0 0,1 0,1 1,0 1,0 0))'),
  (geography 'Point empty'))
SELECT
  count(*) FILTER (WHERE asText(geog) IS DISTINCT FROM ST_AsText(geog)) AS astext,
  count(*) FILTER (WHERE asEWKT(geog) IS DISTINCT FROM ST_AsEWKT(geog)) AS asewkt,
  count(*) FILTER (WHERE asEWKB(geog) IS DISTINCT FROM ST_AsEWKB(geog::geometry)) AS asewkb,
  count(*) FILTER (WHERE asGeoJSON(geog) IS DISTINCT FROM ST_AsGeoJSON(geog)) AS asgeojson,
  count(*) FILTER (WHERE asGeoJSON(geog, 9, 1)::jsonb IS DISTINCT FROM ST_AsGeoJSON(geog, 9, 1)::jsonb) AS asgeojson1
FROM g;

/* The transformation of a geometry and of a geography, byte for byte */
WITH g(geom, srid) AS (VALUES
  (geometry 'SRID=4326;Point(4.35 50.85)', 3857),
  (geometry 'SRID=4326;Point(4.35 50.85)', 3812),
  (geometry 'SRID=4326;Linestring(4.35 50.85,2.35 48.85)', 2154),
  (geometry 'SRID=4326;Polygon((4 50,5 50,5 51,4 51,4 50))', 32631),
  (geometry 'SRID=3857;Point(484245.3 6594434.7)', 4326),
  (geometry 'SRID=4326;Point Z(4.35 50.85 100)', 4978),
  (geometry 'SRID=4326;Point(4.35 50.85)', 4326),
  (geometry 'SRID=4326;Point empty', 3857),
  (ST_Segmentize(geometry 'SRID=4326;Polygon((-35.58 24.60,44.83 24.60,44.83 84.73,
    -35.58 84.73,-35.58 24.60))', 1), 3035))
SELECT count(*) FILTER (WHERE ST_AsEWKB(transform(geom, srid)) IS DISTINCT FROM
  ST_AsEWKB(ST_Transform(geom, srid))) AS transform
FROM g;
SELECT asEWKB(transform(geography 'Point(4.35 50.85)', 4269)) =
  ST_AsEWKB(ST_Transform(geometry 'SRID=4326;Point(4.35 50.85)', 4269));
SELECT asEWKT(transform(geometry 'SRID=4326;Point(4.35 50.85)', 3857), 2);

/* The densification of a geometry, byte for byte, and of a geography, up to 9
 * decimal digits, since the last bits depend on the version of PostGIS */
WITH g(geom, len) AS (VALUES
  (geometry 'Point(1 1)', 0.5),
  (geometry 'MultiPoint(1 1,5 5)', 0.5),
  (geometry 'Linestring(0 0,3 0)', 1),
  (geometry 'Linestring(0 0,4 0)', 1.5),
  (geometry 'SRID=3857;Linestring Z(0 0 0,10 10 10)', 3),
  (geometry 'Linestring M(0 0 0,10 0 5)', 4),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 1))', 1),
  (geometry 'MultiPolygon(((0 0,2 0,2 2,0 0)),((5 5,7 5,7 7,5 5)))', 0.7),
  (geometry 'GeometryCollection(Point(1 1),Linestring(0 0,3 3))', 1),
  (geometry 'CircularString(0 0,1 1,2 0)', 0.1),
  (geometry 'Triangle((0 0,4 0,0 4,0 0))', 1),
  (geometry 'Linestring empty', 1),
  (geometry 'SRID=4326;Polygon((-35.58 24.60,44.83 24.60,44.83 84.73,
    -35.58 84.73,-35.58 24.60))', 1))
SELECT count(*) AS rows,
  count(*) FILTER (WHERE ST_AsEWKB(segmentize(geom, len)) IS DISTINCT FROM
    ST_AsEWKB(ST_Segmentize(geom, len))) AS segmentize
FROM g;
WITH g(geog, len) AS (VALUES
  (geography 'Point(4.35 50.85)', 1000),
  (geography 'MultiPoint(4.35 50.85,2.35 48.85)', -1),
  (geography 'Linestring(4.35 50.85,2.35 48.85)', 50000),
  (geography 'Linestring Z(0 0 0,0 1 100)', 20000),
  (geography 'Polygon((0 0,1 0,1 1,0 1,0 0))', 30000),
  (geography 'GeometryCollection(Point(1 1),Linestring(0 0,1 1))', 40000),
  (geography 'Linestring empty', 1000))
SELECT count(*) AS rows,
  count(*) FILTER (WHERE ST_AsEWKT(segmentize(geog, len)::geometry, 9) IS DISTINCT FROM
    ST_AsEWKT(ST_Segmentize(geog, len)::geometry, 9)) AS segmentize
FROM g;
SELECT ST_AsText(segmentize(geometry 'Linestring(0 0,3 0)', 1));
SELECT ST_NPoints(segmentize(geometry 'SRID=4326;Polygon((-35.58 24.60,44.83 24.60,
  44.83 84.73,-35.58 84.73,-35.58 24.60))', 1));
/* Errors */
SELECT transform(geography 'Point(4.35 50.85)', 3857);
SELECT transform(geogset '{"Point(4.35 50.85)"}', 3857);
SELECT transform(geometry 'Point(1 1)', 3857);
SELECT segmentize(geometry 'Linestring(0 0,3 0)', 0);
SELECT segmentize(geography 'Linestring(0 0,0 1)', 0);
SELECT asGeoJSON(geometry 'CircularString(0 0,1 1,2 0)');

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Two triangles that cross within a few rounding steps, a coordinate of one far
-- smaller than the others, near 7.5 and near 1e91
SELECT relate(a, b), intersects(a, b), touches(a, b) FROM (VALUES
  (geometry 'Polygon((7.5 -1e-323,-1.3883009636878785 6.603464148780036,7.500000000000007 -5.865054352209877e-15,7.5 -1e-323))',
    geometry 'Polygon((7.5 0,-1.38830096368787 6.603464148780025,7.4 -8.3,7.5 0))'),
  (geometry 'Polygon((0 7.33332951480415e+90,1.0283260384164515e+90 -1.5019315779563995e+90,1.0560870077236868e+91 1.1141756863572175e+91,0 7.33332951480415e+90))',
    geometry 'Polygon((1.0560870077236871e+91 1.114175686357217e+91,2.4317444126388785e+90 8.210257443902465e+90,1.0064294952495521e-233 7.333329514804152e+90,1.0560870077236871e+91 1.114175686357217e+91))')
) AS t(a, b);
-- A point is located on the serialized form of a (multi)polygon, as the
-- interval tree of PostGIS locates it: inside, on the boundary of a ring, in a
-- hole, in a polygon lying in the hole of another, on a repeated vertex, and an
-- empty point, against every relationship that asks for the location
-------------------------------------------------------------------------------

WITH g(a, b) AS (VALUES
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(1.5 1.5)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(1 1.5)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(3 3)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(4 2)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(5 5)'),
  (geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1)),((1.5 1.5,2.5 1.5,2.5 2.5,1.5 1.5)))', geometry 'Point(2.4 1.6)'),
  (geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1)),((1.5 1.5,2.5 1.5,2.5 2.5,1.5 1.5)))', geometry 'Point(1.2 2.8)'),
  (geometry 'Polygon((0 0,4 0,4 0,4 4,0 4,0 0))', geometry 'Point(4 0)'),
  (geometry 'Polygon((0 0,4 0,4 0,4 4,0 4,0 0))', geometry 'Point(2 0)'),
  (geometry 'MultiPolygon(EMPTY,((0 0,4 0,4 4,0 0)))', geometry 'Point(3 1)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 0))', geometry 'Point empty'))
SELECT
  count(*) FILTER (WHERE contains(a, b) IS DISTINCT FROM ST_Contains(a, b)) AS contains,
  count(*) FILTER (WHERE covers(a, b) IS DISTINCT FROM ST_Covers(a, b)) AS covers,
  count(*) FILTER (WHERE intersects(a, b) IS DISTINCT FROM ST_Intersects(a, b)) AS intersects,
  count(*) FILTER (WHERE intersects(b, a) IS DISTINCT FROM ST_Intersects(b, a)) AS intersects_ba,
  count(*) FILTER (WHERE touches(a, b) IS DISTINCT FROM ST_Touches(a, b)) AS touches,
  count(*) FILTER (WHERE touches(b, a) IS DISTINCT FROM ST_Touches(b, a)) AS touches_ba,
  count(*) FILTER (WHERE ST_Contains(a, b)) AS n_contains,
  count(*) FILTER (WHERE ST_Touches(a, b)) AS n_touches
FROM g;

-- The distance of a point and a line or a polygon is read on the serialized
-- form of the line or the polygon, and is exactly the PostGIS one in both orders
WITH g(a, b) AS (VALUES
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(1.5 1.5)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(1.2 1.7)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(1 1.5)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(3 3)'),
  (geometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,2 1,2 2,1 2,1 1))', geometry 'Point(7 9)'),
  (geometry 'Linestring(0 0,4 0,4 4)', geometry 'Point(2 2)'),
  (geometry 'Linestring(0 0,4 0,4 4)', geometry 'Point(5 -1)'),
  (geometry 'Linestring(0 0,0 0)', geometry 'Point(2 2)'))
SELECT
  count(*) FILTER (WHERE distance(a, b) IS DISTINCT FROM ST_Distance(a, b)) AS ab,
  count(*) FILTER (WHERE distance(b, a) IS DISTINCT FROM ST_Distance(b, a)) AS ba,
  count(*) FILTER (WHERE ST_Distance(a, b) = 0) AS zero,
  count(*) FILTER (WHERE ST_Distance(a, b) > 0) AS positive
FROM g;

-- A polygon or a triangle with no ring adds no face: a collection, a
-- multipolygon or a polyhedral surface holding one, first, last, in the
-- middle or nested, answers as the same geometry without it (c), in 3D and in
-- 2D, in both orders
WITH g(id, a, b, c) AS (VALUES
  (1, geometry 'Point Z(0 0 0)',
    geometry 'GeometryCollection Z(Point Z(0 0 0),Polygon Z EMPTY)',
    geometry 'GeometryCollection Z(Point Z(0 0 0))'),
  (2, geometry 'Point Z(0 0 1)',
    geometry 'GeometryCollection Z(Polygon Z EMPTY,Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)))',
    geometry 'GeometryCollection Z(Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)))'),
  (3, geometry 'Linestring Z(-2 0 0,2 0 0)',
    geometry 'GeometryCollection Z(Triangle Z EMPTY,Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)))',
    geometry 'GeometryCollection Z(Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)))'),
  (4, geometry 'Linestring Z(-2 0 1,2 0 1)',
    geometry 'GeometryCollection Z(Polygon Z EMPTY,Triangle Z((0 0 0,1 0 0,0 1 0,0 0 0)))',
    geometry 'GeometryCollection Z(Triangle Z((0 0 0,1 0 0,0 1 0,0 0 0)))'),
  (5, geometry 'Point(0 0)',
    geometry 'GeometryCollection(Point(0 0),Polygon EMPTY)',
    geometry 'GeometryCollection(Point(0 0))'),
  (6, geometry 'Point(3 0)',
    geometry 'GeometryCollection(Polygon EMPTY,Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1)))',
    geometry 'GeometryCollection(Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1)))'),
  (7, geometry 'Linestring(-2 3,2 3)',
    geometry 'GeometryCollection(Triangle EMPTY,Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1)))',
    geometry 'GeometryCollection(Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1)))'),
  (8, geometry 'Linestring Z(0 0 -1,0 0 1)',
    geometry 'GeometryCollection Z(Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)),Polygon Z EMPTY)',
    geometry 'GeometryCollection Z(Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)))'),
  (9, geometry 'Point Z(0 0 5)',
    geometry 'GeometryCollection Z(Point Z(0 0 0),Polygon Z EMPTY)',
    geometry 'GeometryCollection Z(Point Z(0 0 0))'),
  (11, geometry 'Point Z(0 0 0)',
    geometry 'GeometryCollection Z(Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)),Polygon Z EMPTY,Point Z(5 5 5))',
    geometry 'GeometryCollection Z(Polygon Z((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)),Point Z(5 5 5))'),
  (12, geometry 'Point Z(0 0 1)',
    geometry 'GeometryCollection Z(Point Z(0 0 0),GeometryCollection Z(Polygon Z EMPTY))',
    geometry 'GeometryCollection Z(Point Z(0 0 0))'),
  (13, geometry 'Point Z(0 0 1)',
    geometry 'MultiPolygon Z(((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)),EMPTY)',
    geometry 'MultiPolygon Z(((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)))'),
  -- The WKB of PolyhedralSurface Z(((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)),EMPTY),
  -- whose empty patch the text input does not read
  (14, geometry 'Point Z(0 0 1)',
    ('01F70300000200000001EB0300000100000005000000000000000000F0BF000000000000F0BF'
     '0000000000000000000000000000F03F000000000000F0BF0000000000000000000000000000'
     'F03F000000000000F03F0000000000000000000000000000F0BF000000000000F03F00000000'
     '00000000000000000000F0BF000000000000F0BF000000000000000001EB03000000000000')::geometry,
    geometry 'PolyhedralSurface Z(((-1 -1 0,1 -1 0,1 1 0,-1 1 0,-1 -1 0)))'),
  (16, geometry 'Linestring(-2 3,2 3)',
    geometry 'MultiPolygon(((-1 -1,1 -1,1 1,-1 1,-1 -1)),EMPTY)',
    geometry 'MultiPolygon(((-1 -1,1 -1,1 1,-1 1,-1 -1)))')),
-- A TIN of 17 triangles, more point arrays than the stack holds, and one of
-- exactly 16, the polygon with no ring last: its rings would start one past
-- the array allocated for the point arrays, and one past the rings on the
-- stack
tin(id, t) AS (
  SELECT n, ('Tin Z(' || string_agg(format('((%s 0 0,%s 0 0,%s 1 0,%s 0 0))',
    i, i + 1, i, i), ',' ORDER BY i) || ')')::geometry
  FROM (VALUES (10, 17), (15, 16)) AS v(n, k), generate_series(0, k - 1) i
  GROUP BY n),
h(id, a, b, c) AS (
  SELECT * FROM g UNION ALL
  SELECT id, geometry 'Point Z(0.25 0.25 0)',
    ST_Collect(t, geometry 'Polygon Z EMPTY'), ST_ForceCollection(t)
  FROM tin)
SELECT id, intersects(a, b) AS intersects_ab, intersects(b, a) AS intersects_ba,
  dwithin(a, b, 1.5) AS dwithin_ab, dwithin(b, a, 1.5) AS dwithin_ba,
  distance(a, b) AS distance_ab, distance(b, a) AS distance_ba,
  (intersects(a, b), intersects(b, a), dwithin(a, b, 1.5), dwithin(b, a, 1.5),
    distance(a, b), distance(b, a)) IS NOT DISTINCT FROM
  (intersects(a, c), intersects(c, a), dwithin(a, c, 1.5), dwithin(c, a, 1.5),
    distance(a, c), distance(c, a)) AS as_without
FROM h ORDER BY id;

-------------------------------------------------------------------------------
-- Clustering
-- The array forms answer as the PostGIS window functions ST_ClusterKMeans and
-- ST_ClusterDBSCAN over the rows in the order of the array, and as the
-- aggregates ST_ClusterIntersecting and ST_ClusterWithin, an empty geometry
-- answering -1 in k-means and a noise point NULL in DBSCAN
-------------------------------------------------------------------------------

WITH g(id, geom) AS (VALUES
  (1, geometry 'Point(0 0)'), (2, geometry 'Point(1 0)'), (3, geometry 'Point(0 1)'),
  (4, geometry 'Point(10 10)'), (5, geometry 'Point(11 10)'), (6, geometry 'Point(10 11)'),
  (7, geometry 'Point(20 0)'), (8, geometry 'Linestring(21 0,22 1)'),
  (9, geometry 'Polygon((30 30,31 30,31 31,30 31,30 30))'), (10, geometry 'Point empty'))
SELECT
  (SELECT clusterKMeans(array_agg(geom ORDER BY id), 3) FROM g) AS kmeans,
  (SELECT array_agg(c ORDER BY id) FROM (SELECT id, ST_ClusterKMeans(geom, 3) OVER (ORDER BY id) AS c FROM g) t) AS st_kmeans,
  (SELECT clusterDBSCAN(array_agg(geom ORDER BY id), 1.5, 2) FROM g) AS dbscan,
  (SELECT array_agg(c ORDER BY id) FROM (SELECT id, ST_ClusterDBSCAN(geom, 1.5, 2) OVER (ORDER BY id) AS c FROM g) t) AS st_dbscan;

WITH g(id, geom) AS (VALUES
  (1, geometry 'Linestring(0 0,1 1)'), (2, geometry 'Linestring(1 1,2 0)'),
  (3, geometry 'Point(5 5)'), (4, geometry 'Polygon((4 4,6 4,6 6,4 6,4 4))'),
  (5, geometry 'Point(10 10)'))
SELECT
  (SELECT array_agg(ST_AsText(c)) FROM unnest((SELECT clusterIntersecting(array_agg(geom ORDER BY id)) FROM g)) c) AS intersecting,
  (SELECT array_agg(ST_AsText(c)) FROM unnest((SELECT ST_ClusterIntersecting(geom ORDER BY id) FROM g)) c) AS st_intersecting,
  (SELECT array_agg(ST_AsText(c)) FROM unnest((SELECT clusterWithin(array_agg(geom ORDER BY id), 4) FROM g)) c) AS within,
  (SELECT array_agg(ST_AsText(c)) FROM unnest((SELECT ST_ClusterWithin(geom, 4 ORDER BY id) FROM g)) c) AS st_within;

SELECT clusterKMeans(ARRAY[]::geometry[], 1) IS NULL, clusterIntersecting(ARRAY[]::geometry[]) IS NULL;
/* Errors */
SELECT clusterKMeans(ARRAY[geometry 'Point(0 0)', geometry 'Point(1 1)'], 3);
SELECT clusterDBSCAN(ARRAY[geometry 'Point(0 0)'], -1, 2);
SELECT clusterWithin(ARRAY[geometry 'SRID=4326;Point(0 0)', geometry 'SRID=3812;Point(1 1)'], 1);

-------------------------------------------------------------------------------
-- The height enters the distance of two geographies
-- Two positions at one place, 1000 meters apart
SELECT distance(geography 'Point Z(0 0 0)', geography 'Point Z(0 0 1000)');
SELECT distance(geography 'Point Z(0 0 0)', geography 'Point Z(0 0 1000)', false);
SELECT dwithin(geography 'Point Z(0 0 0)', geography 'Point Z(0 0 1000)', 1000);
SELECT dwithin(geography 'Point Z(0 0 0)', geography 'Point Z(0 0 1000)', 999.999999);
SELECT intersects(geography 'Point Z(0 0 0)', geography 'Point Z(0 0 1000)');
SELECT disjoint(geography 'Point Z(0 0 0)', geography 'Point Z(0 0 1000)');
-- One operand without a height
SELECT distance(geography 'Point(0 0)', geography 'Point Z(0 0 1000)');
SELECT intersects(geography 'Point(0 0)', geography 'Point Z(0 0 1000)');
-- Crossing routes: one above the other, and at one height
SELECT distance(geography 'Linestring Z(-1 0 100,1 0 100)', geography 'Linestring Z(0 -1 300,0 1 300)');
SELECT intersects(geography 'Linestring Z(-1 0 100,1 0 100)', geography 'Linestring Z(0 -1 300,0 1 300)');
SELECT intersects(geography 'Linestring Z(-1 0 0,1 0 100)', geography 'Linestring Z(0 -1 100,0 1 0)');
-- Level operands keep the distance on the surface, to the rounding
SELECT abs((distance(geography 'Linestring Z(0 0 70,2 1 70)', geography 'Point Z(1 2 70)')) - (distance(geography 'Linestring(0 0,2 1)', geography 'Point(1 2)'))) < 1e-6;
-- The least distance of several parts, two of them almost as close
SELECT abs((distance(geography 'Multipoint Z((-79.381 53.187 70),(-75.979 56.555 70))', geography 'Linestring Z(-71.278 52.412 70,-64.904 47.713 70)')) - (distance(geography 'Multipoint((-79.381 53.187),(-75.979 56.555))', geography 'Linestring(-71.278 52.412,-64.904 47.713)'))) < 1e-6;
-- Two lines on opposite sides of the earth
SELECT round(distance(geography 'Linestring Z(0 0 100,1 0 100)', geography 'Linestring Z(180 0 100,179 0 100)'), 3);
-- A line that passes 1e-6 / sqrt(2) degrees of a meridian from the pole
SELECT round(distance(geography 'Linestring Z(-45 89.999999 0,45 89.999999 0)', geography 'Point Z(0 90 0)'), 6);
-- A line that starts next to the pole, below a point
SELECT round(distance(geography 'Linestring Z(0 89.99999999999999 0,90 0 0)', geography 'Point Z(90 45 500)'), 6);
-- A polygon has no height inside
SELECT distance(geography 'Polygon Z((0 0 0,2 0 0,2 2 0,0 2 0,0 0 0))', geography 'Point Z(1 1 500)');

-------------------------------------------------------------------------------
