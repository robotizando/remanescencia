/*
 * OBJETO 06 - o proprio ESP32-S3.
 *
 * Nao ha rele aqui: o acionamento pulsa em vermelho o LED RGB (WS2812) que
 * ja' vem soldado na DevKitC-1, no ritmo de um coracao. Sao HEART_BEATS
 * batidas e o LED apaga sozinho - a peca mais nova da sala mostrando que
 * tem sinal vital, nao que esta' ligada.
 */
#pragma once

#include <stdbool.h>

#include "esp_err.h"

/* Sobe o canal RMT e a task da animacao, com o LED apagado. */
esp_err_t heart_init(void);

/* Dispara uma rajada de batidas. Ignorado se ja' estiver batendo. */
void heart_beat(void);

bool heart_is_beating(void);
