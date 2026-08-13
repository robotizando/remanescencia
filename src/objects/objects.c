#include "objects/objects.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "audio/audio_player.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "objects/heart.h"
#include "objects/relay.h"

static const char *TAG = "objects";

typedef struct {
    bool    on;               /* estado logico visto pelo usuario          */
    int64_t auto_off_at;      /* 0 = sem auto-desligamento agendado        */
    int64_t next_flicker_at;  /* lampada: proxima troca do rele            */
    int64_t pulse_end_at;     /* CD: fim do pulso no botao de eject        */
    int64_t busy_until;       /* CD: gaveta em movimento                   */
    int64_t last_trigger_at;  /* rate-limit                                */
} obj_state_t;

/* Indexado por object_id_t (1..6); a posicao 0 fica sem uso de proposito,
 * para o codigo falar a mesma numeracao das placas museologicas. */
static obj_state_t s_obj[OBJ_COUNT + 1];

static QueueHandle_t s_cmd_queue;

static inline int64_t now_us(void)
{
    return esp_timer_get_time();
}

static inline int64_t ms_to_us(int64_t ms)
{
    return ms * 1000;
}

/* Quanto tempo cada objeto pode ficar ligado sem ninguem desligar. */
static int auto_off_ms(int id)
{
    switch (id) {
    case OBJ_FAN:   return AUTO_OFF_FAN_MS;
    case OBJ_LAMP:  return AUTO_OFF_LAMP_MS;
    case OBJ_HDD:   return AUTO_OFF_HDD_MS;
    default:        return 0;
    }
}

/* Nem todo objeto tem rele (o 05 e' audio, o 06 e' LED). Para esses o
 * retorno e' RELAY_COUNT, que o relay_set() descarta - assim um id novo
 * nunca cai por engano em cima do rele de outro objeto. */
static relay_id_t relay_of(int id)
{
    switch (id) {
    case OBJ_FAN:   return RELAY_FAN;
    case OBJ_LAMP:  return RELAY_LAMP;
    case OBJ_HDD:   return RELAY_HDD;
    case OBJ_CD:    return RELAY_CD;
    default:        return RELAY_COUNT;
    }
}

static uint32_t flicker_interval_us(void)
{
    const uint32_t span = LAMP_FLICKER_MAX_MS - LAMP_FLICKER_MIN_MS + 1;
    return ms_to_us(LAMP_FLICKER_MIN_MS + (esp_random() % span));
}

/* ------------------------------------------------------------------ */
/* Ligar / desligar                                                    */
/* ------------------------------------------------------------------ */

static void object_set(int id, bool on)
{
    obj_state_t *o = &s_obj[id];
    o->on = on;

    if (on) {
        const int off_ms = auto_off_ms(id);
        o->auto_off_at = off_ms ? now_us() + ms_to_us(off_ms) : 0;
    } else {
        o->auto_off_at = 0;
    }

    if (id == OBJ_LAMP) {
        /* A lampada nao acende parada: entra ja' piscando. */
        relay_set(RELAY_LAMP, on);
        o->next_flicker_at = on ? now_us() + flicker_interval_us() : 0;
    } else {
        relay_set(relay_of(id), on);
    }

    ESP_LOGI(TAG, "objeto %d -> %s", id, on ? "ligado" : "desligado");
}

/* ------------------------------------------------------------------ */
/* Comando vindo do webserver                                          */
/* ------------------------------------------------------------------ */

static void handle_trigger(int id)
{
    obj_state_t *o = &s_obj[id];
    const int64_t t = now_us();

    if (t - o->last_trigger_at < ms_to_us(OBJECT_RATE_LIMIT_MS)) {
        ESP_LOGD(TAG, "objeto %d: acionamento ignorado (rate-limit)", id);
        return;
    }
    o->last_trigger_at = t;

    switch (id) {
    case OBJ_FAN:
    case OBJ_LAMP:
    case OBJ_HDD:
        object_set(id, !o->on);
        break;

    case OBJ_CD:
        /* Um unico botao abre e fecha a gaveta, entao basta um pulso nos
         * contatos. Enquanto a gaveta anda, novos toques sao ignorados. */
        if (t < o->busy_until) {
            ESP_LOGD(TAG, "leitor de CD ocupado, toque ignorado");
            break;
        }
        relay_set(RELAY_CD, true);
        o->pulse_end_at = t + ms_to_us(CD_PULSE_MS);
        o->busy_until   = t + ms_to_us(CD_COOLDOWN_MS);
        ESP_LOGI(TAG, "leitor de CD: pulso de %d ms", CD_PULSE_MS);
        break;

    case OBJ_SPEAKER:
        audio_player_play();
        break;

    case OBJ_BOARD:
        /* A rajada de batidas termina sozinha; toque no meio nao reinicia,
         * senao o coracao gagueja em vez de bater. */
        if (heart_is_beating()) {
            ESP_LOGD(TAG, "coracao ja' batendo, toque ignorado");
            break;
        }
        heart_beat();
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* Task de controle                                                    */
/* ------------------------------------------------------------------ */

static void objects_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        int cmd;
        while (xQueueReceive(s_cmd_queue, &cmd, 0) == pdTRUE) {
            handle_trigger(cmd);
        }

        const int64_t t = now_us();

        /* Lampada piscando: intervalos irregulares, como contato falhando. */
        obj_state_t *lamp = &s_obj[OBJ_LAMP];
        if (lamp->on && t >= lamp->next_flicker_at) {
            relay_set(RELAY_LAMP, !relay_get(RELAY_LAMP));
            lamp->next_flicker_at = t + flicker_interval_us();
        }

        /* Fim do pulso no botao de eject do leitor de CD. */
        obj_state_t *cd = &s_obj[OBJ_CD];
        if (cd->pulse_end_at && t >= cd->pulse_end_at) {
            relay_set(RELAY_CD, false);
            cd->pulse_end_at = 0;
        }

        /* Auto-desligamento. */
        for (int id = OBJ_FAN; id <= OBJ_COUNT; id++) {
            obj_state_t *o = &s_obj[id];
            if (o->on && o->auto_off_at && t >= o->auto_off_at) {
                ESP_LOGI(TAG, "objeto %d: auto-desligamento", id);
                object_set(id, false);
            }
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(OBJECTS_TICK_MS));
    }
}

/* ------------------------------------------------------------------ */
/* API publica                                                         */
/* ------------------------------------------------------------------ */

esp_err_t objects_init(void)
{
    relay_init();

    /* Sem o LED da placa a instalacao inteira ainda funciona: so' o
     * OBJETO 06 fica sem resposta visivel. Nao vale derrubar o boot. */
    if (heart_init() != ESP_OK) {
        ESP_LOGW(TAG, "OBJETO 06 (coracao) indisponivel; o resto segue");
    }

    memset(s_obj, 0, sizeof(s_obj));

    s_cmd_queue = xQueueCreate(16, sizeof(int));
    if (!s_cmd_queue) {
        return ESP_ERR_NO_MEM;
    }

    if (xTaskCreate(objects_task, "objects", 4096, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "maquina de estados dos objetos no ar (tick %d ms)", OBJECTS_TICK_MS);
    return ESP_OK;
}

bool objects_trigger(int id)
{
    if (id < OBJ_FAN || id > OBJ_COUNT || !s_cmd_queue) {
        return false;
    }
    return xQueueSend(s_cmd_queue, &id, 0) == pdTRUE;
}

/* snprintf devolve o tamanho que TERIA sido escrito, entao acumular o
 * retorno cru estoura o offset se o buffer encher. Este helper mantem n
 * sempre dentro do buffer. */
static void json_append(char *buf, size_t buf_len, size_t *n, const char *fmt, ...)
{
    if (*n >= buf_len) {
        return;
    }
    va_list args;
    va_start(args, fmt);
    const int written = vsnprintf(buf + *n, buf_len - *n, fmt, args);
    va_end(args);

    if (written > 0) {
        *n += (size_t)written;
        if (*n >= buf_len) {
            *n = buf_len - 1;
        }
    }
}

void objects_status_json(char *buf, size_t buf_len)
{
    const int64_t t = now_us();
    size_t n = 0;

    if (buf_len == 0) {
        return;
    }

    json_append(buf, buf_len, &n, "{\"objects\":[");

    for (int id = OBJ_FAN; id <= OBJ_COUNT; id++) {
        bool on, busy;

        if (id == OBJ_SPEAKER) {
            on = busy = audio_player_is_playing();
        } else if (id == OBJ_BOARD) {
            on = busy = heart_is_beating();
        } else if (id == OBJ_CD) {
            on   = false;                 /* momentaneo: nunca fica "ligado" */
            busy = t < s_obj[id].busy_until;
        } else {
            on   = s_obj[id].on;
            busy = false;
        }

        json_append(buf, buf_len, &n,
                    "%s{\"id\":%d,\"on\":%s,\"busy\":%s}",
                    (id > OBJ_FAN) ? "," : "",
                    id,
                    on ? "true" : "false",
                    busy ? "true" : "false");
    }

    json_append(buf, buf_len, &n, "]}");
}
