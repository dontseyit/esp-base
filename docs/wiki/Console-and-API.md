# Console and API

[Home](Home.md) / Console and API

The console is one command registry (`Console`, reached as `base.console()`) with two front ends: the serial port, through `base.console().poll(Serial)` in your `loop()`, and the browser, through `WebConsole` (the web server, the WebSocket and the page). Register a command once and it works in both. `-DESPBASE_NO_WEB` removes the browser side and keeps the serial one.

## The web console

Open `http://<hostname>.local/` or `http://192.168.4.1/`. The page is a single gzipped file served from flash, about 9 KB. It is the default portal: the captive portal opens on it. `cfg.consolePath` moves it or turns it off, see [Your own portal](#your-own-portal).

- **Console**: live log with level and text filter, command line with history (arrow keys).
- **Device**: the project's own values and buttons, when it defines any. See [The Device tab](#the-device-tab).
- **WiFi**: stored networks, primary and backup entry, scan, mode and timers.
- **Update**: firmware upload.
- **Info**: device summary as JSON.
- A link to the project's own page, when `cfg.appPage` names one. See [A page of your own](#a-page-of-your-own).

`cfg.webUi = false` keeps the API and the WebSocket but does not serve the page, for a project that ships its own UI. The project's page can live at `/` on `base.web()` and use the same `/api` routes and `/ws` protocol described below.

## Built-in commands

| Command | Does |
| --- | --- |
| `help` | List every command. |
| `info`, `heap` | Device summary (the JSON of `GET /api/info`), heap statistics. |
| `time`, `time set <YYYY-MM-DD HH:MM:SS>` | Local time and where it came from; set it by hand. See [Time](Logging-and-Config.md#time). |
| `reboot`, `factory-reset` | Restart, or erase the `espbase` namespace and restart. |
| `wifi ...` | Networks, mode, scan. See [WiFi](WiFi.md#managing-networks). |
| `config list\|get\|set` | Persisted keys, the project's settings among them. See [Logging and config](Logging-and-Config.md#key-reference). |
| `settings` | The project's own settings; a secret shows only as `(set)` or `(not set)`. Change one with `config set <key> <value>`; without a value it goes back to its default. See [Project settings](Logging-and-Config.md#project-settings). |
| `log level [e\|w\|i\|d]`, `log dump` | Runtime log level (persisted), print the ring buffer. |
| `app ...` | App framework, absent with `-DESPBASE_NO_APPS`. See [Apps](Apps.md#console-and-api). |

## Adding a command

```cpp
base.console().addCommand("led",
  [](const CmdArgs& a, Print& out) {
    if (a.is(0, "on"))       { digitalWrite(LED, HIGH); out.println("on"); }
    else if (a.is(0, "off")) { digitalWrite(LED, LOW);  out.println("off"); }
    else                     out.println("usage: led on|off");
  },
  "led on|off");
```

- `CmdArgs` gives `a[i]`, `a.has(i)`, `a.is(i, "word")` (case insensitive), `a.toInt(i, def)` and `a.size()`. Up to 8 arguments; quote values with spaces.
- Handlers run on the loop task, so any library API is safe. Return quickly: the output is collected and sent as one message.
- Registering an existing name replaces its handler.
- `base.console().poll(Serial)` reads lines from the serial port without blocking and runs them with output to the port. `base.console().execute(line, out)` runs one line from any other source.

## The Device tab

Values and buttons of your own, shown in the page's **Device** tab. The tab appears once you define one.

```cpp
// setup(), after base.begin()
base.status().add("temp", "Temperature");
base.status().add("relay", "Relay");
base.status().addButton("Toggle relay", "relay toggle");   // runs that console command

// loop() or any task, whenever a value changes
base.status().set("temp", String(sensor.read(), 1) + " C");
base.status().set("relay", relayOn ? "on" : "off");
```

- Your code pushes values with `set()`, from any task but not from an ISR. The web server serves the stored copies, so none of your code runs on its task.
- A button runs its command as if it were typed in the console: the same handler, login and log. The command's output shows under the buttons. Register the command with `addCommand()` as usual.
- Up to 16 values and 8 buttons. A value is cut at 127 bytes. Keys and labels must outlive `base`, which string literals do.
- The page shows everything as text and refreshes the tab every 2 s while it is open. `apLandingTab = "device"` opens on it while the device is its own access point.

## Adding an HTTP route

```cpp
base.web().on("/api/state", HTTP_GET, [](AsyncWebServerRequest* r) {
  r->send(200, "application/json", "{\"led\":true}");
});

base.web().on("/api/led", HTTP_POST, [](AsyncWebServerRequest* r, JsonVariant& json) {
  ledRequested = json["on"] | false;   // a flag the loop task acts on
  r->send(200, "application/json", "{\"ok\":true}");
});
```

- Register routes in `setup()` after `base.begin()`.
- Handlers run on the async_tcp task. Never block or call `delay()`. Reading state is fine; hand changes to the loop task with a flag or a queue.
- JSON bodies use ArduinoJson 7 through the handler signature shown above.
- Routes under `/api/` and `/app/` get the origin check and, with a password, the login before your handler runs. Put anything that changes state under `/api/`.

### A page of your own

For a UI beyond values and buttons, serve your own page under `/app/` and name it in the config. The console then shows a link to it in its tab bar.

```cpp
cfg.appPage = "/app/";          // before base.begin()
cfg.appPageTitle = "Dashboard";
base.begin(cfg);
base.web().on("/app/", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "text/html", kDashboardHtml); });
```

- Everything under `/app/` is behind the console login, so the page's own calls to `/api/...` need no login of their own. A page anywhere else is public, even with a password set, and `appPage` refuses it with an error in the log.
- The page is yours: its HTML, scripts and Content-Security-Policy. Serve it from flash (`PROGMEM`, gzipped) or from LittleFS with `serveStatic("/app/", LittleFS, "/www/")`.

### Your own portal

The console shows end users more than a consumer product should. Move it, or turn it off, and serve a portal of your own at `/`, where the captive portal opens:

```cpp
cfg.consolePath = "/console";   // or "" for no console page
base.begin(cfg);
base.web().on("/", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "text/html", kPortalHtml); });
```

- Your portal uses the same JSON API as the console: `/api/wifi/scan` and `/api/wifi` to join a network, `/api/settings`, `/api/status` and `/api/info`. See [HTTP routes](#http-routes).
- Moving or removing the page changes nothing else. The API, the WebSocket with its commands, and OTA all stay. Set `webPassword` before shipping, because without it anyone on the network can use them.
- The console login covers the console page wherever it is. Your page at `/` is public, but its calls to `/api/` need the password when one is set, WiFi setup included.
- The path must start with `/`, contain no `*`, and stay out of `/api/`, `/app/`, `/ws` and `/update`. Otherwise no console page is served and the log says why.

## HTTP routes

| Route | Description |
| --- | --- |
| `GET /` | The console page, at `cfg.consolePath` (`/` by default) unless `cfg.webUi` is false; `Content-Encoding: gzip`, `ETag` and `Cache-Control: no-cache` (304 on revalidation). Without a password, a disallowed Host is redirected to the device's IP. |
| `GET /api/info` | JSON: `chip`, `target`, `rev`, `cores`, `cpuMhz`, `flash`, `heap{free,min,maxAlloc,total}`, `psram{size,free}`, `sketch{size,free}`, `uptime`, `time`, `timeSource`, `hostname`, `mac`, `wifi{mode,state,ssid,ip,rssi,ap{ssid,ip,clients}}`, `fw`, `build`, `lib`, `core`, `idf`, `reset`, `ota`, `ws`, `log`, and `landing` or `app{path,title}` when configured. |
| `GET /api/time` | `{"time","source":"none\|rtc\|manual\|browser\|ntp","tz","ntpServer"}`. `time` is local, `""` until the clock is set. |
| `POST /api/time` | Any of `{"tz","ntpServer"}`, validated, persisted and applied without a reboot. 400 with an `error` on the first invalid field. |
| `GET /api/log` | The ring buffer as text. |
| `GET /api/ws-ticket` | `{"ticket":"..."}`, a single-use WebSocket ticket valid for 30 s. |
| `GET /api/wifi` | `{"mode","state","ssid","ip","rssi","ap":{...},"settings":{"staTimeoutMs","reconnectTimeoutMs","apRetryIntervalMs"},"maxSlots":5,"networks":[{"slot","ssid","hasPassword"}]}`. |
| `POST /api/wifi` | `{"ssid","pass","slot"?,"connect"?}` stores (slot 1 by default) and connects. `"connect":false` stores only, in the given slot or the first free one, and the response carries `"slot"`. `{"slot":n}` alone starts a round at that network. 400 on invalid input. |
| `DELETE /api/wifi?slot=n` | Remove a stored network. |
| `POST /api/wifi/settings` | Any of `{"mode":"sta\|ap\|apsta","staTimeoutMs","reconnectTimeoutMs","apRetryIntervalMs"}`, validated, persisted and applied without a reboot. 400 with an `error` on the first invalid field. |
| `POST /api/wifi/scan` | Start a scan: 202, or 409 when busy. |
| `GET /api/wifi/scan` | `{"scanning":bool,"networks":[{"ssid","rssi","ch","enc"}]}`. |
| `GET /api/apps` | App registry and stack. See [Apps](Apps.md#console-and-api). |
| `GET /api/settings` | `{"settings":[{"key","label","kind":"text\|secret\|choice\|number\|bool","value","set","choices":[...],"hint","maxLen","min","max","decimals"}]}`: the project's settings. Values are text, a Bool's is `"true"` or `"false"`. A secret never has a `value`. |
| `POST /api/settings` | `{"<key>":"<value>"\|<number>\|true\|false\|null, ...}`. A number or `true`/`false` counts as its text, so `{"limit":21.5,"night_off":true}` works. Every pair is checked first, and one bad pair changes nothing: 400 with an `error` that names the key. 503 while too many requests wait. 200 means the request passed the checks; the loop task writes it a moment later, and a write that fails there (NVS full, say) is logged while the other keys still change. `null` clears a value; `""` clears a text or a choice and leaves a secret as it is. |
| `GET /api/status` | `{"values":[{"key","label","value"}],"buttons":[{"label","cmd"}]}`: the project's values and buttons. |
| `POST /update` | Multipart firmware upload. See [Getting started](Getting-Started.md#5-update-the-firmware). |
| `GET /ws` | WebSocket. |

While the device is its own access point and `apLandingTab` is set, `/api/info` also carries `"landing":"wifi"`, `"settings"` or `"device"`, and the page opens on that tab.

Any other path returns 404, except while the AP is up: requests that arrive through the AP interface for a foreign host (the connectivity probes phones and laptops send) are redirected to the portal.

## WebSocket protocol

Connect to `/ws?t=<ticket>` with a ticket from `GET /api/ws-ticket`. Each ticket works once, within 30 s. Messages are JSON text frames, and a frame carries one message or an array of them.

| Direction | Message |
| --- | --- |
| server to client | `{"t":"log","l":"I","ms":1234,"m":"..."}`, level `E`, `W`, `I` or `D` |
| client to server | `{"t":"cmd","c":"wifi status"}` |
| server to client | `{"t":"out","m":"..."}`, the command's output |
| client to server | `{"t":"time","utc":1797500000}`, the browser's clock in seconds since 1970. The page sends it on connect; it is ignored once NTP has set the clock. |

A new client first receives the ring buffer, then live lines. A client that falls behind loses lines and gets one warning saying how many, so it never stalls the device. Beyond 4 clients the oldest is dropped.

## Security

There is no TLS, so treat the web interface as a LAN service. Set `cfg.webPassword` to require HTTP digest auth as user `admin` for the page, the API and uploads. Even without a password, other web sites cannot drive the device. [Security](Security.md) has the details.
