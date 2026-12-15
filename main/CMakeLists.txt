idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES wifi_sta littlefs_web webserver
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    WIFI_SSID=\"Redmi7_8404\"
    WIFI_PASSWORD=\"estelle1013\"
)
