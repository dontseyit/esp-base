# Architecture

[Home](Home.md) / Architecture

esp-base is a framework: it owns the boot sequence, the loop and the device-wide singletons, and the project plugs in. That is what makes a fresh board work in two lines, and it is why the optional parts have compile-time switches and why everything is in `namespace espbase`.

## Modules

| Module | Responsibility | Source | Switch |
| --- | --- | --- | --- |
| `EspBase` | Facade. Owns the modules, runs `begin()` and `loop()`, built-in commands, device info, status LED, deferred reboot. | `EspBase.*` | |
| `Log` | `LOG_x` macros, serial sink, ring buffer. | `Log.*` | |
| `ConfigStore`, `Keys` | Mutex protected wrapper over `Preferences` (NVS); the persisted key names. | `ConfigStore.*`, `Keys.*` | |
| `Console` | Command registry: `addCommand()`, `execute()`, `poll(Serial)`. | `Console.*` | |
| `ProjectSettings` | Project-defined settings, persisted through `ConfigStore`, with task-safe updates and change callbacks. | `ProjectSettings.*`, `SettingsCheck.h` | |
| `DeviceStatus` | Project values and buttons shown in the Device tab. | `DeviceStatus.*` | |
| `TimeSync` | Wall clock: NTP, the browser's clock, `time set`, time zone, sync callback. | `TimeSync.*` | |
| `WifiManager` | Radio modes, stored networks, state machine, AP with captive DNS, mDNS, scan. | `WifiManager.*`, `WifiNaming.h`, `ApNotice.h` | |
| `WebConsole` | HTTP server, WebSocket, `/api` routes, embedded page, login. | `WebConsole.*`, `web/index_html_gz.h` | `ESPBASE_NO_WEB` |
| `OtaUpdater` | ArduinoOTA, browser uploads, and rollback protection for trial firmware. | `OtaUpdater.*` | `ESPBASE_NO_OTA` |
| `AppRegistry`, `AppManager` | App registration, lifecycle, scheduling, navigation. | `App.h`, `AppRegistry.cpp`, `AppManager.*` | `ESPBASE_NO_APPS` |
| `ChipInfo` | The only place with `SOC_*` and `CONFIG_IDF_TARGET` checks. | `ChipInfo.h` | |

Reach them through `base.console()`, `base.wifi()`, `base.config()`, `base.web()` (the `AsyncWebServer`), `base.webConsole()`, `base.settings()`, `base.status()`, `base.timeSync()`, `base.apps()` and `base.ota()`.

`ChipInfo` is usable from project code too:

```cpp
ChipInfo::cores();      // 1 or 2
ChipInfo::hasBle();     // SOC_BLE_SUPPORTED
ChipInfo::hasOwnWifi(); // SOC_WIFI_SUPPORTED: false where WiFi is a second chip (ESP32-P4)
ChipInfo::hasUsbCdc();  // USB Serial/JTAG or USB OTG present
ChipInfo::name();       // "esp32s3"
ChipInfo::appCore();    // core the Arduino loop runs on: 1 on dual core, 0 on single core
```

## What the library sets on the core

These are process wide. A project that uses esp-base accepts them.

| Setting | Why |
| --- | --- |
| `WiFi.persistent(false)` | Credentials live in `ConfigStore`, not in the SDK's own NVS area. |
| `WiFi.setAutoReconnect(false)` | Reconnects are scheduled by the state machine, with backoff and AP fallback. |
| `WiFi.onEvent(...)` | One handler that queues events for the loop task. Yours can be added next to it. |
| `WiFi.setHostname()` | From `cfg.hostname` or the stored `hostname` key. |
| `DefaultHeaders` of ESPAsyncWebServer | `X-Content-Type-Options`, `X-Frame-Options: DENY`, `Referrer-Policy` on every response, your routes included. |
| `ArduinoOTA`, `MDNS` | Owned by `OtaUpdater` and `WifiManager`. Add mDNS services with `MDNS.addService()` after the station is up. |
| SNTP, `TZ` | The time zone at `begin()`; `configTzTime()` on every station connect while an NTP server is set; the sync notification callback. |

## Tasks and hand-offs

Only the loop task changes library state. The other tasks hand their work over.

```mermaid
flowchart LR
  EV["network event task: WiFi.onEvent"] -->|event queue| WM
  TCP["async_tcp task: HTTP and WebSocket"] -->|command queue| WC
  TCP -->|credentials, settings, flags| WM
  SNTP["SNTP task"] -->|flag| TS
  TCP -->|browser time, settings| TS
  ANY["any task: LOG_x"] -->|mutex| RING[(log ring)]
  RING -->|per-client cursor| WC
  subgraph LOOP["loop task: base.loop()"]
    WM[WifiManager] --> TS[TimeSync] --> WC[WebConsole] --> AM[AppManager] --> OT[OtaUpdater]
  end
```

What this means for your code:

- Console commands run on the loop task, whether they came from Serial or the browser. They may call any library API.
- HTTP handlers run on the async_tcp task. Keep them short and never block. For anything that changes device state, set a flag or push to a queue and act on it in `loop()`, the way the built-in routes do.
- `LOG_x` is safe from any task because logging never touches the network stack. It is not allowed from an ISR.
- Every route under `/api/` and `/app/`, plus `/ws` and `/update`, passes the origin check and, with a password, the login before its handler runs. Put routes that change state under `/api/` and pages of your own under `/app/`.

## One loop iteration

`base.loop()` runs these in order, and none of them waits:

1. `WifiManager` starts the driver on the first call, drains WiFi events, applies queued credential and setting changes, runs its timers.
2. `TimeSync` applies a changed zone or server, notes an NTP sync, then a browser's clock.
3. `ProjectSettings` applies the changes the web server handed over and runs the change callbacks.
4. `WebConsole` handles WebSocket connects, runs pending commands, streams new log lines, drops the oldest client beyond the limit.
5. `AppManager` delivers input, ticks apps, draws, applies one navigation transition, checks the idle timeout.
6. `OtaUpdater` keeps an updated firmware once its trial is over, runs `ArduinoOTA.handle()` and reboots after a finished web upload.
7. Status LED and any scheduled reboot.

`begin()` returns within a few milliseconds. The WiFi driver starts on the first `loop()` call. Where WiFi is a second chip, that call can take about 2 s while the other chip starts. Call `base.console().poll(Serial)` after `base.loop()`.

## Rules

The library follows these, and code built on it should too:

1. Nothing blocks. No `delay()` in loop paths, no waiting for the network.
2. The library never touches `Serial`. It writes to the `Print*` in `cfg.logOutput` and reads commands from whatever `Stream` the project passes to `poll()`.
3. No GPIO numbers in `src/`. Pins come from the project.
4. Chip differences go through `ChipInfo` and `SOC_*` capability macros, never chip names. No literal core ids; use `ChipInfo::appCore()`.
5. Partitions, PSRAM and USB flags belong to the project.
6. Warning free with `-Wall -Wextra` on every target.

## Resource budget

Measured on the bundled examples:

| Item | Size |
| --- | --- |
| Static RAM | 39 to 54 KB depending on the chip |
| Flash (`firmware.bin`) | 1.08 to 1.27 MB |
| Web page | about 9 KB gzipped, budget 20 KB |
| Flash saved by `ESPBASE_NO_WEB` | about 120 KB |
| Log ring | 4 KB (`logBufferBytes`) |
| WebSocket clients | 4 (`maxWsClients`) |

Most of the flash is the Arduino core and its WiFi stack. A sketch that only calls `WiFi.begin()` is already 0.78 to 0.94 MB on the same platform. The example adds 0.29 to 0.35 MB to that (ESP32 / ESP32-C6):

| Part | Adds |
| --- | --- |
| esp-base's own code, the page included | 81 / 95 KB |
| ESPAsyncWebServer and AsyncTCP | 66 / 77 KB |
| String literals of everything in this table | 32 / 38 KB |
| mDNS | 30 / 36 KB |
| OTA: ArduinoOTA with its Hash library, Update | 20 / 24 KB |
| Arduino network classes, lwIP, captive DNS, Preferences, the example sketch | 63 / 77 KB |

`-DESPBASE_NO_APPS -DESPBASE_NO_OTA` removes about 50 KB. Partition choices are in [Getting started](Getting-Started.md#partition-table).

## Design decisions

- The AP is open by default and the console login is optional, so first-time setup needs no password printed on the device. Set `apPassword` and `webPassword` before shipping; see [Security](Security.md).
- The app framework is for products with a UI. It separates the fundamentals from the application and gives apps a lifecycle, a scheduler and a navigation stack. A single purpose device writes everything in its sketch and never touches it; `-DESPBASE_NO_APPS` removes it.
- ArduinoJson parses the WebSocket and API input and builds `/api/info`. Hand-rolled parsing would be riskier.
- Versioning rules are in [Development](Development.md#versioning-and-release). The public API is the headers, the persisted keys, the commands, the routes and the WebSocket messages.
