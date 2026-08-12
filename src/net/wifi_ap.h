/*
 * SoftAP standalone (sem internet) + servidor DHCP embarcado do esp_netif.
 */
#pragma once

#include "esp_err.h"

esp_err_t wifi_ap_start(void);
