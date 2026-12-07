# Using quirewise-bzip2

## Add it to a CMake project

```cmake
find_package(QuirewiseBzip2 0.9 CONFIG REQUIRED)
target_link_libraries(my_tool PRIVATE Quirewise::Bzip2)
```

Or as a subdirectory:

```cmake
add_subdirectory(third_party/quirewise-bzip2)
target_link_libraries(my_tool PRIVATE Quirewise::Bzip2)
```

## Decompress a stream

```c
#include "quirewise/bzip2/bzip2.h"

int unpack(const unsigned char *stream, size_t stream_size,
           unsigned char *out, size_t out_size)
{
    /* out_size must be the exact uncompressed length */
    return qwbzip2_decompress(stream, stream_size, out, out_size);
}
```

The decoder never allocates; the caller owns both buffers. That makes it usable
inside a container parser that already knows the expected length from its own
metadata (a MIFF header, a tar entry size, a manifest).

## Errors

The function returns `1` on success and `0` on failure, with no error object and
no global state, so independent buffers can be decoded concurrently. On failure
the output buffer may contain partial data and must not be used.

## When the size is unknown

bzip2 streams carry no uncompressed length. Options, in order of preference:

1. take the length from the container (most formats record it);
2. decompress into a growing buffer through a wrapper that retries;
3. fall back to the reference `bzip2` tool for exploratory work.

This package intentionally does not guess a size, because a wrong guess would
silently truncate.
