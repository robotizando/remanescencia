/*
 * Remanescencia
 * "Quando a tecnologia envelhece, o que sobra? Obsoleto para quem?"
 *
 * ESP32-S3 em AP standalone: entrega IP por DHCP, sequestra o DNS, abre o
 * portal sozinho no celular do visitante e aciona os 6 objetos aposentados.
 */

#include "app_config.h"
#include "audio/audio_player.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "fs/storage.h"
#include "net/dns_hijack.h"
#include "net/http_server.h"
#include "net/wifi_ap.h"
#include "nvs_flash.h"
#include "objects/objects.h"

static const char *TAG = "remanescencia";

static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void app_main(void)
{
    ESP_LOGI(TAG, "=== Remanescencia ===");

    init_nvs();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    /* Hardware primeiro: se a rede falhar, os objetos ainda respondem e o
     * log diz o que houve. Tambem garante que nenhum rele fique ligado
     * durante a subida do Wi-Fi. */
    ESP_ERROR_CHECK(objects_init());
    ESP_ERROR_CHECK(audio_player_init());

    /* Sem site o firmware continua de pe' (storage_mount ja' loga o erro). */
    storage_mount();

    ESP_ERROR_CHECK(wifi_ap_start());
    ESP_ERROR_CHECK(dns_hijack_start());
    ESP_ERROR_CHECK(http_server_start());

    ESP_LOGI(TAG, "pronto: conecte no Wi-Fi '%s' e abra %s", AP_SSID, PORTAL_URL);
}
