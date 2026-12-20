#if AN_OTA
#include "esp_ota_ops.h"
#include "esp_http_client.h"
#include "mbedtls/sha256.h"
#include "esp_crt_bundle.h"
static bool upgrade(const char *url, const char *digest) {
    if (strncmp(url, "https://", 8) || strlen(digest) != 64)
        return false;
    esp_http_client_config_t cfg = {.url = url,
                                    .crt_bundle_attach = esp_crt_bundle_attach,
                                    .timeout_ms = 15000,
                                    .disable_auto_redirect = true};
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client)
        return false;
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    esp_ota_handle_t handle = 0;
    bool ok = false, active = false;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    if (!part || esp_http_client_open(client, 0) != ESP_OK)
        goto done;
    int64_t left = esp_http_client_fetch_headers(client);
    if (left <= 0 || left > part->size || esp_http_client_get_status_code(client) != 200)
        goto done;
    if (mbedtls_sha256_starts(&sha, 0) || esp_ota_begin(part, left, &handle) != ESP_OK)
        goto done;
    active = true;
    static char block[2048];
    while (left > 0) {
        int n =
            esp_http_client_read(client, block, left > sizeof block ? sizeof block : (size_t)left);
        if (n <= 0 || mbedtls_sha256_update(&sha, (unsigned char *)block, n) ||
            esp_ota_write(handle, block, n) != ESP_OK)
            goto done;
        left -= n;
        if (!an_hardware()->feed())
            goto done;
    }
    unsigned char hash[32];
    char hex[65];
    if (mbedtls_sha256_finish(&sha, hash))
        goto done;
    for (int i = 0; i < 32; i++)
        snprintf(hex + i * 2, 3, "%02x", hash[i]);
    if (strcmp(hex, digest))
        goto done;
    active = false;
    if (esp_ota_end(handle) != ESP_OK)
        goto done;
    esp_app_desc_t desc;
    if (esp_ota_get_partition_description(part, &desc) != ESP_OK ||
        strncmp(desc.project_name, esp_app_get_description()->project_name,
                sizeof desc.project_name) ||
        !strncmp(desc.version, esp_app_get_description()->version, sizeof desc.version))
        goto done;
    ok = esp_ota_set_boot_partition(part) == ESP_OK;
done:
    if (active)
        esp_ota_abort(handle);
    mbedtls_sha256_free(&sha);
    esp_http_client_cleanup(client);
    return ok;
}
static void ota_tick(void) {
    static char line[768];
    static size_t n;
    char c;
    for (int i = 0; i < 128 && read(STDIN_FILENO, &c, 1) == 1; i++) {
        if (c != 10 && c != 13) {
            if (n < sizeof line)
                line[n++] = c;
            continue;
        }
        if (n >= sizeof line || n < 76) {
            n = 0;
            continue;
        }
        line[n] = 0;
        n = 0;
        if (!strncmp(line, "OTA ", 4) && line[68] == ' ') {
            line[68] = 0;
            if (upgrade(line + 69, line + 4)) {
                puts("AN_OTA_OK");
                fflush(stdout);
                vTaskDelay(pdMS_TO_TICKS(500));
                esp_restart();
            }
            puts("AN_OTA_FAIL");
        }
    }
}
#endif
