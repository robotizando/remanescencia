#include "objects/relay.h"

#include "app_config.h"
#include "esp_log.h"

static const char *TAG = "relay";

static const gpio_num_t s_pins[RELAY_COUNT] = {
    [RELAY_FAN]   = PIN_RELAY_FAN,
    [RELAY_LAMP]  = PIN_RELAY_LAMP,
    [RELAY_SMOKE] = PIN_RELAY_SMOKE,
    [RELAY_CD]    = PIN_RELAY_CD,
};

static bool s_state[RELAY_COUNT];

#define LEVEL_ON   (RELAY_ACTIVE_LEVEL)
#define LEVEL_OFF  (!RELAY_ACTIVE_LEVEL)

void relay_init(void)
{
    for (int i = 0; i < RELAY_COUNT; i++) {
        /* A ordem importa: escrever o nivel inativo ANTES de virar saida,
         * senao o pino sai do reset em 0 e da um clique no rele. */
        gpio_set_level(s_pins[i], LEVEL_OFF);

        gpio_config_t cfg = {
            .pin_bit_mask = 1ULL << s_pins[i],
            .mode         = GPIO_MODE_OUTPUT,
            .pull_up_en   = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type    = GPIO_INTR_DISABLE,
        };
        gpio_config(&cfg);

        gpio_set_level(s_pins[i], LEVEL_OFF);
        s_state[i] = false;
    }

    ESP_LOGI(TAG, "4 reles inicializados (nivel ativo = %d)", RELAY_ACTIVE_LEVEL);
}

void relay_set(relay_id_t id, bool energized)
{
    if (id >= RELAY_COUNT) {
        return;
    }
    s_state[id] = energized;
    gpio_set_level(s_pins[id], energized ? LEVEL_ON : LEVEL_OFF);
}

bool relay_get(relay_id_t id)
{
    return (id < RELAY_COUNT) ? s_state[id] : false;
}
