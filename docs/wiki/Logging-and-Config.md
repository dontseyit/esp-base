# Logging and config

[Home](Home.md) / Logging and config

## Logging

```cpp
LOG_E("sensor %d failed: %s", id, why);
LOG_W(...);  LOG_I(...);  LOG_D(...);
```

Each line looks like `[   12345][I] message`: milliseconds since boot, then the level.

| Sink | Details |
| --- | --- |
| Serial | Any `Print*` set in `cfg.logOutput`. Nothing is printed when it is null. |
| Ring buffer | 4 KB by default (`logBufferBytes`). `log dump` and `GET /api/log` print it. |
| Console | Streamed from the ring by the loop task, replayed to every new client. |

- Safe from any task. Calls from an ISR are ignored.
- Messages longer than 240 characters are cut and end in `...`.
- Runtime level: `log level d` in the console, persisted as `log_lvl`, or `cfg.logLevel` as the default. `-DESPBASE_LOG_MAX_LEVEL=3` removes `LOG_D` at compile time (0 = none, 4 = debug).
- Lines logged before `base.begin()` are kept in the ring and reach the console later. They are not printed to Serial.
- The Arduino core's own `log_x` messages bypass `Log` and go to the UART; their level is set with `CORE_DEBUG_LEVEL`.
- USB CDC boards: call `Serial.setTxTimeoutMs(0)` after `Serial.begin()`. Otherwise writes wait for a USB host and stall `loop()`.
- Timestamps are milliseconds since boot. For the time of day see [Time](#time).

## ConfigStore

A thread safe wrapper over `Preferences`. Use your own instance and namespace:

```cpp
ConfigStore settings;
settings.begin("myapp");                  // NVS namespace, 15 characters max
int32_t n = settings.getInt("count", 0);  // default when the key is missing
settings.setInt("count", n + 1);
settings.setString("name", "kitchen");
settings.has("name");  settings.remove("name");  settings.erase();
```

Types: `String`, `int32_t`, `uint8_t`. Keys are limited to 15 characters. `base.config()` is the library's own `espbase` namespace, whose key names are in `Keys.h`; keep your keys out of it. `factory-reset` erases only `espbase`.

The key names are API: a stored value survives firmware updates, so a renamed key would lose settings on devices in the field. They only change in a major release, with a migration.

## Key reference

Namespace `espbase`. A stored key overrides the matching `EspBaseConfig` field.

| Key | Set by | Takes effect |
| --- | --- | --- |
| `sta_ssid`, `sta_pass` | `wifi set`, WiFi tab | immediately |
| `sta2_ssid` .. `sta5_pass` | `wifi add`, WiFi tab | from the next connection attempt |
| `wifi_mode` | `wifi mode`, WiFi tab | immediately |
| `sta_timeout`, `reconn_timeout`, `ap_retry` | WiFi tab, `config set` (ms) | immediately |
| `hostname` | `config set` | after a reboot |
| `ap_pass` | `config set` | after a reboot |
| `web_pass` | `config set` | after a reboot |
| `ntp_server`, `tz` | WiFi tab, `config set` | immediately |
| `log_lvl` | `log level` | immediately |
| `boot_app` | `app boot`, `config set`, replacing the root app | next start |

`config list` shows every key with secrets masked. A value with spaces goes in quotes: `config set city "New York"`. `config set` validates WiFi keys the same way the WiFi tab does, accepts only letters, digits and `-` in a hostname, and only a registered app's id in `boot_app` (`""` clears it).

## Time

The device's clock is set by whichever of these comes first, and the `time` command, `info` and `/api/info` say which one it was:

| Source | When |
| --- | --- |
| `ntp` | The station is connected and `ntp_server` is not empty. Synced on every connect and every 3 hours. |
| `browser` | The console page connects and NTP has not set the clock. This is how a device that is only an access point gets the time. |
| `manual` | `time set 2026-12-17 18:30:00`, in local time. |
| `rtc` | The clock was right before any sync: it ran through a reboot, or the project set it before `begin()`. |
| `none` | Not set yet. |

NTP replaces any other source, and the browser never replaces NTP. Times before the firmware was built are refused from the browser and from `time set`.

The time zone is a POSIX TZ string, `CET-1CEST,M3.5.0,M10.5.0/3` for Berlin. Names like `Europe/Berlin` are refused, because the C library would take them for UTC. Set it in the WiFi tab or with `config set tz <string>`.

In your code, read the time with `time()` and `localtime_r()`. React to a sync with a callback, which runs on the loop task once per sync:

```cpp
base.onTimeSynced([](time_t utc) { rtc.write(utc); });   // your RTC chip
```

A project with an RTC chip sets the system time from it with `settimeofday()` before `base.begin()`.

## Project settings

Your project's own settings live beside the library's keys. Define them in `setup()`, after `base.begin(cfg)`:

```cpp
static const SettingDef kSettings[] = {
    {.key = "api_key", .label = "API key", .kind = SettingKind::Secret},
    {.key = "units", .label = "Units", .kind = SettingKind::Choice, .def = "metric", .choices = "metric,imperial"},
    {.key = "city", .label = "City", .def = "Berlin", .hint = "a town", .maxLen = 40},
    {.key = "limit", .label = "Limit (C)", .kind = SettingKind::Number, .def = "21.5", .min = 5, .max = 35, .decimals = 1},
    {.key = "night_off", .label = "Off at night", .kind = SettingKind::Bool},
};
for (const SettingDef& d : kSettings) base.settings().add(d);
base.settings().onChange([](const char* key) { LOG_I("setting %s changed", key); });
```

| Field | Default | Meaning |
| --- | --- | --- |
| `key` | | The NVS key: 1 to 15 of `a-z`, `0-9` and `_`, and not one of the library's keys. |
| `label` | | Shown on the page. |
| `kind` | `Text` | `Text`, `Secret`, `Choice`, `Number` or `Bool`. A secret is write-only: the page, the API and the console tell only whether it is set. |
| `def` | `""` | The value while nothing is stored. A `Choice` needs one of its choices here and a `Number` a number in its range. A `Bool` without one is `"false"`. |
| `choices` | `""` | `Choice` only: `"a,b,c"`. |
| `hint` | `""` | The field's placeholder on the page. |
| `maxLen` | `63` | Bytes, 1 to 255. |
| `min`, `max` | about ±2.1 billion | `Number` only: the range, inclusive. |
| `decimals` | `0` | `Number` only: digits allowed after the point, 0 to 6. 0 means whole numbers. |
| `validate` | none | `bool (*)(const String& value, String& err)`, a check of your own. It runs on the loop task and on the web server's task, so it must not touch state. |

- `add()` returns false and logs an error for a bad or duplicate definition, and for the 25th.
- Values are stored as text. A `Number` is always in plain form (`-12`, `21.5`, with no `+`, exponent or spaces) and a `Bool` is `"true"` or `"false"`. So `getInt(key)`, `getFloat(key)` and `getBool(key)` read them without any parsing of your own. `config set limit 30` and `config set night_off true` work on the console.
- `get(key)` returns the stored value or the default. It also returns the default for a stored value the definition no longer allows, after an update changed the choices, `maxLen` or the range. `set()` and `clear()` are for the loop task; `queue()` hands changes over from any other task.
- `onChange` callbacks run on the loop task after a value changed. Do not log a secret's value there.
- The page shows the settings in a **Settings** tab, which is there only when at least one is defined. The console lists them with `settings`, and `config get|set|list` accept their keys.
- The values are in the `espbase` namespace, so `factory-reset` erases them with everything else.

## EspBaseConfig

| Field | Default | Meaning |
| --- | --- | --- |
| `hostname` | `"esp-base"` | DHCP and mDNS name. |
| `apSsidPrefix` | `"EspBase"` | AP SSID is `prefix-XXXX`. |
| `apPassword` | `""` | Empty for an open AP, else 8 to 63 characters. |
| `wifiMode` | `WifiMode::Sta` | `Sta`, `Ap` or `ApSta`. See [WiFi](WiFi.md). |
| `staTimeoutMs` | `20000` | Per network connect attempt. |
| `reconnectTimeoutMs` | `60000` | Retries after a lost link before the AP; 0 = AP at once. |
| `apRetryIntervalMs` | `60000` | Retry rounds in AP fallback; 0 = never. |
| `ntpServer`, `timezone` | `"pool.ntp.org"`, `"UTC0"` | SNTP server, empty = no NTP, and a POSIX TZ string. The stored keys `ntp_server` and `tz` override them. See [Time](#time). |
| `statusLedPin`, `statusLedActiveLow` | `-1`, `false` | Optional status LED. |
| `httpPort` | `80` | Web console port. |
| `consolePath` | `"/"` | Where the console page is served. Another path such as `"/console"` frees `/` for a portal of your own, and `""` serves no page. The API and `/ws` stay either way. See [Your own portal](Console-and-API.md#your-own-portal). |
| `maxWsClients` | `4` | Console clients before the oldest is dropped. |
| `webUi` | `true` | Serve the built-in page at `/`. `false` keeps `/api` and `/ws` for a project with its own UI. |
| `apLandingTab` | `""` | The tab the page opens on while the device is its own access point: `""` (Console), `"wifi"`, `"settings"` or `"device"`. |
| `appPage`, `appPageTitle` | `""`, `"App"` | A page of the project's own, linked from the tab bar. It must be under `/app/`, which the console login covers. See [A page of your own](Console-and-API.md#a-page-of-your-own). |
| `webPassword` | `""` | Console, API and upload password (user `admin`), 8 to 63 characters; empty = open. |
| `otaEnabled`, `otaPassword` | `true`, `""` | OTA switch. The password protects espota, and `POST /update` while no `webPassword` is set. OTA stays off on a partition table with one app slot. |
| `otaTrialMs` | `30000` | How long an updated firmware must run before it is kept. A reset sooner returns to the previous firmware. `0` keeps it once `loop()` runs. |
| `logOutput`, `logBufferBytes`, `logLevel` | `nullptr`, `4096`, `Info` | Log sinks and default level. |
| `fwVersion` | `FW_VERSION`, else `"0.0.0"` | Shown by `info` and `/api/info`. Pass `-DFW_VERSION=\"x.y.z\"`. |
