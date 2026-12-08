/*
 * bunzip2: decompress a bzip2 stream.
 *
 *   bunzip2 <in.bz2> <out> --size BYTES
 *   bunzip2 --version
 *
 * bzip2 streams do not record their uncompressed length, so the size is
 * explicit (the same way a container passes it out of band).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quirewise/bzip2/bzip2.h"

enum {
    BZIP2_EXIT_OK = 0,
    BZIP2_EXIT_USAGE = 2,
    BZIP2_EXIT_FORMAT = 4,
    BZIP2_EXIT_IO = 5,
    BZIP2_EXIT_RESOURCE = 6
};

static unsigned char *read_all(const char *path, size_t *out_size) {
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

int main(int argc, char **argv) {
    const char *input;
    const char *output;
    size_t size = 0;
    unsigned char *data;
    unsigned char *decoded;
    size_t output_size = 0;
    size_t index;
    int have_size = 0;
    FILE *out;

    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("bunzip2 0.9.0 (abi %u)\n", (unsigned)qwbzip2_abi_version());
        return BZIP2_EXIT_OK;
    }
    if (argc < 4) {
        fprintf(stderr,
                "usage: bunzip2 <in.bz2> <out> --size BYTES\n"
                "       bunzip2 --version\n");
        return BZIP2_EXIT_USAGE;
    }
    input = argv[1];
    output = argv[2];
    for (index = 3; index < (size_t)argc; index++) {
        if (strcmp(argv[index], "--size") == 0 && index + 1 < (size_t)argc) {
            char *end = NULL;
            unsigned long long value;
            value = strtoull(argv[++index], &end, 10);
            if (end == NULL || *end != '\0' || value == 0u) {
                fprintf(stderr, "bunzip2: --size expects a positive number\n");
                return BZIP2_EXIT_USAGE;
            }
            output_size = (size_t)value;
            have_size = 1;
        } else {
            fprintf(stderr, "bunzip2: unknown option %s\n", argv[index]);
            return BZIP2_EXIT_USAGE;
        }
    }
    if (!have_size) {
        fprintf(stderr, "bunzip2: --size BYTES is required\n");
        return BZIP2_EXIT_USAGE;
    }
    data = read_all(input, &size);
    if (data == NULL) {
        fprintf(stderr, "bunzip2: cannot read %s\n", input);
        return BZIP2_EXIT_IO;
    }
    decoded = (unsigned char *)malloc(output_size);
    if (decoded == NULL) {
        free(data);
        return BZIP2_EXIT_RESOURCE;
    }
    if (qwbzip2_decompress(data, size, decoded, output_size) != QW_STATUS_OK) {
        fprintf(stderr, "bunzip2: cannot decompress %s\n", input);
        free(decoded);
        free(data);
        return BZIP2_EXIT_FORMAT;
    }
    free(data);
    out = fopen(output, "wb");
    if (out == NULL) {
        fprintf(stderr, "bunzip2: cannot write %s\n", output);
        free(decoded);
        return BZIP2_EXIT_IO;
    }
    if (fwrite(decoded, 1, output_size, out) != output_size ||
        fclose(out) != 0) {
        fprintf(stderr, "bunzip2: write failed\n");
        free(decoded);
        return BZIP2_EXIT_IO;
    }
    free(decoded);
    return BZIP2_EXIT_OK;
}
