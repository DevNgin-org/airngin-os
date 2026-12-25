# AirNgin OS 1.0.0

**Developer preview for ESP32 devices.** AirNgin OS is a firmware framework built on the FreeRTOS kernel supplied by ESP-IDF. It runs application services, local automation, network transports and device setup in a single firmware image. The sample, AirClimate, exposes a simulated temperature and a virtual fan. It needs no sensor, relay, cloud account or editor extension.

**v1.0.0-rc.1** · [Apache-2.0](LICENSE) · [Release notes](RELEASE-NOTES.md) · [Release checklist](docs/RELEASE.md)

Hardware verification is pending. Use a development board for evaluation.

## First run

Install [ESP-IDF 5.4.4](docs/BUILD.md) and open an activated terminal in this directory.

```sh
sh tests/channels.sh
python tools/profile.py SERIAL_DEMO --target esp32s3
python -m serial.tools.list_ports
```

On a spare board with at least 4 MB of flash, substitute your port. Flashing replaces the bootloader, partition table and application.

```sh
python tools/profile.py SERIAL_DEMO --target esp32s3 --port /dev/cu.usbserial-0001
```

Type FLASH to confirm. At 115200 baud send **temperature 30**, **temperature 21**, then **health**, one line at a time. Expect fan high, fan low, then a line beginning with AN_HEALTH. Close the monitor with Ctrl+] before running the automated board test.

## Guides

| Goal | Start here |
|---|---|
| Set up macOS, Linux or Windows, build and flash | [Build](docs/BUILD.md) |
| Write application code, add a driver, service or event | [Runtime API](docs/RUNTIME.md) |
| Configure MQTT, CoAP, BLE, SoftAP, UART and OTA | [Connectivity](docs/NETWORK.md) |
| Verify the device and review coverage | [Test plan](docs/TESTING.md) and [results](TEST-RESULTS.md) |
| Try an additional sensor service | [Telemetry example](examples/telemetry.cpp) |
| Prepare a GitHub repository | [Release](docs/RELEASE.md), [contributing](CONTRIBUTING.md), [security](SECURITY.md) |
| Review dependencies | [Sources](SOURCES.md) and [notices](NOTICE.md) |
| راهنمای فارسی | [شروع سریع](README-FA.md) |

## Where to edit

- [main/main.cpp](main/main.cpp) owns app_main. [main/device.h](main/device.h) defines channels, rules and periods. [device.cmake](device.cmake) names the application and its version.
- [components/airngin](components/airngin) contains the portable runtime, ESP port and protocol implementations. Public declarations live in [airngin.h](components/airngin/include/airngin.h) and [an_system.h](components/airngin/include/an_system.h).
- [profiles](profiles) selects one transport at build time. [tools](tools) contains build and bench utilities. [tests](tests) includes an offline host suite.

The kernel, toolchains and SDK come from Espressif. Firmware OTA replaces the application and AirNgin together. Updating only AirNgin while retaining a separately compiled manufacturer application is outside this version.

## [Try it yourself](examples/thermostat)

Copy both example files to main in a working copy. Simulated temp cycles through 30, 26, 21 and 26 °C every ten seconds. Expect fan high, high, low, low. No physical fan required.
