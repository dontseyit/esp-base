# Security

[Home](Home.md) / Security

The web interface has no TLS, so treat it as a LAN service. Inside that limit, esp-base protects it in these ways:

- `webPassword`, or `config set web_pass` followed by a reboot, protects the page, every `/api/` route and `POST /update` with HTTP digest auth as user `admin`, so the password never crosses the network in clear text. After 5 wrong passwords from one client address, that address is refused for 30 s; other clients are not affected.
- The WebSocket takes a single-use ticket from the authenticated API instead of HTTP credentials.
- Requests to `/api/`, `/app/`, `/ws` and `/update` whose `Origin` names another site get 403. A web page the user happens to visit therefore cannot drive the device (cross-site request forgery and WebSocket hijacking). Without a password the `Host` header must also be an IP address, `<hostname>` or `<hostname>.local`, which stops DNS rebinding. A page request under any other name, such as the router's own `device.lan`, is redirected to the device's IP so the console still works. With a password set, any host name works.
- The page is served with a hash-based Content-Security-Policy, `X-Frame-Options: DENY`, `X-Content-Type-Options: nosniff` and `Referrer-Policy: no-referrer`. The UI writes text with `textContent` only.
- JSON request bodies are capped at 1 KB (8 KB for `POST /api/settings`) and incoming WebSocket messages at 512 bytes.
- Passwords are never logged or returned. `config` masks every `*_pass` key, only command names reach the log, and the browser keeps password-carrying commands out of its stored history. A project's `Secret` settings are treated the same way: the page, the API and the console tell only whether one is set, and `config set` of one is kept out of the stored history. Control characters in log lines are replaced, and invalid UTF-8 is replaced before it reaches a WebSocket.
- The device logs a warning at boot for each enabled service that runs without a password: the console, espota and `POST /update`.

## Passwords

| Setting | Stored key | Protects |
| --- | --- | --- |
| `apPassword` | `ap_pass` | the fallback access point (WPA2); empty = open AP |
| `webPassword` | `web_pass` | the page, the API and `POST /update` |
| `otaPassword` | none | espota, and `POST /update` while no `webPassword` is set (HTTP basic auth) |

Passwords are 8 to 63 characters. Stored keys override the config fields and apply after a reboot.

## Routes you add

Routes under `/api/` and `/app/` get the origin check and, with a password, the login before your handler runs. Put every route that changes state under `/api/`, and pages of your own under `/app/`. A route anywhere else is public, even with a password set. See [Console and API](Console-and-API.md#adding-an-http-route). The security headers above are added to every response of the server, your routes included.

## What stays with the project

- Moving or turning off the console page (`consolePath`) does not turn off the API, the WebSocket or OTA. `webPassword` protects them.
- Set `webPassword`, `otaPassword` and `apPassword` before shipping. esp-base ships no default password, so first-time setup works without one printed on the device.
- NVS stores the WiFi and console passwords, and a project's secret settings, in plain text. Enable flash encryption with NVS encryption if someone could read the flash.
- esp-base does not check OTA image signatures. Use Secure Boot V2 if firmware authenticity matters.
- The serial console is trusted. Anyone with physical access can run commands, including `factory-reset`, which is also the way back from a forgotten password.
- `-DESPBASE_NO_WEB` removes the web attack surface entirely for devices that only need WiFi, settings and the serial console.

Vulnerabilities: see [SECURITY.md](../../SECURITY.md).
