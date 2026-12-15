#include "webserver.h"

#include <stdio.h>

#include "esp_http_server.h"
#include "esp_log.h"

static const char *TAG = "webserver";

static esp_err_t index_handler(httpd_req_t *req)
{
    FILE *file = fopen("/littlefs/index.html", "r");
    if (file == NULL) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND,
                            "index.html introuvable");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "text/html; charset=utf-8");

    char buffer[1024];
    size_t bytes_read;

    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        if (httpd_resp_send_chunk(req, buffer, bytes_read) != ESP_OK) {
            fclose(file);
            return ESP_FAIL;
        }
    }

    fclose(file);
    return httpd_resp_send_chunk(req, NULL, 0);
}

esp_err_t webserver_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;

    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Démarrage HTTP impossible : %s",
                 esp_err_to_name(err));
        return err;
    }

    httpd_uri_t index_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = index_handler,
        .user_ctx = NULL,
    };

    err = httpd_register_uri_handler(server, &index_uri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Enregistrement de / impossible");
        httpd_stop(server);
        return err;
    }

    ESP_LOGI(TAG, "Serveur HTTP démarré sur le port %d", config.server_port);
    return ESP_OK;
}
