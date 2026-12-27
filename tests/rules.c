#include "airngin.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef TEST_TICK_HZ
#define TEST_TICK_HZ 1000U
#endif
typedef uint32_t TickType_t;
static TickType_t mockTicks;
#define xTaskGetTickCount() mockTicks
#define pdMS_TO_TICKS(x) ((TickType_t)((uint64_t)(x) * TEST_TICK_HZ / 1000U))
static an_device channels[AN_LIMIT];
static unsigned warnings;
static char warning[128];
#define TAG "airngin"
#define ESP_LOGW(tag, ...)                                                                         \
    do {                                                                                           \
        warnings++;                                                                                \
        snprintf(warning, sizeof warning, __VA_ARGS__);                                            \
    } while (0)
#include "rules.inc"

static unsigned writes[3], commands;
static bool writable;

static bool write_pin(int pin, bool level) {
    assert(level && (pin == 1 || pin == 2));
    writes[pin]++;
    return pin == 2 || writable;
}

static void command(const char *key, const char *value) {
    assert(key && !strcmp(value, "on"));
    commands++;
}

static void setup(const an_rule *rules, size_t count, const unsigned *periods) {
    memset(channels, 0, sizeof channels);
    channels[0].state = true;
    for (int i = 1; i <= 2; i++) {
        channels[i - 1].next = &channels[i];
        channels[i].write = write_pin;
        channels[i].pin = i;
    }
    writable = false;
    writes[1] = writes[2] = commands = warnings = 0;
    an_on_command(command);
    an_design(rules, count, periods);
}

static void tick(TickType_t now) {
    mockTicks = now;
    design_tick();
}

static const an_rule outputs[] = {{0, 0, 1, "on", "on"}, {0, 0, 2, "on", "on"}};

static void retry_success(TickType_t start) {
    setup(outputs, 1, NULL);
    tick(start);
    assert(writes[1] == 1 && !channels[1].state && !channels[1].dirty && commands == 0);
    writable = true;
    TickType_t due = start + pdMS_TO_TICKS(250);
    tick(due - 1);
    assert(writes[1] == 1);
    tick(due);
    assert(writes[1] == 2 && channels[1].state && channels[1].dirty && commands == 1);
    assert(warnings == 1 && strstr(warning, "Rule 0 target 1") && strstr(warning, "1/4"));
    channels[1].dirty = false;
    tick(due + pdMS_TO_TICKS(5000));
    assert(writes[1] == 2 && commands == 1 && !channels[1].dirty);
    channels[0].state = false;
    design_tick();
    channels[0].state = true;
    design_tick();
    assert(commands == 2);
}

static void retry_limit(void) {
    const unsigned periods[] = {1, 0, 0};
    setup(outputs, 2, periods);
    tick(0);
    assert(writes[1] == 1 && writes[2] == 1 && channels[2].state && commands == 1);
    const TickType_t waits[] = {pdMS_TO_TICKS(250), pdMS_TO_TICKS(500), pdMS_TO_TICKS(1000)};
    for (unsigned i = 0; i < 3; i++) {
        TickType_t due = mockTicks + waits[i];
        tick(due - 1);
        assert(writes[1] == i + 1);
        tick(due);
        assert(writes[1] == i + 2 && warnings == i + 2);
    }
    assert(channels[0].dirty && !channels[1].dirty && !channels[1].state);
    assert(strstr(warning, "exhausted"));
    writable = true;
    for (unsigned i = 0; i < 100; i++)
        tick(mockTicks + pdMS_TO_TICKS(5000));
    assert(writes[1] == 4 && warnings == 4 && commands == 1 && writes[2] == 1);
    channels[0].state = false;
    design_tick();
    channels[0].state = true;
    design_tick();
    assert(writes[1] == 5 && channels[1].state && commands == 3);
    puts("PASS bounded backoff, exhaustion, re-arm, independent rule and periodic report");
}

static void cancel_retry(void) {
    setup(outputs, 1, NULL);
    tick(0);
    channels[0].state = false;
    tick(1);
    channels[0].state = true;
    design_tick();
    assert(writes[1] == 2 && warnings == 2);
    channels[0].state = false;
    writable = true;
    tick(1 + pdMS_TO_TICKS(250));
    assert(writes[1] == 2 && commands == 0 && !channels[1].state);
    channels[0].state = true;
    design_tick();
    assert(writes[1] == 3 && commands == 1);
    an_design(outputs, 1, NULL);
    design_tick();
    assert(commands == 2);
    puts("PASS pending retry cancellation and fresh design after success");
}

static void late_retry(void) {
    setup(outputs, 1, NULL);
    tick(0);
    TickType_t late = pdMS_TO_TICKS(10000);
    tick(late);
    tick(late);
    tick(late + pdMS_TO_TICKS(500) - 1);
    assert(writes[1] == 2 && warnings == 2 && commands == 0);
    writable = true;
    tick(late + pdMS_TO_TICKS(500));
    assert(writes[1] == 3 && commands == 1);
    puts("PASS late pass schedules from actual failure without catch-up");
}

static void invalid_value(void) {
    const an_rule invalid[] = {{0, 0, 1, "on", "invalid"}};
    setup(invalid, 1, NULL);
    tick(0);
    tick(0);
    assert(warnings == 1 && writes[1] == 0 && commands == 0 && !channels[1].dirty);
    an_design(outputs, 1, NULL);
    writable = true;
    design_tick();
    assert(writes[1] == 1 && commands == 1 && channels[1].state);
    puts("PASS rejected value and fresh design during backoff");
}

int main(void) {
    retry_success(0);
    retry_success(UINT32_MAX - pdMS_TO_TICKS(250) / 2);
    puts("PASS transient failure, successful latch, re-arm and tick wrap");
    retry_limit();
    cancel_retry();
    late_retry();
    invalid_value();
    an_on_command(NULL);
    memset(channels, 0, sizeof channels);
    mockTicks = 0;
    static const an_channel a = {"temp", -1, 0, 1, "number", "20", "", -40, 125},
                            b = {"fan", -1, 0, 0, "enum", "auto", "|auto|low|high|", 0, 1};
    channels[0].spec = &a;
    channels[0].next = channels + 1;
    channels[1].spec = &b;
    const an_rule r[] = {{0, 1, 1, "28", "high"}, {0, 2, 1, "24", "low"}};
    unsigned periods[] = {5, 0};
    an_design(r, 2, periods);
    assert(an_apply(channels, "30", true));
    design_tick();
    assert(!strcmp(channels[1].value, "high"));
    assert(an_apply(&channels[1], "auto", false));
    design_tick();
    assert(!strcmp(channels[1].value, "auto"));
    assert(an_apply(channels, "21", true));
    design_tick();
    assert(!strcmp(channels[1].value, "low"));
    channels[0].dirty = false;
    mockTicks = pdMS_TO_TICKS(5000) - 1;
    design_tick();
    assert(!channels[0].dirty);
    mockTicks = pdMS_TO_TICKS(5000);
    design_tick();
    assert(channels[0].dirty);
    puts("PASS edge rules and periodic report");
}
