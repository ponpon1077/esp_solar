#include "nvs_flash.h"
#include "esp_err.h"
#include "esp_log.h"

#include "wifi_event_context.h"
#include "littlefs_web.h"
#include "webserver.h"
#include "wifi_sta.h"

static const char *TAG = "main";

void app_main(void)
{

  // creation de la structure wifi_event_context_t qui permet de relier
  // wifi_web_handler e=avec wifi_scan

  wifi_event_context_t wifi_ctx={0};

  esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    ESP_ERROR_CHECK(wifi_sta_start(&wifi_ctx));
    ESP_ERROR_CHECK(littlefs_web_mount());
    ESP_ERROR_CHECK(webserver_start(&wifi_ctx));

    ESP_LOGI(TAG, "Ouvre l'adresse IP affichée par le module dans le navigateur");
}
