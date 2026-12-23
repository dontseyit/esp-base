# esp-base documentation

esp-base is a framework for ESP32 projects. `base.begin(cfg)` takes over the boot sequence, the WiFi driver, the web server and the console. Your project plugs in through the config struct, callbacks, commands, routes and apps, and keeps everything hardware specific: pins, display, input, partitions and USB flags.

The [README](../README.md) has the feature list, the requirements and a quick start.

## Tutorials

Lessons for a first contact with esp-base.

| Tutorial | You end up with |
| --- | --- |
| [Your first device](tutorials/first-device.md) | a board on your WiFi with a console, a command of your own and an update from the browser |
| [Your first app](tutorials/first-app.md) | an app of your own in the example launcher, driven from the console |

## How-to guides

Steps for one task each.

| Guide | Covers |
| --- | --- |
| [Set up a project](how-to/set-up-a-project.md) | PlatformIO, the Arduino IDE, the sketch |
| [Choose a partition table](how-to/choose-a-partition-table.md) | slot sizes, stock tables, a table with OTA and a filesystem |
| [Update the firmware](how-to/update-firmware.md) | USB, espota, browser, curl, the trial boot |
| [Add commands, values and buttons to the console](how-to/extend-the-console.md) | `addCommand()`, the Device tab |
| [Add HTTP routes and pages](how-to/add-routes-and-pages.md) | routes, a page under `/app/`, a portal of your own |
| [Store settings](how-to/store-settings.md) | settings the user edits, `ConfigStore` |
| [Set and read the time](how-to/set-and-read-the-time.md) | time zone, NTP, `time set`, an RTC chip |
| [Manage WiFi networks and the radio](how-to/manage-wifi.md) | networks, callbacks, scans, radio off |
| [Write an app](how-to/write-an-app.md) | frame, input, navigation, services |
| [Secure a device before shipping](how-to/secure-a-device.md) | passwords, routes, flash, a forgotten password |

## Explanation

Background on how esp-base works and why.

| Page | Covers |
| --- | --- |
| [Architecture](explanation/architecture.md) | modules, tasks, the loop, the rules, what the library sets on the core, the resource budget |
| [WiFi connection and fallback](explanation/wifi.md) | the state machine, rounds, the access point, one radio |
| [The app framework](explanation/apps.md) | lifecycle, scheduling, navigation, drawing |
| [Security model](explanation/security.md) | what esp-base protects and what stays with your project |

## Reference

Facts to look up.

| Page | Covers |
| --- | --- |
| [Configuration](reference/configuration.md) | build flags, `EspBaseConfig`, stored keys, WiFi modes and timers, passwords |
| [Console](reference/console.md) | the web page, built-in commands, `CmdArgs` |
| [HTTP and WebSocket API](reference/http-api.md) | routes and messages |
| [C++ API](reference/api.md) | modules, `ChipInfo`, `Log`, `ConfigStore`, settings, status, time, WiFi |
| [App framework](reference/apps.md) | `AppInfo`, flags, callbacks, navigation, input |
| [Troubleshooting](reference/troubleshooting.md) | known symptoms and fixes |

To work on esp-base itself, read [CONTRIBUTING.md](../CONTRIBUTING.md).
