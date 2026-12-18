/* Original MaiaRTOS baseline JPEG encoder (ITU-T T.81). The quantization
 * and Huffman tables are the example tables from T.81 Annex K; quality
 * scaling follows the widely used IJG convention. */
#include <maia/services/jpeg_encoder.h>

#include <stddef.h>

enum {
    JPEG_DC_LUMA = 0,
    JPEG_AC_LUMA = 1,
    JPEG_DC_CHROMA = 2,
    JPEG_AC_CHROMA = 3
};

static const uint8_t k_zigzag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

static const uint8_t k_luma_quant[64] = {
    16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,  58,  60,  55,
    14, 13, 16, 24, 40,  57,  69,  56,  14, 17, 22, 29, 51,  87,  80,  62,
    18, 22, 37, 56, 68,  109, 103, 77,  24, 35, 55, 64, 81,  104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99,
};

static const uint8_t k_chroma_quant[64] = {
    17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
};

static const uint8_t k_dc_luma_bits[16] = {0, 1, 5, 1, 1, 1, 1, 1,
                                           1, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t k_dc_chroma_bits[16] = {0, 3, 1, 1, 1, 1, 1, 1,
                                             1, 1, 1, 0, 0, 0, 0, 0};
static const uint8_t k_dc_values[12] = {0, 1, 2, 3, 4,  5,
                                        6, 7, 8, 9, 10, 11};

static const uint8_t k_ac_luma_bits[16] = {0, 2, 1, 3, 3, 2, 4, 3,
                                           5, 5, 4, 4, 0, 0, 1, 0x7d};
static const uint8_t k_ac_luma_values[162] = {
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06,
    0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08,
    0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0, 0x24, 0x33, 0x62, 0x72,
    0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45,
    0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
    0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75,
    0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3,
    0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6,
    0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9,
    0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4,
    0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa,
};

static const uint8_t k_ac_chroma_bits[16] = {0, 2, 1, 2, 4, 4, 3, 4,
                                             7, 5, 4, 4, 0, 1, 2, 0x77};
static const uint8_t k_ac_chroma_values[162] = {
    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41,
    0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
    0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0, 0x15, 0x62, 0x72, 0xd1,
    0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
    0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44,
    0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
    0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74,
    0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a,
    0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4,
    0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7,
    0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
    0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4,
    0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa,
};

typedef struct jpeg_huffman_spec {
    const uint8_t *bits;
    const uint8_t *values;
    uint32_t count;
    uint8_t table_class_id; /* Tc << 4 | Th, as stored in DHT */
} jpeg_huffman_spec_t;

static const jpeg_huffman_spec_t k_huffman[4] = {
    {k_dc_luma_bits, k_dc_values, 12U, 0x00U},
    {k_ac_luma_bits, k_ac_luma_values, 162U, 0x10U},
    {k_dc_chroma_bits, k_dc_values, 12U, 0x01U},
    {k_ac_chroma_bits, k_ac_chroma_values, 162U, 0x11U},
};

/* round(8192 * 0.5 * c(u) * cos((2x + 1) * u * pi / 16)), c(0) = 1/sqrt 2 */
static const int16_t k_dct[8][8] = {
    {2896, 2896, 2896, 2896, 2896, 2896, 2896, 2896},
    {4017, 3406, 2276, 799, -799, -2276, -3406, -4017},
    {3784, 1567, -1567, -3784, -3784, -1567, 1567, 3784},
    {3406, -799, -4017, -2276, 2276, 4017, 799, -3406},
    {2896, -2896, -2896, 2896, 2896, -2896, -2896, 2896},
    {2276, -4017, 799, 3406, -3406, -799, 4017, -2276},
    {1567, -3784, 3784, -1567, -1567, 3784, -3784, 1567},
    {799, -2276, 3406, -4017, 4017, -3406, 2276, -799},
};

static void jpeg_flush(maia_jpeg_encoder_t *e) {
    if (e->out_used != 0U && !e->failed) {
        if (e->write(e->context, e->out, e->out_used) != 0) {
            e->failed = 1;
        } else {
            e->bytes_written += e->out_used;
        }
    }
    e->out_used = 0U;
}

static void jpeg_byte(maia_jpeg_encoder_t *e, uint8_t value) {
    if (e->out_used == MAIA_JPEG_OUTPUT_BUFFER_BYTES) jpeg_flush(e);
    e->out[e->out_used++] = value;
}

static void jpeg_word(maia_jpeg_encoder_t *e, uint32_t value) {
    jpeg_byte(e, (uint8_t)(value >> 8U));
    jpeg_byte(e, (uint8_t)value);
}

static void jpeg_bits(maia_jpeg_encoder_t *e, uint32_t code, uint32_t size) {
    e->bit_buffer = (e->bit_buffer << size) | (code & ((1U << size) - 1U));
    e->bit_count += size;
    while (e->bit_count >= 8U) {
        uint8_t byte = (uint8_t)(e->bit_buffer >> (e->bit_count - 8U));
        jpeg_byte(e, byte);
        if (byte == 0xFFU) jpeg_byte(e, 0x00U); /* byte stuffing */
        e->bit_count -= 8U;
    }
}

static void jpeg_build_huffman(maia_jpeg_encoder_t *e, unsigned table) {
    const jpeg_huffman_spec_t *spec = &k_huffman[table];
    uint32_t code = 0U;
    uint32_t k = 0U;
    for (uint32_t length = 1U; length <= 16U; ++length) {
        for (uint32_t i = 0U; i < spec->bits[length - 1U]; ++i) {
            uint8_t symbol = spec->values[k++];
            e->huff_code[table][symbol] = (uint16_t)code;
            e->huff_size[table][symbol] = (uint8_t)length;
            ++code;
        }
        code <<= 1U;
    }
}

static uint32_t jpeg_category(int32_t value) {
    uint32_t magnitude = (uint32_t)(value < 0 ? -value : value);
    uint32_t bits = 0U;
    while (magnitude != 0U) {
        ++bits;
        magnitude >>= 1U;
    }
    return bits;
}

static void jpeg_symbol(maia_jpeg_encoder_t *e, unsigned table,
                        uint8_t symbol) {
    jpeg_bits(e, e->huff_code[table][symbol], e->huff_size[table][symbol]);
}

static void jpeg_value(maia_jpeg_encoder_t *e, int32_t value,
                       uint32_t category) {
    if (category == 0U) return;
    if (value < 0) value += (int32_t)(1U << category) - 1;
    jpeg_bits(e, (uint32_t)value, category);
}

/* Forward DCT, quantization and entropy coding of one level-shifted block. */
static void jpeg_block(maia_jpeg_encoder_t *e, const int16_t *block,
                       unsigned quant, unsigned dc_table, int32_t *dc_pred) {
    int32_t *work = e->work;
    for (unsigned y = 0U; y < 8U; ++y) {
        for (unsigned u = 0U; u < 8U; ++u) {
            int32_t sum = 0;
            for (unsigned x = 0U; x < 8U; ++x) {
                sum += (int32_t)block[y * 8U + x] * k_dct[u][x];
            }
            work[y * 8U + u] = (sum + 4096) >> 13;
        }
    }
    int32_t coeff[64];
    for (unsigned u = 0U; u < 8U; ++u) {
        for (unsigned v = 0U; v < 8U; ++v) {
            int32_t sum = 0;
            for (unsigned y = 0U; y < 8U; ++y) {
                sum += work[y * 8U + u] * k_dct[v][y];
            }
            int32_t value = (sum + 4096) >> 13;
            int32_t q = e->quant[quant][v * 8U + u];
            value = value >= 0 ? (value + q / 2) / q : -((-value + q / 2) / q);
            /* Annex K AC tables stop at category 10; DC needs 11 bits. */
            int32_t limit = (u | v) == 0U ? 2047 : 1023;
            if (value > limit) value = limit;
            if (value < -limit) value = -limit;
            coeff[v * 8U + u] = value;
        }
    }

    int32_t diff = coeff[0] - *dc_pred;
    *dc_pred = coeff[0];
    uint32_t category = jpeg_category(diff);
    jpeg_symbol(e, dc_table, (uint8_t)category);
    jpeg_value(e, diff, category);

    const unsigned ac_table = dc_table + 1U;
    uint32_t run = 0U;
    for (unsigned k = 1U; k < 64U; ++k) {
        int32_t value = coeff[k_zigzag[k]];
        if (value == 0) {
            ++run;
            continue;
        }
        while (run >= 16U) {
            jpeg_symbol(e, ac_table, 0xF0U); /* ZRL */
            run -= 16U;
        }
        category = jpeg_category(value);
        jpeg_symbol(e, ac_table, (uint8_t)((run << 4U) | category));
        jpeg_value(e, value, category);
        run = 0U;
    }
    if (run != 0U) jpeg_symbol(e, ac_table, 0x00U); /* EOB */
}

static void jpeg_headers(maia_jpeg_encoder_t *e, uint32_t width,
                         uint32_t height) {
    static const uint8_t jfif[] = {
        0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F', 0x00,
        0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00,
    };
    for (unsigned i = 0U; i < sizeof(jfif); ++i) jpeg_byte(e, jfif[i]);

    jpeg_word(e, 0xFFDBU);
    jpeg_word(e, 2U + 2U * 65U);
    for (unsigned t = 0U; t < 2U; ++t) {
        jpeg_byte(e, (uint8_t)t);
        for (unsigned k = 0U; k < 64U; ++k) {
            jpeg_byte(e, e->quant[t][k_zigzag[k]]);
        }
    }

    jpeg_word(e, 0xFFC0U);
    jpeg_word(e, 17U);
    jpeg_byte(e, 8U);
    jpeg_word(e, height);
    jpeg_word(e, width);
    jpeg_byte(e, 3U);
    jpeg_byte(e, 1U); jpeg_byte(e, 0x22U); jpeg_byte(e, 0U);
    jpeg_byte(e, 2U); jpeg_byte(e, 0x11U); jpeg_byte(e, 1U);
    jpeg_byte(e, 3U); jpeg_byte(e, 0x11U); jpeg_byte(e, 1U);

    uint32_t dht_length = 2U;
    for (unsigned t = 0U; t < 4U; ++t) dht_length += 17U + k_huffman[t].count;
    jpeg_word(e, 0xFFC4U);
    jpeg_word(e, dht_length);
    for (unsigned t = 0U; t < 4U; ++t) {
        jpeg_byte(e, k_huffman[t].table_class_id);
        for (unsigned i = 0U; i < 16U; ++i) jpeg_byte(e, k_huffman[t].bits[i]);
        for (uint32_t i = 0U; i < k_huffman[t].count; ++i) {
            jpeg_byte(e, k_huffman[t].values[i]);
        }
    }

    static const uint8_t sos[] = {
        0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02,
        0x11, 0x03, 0x11, 0x00, 0x3F, 0x00,
    };
    for (unsigned i = 0U; i < sizeof(sos); ++i) jpeg_byte(e, sos[i]);
}

static int32_t jpeg_gain(uint32_t value, uint32_t gain_q8) {
    uint32_t scaled = (value * gain_q8 + 128U) >> 8U;
    return (int32_t)(scaled > 255U ? 255U : scaled);
}

static void jpeg_pixel(const uint8_t *pixels, uint32_t stride, uint32_t width,
                       uint32_t height, uint32_t x, uint32_t y,
                       const uint16_t gain_q8[3], int32_t *r, int32_t *g,
                       int32_t *b) {
    if (x >= width) x = width - 1U;
    if (y >= height) y = height - 1U;
    const uint8_t *p = pixels + (size_t)y * stride + (size_t)x * 2U;
    uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8U);
    uint32_t r5 = (v >> 11U) & 0x1FU;
    uint32_t g6 = (v >> 5U) & 0x3FU;
    uint32_t b5 = v & 0x1FU;
    *r = jpeg_gain((r5 << 3U) | (r5 >> 2U), gain_q8[0]);
    *g = jpeg_gain((g6 << 2U) | (g6 >> 4U), gain_q8[1]);
    *b = jpeg_gain((b5 << 3U) | (b5 >> 2U), gain_q8[2]);
}

static int16_t jpeg_clamp_shift(int32_t value) {
    if (value < 0) value = 0;
    if (value > 255) value = 255;
    return (int16_t)(value - 128);
}

maia_jpeg_result_t maia_jpeg_encode_rgb565(maia_jpeg_encoder_t *e,
                                           const uint8_t *pixels,
                                           uint32_t width, uint32_t height,
                                           uint32_t stride_bytes,
                                           uint32_t quality,
                                           maia_jpeg_write_fn write,
                                           void *context,
                                           uint32_t *bytes_out) {
    return maia_jpeg_encode_rgb565_gain(e, pixels, width, height, stride_bytes,
                                        quality, NULL, write, context,
                                        bytes_out);
}

maia_jpeg_result_t maia_jpeg_encode_rgb565_gain(
    maia_jpeg_encoder_t *e, const uint8_t *pixels, uint32_t width,
    uint32_t height, uint32_t stride_bytes, uint32_t quality,
    const uint16_t gain_q8[3], maia_jpeg_write_fn write, void *context,
    uint32_t *bytes_out) {
    static const uint16_t unity[3] = {256U, 256U, 256U};
    if (bytes_out != NULL) *bytes_out = 0U;
    if (e == NULL || pixels == NULL || write == NULL || width == 0U ||
        height == 0U || width > 65535U || height > 65535U ||
        stride_bytes / 2U < width || quality == 0U || quality > 100U) {
        return MAIA_JPEG_INVALID;
    }
    if (gain_q8 == NULL) {
        gain_q8 = unity;
    } else {
        for (unsigned c = 0U; c < 3U; ++c) {
            if (gain_q8[c] == 0U || gain_q8[c] > MAIA_JPEG_GAIN_MAX_Q8) {
                return MAIA_JPEG_INVALID;
            }
        }
    }
    e->out_used = 0U;
    e->bit_buffer = 0U;
    e->bit_count = 0U;
    e->bytes_written = 0U;
    e->failed = 0;
    e->write = write;
    e->context = context;

    uint32_t scale = quality < 50U ? 5000U / quality : 200U - quality * 2U;
    for (unsigned k = 0U; k < 64U; ++k) {
        uint32_t luma = (k_luma_quant[k] * scale + 50U) / 100U;
        uint32_t chroma = (k_chroma_quant[k] * scale + 50U) / 100U;
        e->quant[0][k] = (uint8_t)(luma < 1U ? 1U : luma > 255U ? 255U : luma);
        e->quant[1][k] =
            (uint8_t)(chroma < 1U ? 1U : chroma > 255U ? 255U : chroma);
    }
    for (unsigned t = 0U; t < 4U; ++t) jpeg_build_huffman(e, t);

    jpeg_headers(e, width, height);

    int32_t dc_y = 0;
    int32_t dc_cb = 0;
    int32_t dc_cr = 0;
    for (uint32_t my = 0U; my < height && !e->failed; my += 16U) {
        for (uint32_t mx = 0U; mx < width && !e->failed; mx += 16U) {
            for (uint32_t cy = 0U; cy < 8U; ++cy) {
                for (uint32_t cx = 0U; cx < 8U; ++cx) {
                    int32_t rs = 0;
                    int32_t gs = 0;
                    int32_t bs = 0;
                    for (uint32_t s = 0U; s < 4U; ++s) {
                        uint32_t px = cx * 2U + (s & 1U);
                        uint32_t py = cy * 2U + (s >> 1U);
                        int32_t r;
                        int32_t g;
                        int32_t b;
                        jpeg_pixel(pixels, stride_bytes, width, height,
                                   mx + px, my + py, gain_q8, &r, &g, &b);
                        int32_t luma =
                            (19595 * r + 38470 * g + 7471 * b + 32768) >> 16;
                        unsigned block = (py >> 3U) * 2U + (px >> 3U);
                        e->y[block][(py & 7U) * 8U + (px & 7U)] =
                            jpeg_clamp_shift(luma);
                        rs += r;
                        gs += g;
                        bs += b;
                    }
                    /* Average of four pixels: divide the sums by 4 below. */
                    int32_t cb = ((-11059 * rs - 21709 * gs + 32768 * bs +
                                   131072) >> 18) + 128;
                    int32_t cr = ((32768 * rs - 27439 * gs - 5329 * bs +
                                   131072) >> 18) + 128;
                    e->cb[cy * 8U + cx] = jpeg_clamp_shift(cb);
                    e->cr[cy * 8U + cx] = jpeg_clamp_shift(cr);
                }
            }
            for (unsigned block = 0U; block < 4U; ++block) {
                jpeg_block(e, e->y[block], 0U, JPEG_DC_LUMA, &dc_y);
            }
            jpeg_block(e, e->cb, 1U, JPEG_DC_CHROMA, &dc_cb);
            jpeg_block(e, e->cr, 1U, JPEG_DC_CHROMA, &dc_cr);
        }
    }
    if (e->bit_count != 0U) {
        jpeg_bits(e, 0x7FU, 8U - e->bit_count); /* pad with one bits */
    }
    jpeg_word(e, 0xFFD9U);
    jpeg_flush(e);
    if (e->failed) return MAIA_JPEG_WRITE_FAILED;
    if (bytes_out != NULL) *bytes_out = e->bytes_written;
    return MAIA_JPEG_OK;
}
