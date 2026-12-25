// Copy to main/main.cpp alongside the matching examples/thermostat/device.h. Simulated data only.
#include "airngin.h"
#include "device.h"
#include <cstdio>
#include <cstdlib>

static bool sample(void *) {
    static unsigned index;
    static const char *samples[] = {"30", "26", "21", "26"};
    return an_send("temp", samples[index++ % 4]);
}
static void observe(const an_event *event, void *) {
    if (event->kind == AN_BOOT) {
        const uint32_t boots = an_diagnostics().boots;
        if (!an_store_put("lastBoot", &boots, sizeof boots))
            std::puts("NVS write failed");
    }
    if (event->kind == AN_CHANGE)
        std::printf("change %s = %s\n", event->key, event->value);
}
extern "C" void app_main() {
    const an_service sensor = {"sensor", 10000, nullptr, sample, nullptr, nullptr};
    if (!an_subscribe(observe, nullptr) || !an_service_add(sensor))
        std::abort();
    AIRNGIN_RELAY();
}
