#include "sdkconfig.h"
#ifdef CONFIG_AN_COAP
#include "coap.h"
#include <string.h>
/* Small RFC 7252 subset. One allowed client IP, keyed by port and MID.
   Called by the owner task. Reply buffer must hold at least 64 bytes. */
typedef struct {
    uint32_t when, port;
    uint16_t mid;
    size_t n;
    uint8_t bytes[64];
} reply;
static reply cache[32];
static unsigned cursor;
static int extended(unsigned v, const uint8_t *p, size_t n, size_t *i) {
    if (v < 13)
        return (int)v;
    if (v == 13 && *i < n)
        return 13 + p[(*i)++];
    if (v == 14 && *i + 2 <= n) {
        *i += 2;
        return 269 + 256 * p[*i - 2] + p[*i - 1];
    }
    return -1;
}
size_t an_coap(an_device *d, const uint8_t *p, size_t n, uint8_t *out, uint32_t port,
               uint32_t now) {
    if (n < 4 || n > 512 || p[0] >> 6 != 1 || (p[0] & 0x30) > 0x10 || p[1] >= 32)
        return 0;
    size_t t = p[0] & 15;
    if (t > 8 || n < 4 + t)
        return 0;
    if (!p[1]) {
        if (p[0] != 0x40 || n != 4)
            return 0;
        memcpy(out, p, 4);
        out[0] = 0x70;
        return 4;
    }
    uint16_t mid = 256 * p[2] + p[3];
    for (unsigned k = 0; k < 32; k++) {
        reply *r = &cache[k];
        if (r->n && r->mid == mid && r->port == port && now - r->when < 247) {
            memcpy(out, r->bytes, r->n);
            return r->n;
        }
    }
    size_t i = 4 + t, m = i;
    memcpy(out, p, m);
    out[0] = (p[0] & 16 ? 0x50 : 0x60) | t;
    if (p[0] & 16) {
        static uint16_t seq;
        ++seq;
        out[2] = seq >> 8;
        out[3] = seq;
    }
    uint8_t code = 128;
    int opt = 0, path = 0, format = 0;
    const char *part[] = {"airngin", d->key};
    while (i < n && p[i] != 255) {
        unsigned b = p[i++];
        int delta = extended(b >> 4, p, n, &i), len = extended(b & 15, p, n, &i);
        if (delta < 0 || len < 0 || (size_t)len > n - i || opt + delta > 65535)
            goto end;
        opt += delta;
        if (opt == 11) {
            if (path == 1) {
                char key[33] = {0};
                if (!len || len > 32 || memchr(p + i, 0, len)) {
                    code = 132;
                    goto end;
                }
                memcpy(key, p + i, len);
                d = an_find(d, key);
                if (!d) {
                    code = 132;
                    goto end;
                }
                part[1] = d->key;
            }
            if (path >= 2 || strlen(part[path]) != (size_t)len || memcmp(p + i, part[path], len)) {
                code = 132;
                goto end;
            }
            path++;
        } else if (opt == 12) {
            if (format++ || len > 2 || (len && p[i]) || (len == 2 && p[i + 1])) {
                code = 143;
                goto end;
            }
        } else if (opt == 17 && (len > 1 || (len && p[i] != 0))) {
            code = 134;
            goto end;
        } else if ((opt & 1) && opt != 3 && opt != 7 && opt != 17) {
            code = 130;
            goto end;
        }
        i += len;
    }
    if (path != 2) {
        code = 132;
        goto end;
    }
    if (p[1] == 1) {
        if (i != n)
            goto end;
        code = 69;
        out[m++] = 0xc0; /* Content-Format text/plain */
        out[m++] = 0x20; /* Max-Age zero */
        out[m++] = 255;
        const char *v = an_value(d);
        memcpy(out + m, v, strlen(v));
        m += strlen(v);
    } else if (p[1] == 3) {
        if (i >= n || p[i++] != 255)
            goto end;
        if (n - i > 32 || memchr(p + i, 0, n - i))
            goto end;
        char value[33] = {0};
        memcpy(value, p + i, n - i);
        code = d->input ? 133 : (an_apply(d, value, false) ? 68 : 128);
    } else
        code = 133;
end:
    out[1] = code;
    reply *r = &cache[cursor++ % 32];
    *r = (reply){.n = m, .mid = mid, .port = port, .when = now};
    memcpy(r->bytes, out, m);
    return m;
}
#ifdef ESP_PLATFORM
#include "lwip/sockets.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <unistd.h>
void an_coap_tick(an_device *d, bool online, const char *peer) {
    static int fd = -1;
    static struct in_addr allow;
    if (!online) {
        if (fd >= 0)
            close(fd);
        fd = -1;
        return;
    }
    if (fd < 0) {
        if (inet_pton(AF_INET, peer, &allow) != 1 || !allow.s_addr)
            return;
        struct sockaddr_in local = {.sin_family = AF_INET, .sin_port = htons(5683)};
        fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (fd < 0)
            return;
        if (bind(fd, (struct sockaddr *)&local, sizeof local) < 0) {
            close(fd);
            fd = -1;
            return;
        }
        ESP_LOGI("airngin", "CoAP LAN UDP 5683 /airngin/%s", d->key);
    }
    uint8_t packet[513], response[64];
    struct sockaddr_in from = {0};
    socklen_t len = sizeof from;
    int n = recvfrom(fd, packet, sizeof packet, MSG_DONTWAIT, (struct sockaddr *)&from, &len);
    if (n <= 0 || from.sin_addr.s_addr != allow.s_addr)
        return;
    size_t size = an_coap(d, packet, n, response, from.sin_port, esp_timer_get_time() / 1000000);
    if (size)
        sendto(fd, response, size, 0, (struct sockaddr *)&from, len);
}
#endif
#endif
