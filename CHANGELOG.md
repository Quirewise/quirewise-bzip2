# Changelog

All notable changes to this project are documented here. The format follows
Keep a Changelog and the project adheres to Semantic Versioning.

## [Unreleased]

## [0.9.0] - 2026-12-07

First release as a standalone repository; extracted from `quirewise-base`.

### Added

- Public C API in the `qwbzip2_` namespace: `qwbzip2_abi_version`,
  `qwbzip2_decompress`.
- `bunzip2` command line tool with an explicit `--size BYTES`.
- CMake package config (`find_package(QuirewiseBzip2)`) and install rules.
- Robustness suite that truncates the fixture at every byte offset and mutates
  it randomly, with output canaries.
- Command line end-to-end test, including wrong-size and garbage rejection.
- Fixture provenance notes.

### Changed

- The public header now documents the decoder contract (exact output size,
  complete stream, no encoder) instead of being an undocumented helper for the
  MIFF reader.
- The code compiles warning-free under `-Wall -Wextra -Wpedantic -Wshadow
  -Wstrict-prototypes -Wmissing-prototypes`.
