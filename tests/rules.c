#include "airngin.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned TickType_t;
static unsigned mockTicks;
#define xTaskGetTickCount() mockTicks
#define pdMS_TO_TICKS(x) (x)
static an_device channels[AN_LIMIT];
#include "rules.inc"
int main(void) {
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
    mockTicks = 4999;
    design_tick();
    assert(!channels[0].dirty);
    mockTicks = 5000;
    design_tick();
    assert(channels[0].dirty);
    puts("PASS edge rules and periodic report");
}
