idf_component_register(
  SRCS "webserver.c"
  "wifi_web_handler.c"
  "wifi_mode_handler.c"
  
  INCLUDE_DIRS
       "include"
  
  REQUIRES
       esp_http_server
       esp_netif
       common
       wifi_sta
)
