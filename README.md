# Quirewise bzip2

A standalone **bzip2 decompressor** in ISO C11, with **zero dependencies** and
a small C ABI.

Fourth codec extracted from the [Quirewise](https://github.com/Quirewise)
workspace, after `quirewise-jbig2`, `quirewise-ccitt` and `quirewise-jpeg`.

## Why it exists

bzip2 shows up inside archive formats (MIFF payloads, `.tar.bz2`, document
containers) where pulling in libbz2 for one decompressor is often the only
reason a build needs an external dependency. This is a single C file that
decompresses complete streams, including multi-block ones.

## Scope

| Feature | Status |
|---|---|
| Complete bzip2 stream, levels 1-9 (`BZh1`..`BZh9`) | yes |
| Multi-block streams | yes |
| Output size | supplied by the caller (streams record no length) |
| Encoder | not provided |
| Partial / streaming decode | not provided |

Malformed or truncated input returns `0`; callers must not use the output
buffer after a failure.

## API

```c
#include "quirewise/bzip2/bzip2.h"

if (!qwbzip2_decompress(stream, stream_size, out, out_size)) {
    /* malformed, truncated, or out_size does not match the stream */
}
```

The output size must be the exact uncompressed length. This is the same
contract as `BZ2_bzBuffToBuffDecompress` with its `destLen` in/out parameter,
minus the in-place length update.

The ABI is versioned through `QUIREWISE_BZIP2_ABI_VERSION` /
`qwbzip2_abi_version()`.

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

No dependency needs to be fetched, installed or linked.

## Command line tool

```sh
bunzip2 archive.bz2 archive.tar --size 10240
bunzip2 --version
```

Exit codes: `0` ok, `2` usage, `4` format, `5` io, `6` resource.

## Tests

| Suite | What it proves |
|---|---|
| `quirewise_bzip2_test` | single-block and multi-block streams decompress to their reference payloads; truncated input is rejected |
| `quirewise_bzip2_fuzz_smoke` | every truncation point and random byte mutations never crash and never write outside the output buffer (canary check) |
| `quirewise_bzip2_tool` | the CLI round trips the reference stream, rejects a wrong output size and rejects garbage |

## Licence

Apache-2.0. See [LICENSE](LICENSE) and [SECURITY.md](SECURITY.md).

Part of the Quirewise codec family.
