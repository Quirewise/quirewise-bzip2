/*
 * Robustness smoke test: truncated and mutated bzip2 streams must never crash,
 * and the decompressor must never write past the caller's buffer.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quirewise/bzip2/bzip2.h"

static int failures = 0;

#define CHECK(cond, message)                                                 \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL: %s (%s:%d)\n", message, __FILE__,        \
                    __LINE__);                                               \
            failures++;                                                      \
        }                                                                    \
    } while (0)

#define CANARY 64u

static unsigned char *slurp(const char *path, size_t *out_size) {
    FILE *file = fopen(path, "rb");
    unsigned char *data;
    long length;
    if (file == NULL) {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    data = (unsigned char *)malloc((size_t)length);
    if (data != NULL && fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(file);
    if (data != NULL) {
        *out_size = (size_t)length;
    }
    return data;
}

static uint32_t rng_state = 0x27D4EB2Fu;

static uint32_t rng_next(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static void decode_guarded(const unsigned char *data, size_t size,
                           size_t expected) {
    unsigned char *buffer;
    size_t i;
    int canary_ok = 1;

    if (expected == 0u || expected > 4u * 1024u * 1024u) {
        return;
    }
    buffer = (unsigned char *)malloc(expected + 2u * CANARY);
    if (buffer == NULL) {
        return;
    }
    memset(buffer, 0xA5, CANARY);
    memset(buffer + CANARY, 0, expected);
    memset(buffer + CANARY + expected, 0x5A, CANARY);
    (void)qwbzip2_decompress(data, size, buffer + CANARY, expected);
    for (i = 0; i < CANARY; i++) {
        if (buffer[i] != 0xA5 || buffer[CANARY + expected + i] != 0x5A) {
            canary_ok = 0;
            break;
        }
    }
    CHECK(canary_ok, "decompress wrote outside the output buffer");
    free(buffer);
}

int main(int argc, char **argv) {
    const char *directory;
    char path[1024];
    size_t size = 0;
    unsigned char *data;
    size_t truncation;
    uint32_t round;
    uint32_t rounds = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 512u;
    size_t expected_sizes[] = {11u, 64u, 1024u};

    directory = getenv("QW_BZIP2_DATA_DIR");
    if (directory == NULL || directory[0] == '\0') {
        directory = "tests/data/bzip2";
    }
    CHECK(qwbzip2_abi_version() == QUIREWISE_BZIP2_ABI_VERSION, "abi version");
    snprintf(path, sizeof(path), "%s/sample.bz2", directory);
    data = slurp(path, &size);
    CHECK(data != NULL, "fixture readable");
    if (data == NULL) {
        fprintf(stderr, "bzip2 robustness: fixture missing\n");
        return 1;
    }
    for (truncation = 1; truncation < size; truncation++) {
        decode_guarded(data, truncation, expected_sizes[truncation % 3u]);
    }
    for (round = 0; round < rounds; round++) {
        size_t index = (size_t)(rng_next() % (uint32_t)size);
        unsigned char saved = data[index];
        data[index] = (unsigned char)(saved ^ (unsigned char)(rng_next() | 1u));
        decode_guarded(data, size, expected_sizes[round % 3u]);
        data[index] = saved;
    }
    free(data);
    if (failures != 0) {
        fprintf(stderr, "%d bzip2 robustness check(s) failed\n", failures);
        return 1;
    }
    printf("bzip2 robustness checks passed\n");
    return 0;
}
