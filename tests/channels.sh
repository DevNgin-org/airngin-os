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
