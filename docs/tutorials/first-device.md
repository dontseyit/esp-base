# Your first device

In this tutorial we put a fresh ESP32 board on WiFi with esp-base. We flash the project template, join the board to a network through its captive portal, add a console command and update the firmware from the browser.

## Before you begin

- An ESP32, ESP32-S3 or ESP32-C3 development board and a USB cable.
- [PlatformIO](https://platformio.org/) with the `pio` command.
- A phone or laptop, and a WiFi network for the board to join.

## Step 1: Copy the template

Copy [`examples/Blank`](../../examples/Blank/) to a new folder. It holds two files, `platformio.ini` and `Blank.ino`.

Open `Blank.ino`. Two lines in `setup()` name the device:

```cpp
cfg.hostname = "my-device";     // http://my-device.local/
cfg.apSsidPrefix = "MyDevice";  // fallback AP "MyDevice-XXXX"
```

Leave them as they are for now.

## Step 2: Flash the board

Connect the board. In the new folder, build, upload and open the serial monitor:

```sh
pio run -e esp32 -t upload -t monitor
```

For an ESP32-S3 use `-e esp32s3`, and for an ESP32-C3 use `-e esp32c3`.

The monitor shows the boot log. Among its lines you should see something like:

```
[     712][I] wifi: no stored network
[     905][I] wifi: AP "MyDevice-XXXX" up at 192.168.4.1 (open)
```

The number in front is milliseconds since boot. No network is stored yet, so the device opened its own access point.

## Step 3: Join the board to your WiFi

1. On the phone or laptop, join the WiFi network `MyDevice-XXXX`. The captive portal opens. If it does not, browse to `http://192.168.4.1/`.
2. Open the **WiFi** tab and press **Scan**. Click your network in the list, enter its password and press **Save as primary & connect**.

The serial monitor reports the connection:

```
[   48210][I] wifi: connected to "YourNetwork", ip 192.168.1.50, rssi -58 dBm
```

Notice that the board connected without a reboot. The access point closes 3 s later.

## Step 4: Open the console

Put the phone or laptop back on your own network and browse to `http://my-device.local/`. If the name does not resolve, use the IP address from the log.

The **Console** tab shows the live log. Type `help` in its command line. The reply lists every command with a short description.

Now type `help` in the serial monitor. The list is the same: both consoles run the same commands.

## Step 5: Add a command

In `Blank.ino`, add these lines after `base.begin(cfg);`:

```cpp
base.console().addCommand("led",
    [](const CmdArgs& a, Print& out) { out.println(a.is(0, "on") ? "on" : "off"); },
    "led <on|off>");
```

The command only prints, so it needs no LED.

## Step 6: Update from the browser

Build the firmware without uploading it:

```sh
pio run -e esp32
```

In the browser, open the **Update** tab, choose `.pio/build/esp32/firmware.bin` and press **Upload & flash**. The device writes the new firmware, verifies it and reboots into it.

Reload the page and type `led on` in the **Console** tab. The reply is:

```
on
```

`help` now lists `led` too. Keep the board powered for the first 30 s after the update: the new firmware runs on trial for that long, and a reset would bring the previous one back.

## What you've built

You have a device that joins your WiFi and falls back to its own access point, serves a console on the serial port and in the browser, runs a command of yours and takes new firmware over the network.

## Next steps

- [How to secure a device before shipping](../how-to/secure-a-device.md): the console has no password yet.
- [How to add commands, values and buttons to the console](../how-to/extend-the-console.md)
- [Your first app](first-app.md), for a product with a screen.
