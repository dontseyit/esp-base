# C++ API reference

Everything is in `namespace espbase`. Include `<EspBase.h>`. The app framework has its own page: [App framework reference](apps.md).

## Modules

`EspBase` owns the modules below.

| Module | Reach it with | Responsibility | Source | Switch |
| --- | --- | --- | --- | --- |
| `EspBase` | your `EspBase` object | Facade. Owns the modules, runs `begin()` and `loop()`, built-in commands, device info, status LED, deferred reboot. | `EspBase.*` | |
| `Log` | `LOG_x` macros | Serial sink, ring buffer. | `Log.*` | |
| `ConfigStore`, `Keys` | `base.config()` | Mutex protected wrapper over `Preferences` (NVS). The persisted key names. | `ConfigStore.*`, `Keys.*` | |
| `Console` | `base.console()` | Command registry: `addCommand()`, `execute()`, `poll(Serial)`. | `Console.*` | |
| `ProjectSettings` | `base.settings()` | Project-defined settings, persisted through `ConfigStore`, with task-safe updates and change callbacks. | `ProjectSettings.*`, `SettingsCheck.h` | |
| `DeviceStatus` | `base.status()` | Project values and buttons shown in the Device tab. | `DeviceStatus.*` | |
| `TimeSync` | `base.timeSync()` | Wall clock: NTP, the browser's clock, `time set`, time zone, sync callback. | `TimeSync.*` | |
| `WifiManager` | `base.wifi()` | Radio modes, stored networks, state machine, AP with captive DNS, mDNS, scan. | `WifiManager.*`, `WifiNaming.h`, `ApNotice.h` | |
| `WebConsole` | `base.webConsole()`, and `base.web()` for the `AsyncWebServer` | HTTP server, WebSocket, `/api` routes, embedded page, login. | `WebConsole.*`, `web/index_html_gz.h` | `ESPBASE_NO_WEB` |
| `OtaUpdater` | `base.ota()` | ArduinoOTA, browser uploads, rollback protection for trial firmware. | `OtaUpdater.*` | `ESPBASE_NO_OTA` |
| `AppRegistry`, `AppManager` | `base.apps()` | App registration, lifecycle, scheduling, navigation. | `App.h`, `AppRegistry.cpp`, `AppManager.*` | `ESPBASE_NO_APPS` |
| `ChipInfo` | static functions | The only place with `SOC_*` and `CONFIG_IDF_TARGET` checks. | `ChipInfo.h` | |

## EspBase

| Member | Does |
| --- | --- |
| `begin(cfg)` | Starts the modules with an [`EspBaseConfig`](configuration.md#espbaseconfig). Returns within a few milliseconds. |
| `loop()` | Runs [one iteration](../explanation/architecture.md#one-loop-iteration) of every module without waiting. The first call starts the WiFi driver. |
| `reboot()` | Restarts the device. During an OTA trial it ends the trial and keeps the new firmware. |
| `onTimeSynced(cb)` | Registers `void(time_t utc)`. It runs on the loop task once per sync. |

Call `base.console().poll(Serial)` after `base.loop()`.

## ChipInfo

```cpp
ChipInfo::cores();      // 1 or 2
ChipInfo::hasBle();     // SOC_BLE_SUPPORTED
ChipInfo::hasOwnWifi(); // SOC_WIFI_SUPPORTED: false where WiFi is a second chip (ESP32-P4)
ChipInfo::hasUsbCdc();  // USB Serial/JTAG or USB OTG present
ChipInfo::name();       // "esp32s3"
ChipInfo::appCore();    // core the Arduino loop runs on: 1 on dual core, 0 on single core
```

## Log

```cpp
LOG_E("sensor %d failed: %s", id, why);
LOG_W(...);  LOG_I(...);  LOG_D(...);
```

A line looks like `[   12345][I] message`: milliseconds since boot, then the level.

| Sink | Details |
| --- | --- |
| Serial | Any `Print*` set in `cfg.logOutput`. Nothing is printed when it is null. |
| Ring buffer | 4 KB by default (`logBufferBytes`). `log dump` and `GET /api/log` print it. |
| Console | Streamed from the ring by the loop task and replayed to every new client. |

- `LOG_x` is safe from any task. Calls from an ISR are ignored.
- Messages longer than 240 characters are cut and end in `...`.
- The runtime level is set with `log level d` in the console and persisted as `log_lvl`. `cfg.logLevel` is the default.
- `-DESPBASE_LOG_MAX_LEVEL=3` removes `LOG_D` at compile time (0 = none, 4 = debug).
- Lines logged before `base.begin()` are kept in the ring and reach the console later. They are not printed to Serial.
- The Arduino core's own `log_x` messages bypass `Log` and go to the UART. `CORE_DEBUG_LEVEL` sets their level.
- On USB CDC boards, writes wait for a USB host and stall `loop()` unless `Serial.setTxTimeoutMs(0)` is called after `Serial.begin()`.

## ConfigStore

A thread safe wrapper over `Preferences`. [How to store settings](../how-to/store-settings.md#store-other-data) shows it in use.

- `begin(ns)` opens an NVS namespace of at most 15 characters.
- Types: `String`, `int32_t`, `uint8_t`. A getter takes the default for a missing key.
- `has(key)`, `remove(key)` and `erase()` test, delete and clear.
- Keys are limited to 15 characters.
- `base.config()` is the library's own `espbase` namespace. Its key names are in `Keys.h` and listed in [Stored keys](configuration.md#stored-keys).

## ProjectSettings

| Member | Does |
| --- | --- |
| `add(def)` | Defines a setting from a `SettingDef`. Returns false and logs an error for a bad or duplicate definition, and for the 25th. |
| `get(key)` | Returns the stored value or the default. A stored value the definition no longer allows, after an update changed the choices, `maxLen` or the range, also gives the default. |
| `getInt(key)`, `getFloat(key)`, `getBool(key)` | Read a `Number` or a `Bool` without parsing of your own. |
| `set()`, `clear()` | Change a value. For the loop task only. |
| `queue()` | Hands changes over from any other task. |
| `onChange(cb)` | Registers `void(const char* key)`. It runs on the loop task after a value changed. |

Values are stored as text in the `espbase` namespace. A `Number` is always in plain form (`-12`, `21.5`, with no `+`, exponent or spaces), and a `Bool` is `"true"` or `"false"`.

### SettingDef

| Field | Default | Meaning |
| --- | --- | --- |
| `key` | | The NVS key: 1 to 15 of `a-z`, `0-9` and `_`, and not one of the library's keys. |
| `label` | | Shown on the page. |
| `kind` | `Text` | `Text`, `Secret`, `Choice`, `Number` or `Bool`. A secret is write-only: the page, the API and the console tell only whether it is set. |
| `def` | `""` | The value while nothing is stored. A `Choice` needs one of its choices here and a `Number` a number in its range. A `Bool` without one is `"false"`. |
| `choices` | `""` | `Choice` only: `"a,b,c"`. |
| `hint` | `""` | Hint text shown with the field on the page. |
| `maxLen` | `63` | Bytes, 1 to 255. |
| `min`, `max` | about ±2.1 billion | `Number` only: the range, inclusive. |
| `decimals` | `0` | `Number` only: digits allowed after the point, 0 to 6. 0 means whole numbers. |
| `validate` | none | `bool (*)(const String& value, String& err)`, a check of your own. It runs on the loop task and on the web server's task, so it must not touch state. |

## DeviceStatus

| Member | Does |
| --- | --- |
| `add(key, label)` | Defines a value. |
| `addButton(label, command)` | Defines a button that runs a console command. |
| `set(key, value)` | Stores a value. Safe from any task, not from an ISR. |

- Up to 16 values and 8 buttons.
- A value is cut at 127 bytes.
- Keys and labels must outlive `base`, which string literals do.
- The web server serves the stored copies, so none of your code runs on its task.

## TimeSync

The clock is set by whichever source comes first. The `time` command, `info` and `/api/info` name it.

| Source | When |
| --- | --- |
| `ntp` | The station is connected and `ntp_server` is not empty. Synced on every connect and every 3 hours. |
| `browser` | The console page connects and NTP has not set the clock. This is how a device that is only an access point gets the time. |
| `manual` | `time set 2026-12-17 18:30:00`, in local time. |
| `rtc` | The clock was right before any sync: it ran through a reboot, or the project set it before `begin()`. |
| `none` | Not set yet. |

- NTP replaces any other source. The browser never replaces NTP.
- Times before the firmware was built are refused from the browser and from `time set`.
- The time zone is a POSIX TZ string, `CET-1CEST,M3.5.0,M10.5.0/3` for Berlin. Names like `Europe/Berlin` are refused, because the C library would take them for UTC.

## WifiManager

| Member | Does |
| --- | --- |
| `onConnected(cb)` | Runs `cb` when the station connects. |
| `onDisconnected(cb)` | Runs `cb` when a connected station stops being connected: the link dropped, or the library disconnected it (radio off, for example). |
| `onApStarted(cb)` | Runs `cb` once for each time the library brings the AP up. A chip whose WiFi is a second chip restarts the AP while it is being configured, and that is still one notice. |
| `onScanDone(cb)` | Runs `cb` at the end of every accepted scan. The driver still holds the results. `WiFi.scanComplete()` is negative when the scan failed. The callback may start the next scan. |
| `setCredentials(ssid, pass)` | Stores the network in slot 1 and connects now. |
| `addCredentials(ssid, pass)` | Stores the network in the first free slot. Returns the slot, or 0. |
| `applySetting(key, value, err)` | Sets a WiFi key with the console's validation. |
| `setEnabled(on)` | Turns the radio off or on. Not persisted. |
| `startScan(maxMsPerChannel, logResults)` | Files a scan request. Works in every state, the radio being off included. The defaults are the console's: up to 300 ms per channel, results in the log. |
| `apSsid()` | The AP name. Complete after `begin()` on a chip with WiFi of its own. Where WiFi is a second chip (`ChipInfo::hasOwnWifi()` is false) the address is only there once the driver has started, so it is the prefix alone until the first `loop()`. An `onApStarted` callback has the full name on every chip. |
| `writeJson(obj)` | Writes the status part of `GET /api/wifi`: `mode`, `state`, `ssid`, `ip`, `rssi` and `ap`. |

Callbacks run on the loop task. The setters are safe from any task, and the state machine applies them in `loop()`.
