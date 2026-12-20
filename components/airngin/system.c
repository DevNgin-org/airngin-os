#include "an_system.h"
#include <string.h>
#include <limits.h>
static const an_hal *io;
static an_health health;
static uint64_t origin;
static struct {
    an_service def;
    uint64_t next;
    bool running;
} tasks[AN_SERVICES];
static struct {
    an_listener fn;
    void *ctx;
} subs[AN_LISTENERS];
static an_event queue[AN_EVENTS];
static unsigned count, listeners, head, used;
static bool busy, started;
static int requested[AN_SERVICES];
static bool key_ok(const char *s) {
    return s && *s && strlen(s) <= 15 && *s != '_' &&
           strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ==
               strlen(s);
}
bool an_store_get(const char *k, void *dst, size_t *n) {
    return io && key_ok(k) && dst && n && *n && *n <= AN_BLOB_MAX && io->load(k, dst, n);
}
bool an_store_put(const char *k, const void *src, size_t n) {
    return io && key_ok(k) && src && n && n <= AN_BLOB_MAX && io->save(k, src, n);
}
bool an_store_delete(const char *k) { return io && key_ok(k) && io->erase(k); }
const an_hal *an_hardware(void) { return io; }
bool an_subscribe(an_listener fn, void *ctx) {
    if (!fn || listeners == AN_LISTENERS || busy || started)
        return false;
    subs[listeners].fn = fn;
    subs[listeners++].ctx = ctx;
    return true;
}
bool an_publish(an_kind kind, const char *key, const char *value) {
    if (!io || !key || !value || strlen(key) > 32 || strlen(value) > 32)
        return false;
    if (used == AN_EVENTS) {
        health.dropped++;
        return false;
    }
    an_event *e = queue + (head + used) % AN_EVENTS;
    e->kind = kind;
    strcpy(e->key, key);
    strcpy(e->value, value);
    used++;
    return true;
}
static void fault(const char *name, const char *why) {
    health.errors++;
    an_publish(AN_FAULT, name, why);
}
bool an_system_init(const an_hal *h) {
    if (io || !h || !h->millis || !h->pin_mode || !h->read_pin || !h->write_pin || !h->load ||
        !h->save || !h->erase || !h->watch || !h->feed || !h->heap || !h->reset_reason)
        return false;
    io = h;
    origin = h->millis();
    health.reset_reason = h->reset_reason();
    size_t n = sizeof health.boots;
    if (!h->load("_boots", &health.boots, &n) || n != sizeof health.boots)
        health.boots = 0;
    health.boots++;
    if (!h->save("_boots", &health.boots, sizeof health.boots))
        fault("storage", "boot counter");
    return an_publish(AN_BOOT, "system", "ready");
}
bool an_watchdog(bool enabled) {
    if (!io)
        return false;
    if (enabled == health.watchdog)
        return true;
    if (!io->watch(enabled)) {
        fault("watchdog", "switch");
        return false;
    }
    health.watchdog = enabled;
    return true;
}
bool an_service_add(an_service s) {
    if (started || busy || !key_ok(s.name) || !s.tick || count == AN_SERVICES)
        return false;
    for (unsigned i = 0; i < count; i++)
        if (!strcmp(tasks[i].def.name, s.name))
            return false;
    tasks[count++].def = s;
    return true;
}
static bool change(unsigned i, bool on) {
    an_service *s = &tasks[i].def;
    if (tasks[i].running == on)
        return true;
    an_action fn = on ? s->start : s->stop;
    if (fn && !fn(s->context)) {
        fault(s->name, on ? "start" : "stop");
        return false;
    }
    tasks[i].running = on;
    tasks[i].next = 0;
    if (on)
        health.running++;
    else
        health.running--;
    return true;
}
bool an_service_enable(const char *name, bool on) {
    if (!started || !name)
        return false;
    for (unsigned i = 0; i < count; i++)
        if (!strcmp(tasks[i].def.name, name)) {
            if (busy) {
                requested[i] = on ? 1 : -1;
                return true;
            }
            busy = true;
            bool ok = change(i, on);
            busy = false;
            return ok;
        }
    return false;
}
bool an_services_start(void) {
    if (!io || started || busy)
        return false;
    busy = true;
    for (unsigned i = 0; i < count; i++)
        if (!change(i, true)) {
            while (i)
                change(--i, false);
            busy = false;
            return false;
        }
    busy = false;
    started = true;
    return true;
}
void an_services_stop(void) {
    if (!started || busy)
        return;
    busy = true;
    for (unsigned i = count; i; i--)
        change(i - 1, false);
    started = health.running != 0;
    busy = false;
}
void an_system_tick(void) {
    if (!started || busy)
        return;
    busy = true;
    uint64_t now = io->millis();
    for (unsigned i = 0; i < count; i++)
        if (requested[i]) {
            int action = requested[i];
            requested[i] = 0;
            change(i, action > 0);
        }
    for (unsigned i = 0; i < count; i++) {
        an_service *s = &tasks[i].def;
        if (!tasks[i].running || now < tasks[i].next)
            continue;
        tasks[i].next = now + s->period_ms;
        if (!s->tick(s->context)) {
            fault(s->name, "tick");
            change(i, false);
        }
    }
    unsigned n = used;
    while (n--) {
        an_event e = queue[head];
        head = (head + 1) % AN_EVENTS;
        used--;
        health.events++;
        for (unsigned j = 0; j < listeners; j++)
            subs[j].fn(&e, subs[j].ctx);
    }
    uint64_t elapsed = io->millis() - now;
    if (elapsed > health.max_tick_ms)
        health.max_tick_ms = elapsed > UINT32_MAX ? UINT32_MAX : (uint32_t)elapsed;
    if (health.watchdog) {
        if (io->feed())
            health.feeds++;
        else
            fault("watchdog", "feed");
    }
    busy = false;
}
an_health an_diagnostics(void) {
    an_health h = health;
    if (io) {
        h.uptime_ms = io->millis() - origin;
        h.heap_free = io->heap();
    }
    return h;
}
