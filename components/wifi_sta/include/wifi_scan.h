#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define WIFI_STA_MAX_SCAN_RESULTS 20

typedef struct {
    char ssid[33];
    int8_t rssi;
} wifi_scan_network_t;


esp_err_t wifi_scan_networks(wifi_scan_network_t *networks,
                                 size_t max_networks, size_t *network_count);
