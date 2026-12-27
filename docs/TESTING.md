# Verification plan

## Host suite

Run from the root of a clean checkout. No external SDK, cloud tenant or hardware is needed for C tests. The suite links the included cJSON source.

```sh
sh tests/channels.sh
python3 tools/check_release.py
```

The second command is a source archive check. It deliberately rejects build products and a local secrets.h. Run it on a fresh checkout or an extracted release archive, not on a configured project. It checks paths, local Markdown links, version and Python syntax. It is not a full secret scanner.

On Linux with GCC, enable additional checks with this invocation.

```sh
CFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie" UBSAN_OPTIONS=halt_on_error=1 sh tests/channels.sh
```

- channels.c checks routing, polarity, input debounce, write protection, JSON parsing, CoAP and typed values.
- rules.c uses a simulated clock, a fallible pin writer and the real an_apply to check trigger edges, retry timing and exhaustion, cancellation, wraparound, delayed passes, independent rules, command callbacks, invalid values and periodic reports. Run `CFLAGS="-DTEST_TICK_HZ=100U" sh tests/channels.sh` to exercise a 100 Hz clock in place of the default 1000 Hz test clock.
- rule_validation.c compiles the serial esp.c path with host substitutes for GPIO and FreeRTOS. It checks startup rejection before side effects, typed conditions and actions, malformed live samples, exact equality and trigger edges.
- system.c uses a fake port to exercise initialization, storage errors, service rollback, duplicate detection, scheduling, deferred events, queue overflow and watchdog failure.
- fixture.py creates disposable values for compile-only CI. Never provision real hardware from these fixtures.

## Serial acceptance

1. Use [the build guide](BUILD.md). Capture board model, flash size, SDK version, power supply and tested commit.
2. Enter status. Confirm temperature 25 and fan auto. Enter temperature 30 and expect high. Enter temperature 26 and expect high to persist. Enter temperature 21 and expect low. Try temperature 200 and fan fast. Both should be rejected.
3. Enter health. Expect five running services with the default application, watchdog=1, increasing feeds, and no new dropped events or errors. Reset the board. Check that the boot count increases. NVS is never automatically erased on initialization errors.
4. Close the monitor and run `python tools/board.py /dev/ttyUSB0` from the SDK environment with your actual port. Expect six PASS lines. A busy port, a non-UART console or a different firmware can cause a timeout.
5. In a separate build, try the [example service](../examples/telemetry.cpp). Expect six services and alternating fan transitions every ten seconds. For a watchdog bench test only, on a spare isolated board with no actuators, arrange a one-time application callback delay longer than 45 seconds. Observe the task watchdog panic and reset, then restore the normal image. Avoid persistent boot loops.

## Network and release gates

Follow [network tests](NETWORK.md) on dedicated hardware. Test both successful and rejected setup, reboot persistence, Wi-Fi loss, reconnection, wrong device serial, invalid credentials, approved client addresses and actual broker delivery. Check the maximum runtime pass and free heap under load. For OTA retain UART recovery access and test rejected hashes, wrong model, same version, download interruption and the intended image. Record actual results in [the test report](../TEST-RESULTS.md). A successful build alone does not establish hardware support.
