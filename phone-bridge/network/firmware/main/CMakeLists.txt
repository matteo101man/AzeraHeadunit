idf_component_register(SRCS "main.c" "wifi_service.c" "network_service.c" "gateway.c" "ams_client.c"
 INCLUDE_DIRS "." "../.." "../../../shared" "../../../firmware/main"
 REQUIRES bt nvs_flash driver esp_driver_rmt esp_timer esp_wifi esp_netif esp_event lwip esp_http_server esp_http_client mbedtls)
# USB request trace and descriptor variant (main.c): wrap TinyUSB at link time.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=dcd_event_handler" "-Wl,--wrap=tud_descriptor_device_cb")
