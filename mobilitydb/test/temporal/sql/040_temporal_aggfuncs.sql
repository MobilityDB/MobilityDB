SELECT merge(seq) FROM (VALUES
(tint '{1@2001-01-01, 2@2001-01-02}'),(tint '{2@2001-01-02, 3@2001-01-03}')) t(seq);
SELECT merge(seq) FROM (VALUES
(tint '[1@2001-01-01, 2@2001-01-02]'),(tint '[2@2001-01-02, 3@2001-01-03]')) t(seq);
SELECT merge(seq) FROM (VALUES
(tbigint '{1@2001-01-01, 2@2001-01-02}'),(tbigint '{2@2001-01-02, 3@2001-01-03}')) t(seq);
SELECT merge(seq) FROM (VALUES
(tbigint '[1@2001-01-01, 2@2001-01-02]'),(tbigint '[2@2001-01-02, 3@2001-01-03]')) t(seq);
SELECT merge(inst) FROM (VALUES
(tfloat '1@2001-01-01'),(tfloat '2@2001-01-02')) t(inst);
SELECT merge(seq) FROM (VALUES
(tfloat '[1@2001-01-01]'),(tfloat '[2@2001-01-02]')) t(seq);

/* Errors */
SELECT merge(inst) FROM (VALUES
(tfloat '1@2001-01-01'),(tfloat '2@2001-01-01')) t(inst);
SELECT merge(seq) FROM (VALUES
(tfloat '[1@2001-01-01]'),(tfloat '[2@2001-01-01]')) t(seq);

-------------------------------------------------------------------------------

SELECT tand(temp) FROM (VALUES
(NULL::tbool),(NULL::tbool)) t(temp);
SELECT tand(temp) FROM (VALUES
(NULL::tbool),('true@2001-01-01'::tbool)) t(temp);

SELECT tor(temp) FROM (VALUES
(NULL::tbool),(NULL::tbool)) t(temp);
SELECT tor(temp) FROM (VALUES
(NULL::tbool),('true@2001-01-01'::tbool)) t(temp);

SELECT tcount(temp) FROM (VALUES
(NULL::tbool),(NULL::tbool)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::tbool),('true@2001-01-01'::tbool)) t(temp);

-------------------------------------------------------------------------------

SELECT tmin(temp) FROM (VALUES
(NULL::tint),(NULL::tint)) t(temp);
SELECT tmin(temp) FROM (VALUES
(NULL::tint),('1@2001-01-01'::tint)) t(temp);

SELECT tmax(temp) FROM (VALUES
(NULL::tint),(NULL::tint)) t(temp);
SELECT tmax(temp) FROM (VALUES
(NULL::tint),('1@2001-01-01'::tint)) t(temp);

SELECT tcount(temp) FROM (VALUES
(NULL::tint),(NULL::tint)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::tint),('1@2001-01-01'::tint)) t(temp);

SELECT tsum(temp) FROM (VALUES
(NULL::tint),(NULL::tint)) t(temp);
SELECT tsum(temp) FROM (VALUES
(NULL::tint),('1@2001-01-01'::tint)) t(temp);

SELECT tavg(temp) FROM (VALUES
(NULL::tint),(NULL::tint)) t(temp);
SELECT tavg(temp) FROM (VALUES
(NULL::tint),('1@2001-01-01'::tint)) t(temp);

-------------------------------------------------------------------------------

SELECT tmin(temp) FROM (VALUES
(NULL::tbigint),(NULL::tbigint)) t(temp);
SELECT tmin(temp) FROM (VALUES
(NULL::tbigint),('1@2001-01-01'::tbigint)) t(temp);

SELECT tmax(temp) FROM (VALUES
(NULL::tbigint),(NULL::tbigint)) t(temp);
SELECT tmax(temp) FROM (VALUES
(NULL::tbigint),('1@2001-01-01'::tbigint)) t(temp);

SELECT tcount(temp) FROM (VALUES
(NULL::tbigint),(NULL::tbigint)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::tbigint),('1@2001-01-01'::tbigint)) t(temp);

SELECT tsum(temp) FROM (VALUES
(NULL::tbigint),(NULL::tbigint)) t(temp);
SELECT tsum(temp) FROM (VALUES
(NULL::tbigint),('1@2001-01-01'::tbigint)) t(temp);

SELECT tavg(temp) FROM (VALUES
(NULL::tbigint),(NULL::tbigint)) t(temp);
SELECT tavg(temp) FROM (VALUES
(NULL::tbigint),('1@2001-01-01'::tbigint)) t(temp);

-------------------------------------------------------------------------------

SELECT tmin(temp) FROM (VALUES
(NULL::tfloat),(NULL::tfloat)) t(temp);
SELECT tmin(temp) FROM (VALUES
(NULL::tfloat),('1@2001-01-01'::tfloat)) t(temp);

SELECT tmax(temp) FROM (VALUES
(NULL::tfloat),(NULL::tfloat)) t(temp);
SELECT tmax(temp) FROM (VALUES
(NULL::tfloat),('1@2001-01-01'::tfloat)) t(temp);

SELECT tcount(temp) FROM (VALUES
(NULL::tfloat),(NULL::tfloat)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::tfloat),('1@2001-01-01'::tfloat)) t(temp);

SELECT tsum(temp) FROM (VALUES
(NULL::tfloat),(NULL::tfloat)) t(temp);
SELECT tsum(temp) FROM (VALUES
(NULL::tfloat),('1@2001-01-01'::tfloat)) t(temp);

SELECT tavg(temp) FROM (VALUES
(NULL::tfloat),(NULL::tfloat)) t(temp);
SELECT tavg(temp) FROM (VALUES
(NULL::tfloat),('1@2001-01-01'::tfloat)) t(temp);
SELECT tavg(temp) FROM (VALUES
('1e308@2001-01-01'::tfloat),('1e308@2001-01-01'::tfloat)) t(temp);
SELECT tavg(temp) FROM (VALUES
('[1e308@2001-01-01, 1e308@2001-01-03]'::tfloat),('[1e308@2001-01-02, -1e308@2001-01-04]'::tfloat)) t(temp);

-- A sum at the bound of the integers answers, one beyond raises an error
SELECT tsum(temp) FROM (VALUES
('1000000000@2001-01-01'::tint),('1147483646@2001-01-01'::tint)) t(temp);
SELECT tsum(temp) FROM (VALUES
('2000000000@2001-01-01'::tint),('2000000000@2001-01-01'::tint)) t(temp);
SELECT tsum(temp) FROM (VALUES
('[-2000000000@2001-01-01, -2000000000@2001-01-03]'::tint),('[-2000000000@2001-01-02, -2000000000@2001-01-04]'::tint)) t(temp);
SELECT tsum(temp) FROM (VALUES
('5000000000000000000@2001-01-01'::tbigint),('4223372036854775806@2001-01-01'::tbigint)) t(temp);
SELECT tsum(temp) FROM (VALUES
('5000000000000000000@2001-01-01'::tbigint),('5000000000000000000@2001-01-01'::tbigint)) t(temp);
SELECT tsum(temp) FROM (VALUES
('[-5000000000000000000@2001-01-01, -5000000000000000000@2001-01-03]'::tbigint),('[-5000000000000000000@2001-01-02, -5000000000000000000@2001-01-04]'::tbigint)) t(temp);

-------------------------------------------------------------------------------

SELECT tmin(temp) FROM (VALUES
(NULL::ttext),(NULL::ttext)) t(temp);
SELECT tmin(temp) FROM (VALUES
(NULL::ttext),('AAAA@2001-01-01'::ttext)) t(temp);

SELECT tmax(temp) FROM (VALUES
(NULL::ttext),(NULL::ttext)) t(temp);
SELECT tmax(temp) FROM (VALUES
(NULL::ttext),('AAAA@2001-01-01'::ttext)) t(temp);

SELECT tcount(temp) FROM (VALUES
(NULL::ttext),(NULL::ttext)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::ttext),('AAAA@2001-01-01'::ttext)) t(temp);

-------------------------------------------------------------------------------

SELECT extent(temp) FROM (VALUES
('[true@2001-01-01, false@2001-01-03, true@2001-01-05, false@2001-01-07]'::tbool),
('[true@2001-01-02, false@2001-01-06]'::tbool)) t(temp);

SELECT tcount(temp) FROM (VALUES
('[true@2001-01-01, false@2001-01-03, true@2001-01-05, false@2001-01-07]'::tbool),
('[true@2001-01-02, false@2001-01-06]'::tbool)) t(temp);

SELECT tand(temp) FROM (VALUES
('[true@2001-01-01, false@2001-01-03, true@2001-01-05, false@2001-01-07]'::tbool),
('[true@2001-01-02, false@2001-01-06]'::tbool)) t(temp);

SELECT tor(temp) FROM (VALUES
('[true@2001-01-01, false@2001-01-03, true@2001-01-05, false@2001-01-07]'::tbool),
('[true@2001-01-02, false@2001-01-06]'::tbool)) t(temp);

-------------------------------------------------------------------------------

SELECT extent(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tint),
('[3@2001-01-02, 4@2001-01-06]'::tint)) t(temp);

SELECT tcount(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tint),
('[3@2001-01-02, 4@2001-01-06]'::tint)) t(temp);

SELECT tmin(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tint),
('[3@2001-01-02, 4@2001-01-06]'::tint)) t(temp);

SELECT tmax(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tint),
('[3@2001-01-02, 4@2001-01-06]'::tint)) t(temp);

SELECT tsum(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tint),
('[3@2001-01-02, 4@2001-01-06]'::tint)) t(temp);

SELECT tavg(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tint),
('[3@2001-01-02, 4@2001-01-06]'::tint)) t(temp);

-------------------------------------------------------------------------------

SELECT extent(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tbigint),
('[3@2001-01-02, 4@2001-01-06]'::tbigint)) t(temp);

SELECT tcount(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tbigint),
('[3@2001-01-02, 4@2001-01-06]'::tbigint)) t(temp);

SELECT tmin(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tbigint),
('[3@2001-01-02, 4@2001-01-06]'::tbigint)) t(temp);

SELECT tmax(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tbigint),
('[3@2001-01-02, 4@2001-01-06]'::tbigint)) t(temp);

SELECT tsum(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tbigint),
('[3@2001-01-02, 4@2001-01-06]'::tbigint)) t(temp);

SELECT tavg(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tbigint),
('[3@2001-01-02, 4@2001-01-06]'::tbigint)) t(temp);

-------------------------------------------------------------------------------

SELECT extent(temp) FROM (VALUES
('Interp=Step;[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('Interp=Step;[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT tcount(temp) FROM (VALUES
('Interp=Step;[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('Interp=Step;[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT tmin(temp) FROM (VALUES
('Interp=Step;[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('Interp=Step;[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT tmax(temp) FROM (VALUES
('Interp=Step;[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('Interp=Step;[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT tsum(temp) FROM (VALUES
('Interp=Step;[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('Interp=Step;[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT tavg(temp) FROM (VALUES
('Interp=Step;[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('Interp=Step;[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

-------------------------------------------------------------------------------

SELECT extent(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT tcount(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT round(tmin(temp), 6) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT round(tmax(temp), 6) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT tsum(temp) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

SELECT round(tavg(temp), 6) FROM (VALUES
('[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);

-------------------------------------------------------------------------------

/* Errors */
SELECT tsum(temp) FROM ( VALUES
(tfloat '[1@2001-01-01, 2@2001-01-02]'),
(tfloat '{3@2001-01-03, 4@2001-01-04}')) t(temp);
SELECT tsum(temp) FROM ( VALUES
(tfloat '{3@2001-01-03, 4@2001-01-04}'),
(tfloat '[1@2001-01-01, 2@2001-01-02]')) t(temp);
SELECT tsum(temp) FROM ( VALUES
(tfloat '{1@2001-01-01, 2@2001-01-02}'),
(tfloat '[3@2001-01-03, 4@2001-01-04]')) t(temp);
SELECT tsum(temp) FROM (VALUES
('Interp=Step;[1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07]'::tfloat),
('[3@2001-01-02, 4@2001-01-06]'::tfloat)) t(temp);
SELECT tsum(temp) FROM (VALUES
('{1@2001-01-01, 2@2001-01-03, 1@2001-01-05, 2@2001-01-07}'::tfloat),
('{[3@2001-01-02, 4@2001-01-06]}'::tfloat)) t(temp);
SELECT tsum(temp) FROM (VALUES
('Interp=Step;{[1@2001-01-01, 2@2001-01-03], [1@2001-01-05, 2@2001-01-07]}'::tfloat),
('{[3@2001-01-02, 4@2001-01-06]}'::tfloat)) t(temp);

-------------------------------------------------------------------------------

WITH temp(inst) AS (
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '3@2001-01-03' UNION
  SELECT tint '4@2001-01-04' UNION
  SELECT tint '5@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '3@2001-01-03' UNION
  SELECT tint '4@2001-01-04' UNION
  SELECT tint '5@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '3@2001-01-03' UNION
  SELECT tbigint '4@2001-01-04' UNION
  SELECT tbigint '5@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '3@2001-01-03' UNION
  SELECT tbigint '4@2001-01-04' UNION
  SELECT tbigint '5@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT NULL UNION
  SELECT tfloat '1@2001-01-01' UNION
  SELECT tfloat '2@2001-01-02' UNION
  SELECT tfloat '3@2001-01-03' UNION
  SELECT tfloat '4@2001-01-04' UNION
  SELECT tfloat '5@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT ttext 'AA@2001-01-01' UNION
  SELECT ttext 'BB@2001-01-02' UNION
  SELECT ttext 'CC@2001-01-03' UNION
  SELECT ttext 'DD@2001-01-04' UNION
  SELECT ttext 'EE@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

-- Over a single row every form answers a sequence of one instant, a type
-- with a distance and a type without alike
SELECT appendInstant(inst), appendInstant(inst, 'step'),
  appendInstant(inst, 'step', NULL, interval '1 day')
FROM (VALUES (tint '1@2001-01-01')) t(inst);
SELECT appendInstant(inst), appendInstant(inst, 'step'),
  appendInstant(inst, 'step', interval '1 day')
FROM (VALUES (ttext 'AA@2001-01-01')) t(inst);
-- A type without a distance takes no maximum distance
\set VERBOSITY terse
SELECT appendInstant(inst, 'step', 1.0, interval '1 day')
FROM (VALUES (ttext 'AA@2001-01-01')) t(inst);
\set VERBOSITY default

WITH temp(inst) AS (
  SELECT tint(extract(day from d)::int % 2, d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendInstant(inst ORDER BY inst)) FROM temp;

-- A gap starts a sequence, and the instants appended to it after the gap
-- count in the sequence set they build
WITH temp(inst) AS (
  SELECT tfloat '1@2001-01-01' UNION SELECT tfloat '2@2001-01-02' UNION
  SELECT tfloat '3@2001-01-05' UNION SELECT tfloat '5@2001-01-06' UNION
  SELECT tfloat '4@2001-01-07' ),
agg(seqset) AS (
  SELECT appendInstant(inst, 'linear', NULL, interval '1 day' ORDER BY inst) FROM temp )
SELECT numInstants(seqset), tfloatFromBinary(asBinary(seqset)) = seqset FROM agg;

WITH temp(inst) AS (
  SELECT tintSeq(tint(extract(day from d)::int % 2, d))
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendSequence(inst ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint(extract(day from d)::int % 2, d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendInstant(inst ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tbigintSeq(tbigint(extract(day from d)::int % 2, d))
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendSequence(inst ORDER BY inst)) FROM temp;

-- Coverage
WITH temp(inst) AS (
  SELECT tint(i, timestamptz '2001-01-01' + i * interval '1 day')
  FROM generate_series(1, 64) AS i )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

/* Errors */
WITH temp(inst) AS (
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '2@2001-01-01' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '3@2001-01-03' UNION
  SELECT tint '4@2001-01-04' UNION
  SELECT tint '5@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '2@2001-01-01' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '3@2001-01-03' UNION
  SELECT tbigint '4@2001-01-04' UNION
  SELECT tbigint '5@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

SELECT appendInstant(temp, 'linear', 0.0, NULL::interval)
FROM (VALUES (tfloat '[1@2001-01-01, 2@2001-01-02]')) t(temp);
SELECT appendInstant(temp, 'linear', 0.0, NULL::interval)
FROM (VALUES (tint '1@2001-01-01'), (tint '2@2001-01-02')) t(temp);

-------------------------------------------------------------------------------
-- Interpolation stated

WITH temp(inst) AS (
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '3@2001-01-03' UNION
  SELECT tint '4@2001-01-04' UNION
  SELECT tint '5@2001-01-05' )
SELECT appendInstant(inst, 'discrete' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '3@2001-01-03' UNION
  SELECT tint '4@2001-01-04' UNION
  SELECT tint '5@2001-01-05' )
SELECT appendInstant(inst, 'discrete' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '3@2001-01-03' UNION
  SELECT tbigint '4@2001-01-04' UNION
  SELECT tbigint '5@2001-01-05' )
SELECT appendInstant(inst, 'discrete' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '3@2001-01-03' UNION
  SELECT tbigint '4@2001-01-04' UNION
  SELECT tbigint '5@2001-01-05' )
SELECT appendInstant(inst, 'discrete' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT NULL UNION
  SELECT tfloat '1@2001-01-01' UNION
  SELECT tfloat '2@2001-01-02' UNION
  SELECT tfloat '3@2001-01-03' UNION
  SELECT tfloat '4@2001-01-04' UNION
  SELECT tfloat '5@2001-01-05' )
SELECT appendInstant(inst, 'discrete' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT ttext 'AA@2001-01-01' UNION
  SELECT ttext 'BB@2001-01-02' UNION
  SELECT ttext 'CC@2001-01-03' UNION
  SELECT ttext 'DD@2001-01-04' UNION
  SELECT ttext 'EE@2001-01-05' )
SELECT appendInstant(inst, 'discrete' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tint(extract(day from d)::int % 2, d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendInstant(inst, 'discrete' ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tintSeq(tint(extract(day from d)::int % 2, d))
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendSequence(inst ORDER BY inst, 'discrete')) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint(extract(day from d)::int % 2, d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendInstant(inst, 'discrete' ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tbigintSeq(tbigint(extract(day from d)::int % 2, d))
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendSequence(inst ORDER BY inst, 'discrete')) FROM temp;

-------------------------------------------------------------------------------

-- A discrete sequence has no gap to introduce between its instants
SELECT appendInstant(inst, 'discrete', 1, NULL ORDER BY inst),
  appendInstant(inst, 'discrete', NULL, interval '1 day' ORDER BY inst)
FROM (VALUES (tfloat '1@2001-01-01'), ('2@2001-01-02'), ('9@2001-01-09')) t(inst);
SELECT appendInstant(inst, 'discrete', interval '1 day' ORDER BY inst)
FROM (VALUES (ttext 'AA@2001-01-01'), ('BB@2001-01-02'), ('CC@2001-01-09')) t(inst);

WITH temp(inst) AS (
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '4@2001-01-04' UNION
  SELECT tint '5@2001-01-05' UNION
  SELECT tint '7@2001-01-07' )
SELECT appendInstant(inst, NULL, 1, NULL ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tint '1@2001-01-01' UNION
  SELECT tint '2@2001-01-02' UNION
  SELECT tint '4@2001-01-04' UNION
  SELECT tint '5@2001-01-05' UNION
  SELECT tint '7@2001-01-07' )
SELECT appendInstant(inst, NULL, NULL, interval '1 day' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '4@2001-01-04' UNION
  SELECT tbigint '5@2001-01-05' UNION
  SELECT tbigint '7@2001-01-07' )
SELECT appendInstant(inst, NULL, 1, NULL ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tbigint '1@2001-01-01' UNION
  SELECT tbigint '2@2001-01-02' UNION
  SELECT tbigint '4@2001-01-04' UNION
  SELECT tbigint '5@2001-01-05' UNION
  SELECT tbigint '7@2001-01-07' )
SELECT appendInstant(inst, NULL, NULL, interval '1 day' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tfloat '1@2001-01-01' UNION
  SELECT tfloat '2@2001-01-02' UNION
  SELECT tfloat '4@2001-01-04' UNION
  SELECT tfloat '5@2001-01-05' UNION
  SELECT tfloat '7@2001-01-07' )
SELECT appendInstant(inst, NULL, 1, NULL ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tfloat '1@2001-01-01' UNION
  SELECT tfloat '2@2001-01-02' UNION
  SELECT tfloat '4@2001-01-04' UNION
  SELECT tfloat '5@2001-01-05' UNION
  SELECT tfloat '7@2001-01-07' )
SELECT appendInstant(inst, NULL, NULL, interval '1 day' ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT ttext 'AA@2001-01-01' UNION
  SELECT ttext 'BB@2001-01-02' UNION
  SELECT ttext 'CC@2001-01-04' UNION
  SELECT ttext 'DD@2001-01-05' UNION
  SELECT ttext 'EE@2001-01-07' )
SELECT appendInstant(inst, NULL, interval '1 day' ORDER BY inst) FROM temp;

-------------------------------------------------------------------------------

WITH temp(k, seq) AS (
  SELECT 1, tint '[1@2001-01-01, 2@2001-01-02]' UNION
  SELECT 2, tint '[2@2001-01-02, 3@2001-01-03]' UNION
  SELECT 3, tint '[3@2001-01-03, 4@2001-01-04]' UNION
  SELECT 4, tint '[4@2001-01-04, 5@2001-01-05]' UNION
  SELECT 5, tint '[5@2001-01-05, 6@2001-01-06]' )
SELECT appendSequence(seq ORDER BY k) FROM temp;

WITH temp(k, seq) AS (
  SELECT 1, tint '[1@2001-01-01, 2@2001-01-02]' UNION
  SELECT 2, tint '[3@2001-01-03, 4@2001-01-04]' UNION
  SELECT 3, tint '[5@2001-01-05, 6@2001-01-06]' )
SELECT appendSequence(seq ORDER BY k) FROM temp;

WITH temp1(k, inst) AS (
  SELECT 1, tint '1@2001-01-01' UNION
  SELECT 2, tint '2@2001-01-02' UNION
  SELECT 3, tint '3@2001-01-03' UNION
  SELECT 4, tint '4@2001-01-04' UNION
  SELECT 5, tint '5@2001-01-05' UNION
  SELECT 6, tint '5@2001-01-06' UNION
  SELECT 7, tint '5@2001-01-07' UNION
  SELECT 8, tint '5@2001-01-08' ),
temp2(k, seq) AS (
  SELECT k / 3, appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT appendSequence(seq ORDER BY seq) FROM temp2;

WITH temp(k, seq) AS (
  SELECT 1, tbigint '[1@2001-01-01, 2@2001-01-02]' UNION
  SELECT 2, tbigint '[2@2001-01-02, 3@2001-01-03]' UNION
  SELECT 3, tbigint '[3@2001-01-03, 4@2001-01-04]' UNION
  SELECT 4, tbigint '[4@2001-01-04, 5@2001-01-05]' UNION
  SELECT 5, tbigint '[5@2001-01-05, 6@2001-01-06]' )
SELECT appendSequence(seq ORDER BY k) FROM temp;

WITH temp(k, seq) AS (
  SELECT 1, tbigint '[1@2001-01-01, 2@2001-01-02]' UNION
  SELECT 2, tbigint '[3@2001-01-03, 4@2001-01-04]' UNION
  SELECT 3, tbigint '[5@2001-01-05, 6@2001-01-06]' )
SELECT appendSequence(seq ORDER BY k) FROM temp;

WITH temp1(k, inst) AS (
  SELECT 1, tbigint '1@2001-01-01' UNION
  SELECT 2, tbigint '2@2001-01-02' UNION
  SELECT 3, tbigint '3@2001-01-03' UNION
  SELECT 4, tbigint '4@2001-01-04' UNION
  SELECT 5, tbigint '5@2001-01-05' UNION
  SELECT 6, tbigint '5@2001-01-06' UNION
  SELECT 7, tbigint '5@2001-01-07' UNION
  SELECT 8, tbigint '5@2001-01-08' ),
temp2(k, seq) AS (
  SELECT k / 3, appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT appendSequence(seq ORDER BY seq) FROM temp2;

WITH temp1(k, inst) AS (
  SELECT 1, tfloat '1@2001-01-01' UNION
  SELECT 2, tfloat '2@2001-01-02' UNION
  SELECT 3, tfloat '3@2001-01-03' UNION
  SELECT 4, tfloat '4@2001-01-04' UNION
  SELECT 5, tfloat '5@2001-01-05' UNION
  SELECT 6, tfloat '5@2001-01-06' UNION
  SELECT 7, tfloat '5@2001-01-07' UNION
  SELECT 8, tfloat '5@2001-01-08' ),
temp2(seq) AS (
  SELECT appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT appendSequence(seq ORDER BY seq) FROM temp2;

WITH temp(k, seq) AS (
  SELECT 1, ttext '[AA@2001-01-01, BB@2001-01-02]' UNION
  SELECT 2, ttext '[BB@2001-01-02, CC@2001-01-03]' UNION
  SELECT 3, ttext '[CC@2001-01-03, DD@2001-01-04]' UNION
  SELECT 4, ttext '[DD@2001-01-04, EE@2001-01-05]' UNION
  SELECT 5, ttext '[EE@2001-01-05, FF@2001-01-06]' )
SELECT appendSequence(seq ORDER BY k) FROM temp;

WITH temp(seq) AS (
  SELECT NULL UNION
  SELECT tfloat '[1@2001-01-01, 2@2001-01-02]' UNION
  SELECT tfloat '[3@2001-01-03, 4@2001-01-04]' )
SELECT appendSequence(seq ORDER BY seq) FROM temp;

WITH temp1(k, inst) AS (
  SELECT extract(day from d)::int % 2, tint(extract(day from d)::int % 2, d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d ),
temp2(seq) AS (
  SELECT appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT numInstants(appendSequence(seq ORDER BY seq)) FROM temp2;

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The combine function answers what the aggregate answers
--
-- A COMBINEFUNC is reached only by a parallel plan, and which rows a worker
-- receives is not controllable, so a parallel query cannot state a
-- deterministic expected output. The function is therefore called directly,
-- which is what makes these the first cases to reach it at all.
-------------------------------------------------------------------------------

SELECT extentCombine(tstzspan '[2001-01-01,2001-01-03)',
  tstzspan '[2001-01-05,2001-01-07)');
SELECT extentCombine(NULL::tstzspan, tstzspan '[2001-01-05,2001-01-07)');
SELECT extentCombine(tstzspan '[2001-01-01,2001-01-03)', NULL::tstzspan);
SELECT extentCombine(NULL::tstzspan, NULL::tstzspan);

-- The temporal number extent measures a box, whose span type states what the
-- value dimension holds, so two different ones are a refusal
SELECT extentCombine(tbox 'TBOXINT XT([1,2],[2001-01-01,2001-01-02])',
  tbox 'TBOXINT XT([3,4],[2001-01-03,2001-01-04])');
SELECT extentCombine(tbox 'TBOXINT X([1,2])', tbox 'TBOXFLOAT X([3,4])');
SELECT extentCombine(NULL::tbox, tbox 'TBOXINT X([3,4])');
SELECT extentCombine(tbox 'TBOXINT X([1,2])', NULL::tbox);
SELECT extentCombine(NULL::tbox, NULL::tbox);

-------------------------------------------------------------------------------

-- A skiplist holding more elements than its initial capacity grows its element
-- array, and an element placed in the grown space holds no key, so the
-- aggregate answers the same on memory an earlier aggregate released
SELECT numInstants(tcount(tint(1, t))) FROM generate_series(
  timestamptz '2001-01-01', timestamptz '2001-01-01' + interval '2999 minutes',
  interval '1 minute') t;
SELECT numInstants(tcount(tint(1, t))) FROM generate_series(
  timestamptz '2001-01-01', timestamptz '2001-01-01' + interval '2999 minutes',
  interval '1 minute') t;

-------------------------------------------------------------------------------
-- A direct call expands a copy of the box it is given
DROP TABLE IF EXISTS tbl_extent_state;
CREATE TEMP TABLE tbl_extent_state(s tstzspan, s0 tstzspan, b tbox, b0 tbox);
INSERT INTO tbl_extent_state VALUES (tstzspan '[2001-01-01, 2001-01-02]',
  tstzspan '[2001-01-01, 2001-01-02]',
  tbox 'TBOXFLOAT XT([1, 2],[2001-01-01, 2001-01-02])',
  tbox 'TBOXFLOAT XT([1, 2],[2001-01-01, 2001-01-02])');
SELECT extentTransition(s, tbool 't@2001-02-01'),
  extentCombine(s, tstzspan '[2001-03-01, 2001-03-02]'),
  extentTransition(b, tfloat '100@2001-02-01'),
  extentTransition(b, tbox 'TBOXFLOAT XT([200, 201],[2001-03-01, 2001-03-02])'),
  extentCombine(b, tbox 'TBOXFLOAT XT([300, 301],[2001-04-01, 2001-04-02])')
FROM tbl_extent_state;
SELECT s = s0, b = b0 FROM tbl_extent_state;
DROP TABLE tbl_extent_state;

-------------------------------------------------------------------------------
-- A hashed aggregate on the inner side of a nested loop is rescanned with
-- unchanged parameters: it keeps its hash table and finalizes the same states
-- again, so the final function must leave its state intact. The filter on
-- tbl_rescan_outer is estimated at one row, which puts the aggregate inside
DROP TABLE IF EXISTS tbl_rescan_inner, tbl_rescan_outer;
CREATE TEMP TABLE tbl_rescan_inner AS
SELECT g % 50 AS k,
  tfloat(g::float, timestamptz '2020-01-01' + (g % 300) * interval '1 hour') AS tf,
  tfloat((g % 300)::float, timestamptz '2020-01-01' + (g % 300) * interval '1 hour') AS tm
FROM generate_series(1, 3000) g;
CREATE TEMP TABLE tbl_rescan_outer AS SELECT g AS k FROM generate_series(1, 20) g;
ANALYZE tbl_rescan_inner;
ANALYZE tbl_rescan_outer;
SET enable_hashjoin = off;
SET enable_mergejoin = off;
EXPLAIN (COSTS OFF) SELECT count(*) FROM tbl_rescan_outer o
JOIN (SELECT k, tCount(tf) AS tc FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(numInstants(a.tc)) FROM tbl_rescan_outer o
JOIN (SELECT k, tCount(tf) AS tc FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(numInstants(a.ta)) FROM tbl_rescan_outer o
JOIN (SELECT k, tAvg(tf) AS ta FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(numInstants(a.tm)) FROM tbl_rescan_outer o
JOIN (SELECT k, merge(tm) AS tm FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
RESET enable_hashjoin;
RESET enable_mergejoin;
DROP TABLE tbl_rescan_inner, tbl_rescan_outer;

-- A hashed aggregate calls the final function for a group after it has computed
-- the output of the previous group, here with another function of MobilityDB
EXPLAIN (COSTS OFF) SELECT k, tAvg(temp), tfloatSeqSetGaps(ARRAY[
  tfloat(k, timestamptz '2001-01-01'), tfloat(k, timestamptz '2001-01-03')], '1 day')
FROM (SELECT k, tfloat(k, timestamptz '2001-01-01') AS temp FROM generate_series(1, 3) k) t
GROUP BY k;
SELECT count(a), count(s) FROM (SELECT k, tAvg(temp) AS a, tfloatSeqSetGaps(ARRAY[
  tfloat(k, timestamptz '2001-01-01'), tfloat(k, timestamptz '2001-01-03')], '1 day') AS s
FROM (SELECT k, tfloat(k, timestamptz '2001-01-01') AS temp FROM generate_series(1, 3) k) t
GROUP BY k) t;

-------------------------------------------------------------------------------
