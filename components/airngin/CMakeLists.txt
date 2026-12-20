idf_component_register(SRCS "core.c" "system.c" "port_esp.c" "esp.c" "secure.c" "coap.c" INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_system wifi_provisioning esp_http_client app_update esp_wifi esp_event esp_netif nvs_flash mqtt json driver mbedtls lwip esp_timer esp_hw_support)
