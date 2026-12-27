/* Exercise the real an_begin and design_tick with a fake board and no owner task. */
#include "airngin.h"
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned modes, writes, commands, queues, starts;
static bool pin_mode(int pin, bool input, bool low) {
    modes++;
    return true;
}
static bool write_pin(int pin, bool level) {
    writes++;
    return true;
}
static int read_pin(int pin) { return 0; }
static void command(const char *key, const char *value) { commands++; }
static const an_hal *board(void) {
    static const an_hal h = {.pin_mode = pin_mode, .write_pin = write_pin, .read_pin = read_pin};
    return &h;
}
bool an_esp_init(void) { return false; }
static jmp_buf rejected;
typedef unsigned TickType_t;
typedef void *QueueHandle_t;
#define pdTRUE 1
#define pdPASS 1
#define pdMS_TO_TICKS(ms) (ms)
#define xTaskGetTickCount() 0U
#define vTaskDelay(ms) ((void)0)
#define xTaskCreate(fn, ...) ((void)(fn), ++starts, pdPASS)
#define xQueueCreate(...) (++queues, (void *)&queues)
#define xQueueSend(...) 0
#define xQueueReceive(...) 0
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define an_hardware() board()
#define abort() longjmp(rejected, 1)
#include "esp.c"
#undef abort

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
enum { TEMP, FAN, NOTE, BUTTON, RELAY, SETPOINT };
static an_channel config[] = {
    {"temp", -1, false, true, "number", "25", "", -40, 125},
    {"fan", -1, false, false, "enum", "auto", "|auto|low|high|", 0, 0},
    {"note", -1, false, false, "text", "ready", "", 0, 0},
    {"button", 4, false, true, NULL, NULL, NULL, 0, 0},
    {"relay", 5, true, false, NULL, NULL, NULL, 0, 0},
    {"setpoint", -1, false, false, "number", "5", "", 0, 10},
};
static unsigned checks, failures;
static void check(bool ok, const char *label) {
    checks++;
    if (!ok) {
        failures++;
        fprintf(stderr, "FAIL %s\n", label);
    }
}
static bool begin(const an_rule *rules, size_t n) {
    memset(channels, 0, sizeof channels);
    modes = writes = commands = queues = starts = 0;
    if (setjmp(rejected))
        return false;
    an_design(rules, n, NULL);
    an_begin(config, COUNT(config));
    return true;
}
static void expect(an_rule r, bool valid, const char *label) {
    bool started = begin(&r, 1);
    /* One active-low relay initialization is the only expected physical write. */
    bool effects = valid ? modes == 2 && writes == 1 && queues == 1 && starts == 1
                         : !modes && !writes && !queues && !starts;
    if (started != valid || !effects || commands)
        fprintf(stderr, "op=%u src=%u dst=%u started=%d queues=%u writes=%u commands=%u  ",
                r.op, r.source, r.target, started, queues, writes, commands);
    check(started == valid && effects && !commands, label);
}

static void startup(void) {
    static const char *bad[] = {NULL, "", " ", "abc", "25C", " 25", "25 ", "0x1p2",
                                "+", ".", "1.2.3", "1e", "1e+", "1e9999", "-1e-9999",
                                "NaN", "-Inf", "Infinity", "000000000000000000000000000000001"};
    for (size_t i = 0; i < COUNT(bad); i++) {
        const char *v = bad[i];
        char msg[100];
        snprintf(msg, sizeof msg, "invalid numeric literal [%s]", v ? v : "NULL");
        expect((an_rule){TEMP, 1, FAN, v, "high"}, false, msg);
        expect((an_rule){TEMP, 0, FAN, v, "high"}, false, msg);
        expect((an_rule){BUTTON, 0, SETPOINT, "on", v}, false, msg);
    }
    const an_rule invalid[] = {
        {UINT_MAX, 0, FAN, "on", "low"}, {TEMP, 1, COUNT(config), "20", "low"},
        {TEMP, 3, FAN, "20", "low"}, {FAN, 0, FAN, "auto", "high"},
        {FAN, 0, TEMP, "auto", "20"}, {FAN, 0, BUTTON, "auto", "on"},
        {TEMP, 1, FAN, "-41", "high"}, {TEMP, 2, FAN, "125.1", "high"},
        {TEMP, 0, FAN, "126", "low"}, {TEMP, 2, SETPOINT, "10", "-1"},
        {TEMP, 1, SETPOINT, "10", "10.1"}, {BUTTON, 1, RELAY, "0", "on"},
        {BUTTON, 2, RELAY, "off", "on"}, {NOTE, 1, RELAY, "1", "off"},
        {NOTE, 2, RELAY, "2", "off"}, {FAN, 1, RELAY, "auto", "on"},
        {FAN, 2, RELAY, "low", "on"}, {BUTTON, 0, RELAY, "ON", "on"},
        {BUTTON, 0, RELAY, "off", "1"}, {BUTTON, 0, RELAY, "on", NULL},
        {FAN, 0, RELAY, "au", "off"}, {FAN, 0, NOTE, "auto|low", "ok"},
        {NOTE, 0, FAN, "ready", "fast"}, {NOTE, 0, FAN, "ready", "low|high"},
        {NOTE, 0, FAN, "", "low"}, {NOTE, 0, RELAY, "a\nb", "on"},
        {NOTE, 0, FAN, "a\\b", "high"}, {NOTE, 0, FAN, "a\"b", "high"},
        {TEMP, 2, NOTE, "10", ""}, {TEMP, 1, NOTE, "10", "x\ty"},
        {TEMP, 1, NOTE, "10", "a\\b"}, {TEMP, 1, NOTE, "10", "a\"b"},
        {TEMP, 1, NOTE, "10", "012345678901234567890123456789012"},
        {NOTE, 0, FAN, "012345678901234567890123456789012", "low"},
    };
    for (size_t i = 0; i < COUNT(invalid); i++) {
        char msg[64];
        snprintf(msg, sizeof msg, "reject invalid[%zu] before setup", i);
        expect(invalid[i], false, msg);
    }
    config[FAN].options = "|auto|1|2|";
    expect((an_rule){FAN, 1, RELAY, "1", "on"}, false, "numeric-looking enum");
    expect((an_rule){FAN, 0, RELAY, "1", "on"}, true, "exact enum digit");
    config[FAN].options = NULL;
    expect((an_rule){FAN, 0, NOTE, "auto", "ok"}, false, "missing source options");
    expect((an_rule){TEMP, 2, FAN, "20", "low"}, false, "missing target options");
    config[FAN].options = "|auto|low|high|";
    config[TEMP].min = NAN;
    expect((an_rule){TEMP, 1, FAN, "25", "low"}, false, "NaN lower bound");
    config[TEMP].min = -40;
    config[SETPOINT].max = INFINITY;
    expect((an_rule){TEMP, 1, SETPOINT, "25", "5"}, false, "infinite upper bound");
    config[SETPOINT].max = 10;
    const an_rule valid[] = {
        {TEMP, 1, FAN, "-40", "high"}, {TEMP, 2, FAN, "125", "low"},
        {TEMP, 0, SETPOINT, "25.0", "0"}, {TEMP, 1, SETPOINT, "+2.5e+1", "10"},
        {TEMP, 2, SETPOINT, "-.5", "1E-2"}, {BUTTON, 0, RELAY, "off", "on"},
        {RELAY, 0, FAN, "on", "auto"}, {FAN, 0, NOTE, "low", "سلام"},
        {NOTE, 0, RELAY, "ready", "off"}, {NOTE, 0, FAN, "25", "auto"},
        {SETPOINT, 1, NOTE, "0", "01234567890123456789012345678901"},
    };
    for (size_t i = 0; i < COUNT(valid); i++)
        expect(valid[i], true, "accept valid rule without preflight side effects");
    an_rule mixed[] = {valid[0], invalid[7]};
    check(!begin(mixed, 2) && !modes && !writes && !commands && !queues && !starts,
          "invalid second rule rejects entire table");
    check(begin(NULL, 0), "zero rules");
    check(!begin(NULL, 1), "missing rules");
    check(!begin(valid, AN_LIMIT + 1), "too many rules");
}

static void runtime(void) {
    char limit[12] = "28";
    const an_rule rules[] = {{TEMP, 1, FAN, limit, "high"}, {TEMP, 2, FAN, "24", "low"},
                             {TEMP, 0, NOTE, "25.0", "matched"}, {BUTTON, 0, RELAY, "on", "on"}};
    bool ok = begin(rules, COUNT(rules));
    check(ok, "runtime setup");
    if (!ok)
        return;
    design_tick();
    check(!commands && !strcmp(an_value(&channels[NOTE]), "ready"), "25 differs from 25.0");
    /* Inject faults after preflight to test the evaluator independently. */
    strcpy(limit, "oops");
    design_tick();
    check(!commands && !strcmp(an_value(&channels[FAN]), "auto"), "bad threshold is not zero");
    strcpy(limit, "28");
    commands = 0;
    strcpy(channels[TEMP].value, "bad");
    design_tick();
    check(!commands, "bad sample is not zero");
    commands = 0;
    strcpy(channels[TEMP].value, "30C");
    design_tick();
    check(!commands, "numeric prefix cannot trigger");
    commands = 0;
    check(an_apply(&channels[TEMP], "28", true), "update to boundary");
    design_tick();
    check(!commands, "strict greater");
    check(an_apply(&channels[TEMP], "3e1", true), "valid exponent");
    design_tick();
    check(commands == 1 && !strcmp(an_value(&channels[FAN]), "high"), "first rising edge");
    strcpy(channels[TEMP].value, "NaN");
    design_tick();
    check(an_apply(&channels[TEMP], "30", true), "recover valid sample");
    design_tick();
    check(commands == 1, "invalid sample does not rearm a latched rule");
    commands = 0;
    check(an_apply(&channels[TEMP], "24", true), "update to low boundary");
    design_tick();
    check(!commands, "strict less");
    check(an_apply(&channels[TEMP], "21", true), "low sample");
    design_tick();
    check(commands == 1 && !strcmp(an_value(&channels[FAN]), "low"), "less-than edge");
    check(an_apply(&channels[TEMP], "25.0", true), "exact numeric string");
    design_tick();
    check(commands == 2 && !strcmp(an_value(&channels[NOTE]), "matched"), "exact equality");
    channels[BUTTON].state = true;
    check(an_apply(&channels[TEMP], "30", true), "second high");
    design_tick();
    design_tick();
    check(commands == 4 && writes == 2 && channels[RELAY].state &&
              !strcmp(an_value(&channels[FAN]), "high"), "GPIO action and rearm only once");
    if (!setjmp(rejected)) {
        an_design(NULL, 0, NULL);
        check(false, "reject design replacement after startup");
    } else {
        check(true, "reject design replacement after startup");
    }
}
int main(void) {
    an_on_command(command);
    startup();
    runtime();
    printf("%s rule validation: %u checks, %u failures\n", failures ? "FAIL" : "PASS", checks,
           failures);
    return failures != 0;
}
