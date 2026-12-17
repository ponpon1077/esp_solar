#include "wifi_sta.h"

#include <stdio.h>
#include <stdlib.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#ifndef WIFI_SSID
#error "Definir WIFI_SSID dans main/CMakeLists.txt"
#endif

#ifndef WIFI_PASSWORD
#error "Definir WIFI_PASSWORD dans main/CMakeLists.txt"
#endif

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define WIFI_MAX_RETRY 10

static const char *TAG = "wifi_sta";
static EventGroupHandle_t s_wifi_events;
static int s_retry_count;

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

esp_err_t wifi_sta_scan_networks(
    wifi_sta_network_t *networks,
    size_t max_networks,
    size_t *network_count)
{
    if (networks == NULL || max_networks == 0 || network_count == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *network_count = 0;

    uint16_t record_count = max_networks > UINT16_MAX
        ? UINT16_MAX
        : (uint16_t)max_networks;

    wifi_scan_config_t scan_config = {0};

    /* Attend la fin du scan avant de récupérer les résultats. */
    esp_err_t err = esp_wifi_scan_start(&scan_config, true);
    if (err != ESP_OK) {
        return err;
    }

    wifi_ap_record_t *records = calloc(record_count, sizeof(*records));
    if (records == NULL) {
        return ESP_ERR_NO_MEM;
    }

    err = esp_wifi_scan_get_ap_records(&record_count, records);
    if (err == ESP_OK) {
        for (uint16_t i = 0; i < record_count; i++) {
	  char ssid[33];

          snprintf(ssid, sizeof(ssid), "%s", (const char *)records[i].ssid);

	  /*
	   * Ne fusionne pas les réseaux masqués : leur SSID est vide,
	   * et ils peuvent correspondre à des réseaux différents.
	   */
	  if (ssid[0] == '\0') {
	    continue;
	  }

	  size_t existing = 0;
	  while (existing < *network_count &&
		 strcmp(networks[existing].ssid, ssid) != 0) {
	    existing++;
	  }

	  if (existing < *network_count) {
	    /* Même SSID : conserve le signal le plus fort. */
	    if (records[i].rssi > networks[existing].rssi) {
	      networks[existing].rssi = records[i].rssi;
	    }
	  } else if (*network_count < max_networks) {
	    snprintf(networks[*network_count].ssid,
		     sizeof(networks[*network_count].ssid),
		     "%s", ssid);
	    networks[*network_count].rssi = records[i].rssi;
	    (*network_count)++;
	  }
        }

        *network_count = record_count;
    }

    free(records);
    return err;
}  


/*static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT &&
               event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_count++ < WIFI_MAX_RETRY) {
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(s_wifi_events, WIFI_FAIL_BIT);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Adresse IP : " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_count = 0;
        xEventGroupSetBits(s_wifi_events, WIFI_CONNECTED_BIT);
    } else if (event_base == WIFI_EVENT &&
           event_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *event =(wifi_event_sta_disconnected_t *)event_data;
        ESP_LOGW(TAG, "Déconnexion Wi-Fi, raison=%d", event->reason);
        if (s_retry_count++ < WIFI_MAX_RETRY) {
         esp_wifi_connect();
        } else {
        xEventGroupSetBits(s_wifi_events, WIFI_FAIL_BIT);
        }
    }
    }*/

static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data)
{
    ESP_LOGI(TAG, "Événement reçu : base=%s, id=%" PRId32,
             event_base, event_id);

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "STA_START : tentative de connexion");
        esp_wifi_connect();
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




esp_err_t wifi_sta_start(void)
{
    s_wifi_events = xEventGroupCreate();
    if (s_wifi_events == NULL) {
        return ESP_ERR_NO_MEM;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_config));

    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    wifi_config_t wifi_config = {0};
    snprintf((char *)wifi_config.sta.ssid,
             sizeof(wifi_config.sta.ssid), "%s", WIFI_SSID);
    snprintf((char *)wifi_config.sta.password,
             sizeof(wifi_config.sta.password), "%s", WIFI_PASSWORD);

    ESP_LOGI(TAG, "WIFI_SSID=%s, WIFI_PASSWORD=%s",WIFI_SSID, WIFI_PASSWORD);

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

    ESP_LOGE(TAG, "Connexion Wi-Fi impossible");
    return ESP_FAIL;
}
