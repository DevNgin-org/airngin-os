# Test results for the 1.0.0 candidate

Local Linux builds used ESP-IDF 5.4.4, Python 3.12 and the Espressif Xtensa/RISC-V toolchains. The table records the AirClimate application image, excluding bootloader and partition table. Every row below compiled and linked. No binary is distributed.

| Target | Profile | Application bytes |
|---|---|---:|
| esp32 | SERIAL_DEMO | 197,232 |
| esp32c2 | SERIAL_DEMO | 146,768 |
| esp32c3 | SERIAL_DEMO | 201,104 |
| esp32s3 | SERIAL_DEMO | 219,472 |
| esp32s2 | COAP | 946,992 |
| esp32c6 | TLS_AES | 1,490,816 |
| esp32s3 | TLS | 1,207,424 |
| esp32s3 | TCP | 1,207,408 |
| esp32s3 | TCP_AES | 1,209,696 |

Network builds used non-production fixture settings. SoftAP and OTA were enabled in those builds. BLE was enabled on the network targets other than S2. Unlisted profile and chip combinations were not built.

The offline C suites passed on Linux with regular compiler flags and with AddressSanitizer and UndefinedBehaviorSanitizer. Leak detection was disabled because the local execution sandbox prevented LeakSanitizer from running. The telemetry example passed a desktop C++17 translation check.

Pending verification includes GitHub-hosted CI, native Windows and macOS builds, flashing a physical board, input polarity on hardware, Wi-Fi and BLE pairing, MQTT broker delivery, CoAP over a LAN, persistence across power loss, actual watchdog reset and OTA recovery. This report is not an independent security audit.
