idf_component_register(
    SRCS "main.c" 
    INCLUDE_DIRS "."
    REQUIRES wifi_sta littlefs_web webserver common
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    WIFI_SSID=\"Freebox-25B295\"
    WIFI_PASSWORD=\"62fkfqhfncqrtdzsqxm9bz\"
    WIFI_AP_SSID=\"ESP32_SOLAR\"
    WIFI_AP_PASSWORD=\"estelle\"
)
