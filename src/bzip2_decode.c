#include "quirewise/bzip2/bzip2.h"

#include <stdlib.h>
#include <string.h>

#define BZ_BLOCK_MAGIC UINT64_C(0x314159265359)
#define BZ_END_MAGIC UINT64_C(0x177245385090)
#define BZ_MAX_GROUPS 6
#define BZ_MAX_ALPHA 258
#define BZ_MAX_CODE_LEN 20
#define BZ_GROUP_SIZE 50
#define BZ_MAX_SELECTORS 18002

typedef struct BzBits {
    const uint8_t *data;
    size_t size;
    size_t position;
    uint64_t buffer;
    unsigned count;
} BzBits;

typedef struct BzTable {
    int min_len;
    int limit[BZ_MAX_CODE_LEN + 2];
    int base[BZ_MAX_CODE_LEN + 2];
    int perm[BZ_MAX_ALPHA];
} BzTable;

typedef struct BzBlockReader {
    BzBits *bits;
    const BzTable *tables;
    const uint8_t *selector;
    uint32_t selectors;
    uint32_t group_index;
    uint32_t group_left;
    const BzTable *table;
} BzBlockReader;

static int bz_bits(BzBits *bits, unsigned count, uint32_t *out)
{
    uint32_t value = 0;
    unsigned index;
    if (count == 0u) {
        *out = 0u;
        return 1;
    }
    if (count > 32u) {
        return 0;
    }
    for (index = 0u; index < count; ++index) {
        if (bits->count == 0u) {
            if (bits->position >= bits->size) {
                return 0;
            }
            bits->buffer = bits->data[bits->position++];
            bits->count = 8u;
        }
        bits->count--;
        value = (value << 1) | (uint32_t)((bits->buffer >> bits->count) & 1u);
    }
    *out = value;
    return 1;
}

static int bz_bits64(BzBits *bits, unsigned count, uint64_t *out)
{
    uint64_t value = 0;
    unsigned index;
    for (index = 0u; index < count; ++index) {
        uint32_t bit;
        if (!bz_bits(bits, 1u, &bit)) {
            return 0;
        }
        value = (value << 1) | bit;
    }
    *out = value;
    return 1;
}

static void bz_align(BzBits *bits)
{
    bits->count -= bits->count % 8u;
}

static int bz_table_build(BzTable *table, const uint8_t *lengths, int alpha)
{
    int count[BZ_MAX_CODE_LEN + 2];
    int code = 0;
    int index = 0;
    int max_len = 1;
    int min_len = BZ_MAX_CODE_LEN;
    int symbol;
    int length;
    int position = 0;
    memset(count, 0, sizeof(count));
    for (symbol = 0; symbol < alpha; ++symbol) {
        if (lengths[symbol] < 1u || lengths[symbol] > BZ_MAX_CODE_LEN) {
            return 0;
        }
        if (lengths[symbol] < min_len) min_len = lengths[symbol];
        if (lengths[symbol] > max_len) max_len = lengths[symbol];
    }
    table->min_len = min_len;
    for (symbol = 0; symbol < alpha; ++symbol) {
        count[lengths[symbol]]++;
    }
    for (length = min_len; length <= max_len; ++length) {
        table->base[length] = index - code;
        index += count[length];
        table->limit[length] = code + count[length] - 1;
        code = (code + count[length]) << 1;
    }
    for (length = max_len + 1; length < BZ_MAX_CODE_LEN + 2; ++length) {
        table->limit[length] = 0x7FFFFFFF;
    }
    for (length = min_len; length <= max_len; ++length) {
        for (symbol = 0; symbol < alpha; ++symbol) {
            if (lengths[symbol] == length) {
                if (position >= BZ_MAX_ALPHA) {
                    return 0;
                }
                table->perm[position++] = symbol;
            }
        }
    }
    return 1;
}

static int bz_table_decode(const BzTable *table, BzBits *bits, int *out_symbol)
{
    int length = table->min_len;
    uint32_t raw;
    int code;
    if (!bz_bits(bits, (unsigned)length, &raw)) {
        return 0;
    }
    code = (int)raw;
    for (;;) {
        if (length > BZ_MAX_CODE_LEN) {
            return 0;
        }
        if (code <= table->limit[length]) {
            int index = code + table->base[length];
            if (index < 0 || index >= BZ_MAX_ALPHA) {
                return 0;
            }
            *out_symbol = table->perm[index];
            return 1;
        }
        if (!bz_bits(bits, 1u, &raw)) {
            return 0;
        }
        code = (code << 1) | (int)raw;
        length++;
    }
}

/* Decodes the next Huffman symbol, switching to the next selector group
 * every 50 symbols. */
static int bz_next(BzBlockReader *reader, int *out_symbol)
{
    if (reader->group_left == 0u) {
        if (reader->group_index >= reader->selectors) {
            return 0;
        }
        reader->table = &reader->tables[reader->selector[reader->group_index]];
        reader->group_index++;
        reader->group_left = BZ_GROUP_SIZE;
    }
    reader->group_left--;
    return bz_table_decode(reader->table, reader->bits, out_symbol);
}

static int bz_block(BzBits *bits, size_t max_block, uint8_t *output,
                    size_t output_size, size_t *produced)
{
    uint32_t randomised;
    uint32_t orig_ptr;
    uint32_t used_groups;
    uint8_t seq_to_unseq[256];
    int n_used = 0;
    int alpha;
    uint32_t groups;
    uint32_t selectors;
    uint8_t selector[BZ_MAX_SELECTORS];
    uint8_t selector_mtf[BZ_MAX_GROUPS];
    BzTable tables[BZ_MAX_GROUPS];
    uint8_t lengths[BZ_MAX_ALPHA];
    uint8_t mtf[256];
    uint8_t *tt;
    uint32_t *links;
    size_t tt_count = 0u;
    size_t counts[256];
    BzBlockReader reader;
    int symbol;
    size_t i;

    if (!bz_bits(bits, 1u, &randomised) || randomised) {
        return 0;
    }
    if (!bz_bits(bits, 24u, &orig_ptr)) {
        return 0;
    }
    memset(seq_to_unseq, 0, sizeof(seq_to_unseq));
    if (!bz_bits(bits, 16u, &used_groups)) {
        return 0;
    }
    for (i = 0u; i < 16u; ++i) {
        if (used_groups & (0x8000u >> i)) {
            uint32_t used;
            unsigned j;
            if (!bz_bits(bits, 16u, &used)) {
                return 0;
            }
            for (j = 0u; j < 16u; ++j) {
                if (used & (0x8000u >> j)) {
                    seq_to_unseq[n_used++] = (uint8_t)(i * 16u + j);
                }
            }
        }
    }
    if (n_used < 1 || n_used > 256) {
        return 0;
    }
    alpha = n_used + 2;
    if (!bz_bits(bits, 3u, &groups) || groups < 2u || groups > BZ_MAX_GROUPS) {
        return 0;
    }
    if (!bz_bits(bits, 15u, &selectors) || selectors < 1u ||
        selectors > BZ_MAX_SELECTORS) {
        return 0;
    }
    for (i = 0u; i < groups; ++i) {
        selector_mtf[i] = (uint8_t)i;
    }
    for (i = 0u; i < selectors; ++i) {
        uint32_t value = 0u;
        uint32_t bit;
        uint32_t j;
        for (;;) {
            if (!bz_bits(bits, 1u, &bit)) {
                return 0;
            }
            if (!bit) break;
            value++;
            if (value >= groups) {
                return 0;
            }
        }
        {
            uint8_t keep = selector_mtf[value];
            for (j = value; j > 0u; --j) {
                selector_mtf[j] = selector_mtf[j - 1u];
            }
            selector_mtf[0] = keep;
        }
        selector[i] = selector_mtf[0];
    }
    for (i = 0u; i < groups; ++i) {
        uint32_t length;
        int index;
        if (!bz_bits(bits, 5u, &length)) {
            return 0;
        }
        for (index = 0; index < alpha; ++index) {
            for (;;) {
                uint32_t bit;
                if (!bz_bits(bits, 1u, &bit)) {
                    return 0;
                }
                if (!bit) break;
                if (!bz_bits(bits, 1u, &bit)) {
                    return 0;
                }
                if (bit) {
                    length--;
                } else {
                    length++;
                }
                if (length < 1u || length > BZ_MAX_CODE_LEN) {
                    return 0;
                }
            }
            lengths[index] = (uint8_t)length;
        }
        if (!bz_table_build(&tables[i], lengths, alpha)) {
            return 0;
        }
    }
    tt = (uint8_t *)malloc(max_block ? max_block : 1u);
    links = (uint32_t *)calloc(max_block ? max_block : 1u, sizeof(uint32_t));
    if (tt == NULL || links == NULL) {
        free(tt);
        free(links);
        return 0;
    }
    memset(counts, 0, sizeof(counts));
    for (i = 0u; i < 256u; ++i) {
        mtf[i] = (uint8_t)i;
    }
    memset(&reader, 0, sizeof(reader));
    reader.bits = bits;
    reader.tables = tables;
    reader.selector = selector;
    reader.selectors = selectors;
    reader.table = &tables[0];
    if (!bz_next(&reader, &symbol)) {
        free(tt);
        free(links);
        return 0;
    }
    for (;;) {
        int eob = alpha - 1;
        if (symbol == eob) {
            break;
        }
        if (symbol <= 1) {
            size_t run = 0u;
            size_t weight = 1u;
            while (symbol <= 1) {
                run += weight << (unsigned)symbol;
                weight <<= 1u;
                if (tt_count + run > max_block) {
                    free(tt);
                    free(links);
                    return 0;
                }
                if (!bz_next(&reader, &symbol)) {
                    free(tt);
                    free(links);
                    return 0;
                }
            }
            {
                uint8_t value = seq_to_unseq[mtf[0]];
                size_t k;
                for (k = 0u; k < run; ++k) {
                    tt[tt_count++] = value;
                    counts[value]++;
                }
            }
            continue;
        }
        {
            int index = symbol - 1;
            uint8_t value;
            int k;
            if (index > 255) {
                free(tt);
                free(links);
                return 0;
            }
            value = mtf[index];
            for (k = index; k > 0; --k) {
                mtf[k] = mtf[k - 1];
            }
            mtf[0] = value;
            if (tt_count >= max_block) {
                free(tt);
                free(links);
                return 0;
            }
            tt[tt_count] = seq_to_unseq[value];
            counts[seq_to_unseq[value]]++;
            tt_count++;
        }
        if (!bz_next(&reader, &symbol)) {
            free(tt);
            free(links);
            return 0;
        }
    }
    if (tt_count == 0u) {
        free(tt);
        free(links);
        return orig_ptr == 0u;
    }
    if (orig_ptr >= tt_count) {
        free(tt);
        free(links);
        return 0;
    }
    {
        size_t start[256];
        size_t sum = 0u;
        size_t index;
        for (index = 0u; index < 256u; ++index) {
            start[index] = sum;
            sum += counts[index];
        }
        for (index = 0u; index < tt_count; ++index) {
            uint8_t value = tt[index];
            links[start[value]++] = (uint32_t)index;
        }
    }
    {
        size_t position = links[orig_ptr];
        uint8_t previous = 0u;
        unsigned run = 0u;
        size_t index;
        for (index = 0u; index < tt_count; ++index) {
            uint8_t value = tt[position];
            position = links[position];
            if (run == 4u) {
                unsigned extra;
                for (extra = 0u; extra < value; ++extra) {
                    if (*produced >= output_size) {
                        free(tt);
                        free(links);
                        return 0;
                    }
                    output[(*produced)++] = previous;
                }
                run = 0u;
                previous = 0u;
                continue;
            }
            if (value == previous) {
                run++;
            } else {
                run = 1u;
                previous = value;
            }
            if (*produced >= output_size) {
                free(tt);
                free(links);
                return 0;
            }
            output[(*produced)++] = value;
        }
    }
    free(tt);
    free(links);
    return 1;
}

uint32_t qwbzip2_abi_version(void) {
    return QUIREWISE_BZIP2_ABI_VERSION;
}

QwStatus qwbzip2_decompress(const uint8_t *input, size_t input_size,
                            uint8_t *output, size_t output_size)
{
    BzBits bits;
    size_t produced = 0u;
    if (input == NULL || output == NULL || input_size < 4u) {
        return QW_STATUS_ERR_FORMAT;
    }
    if (input[0] != 'B' || input[1] != 'Z' || input[2] != 'h' ||
        input[3] < '1' || input[3] > '9') {
        return QW_STATUS_ERR_FORMAT;
    }
    memset(&bits, 0, sizeof(bits));
    bits.data = input;
    bits.size = input_size;
    bits.position = 4u;
    {
        size_t max_block = (size_t)(input[3] - '0') * 100000u;
        for (;;) {
            uint64_t magic;
            if (!bz_bits64(&bits, 48u, &magic)) {
                return QW_STATUS_ERR_FORMAT;
            }
            if (magic == BZ_END_MAGIC) {
                uint32_t combined;
                if (!bz_bits(&bits, 32u, &combined)) {
                    return QW_STATUS_ERR_FORMAT;
                }
                bz_align(&bits);
                break;
            }
            if (magic != BZ_BLOCK_MAGIC) {
                return QW_STATUS_ERR_FORMAT;
            }
            {
                uint32_t crc;
                if (!bz_bits(&bits, 32u, &crc)) {
                    return QW_STATUS_ERR_FORMAT;
                }
                if (!bz_block(&bits, max_block, output, output_size,
                              &produced)) {
                    return QW_STATUS_ERR_FORMAT;
                }
            }
        }
    }
    return produced == output_size ? QW_STATUS_OK
                                   : QW_STATUS_ERR_FORMAT;
}
