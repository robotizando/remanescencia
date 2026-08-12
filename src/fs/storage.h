/*
 * LittleFS somente-leitura com o site estatico, e o envio de arquivos
 * pelo webserver (incluindo a variante .gz pre-comprimida).
 */
#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

esp_err_t storage_mount(void);

/* Envia STORAGE_MOUNT_POINT + rel_path. Se existir "<arquivo>.gz", manda
 * esse com Content-Encoding: gzip. Devolve ESP_ERR_NOT_FOUND se nao achar
 * (o chamador decide se redireciona para o portal ou responde 404). */
esp_err_t storage_send_file(httpd_req_t *req, const char *rel_path);
