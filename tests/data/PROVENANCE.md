# Test data provenance

Fixtures for `quirewise_bzip2_test`, `quirewise_bzip2_fuzz_smoke` and
`quirewise_bzip2_tool`. Test inputs only; nothing here is installed, exported
or shipped in the release packages.

## `bzip2/sample.bz2`, `bzip2/sample.txt`

A single-block bzip2 stream of a synthetic text payload, and the expected
uncompressed bytes. Both are embedded verbatim in `tests/bzip2_test.c`
(`bz_stream[]` and `bz_payload[]`) and dumped here so the command line test has
files to read. The payload is generated text, not third-party content; only the
bzip2 encoder that produced the stream is third-party, and no encoder code is
vendored or linked.

## `bzip2/multi.bz2`

A multi-block bzip2 stream of a repeated synthetic line
(`"multi-block bzip2 stream payload line.\n"` repeated to 1,500,000 bytes),
also embedded in `tests/bzip2_test.c` (`bz_multi_stream[]`). The expected
output is generated in the test, so no large payload file is stored.
