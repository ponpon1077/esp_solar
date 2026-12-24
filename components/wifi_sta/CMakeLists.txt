idf_component_register(
    SRCS "wifi_sta.c" "wifi_ap.c" "wifi_scan.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_wifi esp_event esp_netif nvs_flash common
)


#if(NOT DEFINED ENV{WIFI_SSID} OR NOT DEFINED ENV{WIFI_PASSWORD})
#    message(FATAL_ERROR "Définir WIFI_SSID et WIFI_PASSWORD dans l'environnement")
#endif()



target_compile_definitions(${COMPONENT_LIB} PRIVATE
  
    WIFI_AP_SSID=\"ESP32_SOLAR\"
    WIFI_AP_PASSWORD=\"estelle1013\"
  )

