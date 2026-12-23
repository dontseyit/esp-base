# Security model

The web interface has no TLS, so treat it as a LAN service. Inside that limit esp-base protects the device in the ways below. The rest stays with your project.

## Login

`webPassword`, or `config set web_pass` followed by a reboot, protects the page, every `/api/` route and `POST /update` with HTTP digest auth as user `admin`. With digest auth the password never crosses the network in clear text.

After 5 wrong passwords from one client address, that address is refused for 30 s. Other clients are not affected.

The WebSocket takes a single-use ticket from the authenticated API instead of HTTP credentials.

The device logs a warning at boot for each enabled service that runs without a password: the console, espota and `POST /update`.

The [Passwords](../reference/configuration.md#passwords) table lists the three passwords and what each protects.

## Requests from other sites

Even without a password, other web sites cannot drive the device.

Requests to `/api/`, `/app/`, `/ws` and `/update` whose `Origin` names another site get 403. A web page the user happens to visit therefore cannot drive the device. This stops cross-site request forgery and WebSocket hijacking.

Without a password the `Host` header must also be an IP address, `<hostname>` or `<hostname>.local`, which stops DNS rebinding. A page request under any other name, such as the router's own `device.lan`, is redirected to the device's IP so the console still works. With a password set, any host name works.

## The page

The page is served with a hash-based Content-Security-Policy, `X-Frame-Options: DENY`, `X-Content-Type-Options: nosniff` and `Referrer-Policy: no-referrer`. The UI writes text with `textContent` only. `X-Frame-Options`, `X-Content-Type-Options` and `Referrer-Policy` are added to every response of the server, your routes included.

JSON request bodies are capped at 1 KB (8 KB for `POST /api/settings`) and incoming WebSocket messages at 512 bytes.

## Secrets

Passwords are never logged or returned. `config` masks every `*_pass` key, only command names reach the log, and the browser keeps password-carrying commands out of its stored history.

A project's `Secret` settings are treated the same way. The page, the API and the console tell only whether one is set, and a `config set` of one is kept out of the stored history.

Control characters in log lines are replaced, and invalid UTF-8 is replaced before it reaches a WebSocket.

## Routes you add

Routes under `/api/` and `/app/` get the origin check and, with a password, the login before your handler runs. A route anywhere else is public, even with a password set. That is why routes that change state belong under `/api/` and pages of your own under `/app/`.

## What stays with the project

- esp-base ships no default password, so first-time setup works without one printed on the device.
- Moving or turning off the console page (`consolePath`) does not turn off the API, the WebSocket or OTA.
- NVS stores the WiFi and console passwords, and a project's secret settings, in plain text. Enable flash encryption with NVS encryption if someone could read the flash.
- esp-base does not check OTA image signatures. Use Secure Boot V2 if firmware authenticity matters.
- The serial console is trusted. Anyone with physical access can run commands, including `factory-reset`, which is also the way back from a forgotten password.

[How to secure a device before shipping](../how-to/secure-a-device.md) has a step for each of these. To report a vulnerability, see [SECURITY.md](../../SECURITY.md).
