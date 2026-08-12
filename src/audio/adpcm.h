/*
 * Decoder IMA ADPCM 4-bit (o formato do WAV wFormatTag 0x11).
 *
 * Escolhido por ser ~8 KB/s a 16 kHz mono - quatro vezes menor que PCM
 * 16-bit - com um decoder de tabela que nao custa praticamente nada de
 * CPU e nao precisa de PSRAM nem de componente externo.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

typedef struct {
    int32_t predictor;   /* ultima amostra reconstruida */
    int32_t step_index;  /* indice na tabela de passos  */
} adpcm_state_t;

/* Decodifica um bloco IMA ADPCM mono (com o cabecalho de 4 bytes do bloco)
 * para PCM 16-bit. Devolve quantas amostras foram escritas. */
size_t adpcm_decode_block(const uint8_t *block, size_t block_len,
                          int16_t *out, size_t out_capacity);
