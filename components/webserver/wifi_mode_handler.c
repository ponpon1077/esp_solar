#include "esp_err.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_wifi.h"

#include <stdbool.h>
#include <stdio.h>
#include <stddef.h>

static esp_err_t wifi_mode_handler(httpd_req_t *req)
{
    wifi_mode_t wifi_mode;
    esp_err_t err = esp_wifi_get_mode(&wifi_mode);

    if (err != ESP_OK) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_set_type(req, "application/json; charset=utf-8");
        return httpd_resp_sendstr(
            req, "{\"error\":\"Mode Wi-Fi indisponible\"}");
    }

    bool sta_has_ip = false;

    if (wifi_mode == WIFI_MODE_STA || wifi_mode == WIFI_MODE_APSTA) {
        esp_netif_t *sta_netif =
            esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");

        if (sta_netif != NULL) {
            esp_netif_ip_info_t ip_info = {0};

            if (esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK &&
                ip_info.ip.addr != 0) {
                sta_has_ip = true;
            }
        }
    }

    /*
     * En APSTA, l'ESP32 peut héberger le portail AP tout en cherchant
     * encore à se connecter en STA. Sans IP STA, on le considère ici
     * comme étant en mode portail AP.
     */
    const char *mode =
        (wifi_mode == WIFI_MODE_AP ||
         (wifi_mode == WIFI_MODE_APSTA && !sta_has_ip))
            ? "AP"
            : (wifi_mode == WIFI_MODE_APSTA ? "APSTA" : "STA");

    char response[32];
    int written = snprintf(response, sizeof(response),
                           "{\"mode\":\"%s\"}", mode);

    if (written < 0 || (size_t)written >= sizeof(response)) {
        return httpd_resp_send_err(
            req, HTTPD_500_INTERNAL_SERVER_ERROR, "Erreur de formatage");
    }

    httpd_resp_set_type(req, "application/json; charset=utf-8");
    return httpd_resp_sendstr(req, response);
}

esp_err_t wifi_mode_handler_register(httpd_handle_t server)
{
    if (server == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    httpd_uri_t uri = {
        .uri = "/api/wifi/mode",
        .method = HTTP_GET,
        .handler = wifi_mode_handler,
        .user_ctx = NULL,
    };

    return httpd_register_uri_handler(server, &uri);
}
