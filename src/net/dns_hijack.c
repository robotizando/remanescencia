#include "net/dns_hijack.h"

#include <errno.h>
#include <string.h>

#include "app_config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

static const char *TAG = "dns";

#define DNS_PORT        53
#define DNS_BUF_SIZE    512
#define DNS_HEADER_LEN  12

#define DNS_QTYPE_A     1
#define DNS_CLASS_IN    1

#define FLAG_QR         0x8000  /* e' resposta          */
#define FLAG_AA         0x0400  /* resposta autoritativa */
#define FLAG_RD         0x0100  /* recursao desejada     */
#define FLAG_RA         0x0080  /* recursao disponivel   */

static inline uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

static inline void wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFF);
}

/* Avanca sobre o QNAME e devolve o offset logo depois dele, ou -1 se o
 * pacote estiver truncado/malformado. */
static int skip_qname(const uint8_t *buf, int len, int offset)
{
    while (offset < len) {
        const uint8_t label_len = buf[offset];

        if (label_len == 0) {
            return offset + 1;
        }
        if ((label_len & 0xC0) == 0xC0) {   /* ponteiro de compressao */
            return offset + 2;
        }
        offset += 1 + label_len;
    }
    return -1;
}

/* Converte o QNAME em texto legivel, so' para o log. */
static void qname_to_str(const uint8_t *buf, int len, int offset, char *out, size_t out_len)
{
    size_t w = 0;
    while (offset < len && buf[offset] != 0 && w + 1 < out_len) {
        const uint8_t label_len = buf[offset];
        if ((label_len & 0xC0) == 0xC0) {
            break;
        }
        offset++;
        for (int i = 0; i < label_len && offset < len && w + 1 < out_len; i++, offset++) {
            out[w++] = (char)buf[offset];
        }
        if (buf[offset] != 0 && w + 1 < out_len) {
            out[w++] = '.';
        }
    }
    out[w] = '\0';
}

/* Monta a resposta em cima da propria consulta. Devolve o tamanho a
 * enviar, ou 0 se o pacote deve ser descartado. */
static int build_response(uint8_t *buf, int len)
{
    if (len < DNS_HEADER_LEN) {
        return 0;
    }

    const uint16_t flags = rd16(buf + 2);
    if (flags & FLAG_QR) {
        return 0;   /* ja' e' uma resposta, nao e' pra gente */
    }
    if (rd16(buf + 4) != 1) {
        return 0;   /* so' tratamos consultas de uma pergunta */
    }

    const int after_qname = skip_qname(buf, len, DNS_HEADER_LEN);
    if (after_qname < 0 || after_qname + 4 > len) {
        return 0;
    }

    const uint16_t qtype  = rd16(buf + after_qname);
    const uint16_t qclass = rd16(buf + after_qname + 2);
    const int question_end = after_qname + 4;

    if (esp_log_level_get(TAG) >= ESP_LOG_DEBUG) {
        char name[128];
        qname_to_str(buf, len, DNS_HEADER_LEN, name, sizeof(name));
        ESP_LOGD(TAG, "consulta tipo %u: %s", qtype, name);
    }

    /* Cabecalho da resposta: autoritativa, mantendo o RD do cliente. */
    wr16(buf + 2, FLAG_QR | FLAG_AA | FLAG_RA | (flags & FLAG_RD));
    wr16(buf + 6, 0);   /* ANCOUNT - ajustado abaixo */
    wr16(buf + 8, 0);   /* NSCOUNT */
    wr16(buf + 10, 0);  /* ARCOUNT */

    /* Para AAAA e afins respondemos sem answer nenhuma. Devolver um
     * registro A para consulta AAAA quebra a deteccao de portal no iOS. */
    if (qtype != DNS_QTYPE_A || qclass != DNS_CLASS_IN) {
        return question_end;
    }

    if (question_end + 16 > DNS_BUF_SIZE) {
        return question_end;
    }

    uint8_t *a = buf + question_end;
    a[0] = 0xC0;                        /* ponteiro para o QNAME (offset 12) */
    a[1] = 0x0C;
    wr16(a + 2, DNS_QTYPE_A);
    wr16(a + 4, DNS_CLASS_IN);
    /* TTL 0: o celular reconsulta sempre, entao a deteccao de captive
     * portal continua funcionando depois que ele ja' esteve na rede. */
    memset(a + 6, 0, 4);
    wr16(a + 10, 4);
    /* memcpy e nao cast para uint32_t*: o offset da answer depende do
     * tamanho do QNAME, entao o endereco nao e' necessariamente alinhado. */
    const uint32_t ip = ipaddr_addr(AP_IP_ADDR);
    memcpy(a + 12, &ip, sizeof(ip));

    wr16(buf + 6, 1);   /* ANCOUNT = 1 */
    return question_end + 16;
}

static void dns_task(void *arg)
{
    (void)arg;
    uint8_t buf[DNS_BUF_SIZE];

    while (1) {
        const int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (sock < 0) {
            ESP_LOGE(TAG, "socket() falhou (errno %d)", errno);
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        struct sockaddr_in addr = {
            .sin_family      = AF_INET,
            .sin_port        = htons(DNS_PORT),
            .sin_addr.s_addr = htonl(INADDR_ANY),
        };

        if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
            ESP_LOGE(TAG, "bind na porta %d falhou (errno %d)", DNS_PORT, errno);
            close(sock);
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        ESP_LOGI(TAG, "sequestro de DNS ativo: tudo aponta para %s", AP_IP_ADDR);

        while (1) {
            struct sockaddr_storage from;
            socklen_t from_len = sizeof(from);

            const int len = recvfrom(sock, buf, sizeof(buf), 0,
                                     (struct sockaddr *)&from, &from_len);
            if (len < 0) {
                ESP_LOGW(TAG, "recvfrom falhou (errno %d), reabrindo socket", errno);
                break;
            }

            const int reply_len = build_response(buf, len);
            if (reply_len > 0) {
                sendto(sock, buf, reply_len, 0, (struct sockaddr *)&from, from_len);
            }
        }

        close(sock);
    }
}

esp_err_t dns_hijack_start(void)
{
    if (xTaskCreate(dns_task, "dns_hijack", 4096, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
