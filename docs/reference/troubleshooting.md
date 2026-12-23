# Troubleshooting

To see more, run `log level d`: it shows the WiFi state machine and every app transition. `wifi status`, `app list` and `app stack` show the current state, and `GET /api/log` returns the recent log.

## Build and flash

| Symptom | Cause | Fix |
| --- | --- | --- |
| Build stops with "esp-base needs Arduino core 3.x" | the stock `espressif32` platform or an `esp32` boards package 2.x | use the pioarduino platform (see [How to set up a project](../how-to/set-up-a-project.md)) or the `esp32` package 3.x |
| C3 or C6 build fails around `Serial` or `USBSerial` | `ARDUINO_USB_CDC_ON_BOOT` without the USB mode flag | add `-DARDUINO_USB_MODE=1` |
| The build pulls in ESPAsyncTCP or RPAsyncTCP | library compatibility mode is not strict | `lib_compat_mode = strict` and `lib_ldf_mode = chain` |
| Arduino IDE: "Frame does not name a type" in your app | `Frame` must be defined inside `namespace espbase` | wrap the struct in `namespace espbase { ... }` |
| The loop stalls when no USB cable or host is attached | USB CDC writes wait for a host | `Serial.setTxTimeoutMs(0)` after `Serial.begin()` |

## Firmware updates

| Symptom | Cause | Fix |
| --- | --- | --- |
| OTA fails with "not enough space" although the build passed | `firmware.bin` is bigger than the app slot. PlatformIO's `Flash:` figure reads 30 to 75 KB lower. | `board_build.partitions = min_spiffs.csv` or your own table, see [How to choose a partition table](../how-to/choose-a-partition-table.md) |
| After an update the device runs the old firmware | the new one reset during its trial. The log says `ota: the firmware written to ... was rolled back`. | find the crash in the serial log. Keep the device powered for the first 30 s. |
| No **Update** tab, log says `ota: off, the partition table has one app slot` | a one-app partition table | update over USB, or use a two-slot table such as `min_spiffs.csv` |
| espota cannot find the device | mDNS only runs while the station is connected | use the IP. On the AP use `192.168.4.1`. Allow UDP 3232. |

## WiFi and the access point

| Symptom | Cause | Fix |
| --- | --- | --- |
| The captive portal does not pop up | the phone stays on mobile data or cached the check | open `http://192.168.4.1/` by hand |
| On an ESP32-P4 the log says `captive DNS failed to start` and the portal never pops up | before 1.3.0 the captive DNS was started in a form the core disables on a chip without WiFi of its own | update to 1.3.0 |
| On an ESP32-P4 the AP is named `<prefix>-0000` | before 1.3.0 the address was read before the WiFi chip was up | update to 1.3.0 |
| The AP takes long to appear | each stored network gets `sta_timeout` in turn | lower `sta_timeout`. Set `reconn_timeout` to 0 for an instant AP after a lost link. |
| AP clients drop about once a minute | retry rounds briefly pause the AP (one radio) | raise `ap_retry`, or set it to 0 to retry only on demand |
| A hostname or AP password change has no effect | both are read at boot | reboot |

## Console and web

| Symptom | Cause | Fix |
| --- | --- | --- |
| A fifth browser tab kicks out the first | 4 console clients by default | raise `maxWsClients` |
| The console shows the old page after a UI change | the header was not regenerated | `python tools/build_web.py`, rebuild, flash |
| Opening the console by the router's name (`device.lan`, `device.fritz.box`) jumps to the IP | without a password the API accepts only IP addresses, `<hostname>` and `<hostname>.local` (DNS rebinding), so the page redirects | expected. Set a console password to use any name. |
| 403 "cross-origin request refused" on your own `/api` route | the request came from another origin, or without a password from a host name the device does not accept | call it from the console page's origin, by IP, or set a console password |
| The browser keeps asking for the password | five wrong passwords from your address lock it out for 30 s | wait 30 s, log in as `admin` |
| Forgot the console password | it is stored in NVS | on the serial console: `config set web_pass ""`, then `reboot`. Or `factory-reset`. |
| No live log, "WebSocket ... refused" in the serial log | a page cached from older firmware connects without a ticket | reload the page |

## Apps

| Symptom | Cause | Fix |
| --- | --- | --- |
| An app is missing from `app list` | the linker discards objects in a library archive that nothing references | keep apps in the project's sources (sketch folder or `src/`), or set `lib_archive = false` |
| Crash before `setup()` | an app constructor uses `Log` or another global. Constructors run during static init. | move that code to `begin()` |
| "another transition is pending" in the log | a second navigation request in one loop iteration | issue the next one from `open()` or `resume()` |
| "tick took ... us" warnings | a tick exceeds the 20 ms budget | split the work across ticks |
| The device boots into the wrong app | `boot_app` is stored | `app boot -` clears it |

## Time

| Symptom | Cause | Fix |
| --- | --- | --- |
| `time` says "not set yet" | NTP needs a station connection and a few seconds | check `wifi status`. Without a connection, open the console page or use `time set`. |
| The clock is off by whole hours | no time zone is stored, so local time is UTC | `config set tz <POSIX TZ string>`, see [How to set and read the time](../how-to/set-and-read-the-time.md) |
