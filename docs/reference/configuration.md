# Configuration reference

Build flags, the `EspBaseConfig` fields and the keys stored in NVS.

## Build flags

| Flag | Where | Effect |
| --- | --- | --- |
| `-DARDUINO_USB_CDC_ON_BOOT=1` | S3, C3, C6 projects | Routes `Serial` to the USB port. |
| `-DARDUINO_USB_MODE=1` | C3, C6 projects | Required with the flag above. Those chips only have the USB Serial/JTAG peripheral, and their board manifests do not set it. The S3 manifest does. |
| `-DESPBASE_NO_WEB` | optional | No HTTP server, WebSocket or page. WiFi, NVS, the serial console and espota stay. |
| `-DESPBASE_NO_OTA` | optional | No OTA module. |
| `-DESPBASE_NO_APPS` | headless projects | No app framework: no `base.apps()`, `app` command, `/api/apps` or `boot_app` key. |
| `-DESPBASE_LOG_MAX_LEVEL=3` | optional | Compiles `LOG_D` out (0 = none, 4 = debug). |
| `-DFW_VERSION=\"1.2.3\"` | recommended | Firmware version shown by `info` and `/api/info`. |
| `-DCONFIG_ASYNC_TCP_RUNNING_CORE=1` | dual core projects | Pins the async_tcp task to the application core. The AsyncTCP default is any core. |
| `-DCONFIG_ASYNC_TCP_STACK_SIZE=4096` | optional | Stack size of the async_tcp task. The AsyncTCP default is 16 KB. |

## EspBaseConfig

Set the fields before `base.begin(cfg)`.

| Field | Default | Meaning |
| --- | --- | --- |
| `hostname` | `"esp-base"` | DHCP and mDNS name. |
| `apSsidPrefix` | `"EspBase"` | The AP SSID is `prefix-XXXX`. |
| `apPassword` | `""` | Empty for an open AP, else 8 to 63 characters. |
| `wifiMode` | `WifiMode::Sta` | `Sta`, `Ap` or `ApSta`. See [WiFi modes](#wifi-modes). |
| `staTimeoutMs` | `20000` | Time for one connection attempt to one network. |
| `reconnectTimeoutMs` | `60000` | Time spent retrying after a lost link before the AP starts. 0 = AP at once. |
| `apRetryIntervalMs` | `60000` | Interval between retry rounds in AP fallback. 0 = never. |
| `ntpServer`, `timezone` | `"pool.ntp.org"`, `"UTC0"` | SNTP server (empty = no NTP) and a POSIX TZ string. The stored keys `ntp_server` and `tz` override them. |
| `statusLedPin`, `statusLedActiveLow` | `-1`, `false` | Optional [status LED](#status-led). |
| `httpPort` | `80` | Web console port. |
| `consolePath` | `"/"` | Where the console page is served. Another path such as `"/console"` frees `/` for a portal of your own, and `""` serves no page. The API and `/ws` stay either way. |
| `maxWsClients` | `4` | Console clients before the oldest is dropped. |
| `webUi` | `true` | Serves the built-in page. `false` keeps `/api` and `/ws` for a project with its own UI. |
| `apLandingTab` | `""` | The tab the page opens on while the device is its own access point: `""` (Console), `"wifi"`, `"settings"` or `"device"`. |
| `appPage`, `appPageTitle` | `""`, `"App"` | A page of the project's own, linked from the tab bar. It must be under `/app/`, which the console login covers. |
| `webPassword` | `""` | Console, API and upload password (user `admin`), 8 to 63 characters. Empty = open. |
| `otaEnabled`, `otaPassword` | `true`, `""` | OTA switch. The password protects espota, and `POST /update` while no `webPassword` is set. OTA stays off on a partition table with one app slot. |
| `otaTrialMs` | `30000` | How long an updated firmware must run before it is kept. A reset sooner returns to the previous firmware. `0` keeps it once `loop()` runs. |
| `logOutput`, `logBufferBytes`, `logLevel` | `nullptr`, `4096`, `Info` | Log sinks and default level. |
| `fwVersion` | `FW_VERSION`, else `"0.0.0"` | Shown by `info` and `/api/info`. Pass `-DFW_VERSION=\"x.y.z\"`. |

## Stored keys

The library keeps its keys in the NVS namespace `espbase`. A stored key overrides the matching `EspBaseConfig` field.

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

The key names are part of the public API. A stored value survives firmware updates, so a renamed key would lose settings on devices in the field. Key names only change in a major release, with a migration.

A project's own settings are stored in the same namespace. `factory-reset` erases the whole namespace and nothing else.

## WiFi modes

| `wifi_mode` | Station | Access point |
| --- | --- | --- |
| `sta` (default) | connects to the stored networks | only as a fallback when none connects |
| `apsta` | connects to the stored networks | always on |
| `ap` | never used | always on |

Set the mode with `cfg.wifiMode`, the console (`wifi mode ap`) or the WiFi tab. A stored value overrides `cfg`, and a change applies without a reboot.

## WiFi timers

| Key | Default | Range | 0 means |
| --- | --- | --- | --- |
| `sta_timeout` | 20 s | 3 to 300 s | not allowed |
| `reconn_timeout` | 60 s | 0 to 3600 s | AP immediately after a lost link, retries continue |
| `ap_retry` | 60 s | 5 to 3600 s | no automatic retries, use `wifi reconnect` |

Values are stored in milliseconds.

## Passwords

| Setting | Stored key | Protects |
| --- | --- | --- |
| `apPassword` | `ap_pass` | the fallback access point (WPA2). Empty = open AP. |
| `webPassword` | `web_pass` | the page, the API and `POST /update` (HTTP digest auth, user `admin`) |
| `otaPassword` | none | espota, and `POST /update` while no `webPassword` is set (HTTP basic auth) |

`apPassword` and `webPassword` take 8 to 63 characters. Stored keys override the config fields and apply after a reboot.

## Status LED

With `cfg.statusLedPin` set:

| Pattern | State |
| --- | --- |
| fast blink | connecting or reconnecting |
| slow blink | AP mode |
| brief flash every 3 s | connected |
| dark | radio off |
