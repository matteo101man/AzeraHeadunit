idf_component_register(SRCS "main.c" "wifi_service.c" "network_service.c"
 INCLUDE_DIRS "." "../.." "../../../shared" "../../../firmware/main"
 REQUIRES bt nvs_flash driver esp_timer esp_wifi esp_netif esp_event lwip)
