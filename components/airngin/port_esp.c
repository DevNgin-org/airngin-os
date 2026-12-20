#include "an_system.h"
#include "driver/gpio.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"
#include "nvs.h"
#include "nvs_flash.h"

static nvs_handle_t store;
static uint64_t clock_ms(void) { return esp_timer_get_time() / 1000; }
static bool write_level(int pin, bool level) {
    return GPIO_IS_VALID_OUTPUT_GPIO(pin) && gpio_set_level(pin, level) == ESP_OK;
}
static bool configure(int pin, bool input, bool low) {
    if (!GPIO_IS_VALID_OUTPUT_GPIO(pin) || gpio_reset_pin(pin) != ESP_OK)
        return false;
    if (input)
        return gpio_set_direction(pin, GPIO_MODE_INPUT) == ESP_OK &&
               gpio_set_pull_mode(pin, low ? GPIO_PULLUP_ONLY : GPIO_PULLDOWN_ONLY) == ESP_OK;
    return write_level(pin, low) && gpio_set_direction(pin, GPIO_MODE_OUTPUT) == ESP_OK;
}
static int read_level(int pin) { return GPIO_IS_VALID_GPIO(pin) ? gpio_get_level(pin) : -1; }
static bool load(const char *k, void *dst, size_t *n) {
    return nvs_get_blob(store, k, dst, n) == ESP_OK;
}
static bool save(const char *k, const void *src, size_t n) {
    return nvs_set_blob(store, k, src, n) == ESP_OK && nvs_commit(store) == ESP_OK;
}
static bool erase(const char *k) {
    return nvs_erase_key(store, k) == ESP_OK && nvs_commit(store) == ESP_OK;
}
static bool watch(bool on) {
    return (on ? esp_task_wdt_add(NULL) : esp_task_wdt_delete(NULL)) == ESP_OK;
}
static bool feed(void) { return esp_task_wdt_reset() == ESP_OK; }
static uint32_t heap(void) { return esp_get_free_heap_size(); }
static uint32_t reason(void) { return esp_reset_reason(); }
static const an_hal port = {.millis = clock_ms,
                            .pin_mode = configure,
                            .read_pin = read_level,
                            .write_pin = write_level,
                            .load = load,
                            .save = save,
                            .erase = erase,
                            .watch = watch,
                            .feed = feed,
                            .heap = heap,
                            .reset_reason = reason};
bool an_esp_init(void) {
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(nvs_open("airngin_sys", NVS_READWRITE, &store));
    return an_system_init(&port);
}
