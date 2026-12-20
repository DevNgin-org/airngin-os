#if AN_BLE || AN_AP
#include "wifi_provisioning/manager.h"
#include "wifi_provisioning/scheme_softap.h"
#if AN_BLE
#include "wifi_provisioning/scheme_ble.h"
#endif
static EventGroupHandle_t radio_events;
static void radio_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (id == WIFI_PROV_CRED_FAIL)
        wifi_prov_mgr_reset_sm_state_on_failure();
    if (id == WIFI_PROV_CRED_SUCCESS)
        xEventGroupSetBits(radio_events, 1);
    if (id == WIFI_PROV_END)
        xEventGroupSetBits(radio_events, 2);
}
static void radio_setup(void) {
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open("an_radio", NVS_READWRITE, &h));
    wifi_sta_config_t saved = {0};
    size_t len = sizeof saved;
    bool found =
        nvs_get_blob(h, "station", &saved, &len) == ESP_OK && len == sizeof saved && saved.ssid[0];
    bool ble = AN_BLE, force = false;
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
    ESP_LOGI(TAG, "Setup: press B for BLE or A for SoftAP within 5 seconds");
    TickType_t start = xTaskGetTickCount();
    while (xTaskGetTickCount() - start < pdMS_TO_TICKS(5000)) {
        char ch;
        if (read(STDIN_FILENO, &ch, 1) == 1) {
            if (AN_AP && ch == 'A') {
                ble = false;
                force = true;
                break;
            }
            if (AN_BLE && ch == 'B') {
                ble = true;
                force = true;
                break;
            }
        }
        vTaskDelay(1);
    }
    if (!force && (found || identity.ssid[0])) {
        if (found) {
            memset(identity.ssid, 0, sizeof identity.ssid);
            memset(identity.pass, 0, sizeof identity.pass);
            memcpy(identity.ssid, saved.ssid, 32);
            memcpy(identity.pass, saved.password, 64);
        }
        nvs_close(h);
        return;
    }
    radio_events = xEventGroupCreate();
    if (!radio_events)
        abort();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    if (!ble)
        esp_netif_create_default_wifi_ap();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(
        esp_event_handler_register(WIFI_PROV_EVENT, ESP_EVENT_ANY_ID, radio_event, NULL));
    wifi_prov_mgr_config_t config = {.scheme = wifi_prov_scheme_softap,
                                     .scheme_event_handler = WIFI_PROV_EVENT_HANDLER_NONE};
#if AN_BLE
    if (ble) {
        config.scheme = wifi_prov_scheme_ble;
        static uint8_t uuid[] = {0xb4, 0xdf, 0x5a, 0x1c, 0x3f, 0x6b, 0xf4, 0xbf,
                                 0xea, 0x4a, 0x82, 0x03, 0x04, 0x90, 0x1a, 0x02};
        ESP_ERROR_CHECK(wifi_prov_scheme_ble_set_service_uuid(uuid));
    }
#endif
    ESP_ERROR_CHECK(wifi_prov_mgr_init(config));
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    char name[16];
    snprintf(name, sizeof name, "PROV_%02X%02X%02X", mac[3], mac[4], mac[5]);
    ESP_LOGI(TAG, "%s %s", ble ? "BLE" : "SoftAP", name);
    ESP_ERROR_CHECK(wifi_prov_mgr_start_provisioning(WIFI_PROV_SECURITY_1, AN_POP, name,
                                                     ble ? NULL : AN_AP_PASS));
    if (xEventGroupWaitBits(radio_events, 1, pdFALSE, pdTRUE, pdMS_TO_TICKS(300000)) & 1) {
        wifi_config_t cfg = {0};
        ESP_ERROR_CHECK(esp_wifi_get_config(WIFI_IF_STA, &cfg));
        ESP_ERROR_CHECK(nvs_set_blob(h, "station", &cfg.sta, sizeof cfg.sta));
        ESP_ERROR_CHECK(nvs_commit(h));
        xEventGroupWaitBits(radio_events, 2, pdFALSE, pdTRUE, pdMS_TO_TICKS(8000));
    }
    nvs_close(h);
    esp_restart();
}
#endif
