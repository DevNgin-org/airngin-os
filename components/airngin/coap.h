#pragma once
#include "airngin.h"
#include <stdint.h>
size_t an_coap(an_device *, const uint8_t *, size_t, uint8_t *, uint32_t, uint32_t);
void an_coap_tick(an_device *, bool, const char *);
