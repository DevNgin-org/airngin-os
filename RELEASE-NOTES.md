# AirNgin OS v1.0.0-rc.1

First public preview candidate for the 1.0 runtime. The SDK and AirClimate sample identify themselves as 1.0.0. This release is intended for evaluation.

- Adds a hardware abstraction layer, cooperative services, events, NVS storage, diagnostics and ESP task watchdog integration.
- Includes the AirClimate demo, offline C tests and a nine-job firmware build matrix.
- Local Linux builds succeeded with ESP-IDF 5.4.4 across six ESP32 targets. See TEST-RESULTS.md for exact combinations.
- Hardware, actual radio pairing, broker delivery, watchdog reboot and OTA recovery remain unverified. OTA updates the whole application. Do not deploy to production.

Start with README.md and docs/BUILD.md. No device credentials or prebuilt firmware are included.
