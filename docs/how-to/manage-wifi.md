# How to manage WiFi networks and the radio

The device stores up to five networks. You manage them from the console, over HTTP or from code. [WiFi connection and fallback](../explanation/wifi.md) describes what the device does with them.

## Manage networks from the console or over HTTP

```
wifi set <ssid> [pass]    # primary network, connect now
wifi add <ssid> [pass]    # backup network
wifi list
wifi remove <slot>
```

The [wifi](../reference/console.md#wifi) table lists the commands and their HTTP equivalents. The page's **WiFi** tab covers the stored networks, the scan, the mode and the timers. The [modes](../reference/configuration.md#wifi-modes) and [timers](../reference/configuration.md#wifi-timers) are in the configuration reference.

## Manage networks from code

```cpp
base.wifi().setCredentials("Home", "secret");     // slot 1, connect now
base.wifi().addCredentials("Office", "secret2");  // first free slot, returns the slot or 0
String err;
base.wifi().applySetting("ap_retry", "0", err);   // same validation as the console
```

The setters are safe from any task. The state machine applies them in `loop()`. To get the status as JSON in code, call `base.wifi().writeJson(obj)`.

## React to connection changes

```cpp
base.wifi().onConnected([] { LOG_I("up: %s", WiFi.localIP().toString().c_str()); });
base.wifi().onDisconnected([] { /* ... */ });
base.wifi().onApStarted([] { /* ... */ });
```

Callbacks run on the loop task.

## Scan from code

```cpp
base.wifi().onScanDone([] {                       // the driver still holds the results here
  for (int i = 0; i < WiFi.scanComplete(); ++i) { /* WiFi.BSSID(i), WiFi.RSSI(i), WiFi.channel(i) */ }
});
base.wifi().startScan(60, false);                 // at most 60 ms per channel, nothing logged
```

`startScan()` works in every state, the radio being off included. Every scan it accepted ends in `onScanDone`, which may start the next one. [WifiManager](../reference/api.md#wifimanager) has the defaults and the failure case.

## Turn the radio off

To free the one radio for BLE, or to save battery, turn WiFi off:

```cpp
base.wifi().setEnabled(false);                    // radio off, state Off
base.wifi().setEnabled(true);                     // starts over as after boot
```

`wifi off` and `wifi on` do the same from the console.

- The web console, the API, mDNS and OTA are unreachable until the radio is back. Keep a way to turn it on: a key, a timer or the serial console.
- While off, `wifi set|add|remove|forget` and the settings are stored only.
- A scan still works. The state stays `off`.
- Turning it on starts over as after boot: stored networks first, then the AP fallback.
- The switch is not persisted. WiFi is on after every boot.

## Lower the network latency

The library keeps the core's default modem sleep. For lower latency, call `WiFi.setSleep(false)` after `begin()`.

## Add an mDNS service

`WifiManager` owns `MDNS`. Call `MDNS.addService()` after the station is up.
