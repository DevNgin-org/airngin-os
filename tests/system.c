#include "an_system.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint64_t now;
static int ticks, starts, stops, delivered, feeds;
static uint32_t blob;
static bool stored, bad_write, bad_feed, fail_start = true, fail_tick;
static uint64_t clock_ms(void) { return now; }
static bool mode(int p, bool in, bool low) { return p == 4; }
static bool output(int p, bool v) { return p == 4 && v; }
static int read_pin(int p) { return p == 4; }
static bool get(const char *k, void *v, size_t *n) {
    if (!stored || *n < sizeof blob)
        return false;
    memcpy(v, &blob, sizeof blob);
    *n = sizeof blob;
    return true;
}
static bool put(const char *k, const void *v, size_t n) {
    if (bad_write || n != sizeof blob)
        return false;
    memcpy(&blob, v, n);
    stored = true;
    return true;
}
static bool erase(const char *k) {
    stored = false;
    return true;
}
static bool watch(bool v) { return true; }
static bool feed(void) {
    feeds++;
    return !bad_feed;
}
static uint32_t metric(void) { return 123; }
static bool start(void *ctx) {
    starts++;
    return true;
}
static bool maybe(void *ctx) { return !fail_start; }
static bool stop(void *ctx) {
    stops++;
    return true;
}
static bool tick(void *ctx) {
    ticks++;
    now += 2;
    return !fail_tick;
}
static bool idle(void *ctx) { return true; }
static void listener(const an_event *e, void *ctx) {
    delivered++;
    if (e->kind == AN_USER && !strcmp(e->key, "pause"))
        assert(an_service_enable("other", false));
    if (e->kind == AN_BOOT)
        assert(an_publish(AN_USER, "deferred", "ok"));
}
int main(void) {
    static const an_hal h = {clock_ms, mode,  read_pin, output, get,   put,
                             erase,    watch, feed,     metric, metric};
    assert(!an_system_init(NULL));
    assert(an_subscribe(listener, NULL));
    assert(an_system_init(&h) && !an_system_init(&h));
    assert(an_hardware()->read_pin(4) && an_hardware()->write_pin(4, true));
    assert(an_hardware()->pin_mode(4, false, false));
    assert(an_diagnostics().boots == 1 && blob == 1);
    uint32_t x = 87, y = 0;
    size_t n = sizeof y;
    assert(!an_store_put("_boots", &x, n) && !an_store_put("bad/key", &x, n));
    assert(!an_store_put("x", &x, 513));
    bad_write = true;
    assert(!an_store_put("x", &x, n));
    bad_write = false;
    assert(an_store_put("x", &x, n) && an_store_get("x", &y, &n) && x == y);
    assert(an_store_delete("x") && !an_store_get("x", &y, &n));
    an_service s = {"periodic", 100, start, tick, stop, NULL};
    assert(an_service_add(s) && !an_service_add(s));
    assert(an_service_add((an_service){.name = "other", .start = maybe, .tick = idle}));
    assert(!an_services_start() && stops == 1 && an_diagnostics().running == 0);
    fail_start = false;
    assert(an_services_start() && starts == 2);
    assert(an_watchdog(true));
    an_system_tick();
    assert(ticks == 1 && delivered == 2 && feeds == 1);
    an_system_tick();
    assert(ticks == 1 && delivered == 3);
    now = 100;
    an_system_tick();
    assert(ticks == 2);
    assert(an_service_enable("periodic", false));
    now = 400;
    an_system_tick();
    assert(ticks == 2);
    assert(an_service_enable("periodic", true));
    fail_tick = true;
    an_system_tick();
    assert(ticks == 3 && an_diagnostics().running == 1);
    for (int i = 0; i < AN_EVENTS; i++)
        assert(an_publish(AN_USER, "queue", "test"));
    assert(!an_publish(AN_USER, "extra", "drop"));
    bad_feed = true;
    an_system_tick();
    an_health d = an_diagnostics();
    assert(d.errors == 3 && d.dropped == 1 && d.max_tick_ms == 2 && d.heap_free == 123 &&
           d.reset_reason == 123);
    bad_feed = false;
    assert(an_publish(AN_USER, "pause", ""));
    an_system_tick();
    an_system_tick();
    assert(an_diagnostics().running == 0);
    assert(an_watchdog(false));
    an_services_stop();
    assert(an_diagnostics().running == 0);
    puts("PASS HAL, service rollback and lifecycle, events, storage, diagnostics, watchdog");
}
