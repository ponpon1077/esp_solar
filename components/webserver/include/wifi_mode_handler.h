#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

esp_err_t wifi_mode_handler_register(httpd_handle_t server);
