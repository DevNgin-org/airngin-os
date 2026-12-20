#pragma once
#include "airngin.h"
#include <stdint.h>
#define AN_WIRE 1536
bool an_crypto_init(an_device *dev, const char *key);
bool an_open(an_device *dev, const char *wire, size_t len, int64_t utc, int64_t mono);
bool an_seal(an_device *dev, char *out, size_t cap, int64_t utc);
