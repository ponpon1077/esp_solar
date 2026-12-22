#pragma once
#include "esp_err.h"
#include "wifi_event_context.h"

esp_err_t webserver_start(wifi_event_context_t *ctx);
