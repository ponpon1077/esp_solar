#include "wifi_ap.h"

#include <string.h>
#include <stdio.h>
#include <stdbool.h>

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"

#ifndef WIFI_AP_SSID
#error "Définir WIFI_AP_SSID dans main/CMakeLists.txt"
#endif

#ifndef WIFI_AP_PASSWORD
#error "Définir WIFI_AP_PASSWORD dans main/CMakeLists.txt"
#endif

static const char *TAG = "wifi_ap";
static bool s_ap_netif_created;

esp_err_t wifi_ap_init(void)
{
    if (s_ap_netif_created) {
        return ESP_OK;
    }

    if (esp_netif_create_default_wifi_ap() == NULL) {
        return ESP_FAIL;
    }

    s_ap_netif_created = true;
    return ESP_OK;
}

esp_err_t wifi_ap_start(void)
{
    if (!s_ap_netif_created) {
        return ESP_ERR_INVALID_STATE;
    }

    wifi_config_t ap_config = {0};

    snprintf((char *)ap_config.ap.ssid,
             sizeof(ap_config.ap.ssid), "%s", WIFI_AP_SSID);
    snprintf((char *)ap_config.ap.password,
             sizeof(ap_config.ap.password), "%s", WIFI_AP_PASSWORD);

    ap_config.ap.ssid_len = strlen(WIFI_AP_SSID);
    ap_config.ap.max_connection = 4;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;

    esp_err_t err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err != ESP_OK) {
        return err;
    }

    size_t password_len = strlen(WIFI_AP_PASSWORD);

    if (password_len < 8 || password_len > 63) {
      ESP_LOGE(TAG, "Le mot de passe AP doit contenir entre 8 et 63 caractères");
      return ESP_ERR_INVALID_ARG;
    }

    err = esp_wifi_set_config(WIFI_IF_AP, &ap_config);
    if (err != ESP_OK) {
        return err;
    }


    ESP_LOGI(TAG, "Point d’accès configuré : %s", WIFI_AP_SSID);
    return ESP_OK;
    
}
