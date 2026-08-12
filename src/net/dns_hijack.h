/*
 * Servidor DNS minimo que responde qualquer consulta A com o IP do proprio
 * ESP32. E' o que faz o celular cair no portal ao tentar abrir qualquer
 * dominio, e o gatilho da deteccao de captive portal no Android.
 */
#pragma once

#include "esp_err.h"

esp_err_t dns_hijack_start(void);
