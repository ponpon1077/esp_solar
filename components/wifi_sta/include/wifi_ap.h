#pragma once

#include "esp_err.h"
#include <stdbool.h>

esp_err_t wifi_ap_init(void);
esp_err_t wifi_ap_start(bool);
