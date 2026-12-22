#include "wifi_sta.h"
#include "wifi_ap.h"
#include "wifi_event_context.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#include "nvs.h"
#include "nvs_flash.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#define WIFI_SSID_MAX_LEN     33
#define WIFI_PASSWORD_MAX_LEN 65

/*#ifndef WIFI_SSID
#error "Definir WIFI_SSID dans main/CMakeLists.txt"
#endif

#ifndef WIFI_PASSWORD
#error "Definir WIFI_PASSWORD dans main/CMakeLists.txt"
#endif

*/

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define WIFI_MAX_RETRY 10

static const char *TAG = "wifi_sta";
static EventGroupHandle_t s_wifi_events;
static int s_retry_count;

static esp_err_t wifi_credentials_load(char *ssid, size_t ssid_len,
                                       char *password, size_t password_len)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open("wifi_cfg", NVS_READONLY, &handle);
    if (err != ESP_OK) {
        return err; // Par exemple ESP_ERR_NVS_NOT_FOUND
    }

    size_t required = ssid_len;
    err = nvs_get_str(handle, "ssid", ssid, &required);

    if (err == ESP_OK) {
        required = password_len;
        err = nvs_get_str(handle, "password", password, &required);
    }

    nvs_close(handle);
    return err;
}

esp_err_t wifi_credentials_save(const char *ssid, const char *password)
{
    if (ssid == NULL || password == NULL ||
        strlen(ssid) == 0 || strlen(ssid) > 32 ||
        strlen(password) > 64) {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open("wifi_cfg", NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    err = nvs_set_str(handle, "ssid", ssid);
    if (err == ESP_OK) err = nvs_set_str(handle, "password", password);
    if (err == ESP_OK) err = nvs_commit(handle);

    nvs_close(handle);
    return err;
}

esp_err_t wifi_sta_get_info(char *ssid, size_t ssid_len,
                            int8_t *rssi, char *ip, size_t ip_len)
{
    if (ssid == NULL || ssid_len == 0 || rssi == NULL ||
        ip == NULL || ip_len == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    wifi_ap_record_t ap_info = {0};
    esp_err_t err = esp_wifi_sta_get_ap_info(&ap_info);
    if (err != ESP_OK) {
        return err;
    }

    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif == NULL) {
        return ESP_FAIL;
    }

    esp_netif_ip_info_t ip_info = {0};
    err = esp_netif_get_ip_info(netif, &ip_info);
    if (err != ESP_OK) {
        return err;
    }

    snprintf(ssid, ssid_len, "%s", (const char *)ap_info.ssid);
    *rssi = ap_info.rssi;

    int written = snprintf(ip, ip_len, IPSTR, IP2STR(&ip_info.ip));
    if (written < 0 || (size_t)written >= ip_len) {
        return ESP_ERR_INVALID_SIZE;
    }

    return ESP_OK;
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data) {
  wifi_event_context_t *ctx = arg;

  ESP_LOGI(TAG, "Événement reçu : base=%s, id=%" PRId32,
             event_base, event_id);

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
      if (ctx->connect_on_sta_start && !ctx->scan_in_progress) {
        ESP_LOGI(TAG, "STA_START : tentative de connexion");
        esp_wifi_connect();
        }
    } else if (event_base == WIFI_EVENT &&
               event_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *event =
            (wifi_event_sta_disconnected_t *)event_data;

        ESP_LOGW(TAG, "Déconnexion Wi-Fi, raison=%d",
                 event ? event->reason : -1);

        if (s_retry_count++ < WIFI_MAX_RETRY) {
            ESP_LOGI(TAG, "Nouvelle tentative (%d)", s_retry_count);
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(s_wifi_events, WIFI_FAIL_BIT);
        }
    } else if (event_base == IP_EVENT &&
               event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Adresse IP : " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_count = 0;
        xEventGroupSetBits(s_wifi_events, WIFI_CONNECTED_BIT);
    }
}




esp_err_t wifi_sta_start(wifi_event_context_t *ctx) {
  if (ctx == NULL) {
    return ESP_ERR_INVALID_ARG;
  }

  wifi_event_context_t  *s_wifi_ctx = ctx;


  s_wifi_events = xEventGroupCreate();
    if (s_wifi_events == NULL) {
        return ESP_ERR_NO_MEM;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    if (esp_netif_create_default_wifi_sta() == NULL) {
        return ESP_FAIL;
    }

    esp_err_t err = wifi_ap_init();
    if (err != ESP_OK) {
        return err;
    }

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_config));

    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, s_wifi_ctx));
    ESP_ERROR_CHECK(esp_event_handler_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, s_wifi_ctx));

    char ssid[WIFI_SSID_MAX_LEN] = {0};
    char password[WIFI_PASSWORD_MAX_LEN] = {0};

    esp_err_t cred_err =
        wifi_credentials_load(ssid, sizeof(ssid), password, sizeof(password));

    s_wifi_ctx->connect_on_sta_start = (cred_err == ESP_OK);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Aucun identifiant Wi-Fi enregistré; démarrage en AP");

        err = wifi_ap_start();  // Configure l'AP et passe en mode AP
        if (err != ESP_OK) {
            return err;
        }

        return esp_wifi_start(); // Démarre le pilote pour la première fois
    }

    wifi_config_t wifi_config = {0};
    size_t ssid_len = strlen(ssid);
    size_t password_len = strlen(password);

    if (ssid_len == 0 || ssid_len > sizeof(wifi_config.sta.ssid) ||
        password_len > sizeof(wifi_config.sta.password)) {
      //        return ESP_ERR_INVALID_ARG;
     ESP_LOGW(TAG, "Identifiants Wi-Fi invalides; démarrage en AP");

     err = wifi_ap_start();
     if (err != ESP_OK) {
       return err;
     }
     return esp_wifi_start(); 
    }

    memcpy(wifi_config.sta.ssid, ssid, ssid_len);
    memcpy(wifi_config.sta.password, password, password_len);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_events,
        WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
        pdFALSE,
        pdFALSE,
        pdMS_TO_TICKS(30000));

    if (bits & WIFI_CONNECTED_BIT) {
        return ESP_OK;
    }

    ESP_LOGW(TAG, "Connexion Wi-Fi impossible; basculement en AP");
    return wifi_ap_start(); // Le pilote tourne déjà : ne pas rappeler esp_wifi_start()
}
