/*
 * Abstracao dos 4 reles. Isola o resto do codigo da polaridade do modulo
 * (ativo-baixo vs ativo-alto) e garante que nenhum rele clique no boot.
 */
#pragma once

#include <stdbool.h>

typedef enum {
    RELAY_FAN = 0,   /* OBJETO 01 - ventoinha            */
    RELAY_LAMP,      /* OBJETO 02 - lampada              */
    RELAY_SMOKE,     /* OBJETO 03 - maquina de fumaca    */
    RELAY_CD,        /* OBJETO 04 - leitor de CD         */
    RELAY_COUNT
} relay_id_t;

void relay_init(void);
void relay_set(relay_id_t id, bool energized);
bool relay_get(relay_id_t id);
