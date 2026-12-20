#include "airngin.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

static bool valid(const char *s, size_t limit) {
    return s && *s && strlen(s) <= limit &&
           strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ==
               strlen(s);
}
bool an_init(an_device *d, const char *project, const char *serial, const char *key, int pin,
             bool low, an_write writer) {
    if (!d || !writer || pin < 0 || !valid(project, 64) || !valid(serial, 48) || !valid(key, 32))
        return false;
    *d = (an_device){.pin = pin, .low = low, .write = writer};
    strcpy(d->serial, serial);
    strcpy(d->key, key);
    snprintf(d->rx, sizeof d->rx, "%s/ServerToDevice/%s", project, serial);
    snprintf(d->tx, sizeof d->tx, "%s/DeviceToServer", project);
    if (!writer(pin, low))
        return false;
    d->dirty = true;
    return true;
}
an_device *an_find(an_device *d, const char *key) {
    for (; d; d = d->next)
        if (key && !strcmp(key, d->key))
            return d;
    return NULL;
}
void an_sample(an_device *d, bool physical) {
    if (!d || !d->input)
        return;
    if ((physical != d->low) == d->state)
        d->samples = 0;
    else if (++d->samples >= 3) {
        d->state = !d->state;
        d->dirty = true;
        d->samples = 0;
    }
}
bool an_set(an_device *d, bool on) {
    if (!d || d->spec || d->input || !d->write ||
        (d->state != on && !d->write(d->pin, on != d->low)))
        return false;
    d->state = on;
    d->dirty = true;
    return true;
}
static an_handler handler;
void an_on_command(an_handler fn) { handler = fn; }
const char *an_value(const an_device *d) { return d->spec ? d->value : (d->state ? "on" : "off"); }
bool an_apply(an_device *d, const char *v, bool local) {
    if (!d || !v || (!local && d->input))
        return false;
    const an_channel *s = d->spec;
    if (!s) {
        if (strcmp(v, "on") && strcmp(v, "off"))
            return false;
        if (!an_set(d, !strcmp(v, "on")))
            return false;
    } else {
        if (!*v || strlen(v) > 32 || strchr(v, 34) || strchr(v, 92))
            return false;
        for (const unsigned char *p = (const unsigned char *)v; *p; p++)
            if (*p < 32)
                return false;
        if (!strcmp(s->kind, "number")) {
            char *end;
            double n = strtod(v, &end);
            if (*end || !isfinite(n) || strspn(v, "0123456789+-.eE") != strlen(v) || n < s->min ||
                n > s->max)
                return false;
        } else if (!strcmp(s->kind, "enum")) {
            char token[36];
            snprintf(token, sizeof token, "|%s|", v);
            if (strchr(v, '|') || !strstr(s->options, token))
                return false;
        } else if (strcmp(s->kind, "text"))
            return false;
        strcpy(d->value, v);
        d->dirty = true;
    }
    if (!local && handler)
        handler(d->key, an_value(d));
    return true;
}
static const char *field(cJSON *obj, const char *name) {
    const char *value = NULL;
    cJSON *item;
    cJSON_ArrayForEach(item, obj) {
        if (item->string && !strcmp(item->string, name)) {
            if (value || !cJSON_IsString(item))
                return NULL;
            value = item->valuestring;
        }
    }
    return value;
}
/* Cap nesting before invoking the recursive JSON parser. */
static cJSON *parse(const char *s) {
    int depth = 0;
    bool quote = false;
    for (const char *p = s; *p; p++) {
        if (*p == '\\' && quote && p[1]) {
            if (p[1] == 'u' && !strncmp(p + 2, "0000", 4))
                return NULL;
            p++;
        } else if (*p == '"')
            quote = !quote;
        else if (!quote && (*p == '{' || *p == '[')) {
            if (++depth > 6)
                return NULL;
        } else if (!quote && (*p == '}' || *p == ']')) {
            if (--depth < 0)
                return NULL;
        }
    }
    if (depth || quote)
        return NULL;
    return cJSON_ParseWithOpts(s, NULL, 1);
}
bool an_receive(an_device *d, const char *topic, const char *payload, size_t len, bool retained) {
    if (!d || !topic || !payload || retained || !len || len > AN_MAX || strcmp(topic, d->rx) ||
        memchr(payload, 0, len))
        return false;
    char buf[AN_MAX + 1];
    memcpy(buf, payload, len);
    buf[len] = 0;
    cJSON *outer = parse(buf), *inner = NULL;
    bool ok = false;
    if (cJSON_IsObject(outer)) {
        const char *id = field(outer, "deviceSerial"), *data = field(outer, "data");
        if (id && data && !strcmp(id, d->serial))
            inner = parse(data);
    }
    if (cJSON_IsObject(inner)) {
        const char *k = field(inner, "key"), *v = field(inner, "value");
        if (k && v)
            ok = an_apply(an_find(d, k), v, false);
    }
    cJSON_Delete(inner);
    cJSON_Delete(outer);
    return ok;
}
bool an_report(const an_device *d, char *out, size_t size) {
    if (!d || !out || !size || !d->write)
        return false;
    int n = snprintf(out, size, "[{\"key\":\"%s\",\"value\":\"%s\"}]", d->key, an_value(d));
    return n > 0 && (size_t)n < size;
}
