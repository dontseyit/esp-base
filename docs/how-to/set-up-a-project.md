# How to set up a project

A project on esp-base needs Arduino core 3.x and three libraries, and for OTA a partition table with two app slots. [`examples/Blank`](../../examples/Blank/) has all of it, so the quickest start is a copy of that folder.

## PlatformIO

Copy `examples/Blank` to a new folder, or put these settings in your own `platformio.ini`:

```ini
[platformio]
src_dir = .
default_envs = esp32

[env]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.311/platform-espressif32.zip
framework = arduino
lib_compat_mode = strict
lib_ldf_mode = chain
lib_deps =
  https://github.com/dontseyit/esp-base.git#2.1.0
build_flags =
  -DFW_VERSION=\"0.1.0\"
build_src_filter = +<*.ino> +<*.cpp> +<*.c> +<*.h>
board_build.partitions = min_spiffs.csv
monitor_speed = 115200

[env:esp32]
board = esp32dev

[env:esp32s3]
board = esp32-s3-devkitc-1
build_flags = ${env.build_flags} -DARDUINO_USB_CDC_ON_BOOT=1

[env:esp32c3]
board = esp32-c3-devkitm-1
build_flags = ${env.build_flags} -DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1
```

What the lines are for:

- The platform is [pioarduino](https://github.com/pioarduino/platform-espressif32), which ships Arduino core 3.x. The stock `espressif32` platform is still on core 2.x, and esp-base stops that build with a one-line error.
- `lib_deps` pins a release tag. PlatformIO installs ESPAsyncWebServer, AsyncTCP and ArduinoJson with esp-base.
- `lib_compat_mode = strict` and `lib_ldf_mode = chain` keep the ESP8266 and RP2040 TCP backends that ESPAsyncWebServer declares out of an ESP32 build.
- `min_spiffs.csv` gives two 1.9 MB app slots, enough for OTA on every chip. For other tables see [How to choose a partition table](choose-a-partition-table.md).
- The USB flags route `Serial` to the USB port. The C3 and C6 also need `ARDUINO_USB_MODE=1`.
- `src_dir = .` lets the folder double as an Arduino sketch. A classic `src/main.cpp` layout works the same.

Pick a board and run `pio run -t upload -t monitor`.

## Arduino IDE

1. Clone the repository into your `libraries` folder, or install a release zip with **Sketch > Include Library > Add .ZIP Library**.
2. Install **ESP Async WebServer**, **Async TCP** and **ArduinoJson** from the Library Manager.
3. Open **File > Examples > EspBase > Blank**.
4. Pick an ESP32 board of the `esp32` package 3.x.
5. In **Tools**, choose the **Minimal SPIFFS** partition scheme for two OTA slots.
6. On an S3, C3 or C6 board, enable **USB CDC On Boot**.

## The sketch

```cpp
#include <EspBase.h>

using namespace espbase;

EspBaseConfig cfg;
EspBase base;

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);         // do not stall when no USB host is attached
#endif
  cfg.hostname     = "my-device";   // http://my-device.local/
  cfg.apSsidPrefix = "MyDevice";    // fallback AP "MyDevice-XXXX"
  cfg.logOutput    = &Serial;       // optional serial sink for the log
  // cfg.webPassword = "<8+ chars>"; // console password (user "admin"), set it before shipping
  base.begin(cfg);                  // returns immediately
}

void loop() {
  base.loop();
  base.console().poll(Serial);      // commands typed on the serial port
}
```

The [Configuration reference](../reference/configuration.md) lists the config fields and the build flags.
