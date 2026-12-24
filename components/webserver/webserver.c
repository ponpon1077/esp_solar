#include "webserver.h"
#include "wifi_sta.h"
#include "wifi_web_handler.h"
#include "wifi_mode_handler.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>


#include "esp_http_server.h"
#include "esp_log.h"

#define FS_ROOT "/littlefs"
#define FILE_PATH_MAX 256
#define CHUNK_SIZE 1024

static const char *TAG = "webserver";

static const char *content_type_for_path(const char *path){
  const char *ext = strrchr(path, '.');
  if (ext == NULL) {
    return "application/octet-stream";
  }
  if (strcasecmp(ext, ".html") == 0 || strcasecmp(ext, ".htm") == 0){
    return "text/html; charset=utf-8";
  }
  if (strcasecmp(ext, ".css") == 0) {
    return "text/css; charset=utf-8";
  }    
  if (strcasecmp(ext, ".js") == 0){
    return "application/javascript;charset=utf-8";
  }
  if (strcasecmp(ext, ".json") == 0){
    return "application/json; charset=utf-8";
  }
  if (strcasecmp(ext, ".svg") == 0){
    return "image/svg+xml";
  }
  if (strcasecmp(ext, ".png") == 0){
    return "image/png";
  }
  if (strcasecmp(ext, ".jpg") == 0 || strcasecmp(ext, ".jpeg") == 0){
      return "image/jpeg";
  }
  if (strcasecmp(ext, ".gif") == 0){
    return "image/gif";
  }
  if (strcasecmp(ext, ".ico") == 0){
    return "image/x-icon";
  }
  if (strcasecmp(ext, ".txt") == 0){
    return "text/plain; charset=utf-8";
  }
  if (strcasecmp(ext, ".woff") == 0) {
    return "font/woff";
  }
  if (strcasecmp(ext, ".woff2") == 0) {
    return "font/woff2";
  }
  return "application/octet-stream";
}

static esp_err_t static_file_handler(httpd_req_t *req){
  char uri[FILE_PATH_MAX];
  char filepath[FILE_PATH_MAX];
  // Copie l’URI sans sa query string éventuelle.
  size_t uri_len = strcspn(req->uri, "?");
  if (uri_len == 0 || uri_len >= sizeof(uri)) {
    httpd_resp_send_err(req, HTTPD_414_URI_TOO_LONG, "URI trop longue");
    return ESP_FAIL;
  }
  memcpy(uri, req->uri, uri_len);
  uri[uri_len] = '\0';
    // La racine du site correspond à index.html.
  if (strcmp(uri, "/") == 0) {
    strcpy(uri, "/index.html");
  }
  // Refuse les chemins susceptibles de sortir de FS_ROOT.
  // Les noms de fichiers du site ne doivent pas contenir d’encodage %.
  if (strstr(uri, "..") != NULL ||
      strchr(uri, '\\') != NULL ||
      strchr(uri, '%') != NULL) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Chemin invalide");
    return ESP_FAIL;
  }
  int written = snprintf(filepath, sizeof(filepath), "%s%s", FS_ROOT, uri);
  if (written < 0 || written >= sizeof(filepath)) {
    httpd_resp_send_err(req, HTTPD_414_URI_TOO_LONG, "Chemin trop long");
    return ESP_FAIL;
  }
  FILE *file = fopen(filepath, "rb");
  if (file == NULL) {
    ESP_LOGW(TAG, "Fichier introuvable : %s", filepath);
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Fichier introuvable");
    return ESP_FAIL;
  }

  httpd_resp_set_type(req, content_type_for_path(filepath));
  char buffer[CHUNK_SIZE];
  size_t bytes_read;
  while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
    if (httpd_resp_send_chunk(req, buffer, bytes_read) != ESP_OK) {
      fclose(file);
      return ESP_FAIL;
    }
  }
  fclose(file);
  // Termine la réponse envoyée par morceaux.
  return httpd_resp_send_chunk(req, NULL, 0);
  }


  esp_err_t webserver_start(wifi_event_context_t *ctx) {

     if (ctx == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    // Active les URI de type /* afin que le gestionnaire serve les fichiers
    // situés dans les sous-dossiers.
    config.uri_match_fn = httpd_uri_match_wildcard;
    httpd_handle_t server = NULL;
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) {
      ESP_LOGE(TAG, "Démarrage HTTP impossible : %s", esp_err_to_name(err));
      return err;
      }

    err = wifi_web_handler_register(server,ctx);
      if (err != ESP_OK) {
        httpd_stop(server);
        return err;
        }

    err = wifi_mode_handler_register(server);
    if (err != ESP_OK) {
      httpd_stop(server);
      return err;
    }

    

  httpd_uri_t files_uri = {
    .uri = "/*",
    .method = HTTP_GET,
    .handler = static_file_handler,
    .user_ctx = NULL,
  };
  err = httpd_register_uri_handler(server, &files_uri);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Enregistrement du gestionnaire de fichiers impossible");
    httpd_stop(server);
    return err;
  }

  ESP_LOGI(TAG, "Serveur HTTP démarré sur le port %d", config.server_port);
  return ESP_OK;
}
