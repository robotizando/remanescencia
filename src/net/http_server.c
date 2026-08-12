#include "net/http_server.h"

#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "fs/storage.h"
#include "objects/objects.h"

static const char *TAG = "http";

static httpd_handle_t s_server;

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static esp_err_t redirect_to_portal(httpd_req_t *req)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", PORTAL_URL);
    /* Nao guardar o redirect: se o celular cachear, ele nunca mais
     * consulta e a deteccao de portal para de funcionar. */
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

/* Copia o caminho da URL sem a query string. */
static void path_without_query(const httpd_req_t *req, char *out, size_t out_len)
{
    const char *q = strchr(req->uri, '?');
    size_t len = q ? (size_t)(q - req->uri) : strlen(req->uri);

    if (len >= out_len) {
        len = out_len - 1;
    }
    memcpy(out, req->uri, len);
    out[len] = '\0';
}

/* ------------------------------------------------------------------ */
/* Sondas de deteccao de captive portal                                */
/* ------------------------------------------------------------------ */

/* Android, Windows e Firefox: o 302 e' justamente o que dispara o aviso
 * "Fazer login na rede". Responder 204 faria o sistema achar que ha'
 * internet e nenhum portal apareceria. */
static esp_err_t probe_redirect_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "sonda de portal: %s -> redirecionando", req->uri);
    return redirect_to_portal(req);
}

/* iOS e macOS: a janelinha (Captive Network Assistant) abre o conteudo que
 * vier na resposta. Entregar o index direto faz o site aparecer de cara,
 * em vez de mais um salto de redirecionamento. */
static esp_err_t probe_ios_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "sonda iOS: %s -> servindo o portal", req->uri);
    if (storage_send_file(req, "/index.html") != ESP_OK) {
        return redirect_to_portal(req);
    }
    return ESP_OK;
}

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */

/* Se o cliente mandou corpo e a gente nao ler, a conexao fica dessincronizada
 * e a proxima requisicao nesse socket vem quebrada. O nosso <form> nao tem
 * campos, mas a API fica exposta para qualquer cliente na rede. */
static void drain_body(httpd_req_t *req)
{
    char lixo[64];
    int restante = req->content_len;

    while (restante > 0) {
        const int lido = httpd_req_recv(req, lixo,
                                        (restante < (int)sizeof(lixo)) ? restante : (int)sizeof(lixo));
        if (lido <= 0) {
            break;
        }
        restante -= lido;
    }
}

static esp_err_t api_trigger_handler(httpd_req_t *req)
{
    char query[128] = {0};
    char value[64]  = {0};

    drain_body(req);

    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "id", value, sizeof(value)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "falta o parametro id");
        return ESP_FAIL;
    }

    const int id = atoi(value);
    if (!objects_trigger(id)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "objeto invalido");
        return ESP_FAIL;
    }

    /* Caminho sem JavaScript: o <form> manda &redirect=/obj/N.html e a
     * gente devolve o usuario para a pagina do objeto. */
    char redirect[64] = {0};
    if (httpd_query_key_value(query, "redirect", redirect, sizeof(redirect)) == ESP_OK &&
        redirect[0] == '/') {
        httpd_resp_set_status(req, "303 See Other");
        httpd_resp_set_hdr(req, "Location", redirect);
        httpd_resp_send(req, NULL, 0);
        return ESP_OK;
    }

    char json[256];
    objects_status_json(json, sizeof(json));
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_sendstr(req, json);
    return ESP_OK;
}

static esp_err_t api_status_handler(httpd_req_t *req)
{
    char json[256];
    objects_status_json(json, sizeof(json));

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_sendstr(req, json);
    return ESP_OK;
}

/* ------------------------------------------------------------------ */
/* Conteudo estatico                                                   */
/* ------------------------------------------------------------------ */

static esp_err_t root_handler(httpd_req_t *req)
{
    if (storage_send_file(req, "/index.html") != ESP_OK) {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        httpd_resp_sendstr(req,
            "<h1>Remanescencia</h1><p>O sistema de arquivos nao foi gravado.<br>"
            "Rode <code>tools/build_data.sh</code> e <code>pio run -t uploadfs</code>.</p>");
        return ESP_OK;
    }
    return ESP_OK;
}

/* Qualquer outra coisa: tenta servir do LittleFS; se nao existir, o
 * visitante provavelmente digitou um endereco qualquer, entao cai no
 * portal em vez de tomar um 404. */
static esp_err_t static_handler(httpd_req_t *req)
{
    char path[128];
    path_without_query(req, path, sizeof(path));

    if (storage_send_file(req, path) == ESP_OK) {
        return ESP_OK;
    }
    ESP_LOGD(TAG, "sem arquivo para %s, mandando para o portal", path);
    return redirect_to_portal(req);
}

static esp_err_t not_found_handler(httpd_req_t *req, httpd_err_code_t err)
{
    (void)err;
    return redirect_to_portal(req);
}

/* ------------------------------------------------------------------ */
/* Registro                                                            */
/* ------------------------------------------------------------------ */

/* A ordem importa: o esp_http_server usa o primeiro handler que casar, e o
 * curinga casa com tudo - por isso ele fica por ultimo. */
static const httpd_uri_t s_routes[] = {
    { .uri = "/",                          .method = HTTP_GET,  .handler = root_handler },
    { .uri = "/api/trigger",               .method = HTTP_POST, .handler = api_trigger_handler },
    { .uri = "/api/trigger",               .method = HTTP_GET,  .handler = api_trigger_handler },
    { .uri = "/api/status",                .method = HTTP_GET,  .handler = api_status_handler },

    /* iOS / macOS */
    { .uri = "/hotspot-detect.html",       .method = HTTP_GET,  .handler = probe_ios_handler },
    { .uri = "/library/test/success.html", .method = HTTP_GET,  .handler = probe_ios_handler },

    /* Android */
    { .uri = "/generate_204",              .method = HTTP_GET,  .handler = probe_redirect_handler },
    { .uri = "/gen_204",                   .method = HTTP_GET,  .handler = probe_redirect_handler },

    /* Windows */
    { .uri = "/connecttest.txt",           .method = HTTP_GET,  .handler = probe_redirect_handler },
    { .uri = "/ncsi.txt",                  .method = HTTP_GET,  .handler = probe_redirect_handler },
    { .uri = "/redirect",                  .method = HTTP_GET,  .handler = probe_redirect_handler },

    /* Firefox / KDE / outros */
    { .uri = "/canonical.html",            .method = HTTP_GET,  .handler = probe_redirect_handler },
    { .uri = "/success.txt",               .method = HTTP_GET,  .handler = probe_redirect_handler },

    /* Curinga - sempre por ultimo */
    { .uri = "/*",                         .method = HTTP_GET,  .handler = static_handler },
};

esp_err_t http_server_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn     = httpd_uri_match_wildcard;
    config.max_uri_handlers = sizeof(s_routes) / sizeof(s_routes[0]);
    config.max_open_sockets = 7;
    config.lru_purge_enable = true;    /* derruba a conexao mais velha em vez de recusar */
    config.stack_size       = 6144;
    config.recv_wait_timeout = 10;
    config.send_wait_timeout = 10;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start falhou: %s", esp_err_to_name(err));
        return err;
    }

    for (size_t i = 0; i < sizeof(s_routes) / sizeof(s_routes[0]); i++) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(s_server, &s_routes[i]));
    }
    ESP_ERROR_CHECK(httpd_register_err_handler(s_server, HTTPD_404_NOT_FOUND, not_found_handler));

    ESP_LOGI(TAG, "webserver no ar em %s", PORTAL_URL);
    return ESP_OK;
}
