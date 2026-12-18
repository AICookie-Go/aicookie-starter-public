idf_component_register(
    SRCS "src/aic_ble_protocol.c" "src/aic_ble_gatt.c" "src/aic_wifi_prov.c"
    INCLUDE_DIRS "include"
    REQUIRES bt esp_wifi esp_netif esp_event nvs_flash esp_timer
)
