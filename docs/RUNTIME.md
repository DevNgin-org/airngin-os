# Runtime and application API

## Execution model

The entry point is [app_main](../main/main.cpp). Register callbacks and optional application services before the supplied AIRNGIN_RELAY() macro. Despite its legacy name this macro configures all operations, including virtual data. It installs the static rule table with an_design and starts an_begin once. Network provisioning can block before GPIO setup. A reset during provisioning restarts initialization. External circuitry must keep actuators safe until the application configures its pins.

One FreeRTOS owner task runs the AirNgin scheduler. Each pass services user registrations first, then samples, logic, transport, events and diagnostics, in that order. A delay of 20 ms plus one tick follows each pass. This is cooperative scheduling with no hard deadline. Wi-Fi events and MQTT callbacks run in the SDK context. MQTT commands cross a queue to the owner.

| Module | Responsibility |
|---|---|
| [system.c](../components/airngin/system.c) | Lifecycle, deferred events, storage limits and diagnostics |
| [port_esp.c](../components/airngin/port_esp.c) | Clock, GPIO, NVS, reset reason, heap and task watchdog |
| [esp.c](../components/airngin/esp.c) | FreeRTOS task, queues, transport selection and service wiring |
| [core.c](../components/airngin/core.c) | Operation validation, input debounce, JSON message handling |
| [rules.inc](../components/airngin/rules.inc) | Local conditions and scheduled reports |
| [secure.c](../components/airngin/secure.c) | Optional encrypted MQTT payloads |
| [coap.c](../components/airngin/coap.c) | Local UDP resources |
| [provision.inc](../components/airngin/provision.inc), [radio.inc](../components/airngin/radio.inc) | Identity and Wi-Fi setup |
| [ota.inc](../components/airngin/ota.inc) | Local maintenance command and HTTPS updater |

## Build your own device

Copy the project before editing. Set a short, distinct model in device.cmake and bump PROJECT_VER for every release. Keep model and version within 31 ASCII bytes each. The OS version lives in VERSION and AIRNGIN_VERSION. The firmware version identifies the complete product image.

In [device.h](../main/device.h) keep tables valid for the lifetime of the task. The following example replaces that file on a test board where GPIO4 and GPIO5 have been verified as free. Disconnect all loads before selecting a pin.

```cpp
#pragma once
static const an_channel channels_config[] = {
    {"door",4,true,true,nullptr,nullptr,nullptr,0,0},
    {"lamp",5,false,false,nullptr,nullptr,nullptr,0,0},
    {"temp",-1,false,true,"number","20","",-40,125}
};
static const unsigned periods[] = {0,0,30};
static const an_rule rules[] = {{0,0,1,"on","on"},{0,0,1,"off","off"}};
#define AIRNGIN_RELAY() do { an_design(rules,2,periods); an_begin(channels_config,3); } while(0)
```

Fields in order are key, pin, active-low, read-only from the remote side, data type, initial string, choices, lower bound and upper bound. A null type selects GPIO. Use a unique valid output-capable GPIO even for inputs. The ESP port currently uses internal pulls. Active-low inputs use pull-up. A change must survive three successive samples. Outputs start off. For virtual data use pin -1 and a type of number, enum or text. Enumerations use a pipe-delimited list with leading and trailing pipes, e.g. `|auto|low|high|`. Initial values must be valid. Text is limited to 1–32 bytes with no ASCII control characters, double quotes or backslashes. Keys use 1–32 ASCII letters, digits, underscores or hyphens.

Use 1–16 operations and up to 16 rules. Keep one period per channel in seconds, 0 to 3600. Zero disables periodic refresh, while changes and reconnection can still report. Each rule stores zero-based source index, comparator (0 exact string, 1 numeric greater, 2 numeric less), target index, threshold and output value. Rules fire on false-to-true transitions, including an initially true condition. Use numeric comparisons only on numbers. Keep targets writable and avoid cycles or conflicting rules. Application tables are trusted C data. Incorrect counts can cause a fault.

A rule latches only when `an_apply` succeeds. While its condition stays true, a failed action gets up to three retries. Each wait starts at the pass that failed and lasts 250, 500 or 1000 ms in sequence, converted to scheduler ticks with a minimum of one tick. A late pass makes just one attempt. A false condition cancels pending work and resets the attempt count. After four failures the rule waits for a new false-to-true transition. A successful action is never repeated during the same continuous match, even if a manual command changes the target.

Each failure logs the zero-based rule and target indices and attempt count at warning level. The final warning marks exhaustion. The boolean result cannot distinguish a bad value from a failed GPIO write, so both follow the same limit. The logic service keeps running and periodic reporting is independent. Retry state uses a fixed array of AN_LIMIT entries with no heap allocation, queue or flash writes. Calling `an_design` during setup clears rule and periodic timer state.

Call an_design only before an_begin. Keep the tables and strings unchanged for the lifetime of the task. Startup aborts on an invalid rule before hardware setup, provisioning or queue allocation. The source and target must differ. Conditions must be valid source values and actions must be valid target values. GPIO uses exactly `on` or `off`. Enum values must match a whole choice. Text follows the same restrictions as a channel update.

Comparators 1 and 2 require a number channel. Numeric literals, including thresholds, must be complete decimal strings of 1–32 bytes within the channel’s inclusive finite bounds. Signs and decimal exponents are allowed. Whitespace, hexadecimal notation, non-finite results and conversion range errors are rejected. Comparator 0 still compares exact strings, so `25` and `25.0` differ. An invalid sample during a numeric comparison leaves the trigger state unchanged until the next valid comparison.

## Application data

```cpp
static void command(const char *key, const char *value) {
    // Copy strings if they must survive this callback.
}
extern "C" void app_main() {
    an_on_command(command);
    AIRNGIN_RELAY();
    an_send("temperature", "24.5"); // default AirClimate key
}
```

Call an_send from a task after startup, including from service callbacks. It validates a virtual operation and makes a nonblocking copy into a 16-entry queue. Check its boolean return. At most eight updates are drained per pass. It can update report-only virtual channels. It cannot drive a physical output. Commands and local rule actions invoke the registered command handler after applying the value. A successful enqueue never guarantees delivery. An application that needs delivery acknowledgement must implement one. Use an_serial() and an_center() after startup to read the selected identity. The serial demo uses DEMO01 and the CoAP profile uses LOCAL by default.

## Six system interfaces

Read [an_system.h](../components/airngin/include/an_system.h) for signatures. Except for an_send, treat mutable APIs as owner-only. Do not call them from interrupts, network callbacks or a second task. Registration before startup is permitted. Keep callbacks bounded and nonblocking.

1. **Hardware abstraction.** an_hardware() points to a persistent an_hal table after initialization. For an alternative port implement every callback and call an_system_init once with a static table. GPIO writes take physical levels. The portable core can run standalone with an application-supplied clock and manual an_system_tick calls. Provisioning, RTOS integration, networking and OTA still require ESP-IDF in this distribution.
2. **Service manager.** Register a persistent name and context with an_service_add before startup. Up to 12 descriptors fit, with five slots required by the firmware. A zero period runs every pass. A positive millisecond period runs immediately, then no earlier than the next deadline. Missed intervals do not cause catch-up loops. A failed start attempts reverse-order rollback. A failed tick emits a fault and attempts to stop the service. A failed stop leaves the service active. Use an_service_enable from a callback to request an enable or disable on the next pass. Last request wins. The ESP port owns start, stop and ticking. Manual hosts call an_services_start, an_system_tick and an_services_stop themselves.
3. **Event bus.** Register up to eight an_subscribe listeners. an_publish copies two strings of at most 32 bytes to a FIFO of 32 events. The newest event is rejected on overflow. Events posted by listeners are deferred to the next pass. A listener receives a temporary pointer. AN_BOOT marks initialization, AN_CHANGE the first observed state and subsequent changes, AN_LINK Wi-Fi IP transitions, AN_FAULT service or system failures, AN_USER application messages. Multiple changes in a pass may collapse into one.
4. **Storage.** an_store_put, an_store_get and an_store_delete return booleans. Use 1–15 ASCII letters, digits, hyphens or underscores with no initial underscore. Pass a buffer capacity through size_t* for reads. Blobs are 1–512 bytes. Writes commit immediately to NVS namespace airngin_sys. The internal _boots blob increments at initialization, including provisioning restarts. Store configuration sparingly. Do not use flash for high-rate samples. Missing keys and read errors both return false. This layer does not provide confidentiality.
5. **Diagnostics.** an_diagnostics returns an an_health snapshot. Uptime starts at runtime initialization. The default firmware prints AN_HEALTH every minute and on the Serial command health. Heap is free bytes, reset is the numeric ESP reset reason, running counts active services, events counts dispatched events, dropped counts queue overflows, errors counts system faults, feeds counts successful task watchdog resets and max_tick_ms is the longest observed scheduler pass. The snapshot is local to this boot except for the persisted boot count.
6. **Watchdog.** The owner subscribes to ESP-IDF TWDT before starting services. The configured timeout is 45 seconds with panic enabled. The scheduler feeds after a full pass. OTA also feeds after each downloaded block. Boot provisioning precedes subscription. No per-service hardware watchdog exists. Keep an_watchdog and watchdog port controls under platform ownership. A panic or restart depends on SDK settings and debugger state.

## Worked example

Copy [telemetry.cpp](../examples/telemetry.cpp) over main/main.cpp in a disposable copy with the original device.h. Build Serial again. It registers a 10-second service that alternates 30 and 21, logs changes and writes a boot marker. Replace its simulated value with a sensor reading. The service treats a full queue as failure. Choose an explicit retry policy for production.
