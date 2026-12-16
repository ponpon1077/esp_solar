idf_component_register(
  SRCS "webserver.c"
       "wifi_web_handler.c"
  INCLUDE_DIRS
       "include"
  
  REQUIRES
       esp_http_server
       wifi_sta
)
