#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define AN_SERVICES 12
#define AN_LISTENERS 8
#define AN_EVENTS 32
#define AN_BLOB_MAX 512
/* One owner: configure before an_begin, then call from runtime callbacks only. */
typedef struct {
    uint64_t (*millis)(void);
    bool (*pin_mode)(int pin, bool input, bool low);
    int (*read_pin)(int pin);
    bool (*write_pin)(int pin, bool level);
    bool (*load)(const char *, void *, size_t *);
    bool (*save)(const char *, const void *, size_t);
    bool (*erase)(const char *);
    bool (*watch)(bool enable);
    bool (*feed)(void);
    uint32_t (*heap)(void);
    uint32_t (*reset_reason)(void);
} an_hal;
typedef enum { AN_BOOT = 1, AN_CHANGE, AN_LINK, AN_FAULT, AN_USER = 100 } an_kind;
typedef struct {
    an_kind kind;
    char key[33], value[33];
} an_event;
typedef void (*an_listener)(const an_event *, void *);
typedef bool (*an_action)(void *);
typedef struct {
    const char *name;
    uint32_t period_ms;
    an_action start, tick, stop;
    void *context;
} an_service;
typedef struct {
    uint64_t uptime_ms;
    uint32_t boots, heap_free, reset_reason, events, dropped, errors, feeds, max_tick_ms;
    unsigned running;
    bool watchdog;
} an_health;
bool an_system_init(const an_hal *);
const an_hal *an_hardware(void);
bool an_service_add(an_service service);
bool an_service_enable(const char *name, bool enabled);
bool an_services_start(void);
void an_services_stop(void);
void an_system_tick(void);
bool an_subscribe(an_listener listener, void *context);
bool an_publish(an_kind kind, const char *key, const char *value);
bool an_store_get(const char *key, void *dst, size_t *size);
bool an_store_put(const char *key, const void *src, size_t size);
bool an_store_delete(const char *key);
bool an_watchdog(bool enabled);
an_health an_diagnostics(void);
#ifdef __cplusplus
}
#endif
