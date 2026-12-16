#include "wifi_web_handler.h"
#include "wifi_sta.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"

static const char *TAG = "wifi_web_handler";

static esp_err_t json_escape(const char *input, char *output, size_t output_size)
{
    static const char hex[] = "0123456789abcdef";
    size_t out = 0;

    if (input == NULL || output == NULL || output_size == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    for (size_t i = 0; input[i] != '\0'; i++) {
        unsigned char c = (unsigned char)input[i];

        if (c == '"' || c == '\\') {
            if (out + 2 >= output_size) return ESP_ERR_INVALID_SIZE;
            output[out++] = '\\';
            output[out++] = (char)c;
        } else if (c < 0x20) {
            if (out + 6 >= output_size) return ESP_ERR_INVALID_SIZE;
            output[out++] = '\\';
            output[out++] = 'u';
            output[out++] = '0';
            output[out++] = '0';
            output[out++] = hex[c >> 4];
            output[out++] = hex[c & 0x0f];
        } else {
            if (out + 1 >= output_size) return ESP_ERR_INVALID_SIZE;
            output[out++] = (char)c;
        }
    }

    output[out] = '\0';
    return ESP_OK;
}

static esp_err_t wifi_info_handler(httpd_req_t *req)
{
    char ssid[33] = {0};
    char escaped_ssid[sizeof(ssid) * 6] = {0};
    char ip[16] = {0};
    char response[256];
    int8_t rssi = 0;

    esp_err_t err = wifi_sta_get_info(
        ssid, sizeof(ssid), &rssi, ip, sizeof(ip));

    if (err != ESP_OK) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_set_type(req, "application/json; charset=utf-8");
        return httpd_resp_sendstr(req,
                                  "{\"error\":\"Wi-Fi indisponible\"}");
    }

    if (json_escape(ssid, escaped_ssid, sizeof(escaped_ssid)) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                            "Erreur de formatage du SSID");
        return ESP_FAIL;
    }

    int written = snprintf(response, sizeof(response),
                           "{\"ssid\":\"%s\",\"ip\":\"%s\",\"rssi\":%d}",
                           escaped_ssid, ip, (int)rssi);

    if (written < 0 || (size_t)written >= sizeof(response)) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                            "Réponse trop longue");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "application/json; charset=utf-8");
    return httpd_resp_sendstr(req, response);
}

esp_err_t wifi_web_handler_register(httpd_handle_t server)
{
    httpd_uri_t wifi_uri = {
        .uri = "/api/wifi",
        .method = HTTP_GET,
        .handler = wifi_info_handler,
        .user_ctx = NULL,
    };

    esp_err_t err = httpd_register_uri_handler(server, &wifi_uri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Impossible d'enregistrer /api/wifi : %s",
                 esp_err_to_name(err));
    }

    return err;
}
