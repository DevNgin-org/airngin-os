#ifndef AN_BLE
#define AN_BLE 0
#define AN_AP 0
#endif
#include "esp_system.h"
/* Optional first-boot UART enrollment, before starting the network. */
#include "esp_mac.h"
#include "nvs.h"
#include "cJSON.h"
#ifndef AN_UART
#define AN_UART 0
#define AN_PRESET 1
#define AN_MAC 0
#define AN_CENTER ""
#define AN_UART_CENTER 0
#define AN_UART_SERIAL 0
#endif
typedef struct {
    char ssid[33], pass[65], serial[49], center[65];
} enrollment;
static enrollment identity;
static bool read_item(cJSON *obj, const char *key, char *dst, size_t cap, bool id) {
    const char *v = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, key));
    if (!v || strlen(v) >= cap || (!*v && strcmp(key, "password")))
        return false;
    if (id &&
        strspn(v, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != strlen(v))
        return false;
    strcpy(dst, v);
    return true;
}
static void enroll(void) {
    identity = (enrollment){AN_SSID, AN_WIFI_PASSWORD, AN_SERIAL, AN_CENTER};
    if (AN_MAC) {
        uint8_t mac[6];
        ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
        snprintf(identity.serial, sizeof identity.serial, "AN%02X%02X%02X%02X%02X%02X", mac[0],
                 mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
    if (!AN_UART)
        return;
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open("an_setup", NVS_READWRITE, &h));
    enrollment data = {0};
    size_t size = sizeof data;
    const char *slot = AN_UART_SERIAL ? (AN_UART_CENTER ? "both" : "serial")
                                      : (AN_UART_CENTER ? "center" : "wifi");
    bool loaded =
        nvs_get_blob(h, slot, &data, &size) == ESP_OK && size == sizeof data && data.ssid[0];
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
    bool required =
        !loaded && ((!AN_PRESET && !AN_BLE && !AN_AP) || AN_UART_SERIAL || AN_UART_CENTER);
    ESP_LOGI(TAG, "UART setup: send JSON now (115200)");
    TickType_t start = xTaskGetTickCount();
    static char line[1025];
    char ch;
    size_t n = 0;
    while (required || xTaskGetTickCount() - start < pdMS_TO_TICKS(10000)) {
        if (read(STDIN_FILENO, &ch, 1) != 1) {
            vTaskDelay(1);
            continue;
        }
        if (ch != 10 && ch != 13) {
            if (n < sizeof line)
                line[n++] = ch;
            continue;
        }
        if (!n || n >= sizeof line) {
            n = 0;
            continue;
        }
        line[n] = 0;
        n = 0;
        if (!required && !strcmp(line, "reset-provision")) {
            ESP_ERROR_CHECK(nvs_erase_all(h));
            ESP_ERROR_CHECK(nvs_commit(h));
            esp_restart();
        }
        if (line[0] != '{' || strchr(line, '[') || strchr(line + 1, '{'))
            continue;
        cJSON *obj = cJSON_ParseWithOpts(line, NULL, 1);
        enrollment tmp = {0};
        bool valid =
            read_item(obj, "ssid", tmp.ssid, sizeof tmp.ssid, false) &&
            read_item(obj, "password", tmp.pass, sizeof tmp.pass, false) &&
            (!AN_UART_SERIAL || read_item(obj, "serial", tmp.serial, sizeof tmp.serial, true)) &&
            (!AN_UART_CENTER || read_item(obj, "center", tmp.center, sizeof tmp.center, true));
        cJSON_Delete(obj);
        if (!valid) {
            ESP_LOGW(TAG, "Invalid setup");
            continue;
        }
        ESP_ERROR_CHECK(nvs_set_blob(h, slot, &tmp, sizeof tmp));
        ESP_ERROR_CHECK(nvs_commit(h));
        data = tmp;
        loaded = true;
        ESP_LOGI(TAG, "AN_SETUP_SAVED");
        break;
    }
    nvs_close(h);
    if (loaded) {
        memcpy(identity.ssid, data.ssid, sizeof data.ssid);
        memcpy(identity.pass, data.pass, sizeof data.pass);
        if (AN_UART_SERIAL)
            memcpy(identity.serial, data.serial, sizeof data.serial);
        if (AN_UART_CENTER)
            memcpy(identity.center, data.center, sizeof data.center);
    }
}
