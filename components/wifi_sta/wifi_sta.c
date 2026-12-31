#include "wifi_sta.h"
#include "wifi_ap.h"
#include "wifi_event_context.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <stdbool.h>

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


#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define WIFI_MAX_RETRY 10

static const char *TAG = "wifi_sta";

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

esp_err_t wifi_sta_connect_saved(wifi_event_context_t *ctx,
                                 const char *ssid,
                                 const char *password)
{
    if (ctx == NULL || ssid == NULL || password == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (ctx->wifi_events == NULL || ctx->mutex == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    const size_t ssid_len = strlen(ssid);
    const size_t password_len = strlen(password);

    if (ssid_len == 0 || ssid_len > 32 || password_len > 64) {
        return ESP_ERR_INVALID_ARG;
    }

    // Les réseaux ouverts acceptent un mot de passe vide.
    // Pour WPA/WPA2, vérifier aussi côté interface qu’il contient au
    // moins 8 caractères.

    esp_err_t err = wifi_credentials_save(ssid, password);
    if (err != ESP_OK) {
        return err;
    }

    wifi_config_t config = {0};
    memcpy(config.sta.ssid, ssid, ssid_len);
    memcpy(config.sta.password, password, password_len);

    // Conserver le point d’accès afin de garder l’accès au serveur web
    // pendant la tentative de connexion.
    err = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (err != ESP_OK) {
        return err;
    }

    xEventGroupClearBits(ctx->wifi_events, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);

    ctx->retry_count = 0;
    ctx->connect_on_sta_start = false;
    ctx->connect_in_progress = true;
    ctx->sta_reconnect_enabled = true;

    xSemaphoreGive(ctx->mutex);


    // Arrêter une tentative en cours avant d’en démarrer une nouvelle.
    (void)esp_wifi_disconnect();

    return esp_wifi_connect();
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

    size_t ap_ssid_len = 0;
    while (ap_ssid_len < sizeof(ap_info.ssid) &&
           ap_info.ssid[ap_ssid_len] != '\0') {
        ap_ssid_len++;
    }

    if (ap_ssid_len >= ssid_len) {
        return ESP_ERR_INVALID_SIZE;
    }

    memcpy(ssid, ap_info.ssid, ap_ssid_len);
    ssid[ap_ssid_len] = '\0';
    *rssi = ap_info.rssi;

    esp_netif_t *netif =
        esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif == NULL) {
        return ESP_FAIL;
    }

    esp_netif_ip_info_t ip_info = {0};
    err = esp_netif_get_ip_info(netif, &ip_info);
    if (err != ESP_OK) {
        return err;
    }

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
    bool should_connect = false;
    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) == pdTRUE) {
      should_connect = ctx->connect_on_sta_start && !ctx->scan_in_progress;
      xSemaphoreGive(ctx->mutex);
    }
    if (should_connect) {
      ESP_LOGI(TAG, "STA_START : tentative de connexion");
      esp_wifi_connect();
    }
  } else if (event_base == WIFI_EVENT &&
             event_id == WIFI_EVENT_STA_DISCONNECTED) {
    wifi_event_sta_disconnected_t *event = event_data;
    ESP_LOGW(TAG, "Déconnexion Wi-Fi, raison=%d", event ? event->reason : -1);

    bool connection_requested = false;
    bool should_retry = false;
    int retry_number = 0;
    
    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) == pdTRUE) {
      connection_requested =
          ctx->connect_on_sta_start || ctx->connect_in_progress;

      if (connection_requested && ctx->retry_count < WIFI_MAX_RETRY) {
        ctx->retry_count++;
        retry_number = ctx->retry_count;
        should_retry = true;
      }
    xSemaphoreGive(ctx->mutex);
    }

    if (!connection_requested) {
      ESP_LOGI(TAG, "Pas de connexion STA demandée; aucune nouvelle tentative");
      return;
    }
    if (should_retry) {
      ESP_LOGI(TAG, "Nouvelle tentative (%d/%d)", ctx->retry_count,
               WIFI_MAX_RETRY);
      esp_err_t err = esp_wifi_connect();
      if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_connect a échoué : %s", esp_err_to_name(err));
      }
    } else {
      ESP_LOGW(TAG, "Nombre maximal de tentatives atteint");
      xEventGroupSetBits(ctx->wifi_events, WIFI_FAIL_BIT);

      if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) == pdTRUE) {
        ctx->pending_credentials = false;
        ctx->pending_ssid[0] = '\0';
        ctx->pending_password[0] = '\0';
        ctx->connect_in_progress = false;
        xSemaphoreGive(ctx->mutex);
      }
    }
  } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) == pdTRUE) {
      ctx->retry_count = 0;
      ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
      ESP_LOGI(TAG, "Adresse IP : " IPSTR, IP2STR(&event->ip_info.ip));
      xSemaphoreGive(ctx->mutex);
    }

    xEventGroupSetBits(ctx->wifi_events, WIFI_CONNECTED_BIT);
    set_connect_in_progress(ctx, false);
  }
}


esp_err_t wifi_sta_start(wifi_event_context_t *ctx) {
  if (ctx == NULL) {
    return ESP_ERR_INVALID_ARG;
  }

  if (ctx->wifi_events == NULL || ctx->mutex == NULL) {
    return ESP_ERR_INVALID_STATE;
  }
  

  if (ctx->wifi_events == NULL || ctx->mutex== NULL) {
    return ESP_ERR_INVALID_STATE;
  }

  esp_err_t err = esp_netif_init();
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    return err;
  }

  err = esp_event_loop_create_default();
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    return err;
  }

  if (esp_netif_create_default_wifi_sta() == NULL) {
    return ESP_FAIL;
  }

  err = wifi_ap_init();
  if (err != ESP_OK) {
    return err;
  }

  wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
  err = esp_wifi_init(&init_config);
  if (err != ESP_OK) {
    return err;
  }

  err = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                   wifi_event_handler, ctx);
  if (err != ESP_OK) {
    return err;
  }

  err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                   wifi_event_handler, ctx);
  if (err != ESP_OK) {
    return err;
  }

  char ssid[WIFI_SSID_MAX_LEN] = {0};
  char password[WIFI_PASSWORD_MAX_LEN] = {0};

  esp_err_t cred_err =
      wifi_credentials_load(ssid, sizeof(ssid), password, sizeof(password));


  if (cred_err == ESP_OK) {
    wifi_config_t sta_config = {0};
    size_t ssid_len = strlen(ssid);
    size_t password_len = strlen(password);

    if (ssid_len == 0 || ssid_len > sizeof(sta_config.sta.ssid) ||
        password_len > sizeof(sta_config.sta.password)) {
      cred_err = ESP_ERR_INVALID_SIZE;
    } else {
      memcpy(sta_config.sta.ssid, ssid, ssid_len);
      memcpy(sta_config.sta.password, password, password_len);

      err = wifi_ap_start(true); // SoftAP + STA
      if (err != ESP_OK) {        
        return err;
      }

      err = esp_wifi_set_config(WIFI_IF_STA, &sta_config);
      if (err != ESP_OK) {
        return err;
      }

      ctx->connect_on_sta_start = true;
      ctx->scan_in_progress = false;
      return esp_wifi_start();
    }
  }

  ESP_LOGW(TAG, "Aucun identifiant Wi-Fi valide; démarrage du portail AP");
  ctx->connect_on_sta_start = false;
  ctx->scan_in_progress = false;

  err =
      wifi_ap_start(true); // SoftAP + interface STA, sans connexion automatique

  if (err != ESP_OK) {
    return err;
  }
  return esp_wifi_start();
}

