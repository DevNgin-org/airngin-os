# Changelog

## Unreleased

- Fixed local rules latching after a failed action. Failures now log a warning and permit up to three delayed retries while the condition holds.
- Validate rule conditions and actions against their channels before board setup. Ignore malformed numeric samples without changing trigger state.

## 1.0.0 — release candidate

- Added an injectable C hardware interface and an ESP-IDF port covering GPIO, time, NVS, reset reason, heap and the task watchdog.
- Added a cooperative service lifecycle with bounded registration, startup rollback, deferred service control and fault events.
- Added a bounded event FIFO, committed application blobs, boot counter, diagnostics snapshots and the Serial health command.
- Connected sampling, rules, transport, event observation and health reporting to the owner task. Enabled a 45-second ESP-IDF task watchdog with panic on timeout.
- Added desktop tests, an application service example, English guides and a GitHub Actions build matrix.

### Migration from 0.5.0

Start in a fresh checkout. Compare your custom main directory, device.cmake and operation tables before copying them. The 0.5.0 an_send, an_on_command and AIRNGIN_RELAY entry points remain available. Recreate private settings from secrets.example.h and review all defaults. NVS initialization now runs even in Serial mode. The runtime uses the new airngin_sys namespace. Blocking callbacks can now cause a watchdog panic. Keep your previous binary for cable recovery. No editor extension is required.
