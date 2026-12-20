# Network and device lifecycle

Start with the unmodified Serial demo. Use disposable devices on an isolated bench. For any network profile, create a private header from the supplied template. Never check this header or a build directory into Git.

```sh
cp -n components/airngin/secrets.example.h components/airngin/secrets.h
```

Edit secrets.h using C string literals. Leave unused strings empty and Boolean switches at 0. Keep macro names, spacing and one setting per line as supplied. The build tool reads the literal line `#define AN_BLE 1` to enable NimBLE. Rebuild and reflash after changes.

| Profile | Endpoint | Requirements |
|---|---|---|
| SERIAL_DEMO | UART0, 115200 | No header, no Wi-Fi |
| TCP | MQTT 1883 | Credentials sent in cleartext |
| TCP_AES | MQTT 1883 | Encrypted payload, cleartext login |
| TLS | MQTT 8883 | Trusted broker certificate and correct time |
| TLS_AES | MQTT 8883 | TLS plus provisioned AES key |
| COAP | UDP 5683 | Allowed client IPv4, isolated LAN |

## Wi-Fi setup

Use a 2.4 GHz network. Set AN_PRESET to 1 for a compiled AN_SSID and AN_WIFI_PASSWORD. For provisioning only, set AN_PRESET to 0 and **clear both strings**. Choose at least one provisioning method. Stored radio credentials take precedence over UART, which takes precedence over compiled settings when those mechanisms are enabled.

### BLE and SoftAP

1. Set AN_BLE and/or AN_AP to 1. S2 supports SoftAP only. Choose a unique AN_POP proof of possession and a different AN_AP_PASS for SoftAP, each with 12–48 random alphanumeric characters. Do not reuse the router password. For an independent test choose COAP and set AN_COAP_PEER to the IPv4 address of your test computer.
2. Run `python tools/profile.py COAP --target esp32s3 --port /dev/ttyUSB0` with the actual board and port. At first boot with no saved network, BLE has priority if both are enabled. Only one transport runs at a time. To force a method or replace saved settings, reset and send uppercase B or A over UART0 within five seconds of the radio selection prompt.
3. Use a client implementing Espressif Unified Provisioning with Security 1. See [iOS](https://github.com/espressif/esp-idf-provisioning-ios) and [Android](https://github.com/espressif/esp-idf-provisioning-android). Select the advertised PROV_ device printed on UART. For AP join that network with AN_AP_PASS first. Provide AN_POP and the destination SSID and password. SoftAP uses the Espressif protocol, without a browser portal.
4. After success the device commits station settings to NVS namespace an_radio and restarts. Look for an IPv4 log. A five-minute timeout also restarts the board. Wrong credentials should never count as a successful test. Force a method again if the prior network is unreachable.

These radio methods receive Wi-Fi settings only. A compatible mobile client is external to this repository.

### UART provisioning

Set AN_UART to 1 and optionally AN_UART_SERIAL or AN_UART_CENTER to 1. During the setup prompt send one line at 115200 baud. Use an isolated serial connection. This channel is plaintext.

```json
{"ssid":"Lab","password":"replace-me","serial":"LAB001","center":"C01"}
```

The SSID and password fields are required. Empty password is permitted. Omit serial and center unless enabled. Wait for AN_SETUP_SAVED. Required first-time fields block startup before radio setup. On subsequent boots the input window is ten seconds. During that optional window reset-provision clears the an_setup namespace and reboots. It does not erase the radio credentials or application storage. Wipe test devices before changing ownership.

## MQTT identities and data

Supply AN_PROJECT, AN_SERIAL, AN_CLIENT_ID, AN_USER and AN_PASSWORD from your own registered test device. AN_MAC can derive AN followed by 12 uppercase hex digits from the station MAC. Register this exact identifier server-side first. Avoid combining AN_MAC with UART serial override. AN_CENTER is an optional application value and does not change the MQTT project. This firmware does not allocate identities or create cloud accounts.

The client tries mqtt.airngin.com and has a fallback to mqtt.airngin.ir. Only use credentials authorized for these endpoints. For AES profiles supply the device-specific 32-byte key encoded as Base64 in AN_ENCRYPTION_KEY. Use an isolated test tenant. TLS and AES need valid time, obtained via SNTP. Check access to pool.ntp.org. The payload examples below are plaintext application data before the optional AES envelope.

- Subscribe path P/ServerToDevice/D, QoS 1. Replace P and D with matching project and device values. Use a non-retained command with a JSON string inside the data field.
```json
{"deviceSerial":"D","data":"{\"key\":\"fan\",\"value\":\"high\"}"}
```
- Report path P/DeviceToServer, QoS 0. Expect one array per operation.
```json
[{"key":"fan","value":"high"}]
```

Queued reports are best effort. A reconnect schedules a snapshot. The application does not implement a durable message log. Do not share a Client ID across simultaneous devices.

## Local CoAP test

Use the allowed client computer in a separate Python environment. Replace the sample address with the board address. The client sends PUT for a supplied value and follows with GET.

```sh
python3 -m venv /tmp/an-client
/tmp/an-client/bin/pip install aiocoap
/tmp/an-client/bin/python tools/coap_client.py 192.168.1.80 30 --key temperature
/tmp/an-client/bin/python tools/coap_client.py 192.168.1.80 get --key fan
```

Expect high on the second request. Paths are /airngin/temperature and /airngin/fan. Reports in this profile are read locally via GET. There is no DTLS, discovery or Observe. An IP allowlist is insufficient for untrusted networks.

## HTTPS firmware update

Enable AN_OTA in a network profile and install the initial version by cable. Keep the hardware target, model and partition layout identical. Change PROJECT_VER in device.cmake and build the same profile. Host only the new application image on a trusted HTTPS endpoint with a certificate accepted by the ESP bundle, no redirect, HTTP 200 and Content-Length. Keep firmware private. It may contain credentials.

Compute the SHA-256 from the trusted local build, e.g. `shasum -a 256 build/esp32s3/TLS_AES/AirClimate.bin`. Wait for Wi-Fi and time sync. Send one short line over the protected physical UART using a lowercase 64-character hash, then the HTTPS URL. Use no angle brackets.

```text
OTA <sha256> https://your-release-host.example/AirClimate.bin
```

Test with an incorrect hash first. Expect AN_OTA_FAIL and the same running image. With the correct hash, expect AN_OTA_OK, reboot and a changed version in the boot log. A different project name or an identical version is rejected. Older versions are not blocked. The hash and UART command do not establish publisher identity. There is no automatic boot rollback or application/OS split. Preserve a cable recovery image. See [security](../SECURITY.md).
