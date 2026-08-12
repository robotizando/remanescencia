/*
 * OBJETO 05 - caixa de som.
 *
 * Toca um WAV IMA ADPCM do LittleFS por I2S em modo PDM-TX. No ESP32-S3
 * nao existe DAC, entao a saida e' um bitstream PDM num unico pino
 * (PIN_AUDIO_PDM_DOUT), que vira analogico no filtro RC antes do LM386.
 */
#pragma once

#include <stdbool.h>

#include "esp_err.h"

esp_err_t audio_player_init(void);

/* Toca do inicio. Se ja' estiver tocando, reinicia. */
void audio_player_play(void);

bool audio_player_is_playing(void);
