# Console reference

Commands are registered once in `Console` (`base.console()`) and run from two front ends: the serial port, through `base.console().poll(Serial)` in your `loop()`, and the browser, through `WebConsole`. `-DESPBASE_NO_WEB` removes the browser side and keeps the serial one.

## The web page

The page is at `http://<hostname>.local/` or `http://192.168.4.1/`. It is a single gzipped file served from flash, about 9 KB. The captive portal opens on it unless `cfg.consolePath` moves it or turns it off.

| Tab | Content |
| --- | --- |
| **Console** | Live log with level and text filter. Command line with history (arrow keys). |
| **Device** | The project's values and buttons. Shown when the project defines any. |
| **WiFi** | Stored networks, primary and backup entry, scan, mode and timers. |
| **Settings** | The project's settings. Shown when the project defines any. |
| **Update** | Firmware upload. Shown while OTA is on. |
| **Info** | Device summary as JSON. |
| link | The project's own page, when `cfg.appPage` names one. |

## Built-in commands

| Command | Does |
| --- | --- |
| `help` | Lists every command. |
| `info` | Device summary, the JSON of `GET /api/info`. |
| `heap` | Heap statistics. |
| `time` | Local time and where it came from. |
| `time set <YYYY-MM-DD HH:MM:SS>` | Sets the clock by hand, in local time. |
| `reboot` | Restarts the device. |
| `factory-reset` | Erases the `espbase` namespace and restarts. |
| `wifi ...` | Networks, mode, scan. See [wifi](#wifi). |
| `config list` | Shows every persisted key, the project's settings among them, with secrets masked. |
| `config get <key>` | Shows one key. |
| `config set <key> <value>` | Stores one key. See [config set](#config-set). |
| `settings` | Lists the project's settings. A secret shows only as `(set)` or `(not set)`. |
| `log level [e\|w\|i\|d]` | Shows or sets the runtime log level. The level is persisted. |
| `log dump` | Prints the ring buffer. |
| `app ...` | App framework. Absent with `-DESPBASE_NO_APPS`. See [app](#app). |

### wifi

| Task | Console | HTTP |
| --- | --- | --- |
| Show state and networks | `wifi status`, `wifi list` | `GET /api/wifi` |
| Set primary and connect | `wifi set <ssid> [pass]` | `POST /api/wifi {"ssid","pass"}` |
| Add a backup, or update a stored password | `wifi add <ssid> [pass]` | `POST /api/wifi {"ssid","pass","connect":false}` |
| Remove one | `wifi remove <slot>` | `DELETE /api/wifi?slot=n` |
| Connect now | `wifi reconnect [slot]` | `POST /api/wifi {"slot":n}` |
| Mode and timers | `wifi mode <m>`, `config set ap_retry 0` | `POST /api/wifi/settings` |
| Remove all | `wifi forget` | none |
| Scan | `wifi scan` | `POST` then `GET /api/wifi/scan` |
| Radio off and on | `wifi off`, `wifi on` | none |

### config set

- A value with spaces goes in quotes: `config set city "New York"`.
- WiFi keys are validated the same way the WiFi tab validates them.
- `hostname` accepts only letters, digits and `-`.
- `boot_app` accepts only the id of a registered app. `""` clears it.
- For a project setting, `config set <key>` without a value restores the default.

The keys are listed in [Stored keys](configuration.md#stored-keys).

### app

| Command | Does |
| --- | --- |
| `app list` | Shows the registry: id, name, order, rates, flags and state. |
| `app stack` | Shows the navigation stack. |
| `app open <id> [args]` | Pushes an app. |
| `app replace <id> [args]` | Replaces the foreground app. |
| `app close [result]` | Pops the foreground app. |
| `app home` | Pops to the root app. |
| `app boot [id\|-]` | Shows or sets `boot_app`. `-` clears it. |
| `app key <name\|code> [value]` | Sends a key press: `back`, `select`, `up`, `down`, `left`, `right` or a numeric code. |

## Console class

- `addCommand(name, handler, help)` registers a command. Registering an existing name replaces its handler.
- `poll(stream)` reads lines from a `Stream` without blocking and runs them, with output to the same stream.
- `execute(line, out)` runs one line from any other source.

Handlers are `void(const CmdArgs& a, Print& out)` and run on the loop task. For the browser, the output is collected and sent as one message.

### CmdArgs

`CmdArgs` gives `a[i]`, `a.has(i)`, `a.is(i, "word")` (case insensitive), `a.toInt(i, def)` and `a.size()`. A command takes up to 8 arguments. Quote values with spaces.
