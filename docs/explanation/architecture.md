# Architecture

esp-base is a framework, not a library. It owns the boot sequence, the loop and the device-wide singletons: the WiFi driver, the web server and the console. Your project plugs in through the config struct, callbacks, commands, routes and apps. That ownership is what makes a fresh board work in two lines. It is also why the optional parts have compile-time switches and why everything is in `namespace espbase`.

```mermaid
flowchart TB
  P["your project: setup(), loop(), commands, routes, apps, pins"] --> B[EspBase]
  B --> L[Log]
  B --> C[ConfigStore]
  B --> K[Console]
  B --> W[WifiManager]
  B --> WC["WebConsole (ESPBASE_NO_WEB)"]
  B --> O["OtaUpdater (ESPBASE_NO_OTA)"]
  B --> A["AppManager (ESPBASE_NO_APPS)"]
  A --> R[(AppRegistry)]
```

`EspBase` owns every module. You call `base.begin(cfg)` once and `base.loop()` forever, and nothing blocks. The [C++ API reference](../reference/api.md#modules) lists the modules and what each one does.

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

For your code this means:

- Console commands run on the loop task, whether they came from Serial or the browser. They may call any library API.
- HTTP handlers run on the async_tcp task. Keep them short and never block. To change device state, set a flag or push to a queue and act on it in `loop()`, the way the built-in routes do.
- `LOG_x` is safe from any task because logging never touches the network stack. Calls from an ISR are ignored.
- Every route under `/api/` and `/app/`, plus `/ws` and `/update`, passes the origin check and, with a password, the login before its handler runs. Put routes that change state under `/api/` and pages of your own under `/app/`.

## One loop iteration

`base.loop()` runs these in order, and none of them waits:

1. `WifiManager` starts the driver on the first call, drains WiFi events, applies queued credential and setting changes, and runs its timers.
2. `TimeSync` applies a changed zone or server, notes an NTP sync, then a browser's clock.
3. `ProjectSettings` applies the changes the web server handed over and runs the change callbacks.
4. `WebConsole` handles WebSocket connects, runs pending commands, streams new log lines, and drops the oldest client beyond the limit.
5. `AppManager` delivers input, ticks apps, draws, applies one navigation transition, and checks the idle timeout.
6. `OtaUpdater` keeps an updated firmware once its trial is over, runs `ArduinoOTA.handle()`, and reboots after a finished web upload.
7. The status LED and any scheduled reboot.

`begin()` returns within a few milliseconds. The WiFi driver starts on the first `loop()` call. Where WiFi is a second chip, that call can take about 2 s while the other chip starts.

## What the library sets on the core

These settings are process wide. A project that uses esp-base accepts them.

| Setting | Why |
| --- | --- |
| `WiFi.persistent(false)` | Credentials live in `ConfigStore`, not in the SDK's own NVS area. |
| `WiFi.setAutoReconnect(false)` | Reconnects are scheduled by the state machine, with backoff and AP fallback. |
| `WiFi.onEvent(...)` | One handler that queues events for the loop task. Yours can be added next to it. |
| `WiFi.setHostname()` | From `cfg.hostname` or the stored `hostname` key. |
| `DefaultHeaders` of ESPAsyncWebServer | `X-Content-Type-Options`, `X-Frame-Options: DENY` and `Referrer-Policy` on every response, your routes included. |
| `ArduinoOTA`, `MDNS` | Owned by `OtaUpdater` and `WifiManager`. |
| SNTP, `TZ` | The time zone at `begin()`. `configTzTime()` on every station connect while an NTP server is set. The sync notification callback. |

The library keeps the core's default modem sleep.

## Rules

The library follows these rules, and code built on it should too:

1. Nothing blocks. No `delay()` in loop paths, no waiting for the network.
2. The library never touches `Serial`. It writes to the `Print*` in `cfg.logOutput` and reads commands from whatever `Stream` the project passes to `poll()`.
3. No GPIO numbers in `src/`. Pins come from the project.
4. Chip differences go through `ChipInfo` and `SOC_*` capability macros, never chip names. No literal core ids: use `ChipInfo::appCore()`.
5. Partitions, PSRAM and USB flags belong to the project.
6. The code is warning free with `-Wall -Wextra` on every target.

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

`-DESPBASE_NO_APPS -DESPBASE_NO_OTA` removes about 50 KB. [How to choose a partition table](../how-to/choose-a-partition-table.md) turns these numbers into a slot size.

## Design decisions

- The AP is open by default and the console login is optional, so first-time setup needs no password printed on the device. Set `apPassword` and `webPassword` before shipping. See [Security model](security.md).
- The app framework is for products with a UI. It separates the fundamentals from the application and gives apps a lifecycle, a scheduler and a navigation stack. A single purpose device writes everything in its sketch and never touches the framework, and `-DESPBASE_NO_APPS` removes it.
- ArduinoJson parses the WebSocket and API input and builds `/api/info`. Hand-rolled parsing would be riskier.
- The public API is the headers, the persisted keys, the commands, the routes and the WebSocket messages. [CONTRIBUTING.md](../../CONTRIBUTING.md#versioning) has the versioning rules.
