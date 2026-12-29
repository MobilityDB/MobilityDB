-- §1.3 Grid traversal — three lifts, plus the new `<->` operator
-- (resolved §6.1).
--
-- The three temporal lifts call h3_grid_distance_meos of
-- h3_generated.c and h3_cell_to_local_ij_meos and
-- h3_local_ij_to_cell_meos of th3index_traversal.c. The tests
-- assert the output type and a few invariants.
--
-- Test cells:
--   612544986753269759 = res 8 hexagon
--   612544986761658367 = res 8 hexagon (neighbour — distance 1)

-------------------------------------------------------------------------------
-- tGridDistance — binary_synced
-------------------------------------------------------------------------------

-- A cell is at distance 0 from itself
SELECT tGridDistance(
  th3index '880326b885fffff@2001-01-01',
  th3index '880326b885fffff@2001-01-01');

-- A neighbour pair is at distance 1
SELECT tGridDistance(
  th3index '880326b885fffff@2001-01-01',
  th3index '880326b88dfffff@2001-01-01');

-- Distance is symmetric
SELECT tGridDistance(
    th3index '880326b885fffff@2001-01-01',
    th3index '880326b88dfffff@2001-01-01')
  = tGridDistance(
    th3index '880326b88dfffff@2001-01-01',
    th3index '880326b885fffff@2001-01-01');

-- Sequence form
SELECT tGridDistance(
  th3index '[880326b885fffff@2001-01-01, 880326b88dfffff@2001-01-02]',
  th3index '[880326b88dfffff@2001-01-01, 880326b885fffff@2001-01-02]')
  IS NOT NULL;

-------------------------------------------------------------------------------
-- The `<->` operator (synonym for tGridDistance per §6.1)
-------------------------------------------------------------------------------

SELECT (th3index '880326b885fffff@2001-01-01')
  <-> (th3index '880326b88dfffff@2001-01-01');

-- Operator and function form must agree
SELECT (th3index '880326b885fffff@2001-01-01'
        <-> th3index '880326b88dfffff@2001-01-01')
  = tGridDistance(
      th3index '880326b885fffff@2001-01-01',
      th3index '880326b88dfffff@2001-01-01');

-------------------------------------------------------------------------------
-- th3CellToLocalIj — binary_synced
-------------------------------------------------------------------------------

-- Local IJ of a cell from its own perspective is the origin (0, 0).
SELECT th3CellToLocalIj(
  th3index '880326b885fffff@2001-01-01',
  th3index '880326b885fffff@2001-01-01') IS NOT NULL;

-- Local IJ to a neighbour
SELECT th3CellToLocalIj(
  th3index '880326b885fffff@2001-01-01',
  th3index '880326b88dfffff@2001-01-01') IS NOT NULL;

-------------------------------------------------------------------------------
-- th3LocalIjToCell — binary_synced (th3index, tgeompoint)
--
-- Round trip: cell -> local_ij -> cell must be the identity for cells
-- in the same parent. We use the origin as anchor.
-------------------------------------------------------------------------------

SELECT th3LocalIjToCell(
    th3index '880326b885fffff@2001-01-01',
    th3CellToLocalIj(
      th3index '880326b885fffff@2001-01-01',
      th3index '880326b88dfffff@2001-01-01'))
  = th3index '880326b88dfffff@2001-01-01';

-- A sequence set of cells and an instant of a temporal point
SELECT th3LocalIjToCell(
    th3index '{[880326b885fffff@2001-01-01, 880326b885fffff@2001-01-03]}',
    th3CellToLocalIj(
      th3index '880326b885fffff@2001-01-02',
      th3index '880326b88dfffff@2001-01-02'))
  = th3index '880326b88dfffff@2001-01-02';

-------------------------------------------------------------------------------
