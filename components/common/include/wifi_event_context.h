#pragma once

#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"

#define WIFI_CTX_SSID_LEN     33
#define WIFI_CTX_PASSWORD_LEN 65

typedef struct {
    bool scan_in_progress;
    bool connect_on_sta_start;
    bool connect_in_progress;
    bool sta_reconnect_enabled;

    int retry_count;
    bool pending_credentials;
    char pending_ssid[WIFI_CTX_SSID_LEN];
    char pending_password[WIFI_CTX_PASSWORD_LEN];

    EventGroupHandle_t wifi_events;
    SemaphoreHandle_t mutex;
} wifi_event_context_t;


void set_connect_in_progress(wifi_event_context_t *, bool);
void set_scan_in_progress(wifi_event_context_t *, bool );
