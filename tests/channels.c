#include "airngin.h"
#include "coap.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int levels[16];
static bool write_pin(int pin, bool state) {
    levels[pin] = state;
    return true;
}
int main(void) {
    an_device a, b, c;
    assert(an_init(&a, "LAB", "D", "ch1", 4, false, write_pin));
    assert(an_init(&b, "LAB", "D", "ch2", 5, true, write_pin));
    assert(an_init(&c, "LAB", "D", "in1", 7, true, write_pin));
    a.next = &b;
    b.next = &c;
    c.input = true;
    c.dirty = false;
    const char *json =
        "{\"deviceSerial\":\"D\",\"data\":\"{\\\"key\\\":\\\"ch2\\\",\\\"value\\\":\\\"on\\\"}\"}";
    assert(an_receive(&a, a.rx, json, strlen(json), false));
    assert(!a.state && b.state && levels[5] == 0);
    assert(!an_set(&c, true));
    an_sample(&c, false);
    an_sample(&c, true);
    an_sample(&c, false);
    an_sample(&c, false);
    assert(!c.state && !c.dirty);
    an_sample(&c, false);
    assert(c.state && c.dirty);
    uint8_t packet[] = {0x40, 3,   0, 1,   0xb7, 'a', 'i', 'r', 'n', 'g',
                        'i',  'n', 3, 'c', 'h',  '2', 255, 'o', 'f', 'f'};
    uint8_t response[64];
    assert(an_coap(&a, packet, sizeof packet, response, 1, 1) > 0 && response[1] == 68);
    assert(!b.state && levels[5] == 1);
    packet[3] = 2;
    memcpy(packet + 13, "in1", 3);
    assert(an_coap(&a, packet, sizeof packet, response, 1, 2) > 0 && response[1] == 133 && c.state);
    packet[3] = 3;
    packet[1] = 1;
    size_t n = an_coap(&a, packet, 16, response, 1, 3);
    assert(response[1] == 69 && n >= 2 && !memcmp(response + n - 2, "on", 2));
    puts("PASS channel routing, polarity, input debounce, write protection, CoAP GET/PUT");
    an_channel spec = {"fan", -1, false, false, "enum", "auto", "|auto|low|high|", 0, 0};
    an_device f;
    assert(an_init(&f, "LAB", "D", "fan", 0, false, write_pin));
    c.next = &f;
    f.spec = &spec;
    assert(an_apply(&f, "auto", true));
    assert(!an_apply(&f, "auto|low", false));
    const char *cmd = "{\"deviceSerial\":\"D\",\"data\":\"{\\\"key\\\":\\\"fan\\\",\\\"value\\\":"
                      "\\\"high\\\"}\"}";
    assert(an_receive(&a, a.rx, cmd, strlen(cmd), false));
    assert(!strcmp(an_value(&f), "high"));
    packet[3] = 4;
    packet[1] = 3;
    memcpy(packet + 13, "fan", 3);
    memcpy(packet + 17, "low", 3);
    assert(an_coap(&a, packet, sizeof packet, response, 1, 4) > 0 && response[1] == 68);
    assert(!strcmp(an_value(&f), "low"));
    spec.kind = "number";
    spec.min = -40;
    spec.max = 125;
    f.input = true;
    assert(!an_apply(&f, "23.5", false));
    assert(an_apply(&f, "23.5", true));
    assert(!an_apply(&f, "126", true) && !an_apply(&f, "nan", true));
    char report[100];
    assert(an_report(&f, report, sizeof report) && strstr(report, "23.5"));
    spec.kind = "text";
    assert(an_apply(&f, "سلام", true) && !an_apply(&f, "\"", true));
    puts("PASS typed reports, MQTT enum, CoAP choice, bounds and read-only access");
}
