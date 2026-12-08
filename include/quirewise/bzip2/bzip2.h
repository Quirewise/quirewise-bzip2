#ifndef QUIREWISE_BZIP2_H
#define QUIREWISE_BZIP2_H

/*
 * bzip2 decompressor, first-party implementation.
 *
 * Zero dependencies: the translation unit under src/ uses only the C standard
 * library. No libbz2, no bzip2 source, nothing to audit beyond this file.
 *
 * Scope: complete bzip2 stream decoding (BZh level 1-9), including
 * multi-block streams; the caller supplies the exact output size, because a
 * bzip2 stream does not record its uncompressed length. Malformed or
 * truncated input returns 0 instead of producing partial output.
 *
 * This is a decoder only: there is no bzip2 encoder in this package.
 */

#include "quirewise/types/status.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Bumped only for ABI-incompatible changes to the declarations below. */
#define QUIREWISE_BZIP2_ABI_VERSION 1u

/* ABI version of the linked library. */
uint32_t qwbzip2_abi_version(void);

/*
 * Decompresses one complete bzip2 stream into exactly `output_size` bytes.
 * `output_size` must be the exact uncompressed length; the stream carries no
 * length of its own.
 *
 * Returns 1 on success and 0 on malformed, truncated or unsupported input. On
 * failure `output` may contain partial data; callers must not use it.
 */
QwStatus qwbzip2_decompress(const uint8_t *input, size_t input_size,
                       uint8_t *output, size_t output_size);

#ifdef __cplusplus
}
#endif

#endif /* QUIREWISE_BZIP2_H */
