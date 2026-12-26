idf_component_register(SRCS "main.c" "iap.c" "uei.c" "sesion.c" "contrato.c" "red.c" INCLUDE_DIRS "."
    PRIV_REQUIRES bt nvs_flash esp_driver_uart json mqtt esp_wifi esp_netif esp_event esp_http_server app_update esp_timer)
