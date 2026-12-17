# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/).

## [2.1.0] - 2026-12-17

### Added

- The device has the time without NTP too (`TimeSync`, #1): the console page sends the browser's clock when it connects, and the device uses it while
  NTP has not set its own. A device that is only an access point gets the time this way. NTP replaces it, and the browser never replaces NTP.
- Stored keys `ntp_server` and `tz`, which override `cfg.ntpServer` and `cfg.timezone` and apply without a reboot. Set them in the WiFi tab, with
  `config set`, or with `POST /api/time`; `GET /api/time` reads them. A `tz` that is not a POSIX TZ string is refused.
- `time set <YYYY-MM-DD HH:MM:SS>` sets the clock by hand, in local time.
- `base.onTimeSynced(cb)` runs on the loop task once per sync, for example to write an RTC chip.
- `timeSource` in `info` and `/api/info`, also shown by `time`: `none`, `rtc`, `manual`, `browser` or `ntp`.

### Changed

- `ntp_server` and `tz` are library keys now. A project setting with one of these names is refused at `add()`, so rename yours.
- `cfg.timezone` applies from `begin()`, not from the first station connection, and a value that is not a POSIX TZ string logs a warning.

## [2.0.0] - 2026-11-27

esp-base is a framework: it owns the boot sequence, the loop, the WiFi driver, the web server and the console. This release makes that explicit and
makes every optional part optional. Existing projects need the migration steps below; the persisted keys are unchanged, so devices keep their settings.

### Migration

- Everything is in `namespace espbase`. Add `using namespace espbase;` after the includes, or qualify the names.
- The project's drawing surface is `espbase::Frame` now: wrap its definition in `namespace espbase { struct Frame { ... }; }`.
- `EspBaseKeys::` is `Keys::` (header `Keys.h`), and `validPassword()` takes the length.
- Commands live on `Console` (`base.console()`, API unchanged). The HTTP side is `base.webConsole()`; `base.web()` still returns the server.
- `OtaUpdater::begin(cfg, hostname)` no longer takes the console; `EspBase` wires uploads itself.
- Replace a serial command loop with `base.console().poll(Serial)`.
- `CmdArgs::get()` and `raw()`, `ConfigStore::getBool/setBool`, `Log.pending/sequence/overwritten`, `WifiManager::reconnectCount/scanCompletedAt`,
  `AppManager::setTickBudget/loopsPerSecond/stackAt/depth/frame/started/printStats`, `App::stats()`, `WebConsole::printInfo/writeInfo/ws()` are gone
  (no callers). Device info is `EspBase::writeInfo(JsonObject)`; WiFi status is `WifiManager::writeJson(JsonObject)`.
- `POST /api/apps` and the `app stats` command are gone; `GET /api/apps` no longer carries per-app stats. `GET /api/wifi/scan` has no `age` field.
- The `info` command prints the same JSON as `GET /api/info`.

### Added

- Arduino IDE support: `library.properties`, `keywords.txt`, examples in sketch layout (`examples/Minimal`, `examples/Blank`).
- `examples/Blank`: a project template with the `platformio.ini` a new board needs (platform pin, partitions, USB flags per chip) and a ten line sketch.
- Compile-time module switch `ESPBASE_NO_WEB`, next to `ESPBASE_NO_APPS` and `ESPBASE_NO_OTA`; CI builds the lean variants.
- `cfg.webUi = false` serves `/api` and `/ws` without the built-in page, like `consolePath = ""`, for projects with their own UI.
- One-line compile error on Arduino core 2.x or a non-ESP32 target, instead of pages of template errors.
- NTP time: `cfg.ntpServer` (default `pool.ntp.org`) and `cfg.timezone` (POSIX TZ, default `UTC0`), synced whenever the station connects; `time`
  command; `time` field in the device info.
- `Console::poll(Stream&)`: serial commands in one line.
- Host unit tests for the command parser and registry, the log ring buffer, the persisted key helpers and the app registry.
- `tools/check_version.py` fails when the version pins disagree; CI runs it.
- `.clang-format`, `.editorconfig`, `CONTRIBUTING.md`, `SECURITY.md`.

### Changed

- The login lockout is per client address instead of global: five failures lock that address out for 30 s, nobody else.
- Without a console password, a page request with a Host the device does not accept (a router's own domain such as `device.lan`) is redirected to
  the device's IP instead of loading a page whose API calls then fail with 403.
- The app framework stays, as the optional layer for products with a UI. Its per-app timing statistics are gone; a tick over the fixed 20 ms budget is
  still logged.

### Fixed

- `espota` and `POST /update` each warn separately when they run without a password, so the warning matches what is actually enabled.

## [1.5.0] - 2026-11-26

### Changed

- A console password (`webPassword` or `web_pass`) outside 8..63 characters logs a warning at boot. It is still used.
- `config set log_lvl` answers `log_lvl saved`, like every other key, and `log level` with a bad level answers `log_lvl must be one of e w i d`.
- For code that used them: `EspBaseKeys::All[]` and `EspBaseKeys::isSecret()` are gone. `EspBaseKeys::Defs[]` lists every library key with its type, and `EspBaseKeys::find()` looks one up.

### Fixed

- `config set boot_app <id>` was refused with "not a wifi setting". It now takes a registered app's id, and `""` clears it.

- `POST /api/settings` refused a save of many long settings at once: bodies were capped at 4 KB, and a project's 24 settings at 255 bytes need about 6.6 KB. The cap is now 8 KB.
- `tools/build_web.py` failed with a `TypeError` on Python 3.9, the `python3` that ships with macOS.
- `WifiManager::staSsid()`, and with it `wifi.ssid` in `/api/info` and `/api/wifi`, read the network list while the loop task rewrote it, and could return a garbled name. It now reads the attempt's network from `ConfigStore`. Until the first connection attempt it is empty instead of naming the first stored network, so it stays empty on a device that boots in mode `ap`.

## [1.4.0] - 2026-11-26

### Added

- `-DESPBASE_NO_APPS` compiles the app framework out for headless devices, along with `base.apps()`, the `app` command, `/api/apps` and the `boot_app` key. It saves about 13 KB of flash on the bundled example.
- The `esp32-lean` build env, built by CI, sets `ESPBASE_NO_APPS` and `ESPBASE_NO_OTA` so both flags stay buildable.
- `DeviceStatus`, reached through `base.status()`: the project's own values and buttons, shown in a **Device** tab of the page (`GET /api/status`). `set()` works from any task, and a button runs a console command. `apLandingTab` accepts `"device"`.
- `SettingKind::Number` (with `min`, `max` and `decimals`) and `SettingKind::Bool` for a project's settings, with `getInt()`, `getFloat()` and `getBool()`. The page shows a number field and a checkbox, and `POST /api/settings` also accepts JSON numbers and `true`/`false`.
- `EspBaseConfig::consolePath`: where the console page is served, `/` by default. Another path frees `/` for a portal of the project's own, and `""` serves no page. The API and `/ws` stay either way.
- `EspBaseConfig::appPage` and `appPageTitle`: a page of the project's own under `/app/`, linked from the tab bar.
- Host tests of the WiFi state machine (`test/test_wifi_manager`): `WifiManager.cpp` is compiled unchanged against stand-ins for the Arduino core and the WiFi driver (`test/fakes`), and 17 tests play the network. They cover about 83% of its lines.
- `EspBaseConfig::otaTrialMs` (30 s): a firmware written by OTA boots on trial, and the bootloader returns to the previous firmware if it resets before the trial ends. `base.reboot()` and `OtaUpdater::keep()` end the trial early.

### Changed

- Routes under `/app/` now pass the origin check and, with a password, the console login, like `/api/`.
- On a partition table with one app slot (`huge_app.csv`, `no_ota.csv`, `max_app_4MB.csv`) OTA switches itself off with one log line, and `info` and `/api/info` report it off.
- The page shows the **Update** tab only while OTA is on.

### Fixed

- An update that crashed in `setup()` or `loop()` boot-looped until it was reflashed over USB. Arduino keeps every updated image before `setup()` runs. The library now makes that decision when the trial ends.
- With OTA off (`otaEnabled = false`, or no second app slot) the **Update** tab stayed, and an upload ran to the end before it failed.

## [1.3.0] - 2026-11-24

### Added

- `ProjectSettings`, reached through `base.settings()`: a project's own settings. `base.settings().add(def)` defines one (`Text`, `Secret` or `Choice`, with a default, a length limit and an optional check of your own); the values are stored through `ConfigStore`. `get`, `set`, `clear` and `onChange` on the loop task, `queue` for changes that arrive on another task.
- `GET /api/settings` and `POST /api/settings`, and a **Settings** tab on the page, which is there only when a project defines settings. A secret is write-only: the page, the API and the console tell only whether it is set.
- The `settings` command; `config get|set|list` accept a project's keys.
- `EspBaseConfig::apLandingTab`: the tab the page opens on while the device is its own access point. `/api/info` carries it as `landing`.
- After a network is saved over the access point, the page says that the access point closes and where the device will be found.
- ESP32-P4 with hosted WiFi (an ESP32-C6 over SDIO) as a build target, `esp32p4`. It has run on an M5Stack Tab5.
- `ChipInfo::hasOwnWifi()`: false where WiFi is a second chip.
- The browser no longer keeps `config set` of a project's secret setting in its stored command history.

### Fixed

- The captive DNS did not start on a chip without WiFi of its own (`wifi: captive DNS failed to start`), so the portal never opened by itself: the core compiles the argument-less `DNSServer::start()` as a failure there. The explicit form is used on every chip.
- On such a chip every access point was named `<prefix>-0000`, because the address was read before the driver existed. There the name is now finished when the driver starts, and `apSsid()` returns the prefix alone until the first `loop()`. On a chip with WiFi of its own nothing changes: the name is complete after `begin()`.
- `onApStarted` ran twice on such a chip, because hosted WiFi restarts the access point while it is being configured. The notice is now given once for each time the library brings the access point up.
- `config set <key> a b` stored `a` and dropped the rest without a word, so `config set web_pass long password` set the password to `long`. It is now refused; quote a value with spaces.

## [1.2.0] - 2026-09-17

### Added

- `WifiManager::onScanDone(cb)`: every scan initiated by `startScan()` concludes within the loop task, while `WiFi.BSSID(i)`, `RSSI(i)`, and other scan accessors remain valid.
- `startScan(maxMsPerChannel, logResults)`: bounds the time spent on each channel (at most 1500 ms) and keeps a periodic scan out of the log. The defaults keep the previous behaviour.

### Changed

- `startScan()` and `wifi scan` are no longer refused while the radio is off: the radio is powered for that scan only, as a station that never connects, and stopped again when the results are in. The state stays `off`.
- `startScan()` files a request that the loop task starts, and `setEnabled()` waits for a running scan. A scan is still refused while another scan or a connection attempt is in flight.

### Fixed

- A connection attempt or retry round that began during a scan aborted it, as `esp_wifi_connect()` does. The attempt now waits for the scan.
- `POST /api/wifi/scan` called the WiFi driver from the web server task, next to the loop task's own driver calls. Scans are started by the loop task only.
- The release job never ran: it waited for `v*` tags while releases are tagged `X.Y.Z`. It now runs on `X.Y.Z` tags and only attaches the example binaries, so the notes written when publishing a release are kept.
- README and Getting Started pinned `#v1.0.1`, a tag that does not exist. They pin the current release, and the release steps in Development now include that line.

## [1.1.0] - 2026-09-17

### Added

- `WifiManager::setEnabled(bool)` and `enabled()`, state `WifiState::Off` (`"off"` in `/api/info` and `wifi status`), console `wifi off` and `wifi on`. Off drops the station and the AP and stops the WiFi driver from any state, for projects that need the radio for BLE or the battery for longer; on starts over as after boot. Not persisted. While off, credentials and settings are stored only, `startScan()` returns false and the status LED stays dark.

## [1.0.1] - 2026-09-11

### Fixed

- `EspBase::begin()` aborted with `assert failed: xQueueSemaphoreTake` on every chip: the web console bound its listening socket before the network stack existed. `WifiManager::begin()` now runs `Network.begin()` (lwIP and the event loop, no radio) before the console starts.

## [1.0.0] - 2026-09-10

### Added

- `EspBase` facade: `begin(cfg)` / `loop()` wiring for every module, status LED patterns per WiFi state, deferred `reboot()` and `factoryReset()`.
- `Log`: `LOG_E/W/I/D` printf style macros with millis and level prefix, optional serial sink (any `Print*`), 4 KB ring buffer replayed to new console clients, runtime level persisted as `log_lvl`, compile time gating with `ESPBASE_LOG_MAX_LEVEL`.
- `ConfigStore`: mutex protected `Preferences` wrapper, namespace `espbase`, typed get/set, `erase()` for factory reset, reusable by projects with their own namespace.
- `WifiManager`: event driven state machine (STA connecting, connected, reconnecting with 1..30 s backoff, AP fallback, AP only). Up to five stored networks are tried in slot order without a scan, so hidden networks work, and retry rounds continue from AP mode. Radio modes `sta` / `ap` / `apsta` and the three retry timers are persisted and changeable at runtime (0 = disabled). Also captive portal DNS, `wifi set|add|remove|forget|reconnect|mode` without a reboot, async scan, mDNS `<hostname>.local` and `onConnected` / `onDisconnected` / `onApStarted` callbacks.
- `WebConsole`: `AsyncWebServer` + `AsyncWebSocket` at `/ws` with a gzipped single page UI (live logs, level filter, command history, WiFi setup, OTA upload and info tabs). Routes `GET /api/info`, `GET /api/log`, `GET|POST|DELETE /api/wifi`, `POST /api/wifi/settings` and `GET|POST /api/wifi/scan`. Captive portal redirects for Android, Apple, Windows and Firefox probes. Command registry with the built-ins `help`, `info`, `heap`, `reboot`, `factory-reset`, `wifi`, `config` and `log`.
- `OtaUpdater`: ArduinoOTA (espota, port 3232) and `POST /update` uploads from a browser or curl as user `admin`, protected by the console password or, without one, the OTA password. Progress goes through `Log`; `ESPBASE_NO_OTA` compiles the module out.
- App framework: the `App` interface (begin/open/pause/resume/close/tick/draw/input) and `REGISTER_APP` static-init registration into an intrusive, order-independent registry. `AppManager` runs each app at its tick and draw rates, draws dirty apps into a project-defined `Frame`, and keeps a navigation stack (push/pop with result/replace/popToRoot) whose transitions wait for the end of the loop iteration. It also handles overlays, hidden services, background ticking, an input queue with an ISR entry point, an idle timeout, a tick budget with overrun logging, a persisted `boot_app`, the `app` console command and `/api/apps`. The example has a text frame, a launcher, a clock, a confirm dialog and a heartbeat service.
- `ChipInfo`: the only place with `SOC_*` / `CONFIG_IDF_TARGET` checks (`cores()`, `hasBle()`, `hasUsbCdc()`, `hasPsramSupport()`, `name()`, `appCore()`).
- `tools/build_web.py` web asset pipeline with a deterministic gzip and a zlib independent `--check` mode.
- Host unit tests for the request checks (`pio test -e native`).
- GitHub Actions: stale asset guard, build matrix for esp32, esp32s3, esp32c3, esp32c6, esp32s2, warning guard, release job attaching example binaries on `v*` tags.

### Security

- Optional console password (`webPassword`, persisted as `web_pass`): HTTP digest auth for the page, the API and `POST /update`, with a 30 s lockout after five failures.
- Origin checks on `/api/`, `/ws` and `/update` against cross-site request forgery and WebSocket hijacking, and a `Host` allowlist against DNS rebinding while no password is set.
- Single-use WebSocket tickets from `GET /api/ws-ticket`.
- Hash-based Content-Security-Policy for the page, plus `X-Frame-Options`, `X-Content-Type-Options` and `Referrer-Policy` headers.
- 1 KB limit on JSON request bodies.
- OTA uploads are authorized before the first flash write, run one at a time and abort when the client disconnects.
- Command arguments are not logged, and commands that carry passwords stay out of stored browser history.
- Control characters in log lines are replaced, and invalid UTF-8 never reaches a WebSocket.
- Hostnames set from the console are validated as RFC 1123 labels.
- Boot warnings while the console or OTA has no password.
- CI actions pinned to commit SHAs with a read-only default token; PlatformIO and the platform (pioarduino 55.03.311) pinned.
