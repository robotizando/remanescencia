/*
 * Maquina de estados dos 6 objetos da instalacao.
 *
 * Os handlers HTTP so' enfileiram comandos; toda a temporizacao (pisca da
 * lampada, pulso do CD, auto-desligamento) roda numa task propria, para o
 * webserver nunca ficar bloqueado esperando hardware.
 *
 * A numeracao segue as placas museologicas do docs/Projeto.odt.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

typedef enum {
    OBJ_FAN = 1,      /* OBJETO 01 - ventoinha de fonte de PC */
    OBJ_LAMP,         /* OBJETO 02 - lampada                  */
    OBJ_HDD,          /* OBJETO 03 - disco rigido             */
    OBJ_CD,           /* OBJETO 04 - leitor de CD             */
    OBJ_SPEAKER,      /* OBJETO 05 - caixa de som             */
    OBJ_BOARD,        /* OBJETO 06 - o proprio ESP32-S3       */
    OBJ_COUNT = OBJ_BOARD
} object_id_t;

/* Sobe os reles e a task de controle. */
esp_err_t objects_init(void);

/* Enfileira um acionamento. Retorna false se o id for invalido ou a fila
 * estiver cheia. O rate-limit e' aplicado dentro da task, nao aqui. */
bool objects_trigger(int id);

/* Serializa o estado dos 6 objetos em JSON, para o polling do front. */
void objects_status_json(char *buf, size_t buf_len);
