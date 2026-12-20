#pragma once
#include "an_system.h"
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define AIRNGIN_VERSION "1.0.0"
#define AN_MAX 768
typedef bool (*an_write)(int pin, bool level);
#define AN_LIMIT 16
typedef struct {
    const char *key;
    int pin;
    bool low, input;
    const char *kind, *initial, *options;
    double min, max;
} an_channel;
typedef struct an_device {
    struct an_device *next;
    bool input;
    const an_channel *spec;
    char value[33];
    unsigned samples;
    char serial[49], key[33], rx[160], tx[160];
    int pin;
    bool low, state, dirty;
    an_write write;
} an_device;
/* Single owner. The writer returns true after applying a physical level. */
bool an_init(an_device *, const char *project, const char *serial, const char *key, int pin,
             bool active_low, an_write);
bool an_set(an_device *, bool on);
bool an_receive(an_device *, const char *topic, const char *payload, size_t length, bool retained);
bool an_report(const an_device *, char *out, size_t size);
an_device *an_find(an_device *d, const char *key);
void an_sample(an_device *d, bool physical);
const char *an_value(const an_device *);
bool an_apply(an_device *, const char *, bool local);
bool an_send(const char *key, const char *value);
typedef void (*an_handler)(const char *, const char *);
void an_on_command(an_handler handler);
const char *an_center(void);
const char *an_serial(void);
typedef struct {
    unsigned source, op, target;
    const char *when, *value;
} an_rule;
void an_design(const an_rule *, size_t, const unsigned *);
void an_begin(const an_channel *channels, size_t count);
void an_start(const char *key, int pin, bool active_low);
#ifdef __cplusplus
}
namespace AirNgin {
inline void relay(const char *key, int gpio, bool activeLow = false) {
    an_start(key, gpio, activeLow);
}
} // namespace AirNgin
#endif
