#pragma once
#define AN_SSID ""
#define AN_WIFI_PASSWORD ""
#define AN_PROJECT ""
#define AN_SERIAL ""
#define AN_CLIENT_ID ""
#define AN_USER ""
#define AN_PASSWORD ""
#define AN_ENCRYPTION_KEY ""
#define AN_COAP_PEER ""
#define AN_PRESET 1
#define AN_UART 0
#define AN_UART_SERIAL 0
#define AN_UART_CENTER 0
#define AN_CENTER ""
#define AN_MAC 0
#define AN_BLE 0
#define AN_AP 0
#define AN_POP ""
#define AN_AP_PASS ""
#define AN_OTA 0

#if (AN_AP || AN_BLE)
_Static_assert(sizeof(AN_POP) >= 13, "Set a unique proof of possession (12+ characters)");
#endif
#if AN_AP
_Static_assert(sizeof(AN_AP_PASS) >= 13 && sizeof(AN_AP_PASS) <= 64,
               "Set a separate AP password (12-63 characters)");
#endif
