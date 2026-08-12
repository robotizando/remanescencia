/*
 * Webserver: site estatico do LittleFS, API de acionamento dos objetos e
 * as sondas de deteccao de captive portal do Android/iOS/Windows.
 */
#pragma once

#include "esp_err.h"

esp_err_t http_server_start(void);
