#include "littlefs_web.h"

#include "esp_log.h"
#include "esp_littlefs.h"

static const char *TAG = "littlefs_web";

esp_err_t littlefs_web_mount(void)
{
    esp_vfs_littlefs_conf_t config = {
        .base_path = "/littlefs",
        .partition_label = "storage",
        .format_if_mount_failed = false,
        .dont_mount = false,
    };

    esp_err_t err = esp_vfs_littlefs_register(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Montage LittleFS impossible : %s",
                 esp_err_to_name(err));
        return err;
    }

    size_t total = 0;
    size_t used = 0;
    err = esp_littlefs_info("storage", &total, &used);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "LittleFS : %u / %u octets utilisés",
                 (unsigned)used, (unsigned)total);
    }
    return err;
}

