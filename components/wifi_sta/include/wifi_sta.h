#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t wifi_sta_start(void);


esp_err_t wifi_sta_get_info(char *ssid, size_t ssid_len,
                            int8_t *rssi, char *ip, size_t ip_len);
