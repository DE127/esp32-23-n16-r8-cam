idf_component_register(SRCS "hello_world_main.c"
                       REQUIRES esp_wifi esp_netif esp_http_server esp32-camera nvs_flash
                       INCLUDE_DIRS "")
