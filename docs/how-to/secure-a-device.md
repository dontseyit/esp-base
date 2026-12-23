# How to secure a device before shipping

A device that leaves your hands needs passwords and a few build choices. [Security model](../explanation/security.md) explains what each step protects.

## 1. Set the three passwords

```cpp
cfg.webPassword = "...";   // the page, the API and POST /update, user "admin"
cfg.otaPassword = "...";   // espota
cfg.apPassword  = "...";   // the fallback access point (WPA2)
```

`webPassword` and `apPassword` take 8 to 63 characters. On a device in the field, `config set web_pass <password>` and `config set ap_pass <password>` store them, and they apply after a reboot.

To check, read the boot log. It warns when the console, espota or `POST /update` still runs without a password.

## 2. Put your routes behind the login

Put every route that changes state under `/api/`, and pages of your own under `/app/`. A route anywhere else is public, even with a password set.

Moving or turning off the console page with `consolePath` leaves the API, the WebSocket and OTA in place. `webPassword` protects them.

## 3. Protect the flash

- Enable flash encryption with NVS encryption if someone could read the flash.
- Use Secure Boot V2 if firmware authenticity matters.

## 4. Remove what you do not need

For a device that only needs WiFi, settings and the serial console, build with `-DESPBASE_NO_WEB`. It removes the web attack surface entirely.

## Recover from a forgotten password

On the serial console, run `config set web_pass ""`, then `reboot`. `factory-reset` also erases the stored password, along with the rest of the `espbase` namespace.
