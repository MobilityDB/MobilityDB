-------------------------------------------------------------------------------
-- Temporal equal
-------------------------------------------------------------------------------

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #= geometry 'Polygon((1 1,2 2,3 1,1 1))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #= geometry 'Polygon((1 1,2 2,3 1,1 1))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #= geometry 'Polygon((1 1,2 2,3 1,1 1))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #= geometry 'Polygon((1 1,2 2,3 1,1 1))';

SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

-- A segment meets one standing still at 2/3 of a second at the microsecond nearest to that instant, and one 2^-30 off its line at none
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01 00:00:00, Pose(Point(4 1), 0)@2001-01-01 00:00:01]' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(3 1), 0)@2001-01-01 00:00:00, Pose(Point(3 1), 0)@2001-01-01 00:00:01]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01 00:00:00, Pose(Point(4 1), 0)@2001-01-01 00:00:01]' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(3 1.0000000009313226), 0)@2001-01-01 00:00:00, Pose(Point(3 1.0000000009313226), 0)@2001-01-01 00:00:01]';
-- Bodies that no rigid motion maps onto each other are never one
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(2 0), 1)@2001-01-01 01:00]' #= trgeometry 'Polygon((0 0,2 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(2 0), 1)@2001-01-01 01:00]';
SELECT eEqual(trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(2 0), 1)@2001-01-01 01:00]', trgeometry 'Polygon((0 0,2 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(2 0), 1)@2001-01-01 01:00]');
-- A translated copy of the body: the placed bodies are one where the poses differ by the motion
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));Pose(Point(1 0), 0)@2001-01-01' #= trgeometry 'Polygon((1 0,2 0,1 1,1 0));Pose(Point(0 0), 0)@2001-01-01';
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(2 0), 0)@2001-01-01 01:00]' #= trgeometry 'Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 0)@2001-01-01 01:00]';
-- A body turned a quarter about the origin, the first turning 2 rad an hour: one at pi/4 h
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 2)@2001-01-01 01:00]' #= trgeometry 'Polygon((0 0,0 1,-1 0,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 0)@2001-01-01 01:00]';
-- A translated copy, both turning alike: one where the turned offset meets the relative position
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 1), 0)@2001-01-01 00:00, Pose(Point(0 1), 2)@2001-01-01 01:00]' #= trgeometry 'Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 2)@2001-01-01 01:00]';
-- The first turning 1.9 rad an hour: never
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 1), 0)@2001-01-01 00:00, Pose(Point(0 1), 1.9)@2001-01-01 01:00]' #= trgeometry 'Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 2)@2001-01-01 01:00]';
SELECT eEqual(trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 1), 0)@2001-01-01 00:00, Pose(Point(0 1), 1.9)@2001-01-01 01:00]', trgeometry 'Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 2)@2001-01-01 01:00]');
-- Inequality, ever and always
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 2)@2001-01-01 01:00]' #<> trgeometry 'Polygon((0 0,0 1,-1 0,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 0)@2001-01-01 01:00]';
SELECT eEqual(trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 2)@2001-01-01 01:00]', trgeometry 'Polygon((0 0,0 1,-1 0,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 0)@2001-01-01 01:00]'), aNotEqual(trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 2)@2001-01-01 01:00]', trgeometry 'Polygon((0 0,0 1,-1 0,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 0)@2001-01-01 01:00]');
-- Step sequences, and a step sequence against a linear one
SELECT trgeometry 'Interp=Step;Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(1 0), 0)@2001-01-01 01:00, Pose(Point(3 0), 0)@2001-01-01 02:00]' #= trgeometry 'Interp=Step;Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(0 0), 0)@2001-01-01 02:00]';
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(2 0), 0)@2001-01-01 01:00]' #= trgeometry 'Interp=Step;Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(5 0), 0)@2001-01-01 01:00]';
-- In 3D: a translated copy, a quarter turn about z, both turning alike, turning at another rate, an instant
SELECT trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(2 0 0),1,0,0,0)@2001-01-01 01:00]' #= trgeometry 'Polygon Z((1 0 0,2 0 0,1 1 0,1 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),1,0,0,0)@2001-01-01 01:00]';
SELECT trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),0.5403023058681398,0,0,0.8414709848078965)@2001-01-01 01:00]' #= trgeometry 'Polygon Z((0 0 0,0 1 0,-1 0 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),1,0,0,0)@2001-01-01 01:00]';
SELECT trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 1 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 1 0),0.5403023058681398,0,0,0.8414709848078965)@2001-01-01 01:00]' #= trgeometry 'Polygon Z((1 0 0,2 0 0,1 1 0,1 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),0.5403023058681398,0,0,0.8414709848078965)@2001-01-01 01:00]';
SELECT trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 1 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 1 0),0.5816830894638836,0,0,0.8134155047893737)@2001-01-01 01:00]' #= trgeometry 'Polygon Z((1 0 0,2 0 0,1 1 0,1 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),0.5403023058681398,0,0,0.8414709848078965)@2001-01-01 01:00]';
SELECT eEqual(trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),0.5403023058681398,0,0,0.8414709848078965)@2001-01-01 01:00]', trgeometry 'Polygon Z((0 0 0,0 1 0,-1 0 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),1,0,0,0)@2001-01-01 01:00]'), aEqual(trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),0.5403023058681398,0,0,0.8414709848078965)@2001-01-01 01:00]', trgeometry 'Polygon Z((0 0 0,0 1 0,-1 0 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(0 0 0),1,0,0,0)@2001-01-01 01:00]');
SELECT trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));Pose(Point(0 1 0),0.7071067811865476,0,0,0.7071067811865476)@2001-01-01' #= trgeometry 'Polygon Z((1 0 0,2 0 0,1 1 0,1 0 0));Pose(Point(0 0 0),0.7071067811865476,0,0,0.7071067811865476)@2001-01-01';
-- A geometry is a body held still: placed on it between the instants, turned onto it, a body it is not, a point, a geometry with M
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]' #= geometry 'Polygon((4 2,5 3,6 2,4 2))';
SELECT geometry 'Polygon((4 2,5 3,6 2,4 2))' #= trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]' #<> geometry 'Polygon((4 2,5 3,6 2,4 2))';
SELECT eEqual(trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]', geometry 'Polygon((4 2,5 3,6 2,4 2))'), aEqual(trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]', geometry 'Polygon((4 2,5 3,6 2,4 2))'), eNotEqual(geometry 'Polygon((4 2,5 3,6 2,4 2))', trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]');
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01, Pose(Point(0 0), 2)@2001-01-02]' #= geometry 'Polygon((0 0,0 1,-1 0,0 0))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]' #= geometry 'Polygon((4 2,5 3,7 2,4 2))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]' #= geometry 'Point(4 2)';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(4 1), 0)@2001-01-02]' #= geometry 'Polygon M((4 2 0,5 3 0,6 2 0,4 2 0))';
SELECT trgeometry 'Interp=Step;Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, Pose(Point(3 1), 0)@2001-01-02, Pose(Point(4 1), 0)@2001-01-03]' #= geometry 'Polygon((4 2,5 3,6 2,4 2))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0)@2001-01-01, Pose(Point(3 1), 0)@2001-01-02}' #= geometry 'Polygon((4 2,5 3,6 2,4 2))';
SELECT trgeometry 'Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01 00:00, Pose(Point(2 0 0),1,0,0,0)@2001-01-01 01:00]' #= geometry 'Polygon Z((1 0 0,2 0 0,1 1 0,1 0 0))';

-------------------------------------------------------------------------------
-- Temporal not equal
-------------------------------------------------------------------------------

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #<> geometry 'Polygon((1 1,2 2,3 1,1 1))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #<> geometry 'Polygon((1 1,2 2,3 1,1 1))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #<> geometry 'Polygon((1 1,2 2,3 1,1 1))';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #<> geometry 'Polygon((1 1,2 2,3 1,1 1))';

SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT geometry 'Polygon((1 1,2 2,3 1,1 1))' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{Pose(Point(1 1), 0.3)@2001-01-01, Pose(Point(1 1), 0.5)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03}';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}' #<> trgeometry 'Polygon((1 1,2 2,3 1,1 1));{[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03], [Pose(Point(2 2), 0.6)@2001-01-04, Pose(Point(2 2), 0.6)@2001-01-05]}';

-- An empty geometry has no point, so it equals no value
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #= geometry 'Polygon empty';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' #<> geometry 'Polygon empty';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' ?= geometry 'Polygon empty';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0.2)@2001-01-01, Pose(Point(1 1), 0.4)@2001-01-02, Pose(Point(1 1), 0.5)@2001-01-03]' %<> geometry 'Polygon empty';

/* Errors */
SELECT trgeometry 'Polygon((0 0,0 0,0 0,0 0));Pose(Point(0 0), 0)@2001-01-01' #= trgeometry 'Polygon((0 0,0 0,0 0,0 0));Pose(Point(0 0), 0)@2001-01-01';
SELECT trgeometry 'Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01' #= trgeometry 'SRID=3812;Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.5)@2001-01-01';

-------------------------------------------------------------------------------/

-------------------------------------------------------------------------------

-- Ever and always overlaps: a value and a spatiotemporal box

SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(10 10), 0)@2001-01-01 10:00]' ?&& stbox 'STBOX XT(((8,0),(10,2)),[2001-01-01 00:00, 2001-01-01 10:00])';
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(10 10), 0)@2001-01-01 10:00]' && stbox 'STBOX XT(((8,0),(10,2)),[2001-01-01 00:00, 2001-01-01 10:00])';
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(10 10), 0)@2001-01-01 10:00]' ?&& stbox 'STBOX XT(((4,4),(6,6)),[2001-01-01 04:00, 2001-01-01 06:00])';
SELECT stbox 'STBOX XT(((4,4),(6,6)),[2001-01-01 08:00, 2001-01-01 10:00])' ?&& trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(10 10), 0)@2001-01-01 10:00]';
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(10 10), 0)@2001-01-01 10:00]' %&& stbox 'STBOX X((0,0),(11,11))';
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01 00:00, Pose(Point(10 10), 0)@2001-01-01 10:00]' %&& stbox 'STBOX X((0,0),(9,9))';
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01, Pose(Point(10 10), 0)@2001-01-02]' ?&& stbox 'STBOX T([2001-01-03, 2001-01-04])';
/* Errors */
SELECT trgeometry 'Polygon((0 0,1 0,0 1,0 0));Pose(Point(0 0), 0)@2001-01-01' ?&& stbox 'SRID=4326;STBOX X((0,0),(1,1))';
