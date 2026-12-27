#!/bin/sh
set -eu
d=tests/cjson
a=components/airngin
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
touch "$t/sdkconfig.h"
${CC:-cc} ${CFLAGS:-} -Wall -Werror -DCONFIG_AN_COAP -I"$t" -I"$a/include" -I"$a" -I"$d" tests/channels.c "$a/core.c" "$a/coap.c" "$d/cJSON.c" -o "$t/check"
"$t/check"
${CC:-cc} ${CFLAGS:-} -Wall -Werror -I"$a/include" -I"$a" -I"$d" tests/rules.c "$a/core.c" "$d/cJSON.c" -o "$t/rules"
"$t/rules"
${CC:-cc} ${CFLAGS:-} -std=c11 -Wall -Werror -I"$a/include" tests/system.c "$a/system.c" -o "$t/system"
"$t/system"

# Compile the serial path of esp.c with host stand-ins for the SDK and FreeRTOS.
mkdir "$t/freertos"
touch "$t/esp_log.h" "$t/freertos/FreeRTOS.h" "$t/freertos/task.h" "$t/freertos/queue.h"
${CC:-cc} ${CFLAGS:-} -std=c11 -Wall -Werror -I"$t" -I"$a/include" -I"$a" -I"$d" \
    tests/rule_validation.c "$a/core.c" "$a/system.c" "$d/cJSON.c" -o "$t/validation"
"$t/validation"
