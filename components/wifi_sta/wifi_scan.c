#include "wifi_scan.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "esp_err.h"
#include "esp_wifi.h"

esp_err_t wifi_scan_networks(
    wifi_scan_network_t *networks,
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

    wifi_mode_t previous_mode;
    esp_err_t err = esp_wifi_get_mode(&previous_mode);
    if (err != ESP_OK) {
        return err;
    }

    bool restore_mode = (previous_mode == WIFI_MODE_AP);
    if (restore_mode) {
        err = esp_wifi_set_mode(WIFI_MODE_APSTA);
        if (err != ESP_OK) {
            return err;
        }
    }

    wifi_scan_config_t scan_config = {0};
    err = esp_wifi_scan_start(&scan_config, true);
    if (err != ESP_OK) {
        goto cleanup;
    }

    wifi_ap_record_t *records = calloc(record_count, sizeof(*records));
    if (records == NULL) {
        err = ESP_ERR_NO_MEM;
        goto cleanup;
    }

    err = esp_wifi_scan_get_ap_records(&record_count, records);
    if (err == ESP_OK) {
        for (uint16_t i = 0; i < record_count; i++) {
            char ssid[33];

            /* Le champ SSID peut occuper 32 octets sans '\0'. */
            size_t ssid_len = 0;
            while (ssid_len < sizeof(records[i].ssid) &&
                   records[i].ssid[ssid_len] != '\0') {
                ssid_len++;
            }

            if (ssid_len == 0 || ssid_len >= sizeof(ssid)) {
                continue;
            }

            memcpy(ssid, records[i].ssid, ssid_len);
            ssid[ssid_len] = '\0';

            size_t existing = 0;
            while (existing < *network_count &&
                   strcmp(networks[existing].ssid, ssid) != 0) {
                existing++;
            }

            if (existing < *network_count) {
                /* SSID déjà vu : garder le signal le plus fort. */
                if (records[i].rssi > networks[existing].rssi) {
                    networks[existing].rssi = records[i].rssi;
                }
            } else if (*network_count < max_networks &&
                       ssid_len < sizeof(networks[0].ssid)) {
                memcpy(networks[*network_count].ssid, ssid, ssid_len + 1);
                networks[*network_count].rssi = records[i].rssi;
                (*network_count)++;
            }
        }
    }

    free(records);

cleanup:
    if (restore_mode) {
        esp_err_t restore_err = esp_wifi_set_mode(previous_mode);
        if (err == ESP_OK) {
            err = restore_err;
        }
    }

    return err;
}
