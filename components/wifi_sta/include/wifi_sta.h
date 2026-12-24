#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "wifi_event_context.h"

#define WIFI_STA_MAX_SCAN_RESULTS 20


esp_err_t wifi_sta_start(wifi_event_context_t *ctx);


esp_err_t wifi_sta_get_info(char *ssid, size_t ssid_len,
                            int8_t *rssi, char *ip, size_t ip_len);


esp_err_t wifi_credentials_save(const char *ssid, const char *password);

esp_err_t wifi_sta_connect_saved(wifi_event_context_t *ctx,
                                 const char *ssid,
                                 const char *password);
