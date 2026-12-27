#include "sdkconfig.h"
#include "airngin.h"
#include "an_system.h"
bool an_esp_init(void);
static void print_health(void);
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#define TAG "airngin"
static an_device channels[AN_LIMIT];
static void sync_all(void) {
    for (an_device *d = &channels[0]; d; d = d->next)
        d->dirty = true;
}
static bool output(int pin, bool level) { return an_hardware()->write_pin(pin, level); }
#ifdef CONFIG_AN_CLOUD
#include "secrets.h"
#include "coap.h"
#include "secure.h"
#include "esp_timer.h"
#ifdef CONFIG_AN_COAP
#undef AN_PROJECT
#undef AN_SERIAL
#define AN_PROJECT "LAN"
#define AN_SERIAL "LOCAL"
_Static_assert(sizeof(AN_COAP_PEER) > 1, "Set the allowed LAN client IPv4");
#endif
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_crt_bundle.h"
#include "esp_sntp.h"
#include "mqtt_client.h"
#include "nvs_flash.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include <time.h>
#include "provision.inc"
#include "radio.inc"
#include "ota.inc"
_Static_assert((AN_UART || AN_BLE || AN_AP || sizeof(AN_SSID) > 1) && sizeof(AN_SSID) <= 33 &&
                   sizeof(AN_WIFI_PASSWORD) <= 65,
               "Check Wi-Fi configuration");
#ifndef CONFIG_AN_COAP
_Static_assert(sizeof(AN_CLIENT_ID) > 1 && sizeof(AN_USER) > 1 && sizeof(AN_PASSWORD) > 1,
               "Missing MQTT credentials");
#endif
enum { IP_OK = 1, READY = 2, LOST = 4, RESYNC = 8, WIFI_RETRY = 16 };
static EventGroupHandle_t flags;
#ifndef CONFIG_AN_COAP
static QueueHandle_t inbox;
static esp_mqtt_client_handle_t client;
static int subscription;
typedef struct {
    size_t len;
    char body[AN_WIRE];
} message;
#endif
static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ip = data;
        ESP_LOGI(TAG, "IPv4 " IPSTR, IP2STR(&ip->ip_info.ip));
        xEventGroupSetBits(flags, IP_OK);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(flags, IP_OK | READY);
        xEventGroupSetBits(flags, LOST | WIFI_RETRY);
    }
}
#ifndef CONFIG_AN_COAP
static void mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    esp_mqtt_event_handle_t e = data;
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        subscription = esp_mqtt_client_subscribe(e->client, channels[0].rx, 1);
        if (subscription < 0)
            xEventGroupSetBits(flags, LOST);
        break;
    case MQTT_EVENT_SUBSCRIBED:
        if (e->msg_id == subscription) {
            xEventGroupSetBits(flags, READY | RESYNC);
            ESP_LOGI(TAG, "MQTT subscribed");
        }
        break;
    case MQTT_EVENT_DISCONNECTED:
    case MQTT_EVENT_ERROR:
        xEventGroupClearBits(flags, READY);
        xEventGroupSetBits(flags, LOST);
        break;
    case MQTT_EVENT_DATA: {
        if (e->retain || e->current_data_offset || e->data_len != e->total_data_len ||
            e->data_len < 1 || e->data_len > AN_WIRE || !e->topic ||
            e->topic_len != (int)strlen(channels[0].rx) ||
            memcmp(e->topic, channels[0].rx, e->topic_len))
            break;
        message m = {.len = (size_t)e->data_len};
        memcpy(m.body, e->data, m.len);
        if (xQueueSend(inbox, &m, 0) != pdTRUE)
            ESP_LOGW(TAG, "Command queue full");
        break;
    }
    default:
        break;
    }
}
#endif
static void network(void) {
    flags = xEventGroupCreate();
    if (!flags)
        abort();
#ifndef CONFIG_AN_COAP
    inbox = xQueueCreate(6, sizeof(message));
    if (!inbox)
        abort();
#endif

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    if (!esp_netif_create_default_wifi_sta())
        abort();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL));
    wifi_config_t wifi = {0};
    memcpy(wifi.sta.ssid, identity.ssid, 32);
    memcpy(wifi.sta.password, identity.pass, 64);
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi));
    ESP_ERROR_CHECK(esp_wifi_start());
    xEventGroupSetBits(flags, WIFI_RETRY);
#if defined(CONFIG_AN_USE_AES) || defined(CONFIG_AN_USE_TLS) || AN_OTA
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
#endif
}
static bool due(TickType_t now, TickType_t deadline) { return (int32_t)(now - deadline) >= 0; }
static void cloud_tick(void) {
    static TickType_t next_wifi;
    TickType_t now = xTaskGetTickCount();
    EventBits_t bits = xEventGroupGetBits(flags);
    if ((bits & WIFI_RETRY) && due(now, next_wifi)) {
        xEventGroupClearBits(flags, WIFI_RETRY);
        next_wifi = now + pdMS_TO_TICKS(5000);
        if (esp_wifi_connect() != ESP_OK)
            xEventGroupSetBits(flags, WIFI_RETRY);
    }
#ifdef CONFIG_AN_COAP
    an_coap_tick(&channels[0], (bits & IP_OK) != 0, AN_COAP_PEER);
#else
    static TickType_t next_mqtt, timeout;
    static unsigned failures;
#if defined(CONFIG_AN_USE_AES) || defined(CONFIG_AN_USE_TLS) || AN_OTA
    if (!client && time(NULL) < 1704067200)
        return;
#endif
    if (client && ((bits & LOST) || (!(bits & READY) && due(now, timeout)))) {
        esp_mqtt_client_destroy(client);
        client = NULL;
        xQueueReset(inbox);
        xEventGroupClearBits(flags, READY | RESYNC | LOST);
        failures = (failures + 1) % 6;
        next_mqtt = now + pdMS_TO_TICKS(failures ? 5000 : 300000);
        ESP_LOGW(TAG, "MQTT retry scheduled");
        return;
    }
    if (!client && (bits & IP_OK) && due(now, next_mqtt)) {
        xEventGroupClearBits(flags, LOST);
        esp_mqtt_client_config_t cfg = {
#ifdef CONFIG_AN_USE_TLS
            .broker.address.uri =
                failures < 3 ? "mqtts://mqtt.airngin.com:8883" : "mqtts://mqtt.airngin.ir:8883",
            .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
#else
            .broker.address.uri =
                failures < 3 ? "mqtt://mqtt.airngin.com:1883" : "mqtt://mqtt.airngin.ir:1883",
#endif
            .credentials.client_id = AN_CLIENT_ID,
            .credentials.username = AN_USER,
            .credentials.authentication.password = AN_PASSWORD,
            .session.protocol_ver = MQTT_PROTOCOL_V_3_1_1,
            .session.keepalive = 30,
            .network.timeout_ms = 15000,
            .network.disable_auto_reconnect = true,
            .buffer.size = 2048};
        client = esp_mqtt_client_init(&cfg);
        timeout = now + pdMS_TO_TICKS(35000);
        next_mqtt = now + pdMS_TO_TICKS(5000);
        if (client &&
            (esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event, NULL) != ESP_OK ||
             esp_mqtt_client_start(client) != ESP_OK))
            xEventGroupSetBits(flags, LOST);
    }
    if (!client || !(bits & READY))
        return;
    if (bits & RESYNC) {
        failures = 0;
        sync_all();
        xEventGroupClearBits(flags, RESYNC);
    }
    static message msg;
    if (xQueueReceive(inbox, &msg, 0) == pdTRUE) {
#ifdef CONFIG_AN_USE_AES
        bool ok =
            an_open(&channels[0], msg.body, msg.len, time(NULL), esp_timer_get_time() / 1000000);
#else
        bool ok = an_receive(&channels[0], channels[0].rx, msg.body, msg.len, false);
#endif
        if (!ok)
            ESP_LOGW(TAG, "Rejected command");
    }
    for (an_device *d = &channels[0]; d; d = d->next) {
        if (!d->dirty)
            continue;
        char report[512];
#ifdef CONFIG_AN_USE_AES
        if (!an_seal(d, report, sizeof report, time(NULL)))
            return;
#else
        if (!an_report(d, report, sizeof report))
            return;
#endif
        if (esp_mqtt_client_enqueue(client, channels[0].tx, report, 0, 0, 0, true) < 0)
            return;
        ESP_LOGI(TAG, "Report queued: %s", d->key);
        d->dirty = false;
    }
#endif
}
#else
#define AN_PROJECT "LAB"
#define AN_SERIAL "DEMO01"
static void console_tick(void) {
    static char line[AN_MAX + 1];
    static size_t n;
    char c;
    for (int i = 0; i < 128 && read(STDIN_FILENO, &c, 1) == 1; i++) {
        if (c != '\r' && c != '\n') {
            if (n < AN_MAX)
                line[n++] = c;
            else
                n = AN_MAX + 1;
            continue;
        }
        if (!n)
            continue;
        bool ok = false;
        if (n <= AN_MAX) {
            line[n] = 0;
            if (!strcmp(line, "health")) {
                print_health();
                ok = true;
            } else if (n == 2 && !memcmp(line, "on", 2))
                ok = an_apply(&channels[0], "on", false);
            else if (n == 3 && !memcmp(line, "off", 3))
                ok = an_apply(&channels[0], "off", false);
            else if (n == 6 && !memcmp(line, "status", 6)) {
                sync_all();
                ok = true;
            } else if (line[0] != '{' && strchr(line, ' ')) {
                char *value = strchr(line, ' ');
                *value++ = 0;
                ok = an_apply(an_find(&channels[0], line), value, false);
            } else
                ok = an_receive(&channels[0], channels[0].rx, line, n, false);
        }
        n = 0;
        if (!ok)
            ESP_LOGW(TAG, "Rejected command");
        break;
    }
    char report[100];
    for (an_device *d = &channels[0]; d; d = d->next)
        if (d->dirty && an_report(d, report, sizeof report)) {
            ESP_LOGI(TAG, "%s %s", channels[0].tx, report);
            d->dirty = false;
        }
}
#endif
typedef struct {
    char key[33], value[33];
} update;
static QueueHandle_t updates;
const char *an_serial(void) { return channels[0].serial; }
const char *an_center(void) {
#ifdef CONFIG_AN_CLOUD
    return identity.center;
#else
    return "";
#endif
}
bool an_send(const char *key, const char *value) {
    if (!updates || !key || !value || strlen(value) > 32 || strlen(key) > 32)
        return false;
    an_device *d = an_find(channels, key);
    if (!d || !d->spec)
        return false;
    an_device copy = {.spec = d->spec};
    if (!an_apply(&copy, value, true))
        return false;
    update item;
    strcpy(item.key, key);
    strcpy(item.value, value);
    return xQueueSend(updates, &item, 0) == pdTRUE;
}
#include "rules.inc"
static bool sample_task(void *ctx) {
    update u;
    for (int i = 0; i < 8 && xQueueReceive(updates, &u, 0) == pdTRUE; i++)
        an_apply(an_find(channels, u.key), u.value, true);
    for (an_device *d = channels; d; d = d->next)
        if (d->input && !d->spec)
            an_sample(d, an_hardware()->read_pin(d->pin) != 0);
    return true;
}
static bool rule_task(void *ctx) {
    design_tick();
    return true;
}
static bool link_task(void *ctx) {
#ifdef CONFIG_AN_CLOUD
    static bool online;
    cloud_tick();
    bool active = (xEventGroupGetBits(flags) & IP_OK) != 0;
    if (online != active) {
        online = active;
        an_publish(AN_LINK, "wifi", online ? "up" : "down");
    }
#if AN_OTA
    if (active)
        ota_tick();
#endif
#else
    console_tick();
#endif
    return true;
}
static bool observe(void *ctx) {
    static char previous[AN_LIMIT][33];
    for (an_device *d = channels; d; d = d->next) {
        char *prev = previous[d - channels];
        const char *v = an_value(d);
        if (strcmp(prev, v) && an_publish(AN_CHANGE, d->key, v))
            strcpy(prev, v);
    }
    return true;
}
static void print_health(void) {
    an_health h = an_diagnostics();
    printf("AN_HEALTH boots=%lu uptime_ms=%llu reset=%lu free_heap=%lu services=%u events=%lu "
           "dropped=%lu errors=%lu watchdog=%d feeds=%lu max_tick_ms=%lu\n",
           (unsigned long)h.boots, (unsigned long long)h.uptime_ms, (unsigned long)h.reset_reason,
           (unsigned long)h.heap_free, h.running, (unsigned long)h.events, (unsigned long)h.dropped,
           (unsigned long)h.errors, h.watchdog, (unsigned long)h.feeds,
           (unsigned long)h.max_tick_ms);
}
static bool diagnostics_task(void *ctx) {
    print_health();
    return true;
}
static void run(void *arg) {
#ifdef CONFIG_AN_CLOUD
#ifdef CONFIG_AN_USE_AES
    if (!an_crypto_init(&channels[0], AN_ENCRYPTION_KEY)) {
        ESP_LOGE(TAG, "Invalid device key; output remains off");
        vTaskDelete(NULL);
        return;
    }
#endif
    network();
#if AN_OTA
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
#endif
    ESP_LOGI(TAG, "Starting network");
#else
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
    ESP_LOGI(TAG, "Serial demo: <key> <value> / status / health");
#endif
    if (!an_service_add((an_service){.name = "samples", .tick = sample_task}) ||
        !an_service_add((an_service){.name = "logic", .tick = rule_task}) ||
        !an_service_add((an_service){.name = "transport", .tick = link_task}) ||
        !an_service_add((an_service){.name = "events", .tick = observe}) ||
        !an_service_add(
            (an_service){.name = "diagnostics", .tick = diagnostics_task, .period_ms = 60000}) ||
        !an_watchdog(true) || !an_services_start())
        abort();
    for (;;) {
        an_system_tick();
        vTaskDelay(pdMS_TO_TICKS(20) + 1);
    }
}
static bool skip_output(int pin, bool level) { return true; }
static bool rule_literal(const an_channel *c, const char *v) {
    if (!v || !*v)
        return false;
    if (!c->kind)
        return !strcmp(v, "on") || !strcmp(v, "off");
    if (!strcmp(c->kind, "number")) {
        double n;
        return rule_number(c, v, &n);
    }
    if (!strcmp(c->kind, "enum") && !c->options)
        return false;
    /* Use the core's enum/text checks without GPIO writes or command callbacks. */
    an_device probe = {.spec = c};
    return an_apply(&probe, v, true);
}
static bool rule_valid(const an_rule *r, const an_channel *list, size_t count) {
    if (r->source >= count || r->target >= count || r->source == r->target || r->op > 2)
        return false;
    const an_channel *src = &list[r->source], *dst = &list[r->target];
    if (dst->input || (r->op && (!src->kind || strcmp(src->kind, "number"))))
        return false;
    return rule_literal(src, r->when) && rule_literal(dst, r->value);
}
void an_begin(const an_channel *list, size_t count) {
    if (!count || count > AN_LIMIT || !list || channels[0].write)
        abort();
    for (size_t i = 0; i < rule_count; i++)
        if (!rule_valid(&automation[i], list, count))
            abort();
    if (!an_hardware() && !an_esp_init())
        abort();
#ifdef CONFIG_AN_CLOUD
    enroll();
#if AN_BLE || AN_AP
    radio_setup();
#endif
    const char *serial = identity.serial;
#else
    const char *serial = AN_SERIAL;
#endif
    updates = xQueueCreate(16, sizeof(update));
    if (!updates)
        abort();
    for (size_t i = 0; i < count; i++) {
        const an_channel c = list[i];
        if (c.kind && (!c.initial || (!strcmp(c.kind, "enum") && !c.options)))
            abort();
        if (!c.key || (!c.kind && (c.pin < 0 || c.pin > 63)))
            abort();
        for (size_t j = 0; j < i; j++)
            if ((!c.kind && list[j].pin == c.pin) || !strcmp(list[j].key, c.key))
                abort();
    }
    for (size_t i = 0; i < count; i++) {
        const an_channel c = list[i];
        an_device *d = &channels[i];
        if (c.kind) {
            if (!an_init(d, AN_PROJECT, serial, c.key, 0, false, skip_output))
                abort();
            d->spec = &list[i];
            d->input = c.input;
            if (!an_apply(d, c.initial, true))
                abort();
            if (i)
                channels[i - 1].next = d;
            continue;
        }
        if (!an_hardware()->pin_mode(c.pin, c.input, c.low))
            abort();
        if (!an_init(d, AN_PROJECT, serial, c.key, c.pin, c.low, c.input ? skip_output : output))
            abort();
        d->input = c.input;
        if (i)
            channels[i - 1].next = d;
        if (c.input)
            d->state = (an_hardware()->read_pin(c.pin) != 0) != c.low;
    }
    sync_all();
    if (xTaskCreate(run, "airngin", 16384, NULL, 5, NULL) != pdPASS)
        abort();
}
void an_start(const char *key, int pin, bool low) {
    const an_channel single = {key, pin, low, false, NULL, NULL, NULL, 0, 0};
    an_begin(&single, 1);
}
