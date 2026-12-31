#include "wifi_web_handler.h"
#include "wifi_scan.h"
#include "wifi_sta.h"
#include "wifi_event_context.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "esp_wifi.h"
#include "esp_log.h"

static const char *TAG = "wifi_web_handler";

#define MAX_SCAN_APS 20
#define SCAN_RESPONSE_SIZE (MAX_SCAN_APS * 256 + 3)

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static esp_err_t form_decode(const char *src, size_t src_len,
                             char *dst, size_t dst_size)
{
    size_t out = 0;

    for (size_t i = 0; i < src_len; i++) {
        unsigned char c = (unsigned char)src[i];

        if (c == '+') {
            c = ' ';
        } else if (c == '%') {
            if (i + 2 >= src_len) return ESP_ERR_INVALID_ARG;
            int hi = hex_value(src[i + 1]);
            int lo = hex_value(src[i + 2]);
            if (hi < 0 || lo < 0) return ESP_ERR_INVALID_ARG;
            c = (unsigned char)((hi << 4) | lo);
            i += 2;
        }

        // Les champs sont des chaînes C : refuser les octets NUL.
        if (c == '\0' || out + 1 >= dst_size) {
            return ESP_ERR_INVALID_SIZE;
        }
        dst[out++] = (char)c;
    }

    dst[out] = '\0';
    return ESP_OK;
}

static esp_err_t wifi_connect_handler(httpd_req_t *req)
{
    wifi_event_context_t *ctx = req->user_ctx;
    char body[256];
    char ssid[33] = {0};
    char password[65] = {0};

    if (ctx == NULL || ctx->mutex == NULL) {
      return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                 "Contexte Wi-Fi indisponible");
    }


    if (req->content_len <= 0 || req->content_len >= sizeof(body)) {
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                 "Requête invalide");
      }

    int received = 0;
    while (received < req->content_len) {
        int n = httpd_req_recv(req, body + received,
                               req->content_len - received);
        if (n <= 0) {
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                       "Lecture de la requête impossible");
        }
        received += n;
    }
    body[received] = '\0';

    bool have_ssid = false;
    bool have_password = false;

    char *saveptr = NULL;
    for (char *field = strtok_r(body, "&", &saveptr);
         field != NULL;
         field = strtok_r(NULL, "&", &saveptr)) {
        char *equals = strchr(field, '=');
        if (equals == NULL) continue;

        size_t key_len = (size_t)(equals - field);
        const char *value = equals + 1;
        size_t value_len = strlen(value);

        if (key_len == 4 && memcmp(field, "ssid", 4) == 0) {
            if (form_decode(value, value_len, ssid, sizeof(ssid)) != ESP_OK) {
                return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                           "SSID invalide");
            }
            have_ssid = true;
        } else if (key_len == 8 && memcmp(field, "password", 8) == 0) {
            if (form_decode(value, value_len, password,
                            sizeof(password)) != ESP_OK) {
                return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                           "Mot de passe invalide");
            }
            have_password = true;
        }
    }

    if (!have_ssid || !have_password || ssid[0] == '\0') {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                   "SSID ou mot de passe manquant");
    }

    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) != pdTRUE) {
      memset(password, 0, sizeof(password));
      return httpd_resp_send_err(
          req, HTTPD_500_INTERNAL_SERVER_ERROR, "Mutex indisponible");
    }

    if (ctx->scan_in_progress || ctx->connect_in_progress) {
      xSemaphoreGive(ctx->mutex);
      memset(password, 0, sizeof(password));
      httpd_resp_set_status(req, "409 Conflict");
      httpd_resp_set_type(req, "application/json; charset=utf-8");
      return httpd_resp_sendstr(
          req, "{\"error\":\"Opération Wi-Fi déjà en cours\"}");
    }

    ctx->connect_in_progress = true;
    xSemaphoreGive(ctx->mutex);  
  
    esp_err_t err = wifi_sta_connect_saved(ctx, ssid, password);
    // Effacer la copie temporaire du mot de passe.
    memset(password, 0, sizeof(password));

    if (err != ESP_OK) {
      set_connect_in_progress(ctx, false);
      httpd_resp_set_status(req, "500 Internal Server Error");
      httpd_resp_set_type(req, "application/json; charset=utf-8");
      return httpd_resp_sendstr(req, "{\"error\":\"Connexion non lancée\"}");
    }

    httpd_resp_set_type(req, "application/json; charset=utf-8");
    return httpd_resp_sendstr(req, "{\"status\":\"connecting\"}");
}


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

    esp_err_t err =
        wifi_sta_get_info(ssid, sizeof(ssid), &rssi, ip, sizeof(ip));


    ESP_LOGI(TAG, "wifi_sta_get_info: %s", esp_err_to_name(err));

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

static esp_err_t wifi_scan_handler(httpd_req_t *req)
{
    wifi_event_context_t *ctx = (wifi_event_context_t *)req->user_ctx;
    wifi_scan_network_t networks[WIFI_STA_MAX_SCAN_RESULTS] = {0};
    size_t network_count = 0;
    char *response = NULL;
    const size_t response_size = WIFI_STA_MAX_SCAN_RESULTS * 256 + 3;
    esp_err_t err = ESP_OK;

    const char *error_status = "500 Internal Server Error";

    ESP_LOGI(TAG,"/api/web/scan demandée");

    if (ctx == NULL || ctx->mutex == NULL) {
        return httpd_resp_send_err(
            req, HTTPD_500_INTERNAL_SERVER_ERROR, "Contexte absent");
    }

    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) != pdTRUE) {
        return httpd_resp_send_err(
            req, HTTPD_500_INTERNAL_SERVER_ERROR, "Mutex indisponible");
    }

    if (ctx->scan_in_progress || ctx->connect_in_progress) {
      xSemaphoreGive(ctx->mutex);
      httpd_resp_set_status(req, "409 Conflict");
      httpd_resp_set_type(req, "application/json; charset=utf-8");
      return httpd_resp_sendstr(
          req, "{\"error\":\"Opération Wi-Fi déjà en cours\"}");
    }

    ctx->scan_in_progress = true;
    xSemaphoreGive(ctx->mutex);   

    err =
        wifi_scan_networks(networks, WIFI_STA_MAX_SCAN_RESULTS, &network_count);

    ESP_LOGI(TAG,"scan terminé");

    if (err == ESP_OK) {
        response = malloc(response_size);

        if (response != NULL) {
            size_t used = 0;
            int written = snprintf(response, response_size, "[");

            if (written >= 0 && (size_t)written < response_size) {
                used = (size_t)written;

                for (size_t i = 0; i < network_count && err == ESP_OK; i++) {
                    char escaped_ssid[sizeof(networks[i].ssid) * 6] = {0};

                    err = json_escape(
                        networks[i].ssid,
                        escaped_ssid,
                        sizeof(escaped_ssid));

                    if (err == ESP_OK) {
                        written = snprintf(
                            response + used, response_size - used,
                            "%s{\"ssid\":\"%s\",\"rssi\":%d}",
                            i == 0 ? "" : ",",
                            escaped_ssid,
                            (int)networks[i].rssi);

                        if (written < 0 ||
                            (size_t)written >= response_size - used) {
                            err = ESP_ERR_INVALID_SIZE;
                        } else {
                            used += (size_t)written;
                        }
                    }
                }

                if (err == ESP_OK && used + 2 <= response_size) {
                    response[used++] = ']';
                    response[used] = '\0';
                } else if (err == ESP_OK) {
                    err = ESP_ERR_INVALID_SIZE;
                }
            } else {
                err = ESP_FAIL;
            }
        } else {
            err = ESP_ERR_NO_MEM;
        }
    }

    if (err == ESP_OK) {
        httpd_resp_set_type(req, "application/json; charset=utf-8");
        err = httpd_resp_send(req, response, strlen(response));
    } else {
      const char *error_message = NULL;
      if (err == ESP_ERR_NO_MEM || err == ESP_ERR_INVALID_SIZE) {
        error_status = "500 Internal Server Error";
        error_message = "Erreur de mémoire ou de taille";
      } else {
        error_status = "503 Service Unavailable";
        error_message = "Échec du scan Wi-Fi ou de la préparation JSON";
      }
      httpd_resp_set_status(req, error_status);
      httpd_resp_set_type(req, "application/json; charset=utf-8");
      httpd_resp_sendstr(req, "{\"error\":\"Échec du scan Wi-Fi\"}");
    }


    /* Remettre le drapeau à false, même après une erreur. */
    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) == pdTRUE) {
      ctx->scan_in_progress = false;
      xSemaphoreGive(ctx->mutex);     
}
    
    free(response);
    return err;
}


esp_err_t wifi_web_handler_register(httpd_handle_t server,wifi_event_context_t *ctx)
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
      return err;   
    }

    httpd_uri_t wifi_scan_uri = {
    .uri = "/api/wifi/scan",
    .method = HTTP_GET,
    .handler = wifi_scan_handler,
    .user_ctx = ctx,
};

    err = httpd_register_uri_handler(server, &wifi_scan_uri);
    if (err != ESP_OK) {
      ESP_LOGE(TAG, "Impossible d'enregistrer /api/wifi/scan : %s",esp_err_to_name(err));
      return err;
    } else {
      ESP_LOGI(TAG,"/api/wifi/scan enregistrée");
      }      

    httpd_uri_t wifi_connect_uri = {
    .uri = "/api/wifi/connect",
    .method = HTTP_POST,
    .handler = wifi_connect_handler,
    .user_ctx = ctx,
};

err = httpd_register_uri_handler(server, &wifi_connect_uri);
if (err != ESP_OK) {
    return err;
}

    return ESP_OK;
}
