-- The extension reports the messages of its copy of libpc at the levels
-- pgPointCloud reports those of its own. This file loads the extension BEFORE
-- pgPointCloud: its first statement calls the extension alone, and the value
-- it builds is never output, which pgPointCloud's output function would do.
-- The library of pgPointCloud then calls the extension's copy of libpc,
-- starting with the handlers it installs as it loads, so a message of libpc
-- reads the same before and after it loads only while both report at the same
-- levels. No statement calling pgPointCloud may precede the first one.
--
-- pcid 1 of the fixture stores X as an int32_t of scale 0.01, so an X of 1e8
-- is truncated to the largest int32_t, which libpc reports as a warning.
SELECT pcpoint(1, 1e8, 0, 0) IS NOT NULL;

SELECT PC_AsText(PC_MakePoint(1, ARRAY[1, 2, 3]::float8[]));

SELECT pcpoint(1, 1e8, 0, 0) IS NOT NULL;
