#include "net/wifi_ap.h"

#include <string.h>

#include "app_config.h"
#include "dhcpserver/dhcpserver.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "lwip/inet.h"

static const char *TAG = "wifi_ap";

/* Senha fora da faixa faz esp_wifi_set_config() devolver ESP_ERR_WIFI_PASSWORD,
 * e o ESP_ERROR_CHECK la' embaixo abortaria o boot - com a obra montada na
 * galeria. Melhor quebrar aqui, na compilacao. */
_Static_assert(sizeof(AP_PASSWORD) - 1 >= 8 && sizeof(AP_PASSWORD) - 1 <= 63,
               "AP_PASSWORD precisa ter de 8 a 63 caracteres (WPA2)");

/* O servidor DHCP guarda o PONTEIRO da URI (dhcpserver.c faz
 * `dhcps->dhcps_captiveportal_uri = opt_info`), entao isto precisa ter
 * tempo de vida estatico - nao pode ser buffer de pilha. */
static char s_portal_uri[] = PORTAL_URL;

static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    (void)arg;
    (void)base;

    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t *e = (wifi_event_ap_staconnected_t *)event_data;
        ESP_LOGI(TAG, "celular conectou: " MACSTR " (AID=%d)", MAC2STR(e->mac), e->aid);
    } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t *e = (wifi_event_ap_stadisconnected_t *)event_data;
        ESP_LOGI(TAG, "celular saiu: " MACSTR " (AID=%d, motivo=%d)",
                 MAC2STR(e->mac), e->aid, e->reason);
    }
}

/* IP fixo do AP. Roda antes do Wi-Fi subir, com o dhcps ainda parado. */
static void configure_ip(esp_netif_t *ap)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_netif_dhcps_stop(ap));

    esp_netif_ip_info_t ip_info = {
        .ip      = { .addr = ipaddr_addr(AP_IP_ADDR) },
        .gw      = { .addr = ipaddr_addr(AP_IP_ADDR) },
        .netmask = { .addr = ipaddr_addr(AP_NETMASK) },
    };
    ESP_ERROR_CHECK(esp_netif_set_ip_info(ap, &ip_info));
}

/* As opcoes de DHCP so' podem ser mexidas com o servidor parado, e o
 * servidor so' existe depois que o netif do AP subiu - por isso isto roda
 * depois do esp_wifi_start(), como no exemplo captive_portal do IDF. */
static void configure_dhcp_server(esp_netif_t *ap)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_netif_dhcps_stop(ap));

    /* Entrega o proprio ESP como servidor DNS - e' o que faz o sequestro
     * de DNS funcionar para qualquer dominio que o celular tentar. */
    uint8_t offer_dns = OFFER_DNS;
    ESP_ERROR_CHECK(esp_netif_dhcps_option(ap, ESP_NETIF_OP_SET,
                                           ESP_NETIF_DOMAIN_NAME_SERVER,
                                           &offer_dns, sizeof(offer_dns)));

    esp_netif_dns_info_t dns = {
        .ip = {
            .type = ESP_IPADDR_TYPE_V4,
            .u_addr.ip4.addr = ipaddr_addr(AP_IP_ADDR),
        },
    };
    ESP_ERROR_CHECK(esp_netif_set_dns_info(ap, ESP_NETIF_DNS_MAIN, &dns));

    /* Opcao 114 (RFC 8910): iOS e Android modernos abrem o portal a partir
     * daqui, sem depender do sequestro de DNS. */
    ESP_ERROR_CHECK(esp_netif_dhcps_option(ap, ESP_NETIF_OP_SET,
                                           ESP_NETIF_CAPTIVEPORTAL_URI,
                                           s_portal_uri, strlen(s_portal_uri)));

    ESP_ERROR_CHECK(esp_netif_dhcps_start(ap));
    ESP_LOGI(TAG, "DHCP server ativo, portal anunciado em %s", s_portal_uri);
}

esp_err_t wifi_ap_start(void)
{
    esp_netif_t *ap = esp_netif_create_default_wifi_ap();
    if (!ap) {
        return ESP_FAIL;
    }

    configure_ip(ap);

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                               &wifi_event_handler, NULL));

    wifi_config_t wifi_cfg = {
        .ap = {
            .ssid           = AP_SSID,
            .ssid_len       = strlen(AP_SSID),
            .password       = AP_PASSWORD,
            .channel        = AP_CHANNEL,
            .max_connection = AP_MAX_CONNECTIONS,
            /* Rede fechada. Ninguem digita a senha: o QR da plaquinha entrega
             * SSID e senha para a camera do celular. */
            .authmode        = WIFI_AUTH_WPA2_PSK,
            /* Sem TKIP. Zerado, o IDF anuncia TKIP+CCMP e o iOS troca um aviso
             * por outro, marcando a rede como "Seguranca fraca". */
            .pairwise_cipher = WIFI_CIPHER_TYPE_CCMP,
            /* PMF oferecido, nunca exigido: exigir deixa celular antigo de fora,
             * e nao da' para escolher o aparelho de quem visita. */
            .pmf_cfg         = { .capable = true, .required = false },
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    /* Sem power save: a instalacao e' alimentada da tomada e a resposta
     * precisa ser imediata quando alguem aperta o botao. */
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    /* So' agora o dhcps existe de fato e aceita as opcoes. */
    configure_dhcp_server(ap);

    ESP_LOGI(TAG, "AP '%s' no ar, WPA2-CCMP (canal %d, ate %d celulares) em %s",
             AP_SSID, AP_CHANNEL, AP_MAX_CONNECTIONS, AP_IP_ADDR);
    return ESP_OK;
}
