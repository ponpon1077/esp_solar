#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define WIFI_STA_MAX_SCAN_RESULTS 20

typedef struct {
    char ssid[33];
    int8_t rssi;
} wifi_sta_network_t;

esp_err_t wifi_sta_start(void);


esp_err_t wifi_sta_get_info(char *ssid, size_t ssid_len,
                            int8_t *rssi, char *ip, size_t ip_len);

esp_err_t wifi_sta_scan_networks(
    wifi_sta_network_t *networks,
    size_t max_networks,
    size_t *network_count);
