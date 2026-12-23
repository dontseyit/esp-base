# HTTP and WebSocket API reference

The routes the web server registers and the messages on `/ws`. `-DESPBASE_NO_WEB` removes all of them.

Every route under `/api/` and `/app/`, plus `/ws` and `/update`, passes the origin check and, with a password, the login before its handler runs. JSON request bodies are capped at 1 KB (8 KB for `POST /api/settings`).

## Routes

| Route | Description |
| --- | --- |
| `GET /` | The console page, at `cfg.consolePath` (`/` by default) unless `cfg.webUi` is false. Sent with `Content-Encoding: gzip`, `ETag` and `Cache-Control: no-cache` (304 on revalidation). Without a password, a disallowed Host is redirected to the device's IP. |
| `GET /api/info` | JSON: `chip`, `target`, `rev`, `cores`, `cpuMhz`, `flash`, `heap{free,min,maxAlloc,total}`, `psram{size,free}`, `sketch{size,free}`, `uptime`, `time`, `timeSource`, `hostname`, `mac`, `wifi{mode,state,ssid,ip,rssi,ap{ssid,ip,clients}}`, `fw`, `build`, `lib`, `core`, `idf`, `reset`, `ota`, `ws`, `log`, and `landing` or `app{path,title}` when configured. |
| `GET /api/time` | `{"time","source":"none\|rtc\|manual\|browser\|ntp","tz","ntpServer"}`. `time` is local, `""` until the clock is set. |
| `POST /api/time` | Any of `{"tz","ntpServer"}`. Validated, persisted and applied without a reboot. 400 with an `error` on the first invalid field. |
| `GET /api/log` | The ring buffer as text. |
| `GET /api/ws-ticket` | `{"ticket":"..."}`, a single-use WebSocket ticket valid for 30 s. |
| `GET /api/wifi` | `{"mode","state","ssid","ip","rssi","ap":{...},"settings":{"staTimeoutMs","reconnectTimeoutMs","apRetryIntervalMs"},"maxSlots":5,"networks":[{"slot","ssid","hasPassword"}]}`. |
| `POST /api/wifi` | `{"ssid","pass","slot"?,"connect"?}` stores the network (slot 1 by default) and connects. `"connect":false` stores only, in the given slot or the first free one, and the response carries `"slot"`. `{"slot":n}` alone starts a round at that network. 400 on invalid input. |
| `DELETE /api/wifi?slot=n` | Removes a stored network. |
| `POST /api/wifi/settings` | Any of `{"mode":"sta\|ap\|apsta","staTimeoutMs","reconnectTimeoutMs","apRetryIntervalMs"}`. Validated, persisted and applied without a reboot. 400 with an `error` on the first invalid field. |
| `POST /api/wifi/scan` | Starts a scan: 202, or 409 when busy. |
| `GET /api/wifi/scan` | `{"scanning":bool,"networks":[{"ssid","rssi","ch","enc"}]}`. |
| `GET /api/apps` | The app registry and the stack. |
| `GET /api/settings` | `{"settings":[{"key","label","kind":"text\|secret\|choice\|number\|bool","value","set","choices":[...],"hint","maxLen","min","max","decimals"}]}`: the project's settings. Values are text, and a Bool's is `"true"` or `"false"`. A secret never has a `value`. |
| `POST /api/settings` | `{"<key>":"<value>"\|<number>\|true\|false\|null, ...}`. See [POST /api/settings](#post-apisettings). |
| `GET /api/status` | `{"values":[{"key","label","value"}],"buttons":[{"label","cmd"}]}`: the project's values and buttons. |
| `POST /update` | Multipart firmware upload. See [How to update the firmware](../how-to/update-firmware.md). |
| `GET /ws` | WebSocket. |

While the device is its own access point and `apLandingTab` is set, `/api/info` also carries `"landing":"wifi"`, `"settings"` or `"device"`, and the page opens on that tab.

Any other path returns 404, except while the AP is up. Requests that arrive through the AP interface for a foreign host (the connectivity probes phones and laptops send) are redirected to the portal.

### POST /api/settings

- A number or `true`/`false` counts as its text, so `{"limit":21.5,"night_off":true}` works.
- `null` clears a value. `""` clears a text or a choice and leaves a secret as it is.
- Every pair is checked first, and one bad pair changes nothing: 400 with an `error` that names the key.
- 503 while too many requests wait.
- 200 means the request passed the checks. The loop task writes it a moment later. A write that fails there (NVS full, say) is logged while the other keys still change.

## WebSocket

Connect to `/ws?t=<ticket>` with a ticket from `GET /api/ws-ticket`. Each ticket works once, within 30 s. Messages are JSON text frames, and a frame carries one message or an array of them. Incoming messages are capped at 512 bytes.

| Direction | Message |
| --- | --- |
| server to client | `{"t":"log","l":"I","ms":1234,"m":"..."}`, level `E`, `W`, `I` or `D` |
| client to server | `{"t":"cmd","c":"wifi status"}` |
| server to client | `{"t":"out","m":"..."}`, the command's output |
| client to server | `{"t":"time","utc":1797500000}`, the browser's clock in seconds since 1970. The page sends it on connect. It is ignored once NTP has set the clock. |

A new client first receives the ring buffer, then live lines. A client that falls behind loses lines and gets one warning saying how many, so it never stalls the device. Beyond 4 clients (`maxWsClients`) the oldest is dropped.
