#include "objects/heart.h"

#include "app_config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"

static const char *TAG = "heart";

static led_strip_handle_t s_strip;
static TaskHandle_t       s_task;
static volatile bool      s_beating;

/* ------------------------------------------------------------------ */
/* Desenho da batida                                                   */
/* ------------------------------------------------------------------ */

/*
 * O ciclo e' descrito em milesimos, nao em milissegundos, para
 * HEART_PERIOD_MS continuar sendo o unico controle de velocidade.
 *
 *   |/\        sistole ("lub")
 *   |  \   /\  diastole ("dub"), menor
 *   |___\_/__\________________  repouso ate' o fim do ciclo
 *   0   200  480              1000
 */
#define LUB_TOPO    60
#define LUB_FIM    200
#define DUB_INICIO 260
#define DUB_TOPO   320
#define DUB_FIM    480
#define DUB_NIVEL  150   /* a segunda batida e' mais fraca (0-255) */

/* Rampa linear de "de" ate' "para" enquanto p anda de p0 ate' p1. */
static int rampa(int p, int p0, int p1, int de, int para)
{
    return de + ((para - de) * (p - p0)) / (p1 - p0);
}

/* Nivel bruto (0-255) da batida na posicao p do ciclo (0-999). */
static int perfil(int p)
{
    if (p < LUB_TOPO)   return rampa(p, 0, LUB_TOPO, 0, 255);
    if (p < LUB_FIM)    return rampa(p, LUB_TOPO, LUB_FIM, 255, 0);
    if (p < DUB_INICIO) return 0;
    if (p < DUB_TOPO)   return rampa(p, DUB_INICIO, DUB_TOPO, 0, DUB_NIVEL);
    if (p < DUB_FIM)    return rampa(p, DUB_TOPO, DUB_FIM, DUB_NIVEL, 0);
    return 0;
}

/* O olho enxerga luz de forma nao-linear: sem essa curva a rampa parece
 * um degrau aceso, e nao uma batida subindo. */
static uint8_t vermelho(int nivel)
{
    return (uint8_t)((nivel * nivel * HEART_MAX_BRIGHT) / (255 * 255));
}

static void pinta(int nivel)
{
    led_strip_set_pixel(s_strip, 0, vermelho(nivel), 0, 0);
    led_strip_refresh(s_strip);
}

/* ------------------------------------------------------------------ */
/* Task da animacao                                                    */
/* ------------------------------------------------------------------ */

static void heart_task(void *arg)
{
    (void)arg;

    while (1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        ESP_LOGI(TAG, "coracao: %d batidas", HEART_BEATS);

        TickType_t last_wake = xTaskGetTickCount();
        const int total_ms = HEART_BEATS * HEART_PERIOD_MS;

        for (int t = 0; t < total_ms; t += HEART_FRAME_MS) {
            const int p = ((t % HEART_PERIOD_MS) * 1000) / HEART_PERIOD_MS;
            pinta(perfil(p));
            vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(HEART_FRAME_MS));
        }

        /* Terminou a rajada: o objeto volta a ficar apagado. */
        pinta(0);
        s_beating = false;
    }
}

/* ------------------------------------------------------------------ */
/* API publica                                                         */
/* ------------------------------------------------------------------ */

esp_err_t heart_init(void)
{
    const led_strip_config_t strip_cfg = {
        .strip_gpio_num         = PIN_RGB_LED,
        .max_leds               = 1,
        .led_model              = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
    };

    /* 10 MHz de resolucao e' o padrao do componente e ja' da' folga de
     * sobra para os pulsos de ~0,4 us do WS2812. Sem DMA: e' um LED so'. */
    const led_strip_rmt_config_t rmt_cfg = {
        .clk_src       = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
    };

    esp_err_t err = led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &s_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "led_strip no GPIO %d falhou: %s", PIN_RGB_LED, esp_err_to_name(err));
        return err;
    }

    led_strip_clear(s_strip);

    if (xTaskCreate(heart_task, "heart", 2048, NULL, 4, &s_task) != pdPASS) {
        led_strip_del(s_strip);
        s_strip = NULL;
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "coracao no GPIO %d, apagado", PIN_RGB_LED);
    return ESP_OK;
}

void heart_beat(void)
{
    if (!s_task || s_beating) {
        return;
    }
    /* Marcado aqui, e nao dentro da task: entre o notify e a task acordar
     * cabe outro acionamento, que dispararia uma segunda rajada em fila. */
    s_beating = true;
    xTaskNotifyGive(s_task);
}

bool heart_is_beating(void)
{
    return s_beating;
}
