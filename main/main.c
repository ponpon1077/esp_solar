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
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    static wifi_event_context_t wifi_ctx = {0};
    wifi_ctx.wifi_events = xEventGroupCreate();
    wifi_ctx.mutex = xSemaphoreCreateMutex();

    if (wifi_ctx.wifi_events == NULL || wifi_ctx.mutex == NULL) {
        ESP_LOGE(TAG, "Impossible de créer les objets FreeRTOS Wi-Fi");
        return;
    }

    ESP_ERROR_CHECK(wifi_sta_start(&wifi_ctx));
    ESP_ERROR_CHECK(littlefs_web_mount());
    ESP_ERROR_CHECK(webserver_start(&wifi_ctx));

    ESP_LOGI(TAG, "Serveur web démarré");
}
