# esp-base

A common ground for ESP32 projects.

- WiFi station with AP fallback and captive portal, up to five stored networks, three radio modes and mDNS.
- A console on the serial port and in the browser: live logs, commands, WiFi setup and firmware upload.
- OTA updates through espota or the browser, with optional passwords and rollback after a failed trial boot.
- Persistent settings in NVS, structured logging with a ring buffer, the time of day from NTP or the browser, and project-defined settings in the browser.
- A Device tab for project values and buttons, and a link to a project page under `/app/`, behind the same login.
- An optional app framework with a navigation stack for building the product on top.

esp-base is a framework, not a library. It handles the startup process, main loop, WiFi, web server and console. Your project adds settings, callbacks, commands, routes and apps. You also control the pins, display, input, partitions and USB settings. In `espbase` namespace you can turn each optional module on or off at compile time.

Code builds for ESP32, ESP32-S3 and ESP32-C3 (hardware tested) and for ESP32-C6, ESP32-S2 and ESP32-P4 (build tested). On the P4 the WiFi is a second chip (ESP-Hosted) that still needs to be wired. It can run that way on an M5Stack Tab5.

## Requirements

| Component | Version |
| --- | --- |
| Arduino core | 3.x. PlatformIO: [pioarduino](https://github.com/pioarduino/platform-espressif32) 55.03.311 (Arduino core 3.3.11, ESP-IDF 5.5.5). The rolling `stable` release also works. Arduino IDE: the `esp32` boards package 3.x. |
| Libraries | `ESP Async WebServer` ^3.12 and `Async TCP` ^3.5 by ESP32Async, `ArduinoJson` ^7.4. PlatformIO installs them with esp-base. In the Arduino IDE, install them from the Library Manager. |

An older core or another chip family stops the build with one line saying so.

## Quick start

**PlatformIO:** copy [`examples/Blank`](examples/Blank/). It is a complete project. A `platformio.ini` with the platform pin, the OTA partition table and the USB flags per chip, and this sketch:

```cpp
#include <EspBase.h>

using namespace espbase;

EspBaseConfig cfg;
EspBase base;

void setup() {
  Serial.begin(115200);
  cfg.hostname = "my-device";     // http://my-device.local/
  cfg.apSsidPrefix = "MyDevice";  // fallback AP "MyDevice-XXXX"
  cfg.logOutput = &Serial;        // serial sink for LOG_x
  base.begin(cfg);                // returns at once; the network comes up from loop()
}

void loop() {
  base.loop();
  base.console().poll(Serial);  // "help" on the serial port lists the commands
}
```

Pick a board in `platformio.ini` and run `pio run -t upload`. Pin a release in `lib_deps` (`https://github.com/dontseyit/esp-base.git#2.1.0`).

**Arduino IDE:** clone this repository into your `libraries` folder, or install the release zip with **Sketch > Include Library > Add .ZIP Library**. Install the three dependencies from the Library Manager, then open **File > Examples > EspBase > Blank**. Pick an ESP32 board and the **Minimal SPIFFS** partition scheme, which gives two OTA slots.

On first boot no network is stored, so the device starts the access point `MyDevice-XXXX`. Join it and pick a network in the **WiFi** tab of the captive portal. The console then moves to `http://my-device.local/`. From there, add your own commands, callbacks and routes:

```cpp
base.console().addCommand("led",
    [](const CmdArgs& a, Print& out) { out.println(a.is(0, "on") ? "on" : "off"); },
    "led <on|off>");                                                   // serial and browser
base.wifi().onConnected([] { LOG_I("up: %s", WiFi.localIP().toString().c_str()); });
base.web().on("/api/state", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "application/json", "{}"); });
```

[`examples/Minimal`](examples/Minimal/) adds the app framework: a text frame, a launcher, a clock, a dialog and a background service.

## Documentation

The [documentation](docs/README.md) is in four parts:

| Part | Read it to | Start with |
| --- | --- | --- |
| [Tutorials](docs/README.md#tutorials) | learn esp-base step by step | [Your first device](docs/tutorials/first-device.md) |
| [How-to guides](docs/README.md#how-to-guides) | get one task done | [Set up a project](docs/how-to/set-up-a-project.md) |
| [Explanation](docs/README.md#explanation) | understand how it works and why | [Architecture](docs/explanation/architecture.md) |
| [Reference](docs/README.md#reference) | look up a field, key, command or route | [Configuration](docs/reference/configuration.md) |

## Compile-time options

`-DESPBASE_NO_WEB`, `-DESPBASE_NO_OTA` and `-DESPBASE_NO_APPS` compile a module out. `-DESPBASE_LOG_MAX_LEVEL` compiles log levels out, and `-DFW_VERSION` sets the firmware version. [Build flags](docs/reference/configuration.md#build-flags) has the full table.

## Security

The web interface has no TLS. Set `webPassword`, `otaPassword` and `apPassword` before shipping, because esp-base ships no default passwords. [Security model](docs/explanation/security.md) lists the protections and what stays with your project.

## Development

```sh
pio run                                   # examples/Minimal for tier 1 targets
pio run -e esp32c6 -e esp32s2 -e esp32p4 # tier 2
PLATFORMIO_SRC_DIR=examples/Blank pio run -e esp32-lean -e esp32c3-noweb
pio test -e native                        # host unit tests
python tools/build_web.py --check         # generated web header matches webui/
python tools/check_version.py             # every version pin agrees
```

[CONTRIBUTING.md](CONTRIBUTING.md) covers the web UI workflow, CI and releases.

## License

esp-base is released under the [MIT License](LICENSE).

Firmware built with it also contains ESPAsyncWebServer and AsyncTCP (LGPL-3.0), ArduinoJson (MIT) and the Arduino ESP32 core (LGPL-2.1 or later). If you distribute firmware binaries, the terms of those licenses apply to them as well.
