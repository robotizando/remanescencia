#include "audio/adpcm.h"

/* Tabelas do padrao IMA/DVI ADPCM. */
static const int16_t k_step_table[89] = {
        7,     8,     9,    10,    11,    12,    13,    14,    16,    17,
       19,    21,    23,    25,    28,    31,    34,    37,    41,    45,
       50,    55,    60,    66,    73,    80,    88,    97,   107,   118,
      130,   143,   157,   173,   190,   209,   230,   253,   279,   307,
      337,   371,   408,   449,   494,   544,   598,   658,   724,   796,
      876,   963,  1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
     2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,
     5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

static const int8_t k_index_table[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static inline int16_t decode_nibble(adpcm_state_t *st, uint8_t nibble)
{
    const int32_t step  = k_step_table[st->step_index];
    const int32_t delta = nibble & 0x07;

    /* diff = step * (delta + 0.5) / 4, em inteiro.
     *
     * A multiplicacao direta e nao a soma classica de deslocamentos
     * (step>>3 + step>>2 + step>>1 + step): as duas formas circulam por
     * ai', mas a soma de shifts descarta bits e diverge do decoder do
     * ffmpeg, que e' justamente quem codifica o arquivo em
     * tools/make_audio.sh. Assim o resultado bate bit a bit com a
     * referencia. Cabe em int32: 15 * 32767 = 491505. */
    const int32_t diff = ((2 * delta + 1) * step) >> 3;

    st->predictor += (nibble & 0x08) ? -diff : diff;

    if (st->predictor > 32767)       st->predictor = 32767;
    else if (st->predictor < -32768) st->predictor = -32768;

    st->step_index += k_index_table[nibble];
    if (st->step_index < 0)       st->step_index = 0;
    else if (st->step_index > 88) st->step_index = 88;

    return (int16_t)st->predictor;
}

size_t adpcm_decode_block(const uint8_t *block, size_t block_len,
                          int16_t *out, size_t out_capacity)
{
    /* Cabecalho do bloco: predictor (int16 LE), indice (uint8), reservado. */
    if (block_len < 4 || out_capacity == 0) {
        return 0;
    }

    adpcm_state_t st = {
        .predictor  = (int16_t)(block[0] | (block[1] << 8)),
        .step_index = block[2],
    };
    if (st.step_index > 88) {
        st.step_index = 88;
    }

    size_t written = 0;

    /* A primeira amostra do bloco e' o proprio predictor. */
    out[written++] = (int16_t)st.predictor;

    for (size_t i = 4; i < block_len && written + 1 < out_capacity; i++) {
        /* Nibble baixo primeiro, depois o alto. */
        out[written++] = decode_nibble(&st, block[i] & 0x0F);
        out[written++] = decode_nibble(&st, block[i] >> 4);
    }

    return written;
}
