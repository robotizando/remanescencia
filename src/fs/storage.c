#include "fs/storage.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "app_config.h"
#include "esp_littlefs.h"
#include "esp_log.h"

static const char *TAG = "storage";

#define PATH_MAX_LEN   192
#define CHUNK_SIZE     4096

static bool s_mounted;

esp_err_t storage_mount(void)
{
    esp_vfs_littlefs_conf_t conf = {
        .base_path              = STORAGE_MOUNT_POINT,
        .partition_label        = STORAGE_PARTITION_LABEL,
        .format_if_mount_failed = false,
        .dont_mount             = false,
    };

    esp_err_t err = esp_vfs_littlefs_register(&conf);
    if (err != ESP_OK) {
        /* Sem site o firmware ainda sobe: os objetos continuam funcionando
         * e o log diz exatamente o que fazer. */
        ESP_LOGE(TAG, "falha ao montar LittleFS (%s)", esp_err_to_name(err));
        ESP_LOGE(TAG, "rode: tools/build_data.sh && pio run -t uploadfs");
        return err;
    }

    size_t total = 0, used = 0;
    if (esp_littlefs_info(STORAGE_PARTITION_LABEL, &total, &used) == ESP_OK) {
        ESP_LOGI(TAG, "LittleFS montado em %s: %u KB usados de %u KB",
                 STORAGE_MOUNT_POINT, (unsigned)(used / 1024), (unsigned)(total / 1024));
    }

    s_mounted = true;
    return ESP_OK;
}

static const char *mime_type_of(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (!dot) {
        return "application/octet-stream";
    }

    if (!strcmp(dot, ".html")) return "text/html; charset=utf-8";
    if (!strcmp(dot, ".css"))  return "text/css";
    if (!strcmp(dot, ".js"))   return "application/javascript";
    if (!strcmp(dot, ".json")) return "application/json";
    if (!strcmp(dot, ".webp")) return "image/webp";
    if (!strcmp(dot, ".png"))  return "image/png";
    if (!strcmp(dot, ".jpg") || !strcmp(dot, ".jpeg")) return "image/jpeg";
    if (!strcmp(dot, ".svg"))  return "image/svg+xml";
    if (!strcmp(dot, ".ico"))  return "image/x-icon";
    if (!strcmp(dot, ".woff2")) return "font/woff2";
    if (!strcmp(dot, ".ttf"))  return "font/ttf";
    if (!strcmp(dot, ".wav"))  return "audio/wav";

    return "application/octet-stream";
}

/* Imagens, fontes e audio nao mudam; HTML/CSS/JS sao revalidados sempre
 * para nao precisar limpar cache do celular ao editar o site. */
static const char *cache_policy_of(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (dot && (!strcmp(dot, ".webp") || !strcmp(dot, ".png") ||
                !strcmp(dot, ".jpg")  || !strcmp(dot, ".jpeg") ||
                !strcmp(dot, ".woff2") || !strcmp(dot, ".ttf") ||
                !strcmp(dot, ".wav"))) {
        return "public, max-age=86400";
    }
    return "no-cache";
}

/* Mandar conteudo comprimido para quem nao pediu e' violacao de HTTP, e na
 * pratica quebra clientes limitados - o navegador de captive portal do
 * Android, por exemplo, trata os bytes como download. */
static bool client_accepts_gzip(httpd_req_t *req)
{
    char encoding[128] = {0};

    const esp_err_t err = httpd_req_get_hdr_value_str(req, "Accept-Encoding",
                                                      encoding, sizeof(encoding));
    /* TRUNC ainda preenche o buffer, e "gzip" costuma vir no comeco da lista. */
    if (err != ESP_OK && err != ESP_ERR_HTTPD_RESULT_TRUNC) {
        return false;
    }
    return strstr(encoding, "gzip") != NULL;
}

esp_err_t storage_send_file(httpd_req_t *req, const char *rel_path)
{
    if (!s_mounted) {
        return ESP_ERR_NOT_FOUND;
    }

    /* O caminho vem da URL: barra path traversal antes de tocar no disco. */
    if (strstr(rel_path, "..") || rel_path[0] != '/') {
        return ESP_ERR_INVALID_ARG;
    }

    char path[PATH_MAX_LEN];
    const int len = snprintf(path, sizeof(path), "%s%s", STORAGE_MOUNT_POINT, rel_path);
    if (len < 0 || len >= (int)sizeof(path)) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Tipo e cache saem SEMPRE do caminho real, nunca do ".gz": derivar o
     * MIME do nome comprimido devolvia application/octet-stream para toda
     * pagina, e o Android abria o gerenciador de arquivos em vez do site. */
    const char *mime  = mime_type_of(path);
    const char *cache = cache_policy_of(path);

    bool gzipped = false;
    FILE *f = NULL;

    if (client_accepts_gzip(req)) {
        char gz_path[PATH_MAX_LEN];
        const int gz_len = snprintf(gz_path, sizeof(gz_path), "%s.gz", path);
        if (gz_len > 0 && gz_len < (int)sizeof(gz_path)) {
            f = fopen(gz_path, "rb");
            gzipped = (f != NULL);
        }
    }
    if (!f) {
        f = fopen(path, "rb");
    }
    if (!f) {
        ESP_LOGD(TAG, "nao encontrado: %s", path);
        return ESP_ERR_NOT_FOUND;
    }

    httpd_resp_set_type(req, mime);
    httpd_resp_set_hdr(req, "Cache-Control", cache);
    httpd_resp_set_hdr(req, "Vary", "Accept-Encoding");
    if (gzipped) {
        httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    }

    char *buf = malloc(CHUNK_SIZE);
    if (!buf) {
        fclose(f);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "sem memoria");
        return ESP_FAIL;
    }

    esp_err_t result = ESP_OK;
    size_t read_bytes;
    do {
        read_bytes = fread(buf, 1, CHUNK_SIZE, f);
        if (read_bytes > 0 && httpd_resp_send_chunk(req, buf, read_bytes) != ESP_OK) {
            /* Celular fechou a conexao no meio do download. */
            ESP_LOGD(TAG, "envio interrompido: %s", path);
            result = ESP_FAIL;
            break;
        }
    } while (read_bytes == CHUNK_SIZE);

    free(buf);
    fclose(f);

    if (result == ESP_OK) {
        httpd_resp_send_chunk(req, NULL, 0);   /* fecha o chunked */
    }
    return result;
}
