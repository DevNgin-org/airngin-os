#include "sdkconfig.h"
#ifdef CONFIG_AN_USE_AES
#include "secure.h"
#include "mbedtls/gcm.h"
#include "mbedtls/base64.h"
#include "mbedtls/platform_util.h"
#include "cJSON.h"
#include <stdio.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_random.h"
#else
void esp_fill_random(void *, size_t);
#endif
/* Owned by the same task as the single relay. Never evict live entries. */
static struct {
    unsigned char nonce[12];
    int64_t until;
} recent[256];
static mbedtls_gcm_context ctx;
static bool initialized;
static bool encode(char *dst, size_t cap, const unsigned char *src, size_t n) {
    size_t written = 0;
    return !mbedtls_base64_encode((unsigned char *)dst, cap, &written, src, n);
}
static size_t decode(const char *s, unsigned char *out, size_t cap) {
    size_t n = 0;
    if (!s || !*s || strlen(s) > 4 * ((cap + 2) / 3) || strlen(s) % 4 ||
        strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=") !=
            strlen(s) ||
        mbedtls_base64_decode(out, cap, &n, (const unsigned char *)s, strlen(s)))
        return 0;
    char check[1025];
    bool ok = n && encode(check, sizeof check, out, n) && !strcmp(check, s);
    mbedtls_platform_zeroize(check, sizeof check);
    return ok ? n : 0;
}
bool an_crypto_init(an_device *dev, const char *key) {
    if (initialized || !dev || strlen(dev->rx) + 5 > sizeof dev->rx ||
        strlen(dev->tx) + 5 > sizeof dev->tx)
        return false;
    unsigned char raw[32];
    mbedtls_gcm_init(&ctx);
    initialized = decode(key, raw, sizeof raw) == 32 &&
                  !mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, raw, 256);
    mbedtls_platform_zeroize(raw, sizeof raw);
    if (!initialized) {
        mbedtls_gcm_free(&ctx);
        return false;
    }
    strcat(dev->rx, "/AES");
    strcat(dev->tx, "/AES");
    return true;
}
bool an_seal(an_device *dev, char *out, size_t cap, int64_t utc) {
    char report[100], ct[140], iv[20], mac[28];
    unsigned char cipher[100], tag[16], nonce[12];
    if (!initialized || utc < 1704067200 || !an_report(dev, report, sizeof report))
        return false;
    esp_fill_random(nonce, sizeof nonce);
    size_t n = strlen(report);
    if (mbedtls_gcm_crypt_and_tag(&ctx, MBEDTLS_GCM_ENCRYPT, n, nonce, 12, NULL, 0,
                                  (unsigned char *)report, cipher, 16, tag) ||
        !encode(ct, sizeof ct, cipher, n) || !encode(iv, sizeof iv, nonce, 12) ||
        !encode(mac, sizeof mac, tag, 16))
        return false;
    int r =
        snprintf(out, cap,
                 "{\"ciphertext\":\"%s\",\"tag\":\"%s\",\"nonce\":\"%s\","
                 "\"version\":\"1.0\",\"timestamp\":%lld,\"deviceSerial\":\"%s\",\"more\":\"\"}",
                 ct, mac, iv, (long long)utc, dev->serial);
    return r > 0 && (size_t)r < cap;
}
static const char *str(cJSON *o, const char *name) {
    return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, name));
}
bool an_open(an_device *dev, const char *wire, size_t len, int64_t utc, int64_t mono) {
    if (!initialized || utc < 1704067200 || !len || len > AN_WIRE || memchr(wire, 0, len))
        return false;
    char text[AN_WIRE + 1];
    memcpy(text, wire, len);
    text[len] = 0;
    /* This envelope is flat and ASCII. Reject escapes and nested containers. */
    if (strchr(text, '\\') || strchr(text, '[') || strchr(text, '}') == NULL ||
        !strchr(text, '{') || strchr(strchr(text, '{') + 1, '{'))
        return false;
    cJSON *o = cJSON_ParseWithOpts(text, NULL, 1);
    bool ok = false;
    if (!cJSON_IsObject(o) || cJSON_GetArraySize(o) != 7)
        goto done;
    const char *ver = str(o, "version"), *sn = str(o, "deviceSerial");
    cJSON *stamp = cJSON_GetObjectItemCaseSensitive(o, "timestamp");
    if (!ver || strcmp(ver, "1.0") || !sn || strcmp(sn, dev->serial) || !str(o, "more") ||
        !cJSON_IsNumber(stamp) || stamp->valuedouble < utc - 60 || stamp->valuedouble > utc + 60 ||
        stamp->valuedouble != (double)(int64_t)stamp->valuedouble)
        goto done;
    unsigned char iv[12], tag[16], cipher[AN_MAX], plain[AN_MAX];
    if (decode(str(o, "nonce"), iv, 12) != 12 || decode(str(o, "tag"), tag, 16) != 16)
        goto done;
    int slot = -1;
    for (int i = 0; i < 256; i++) {
        if (recent[i].until <= mono)
            slot = i;
        else if (!memcmp(iv, recent[i].nonce, 12))
            goto done;
    }
    size_t n = decode(str(o, "ciphertext"), cipher, sizeof cipher);
    if (slot < 0 || !n ||
        mbedtls_gcm_auth_decrypt(&ctx, n, iv, 12, NULL, 0, tag, 16, cipher, plain))
        goto done;
    memcpy(recent[slot].nonce, iv, 12);
    recent[slot].until = mono + 121;
    ok = an_receive(dev, dev->rx, (char *)plain, n, false);
    mbedtls_platform_zeroize(plain, sizeof plain);
done:
    cJSON_Delete(o);
    return ok;
}
#endif
