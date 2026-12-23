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

esp_err_t wifi_ap_start(bool keep_sta)
{
    if (!s_ap_netif_created) {
        return ESP_ERR_INVALID_STATE;
    }


    size_t ssid_len = strlen(WIFI_AP_SSID);
    size_t password_len = strlen(WIFI_AP_PASSWORD);

    if (ssid_len == 0 || ssid_len > 32 || password_len < 8 ||
        password_len > 63) {
      ESP_LOGE(TAG, "Longueur SSID ou mot de passe AP invalide");
      return ESP_ERR_INVALID_ARG;
    }
    
    wifi_config_t ap_config = {0};
    memcpy(ap_config.ap.ssid, WIFI_AP_SSID, ssid_len);
    memcpy(ap_config.ap.password, WIFI_AP_PASSWORD, password_len);

    ap_config.ap.ssid_len = ssid_len;
    ap_config.ap.max_connection = 4;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;

    esp_err_t err =
        esp_wifi_set_mode(keep_sta ? WIFI_MODE_APSTA : WIFI_MODE_AP);
    if (err != ESP_OK) {
      return err;
    }

return esp_wifi_set_config(WIFI_IF_AP, &ap_config);
}    
    
 
