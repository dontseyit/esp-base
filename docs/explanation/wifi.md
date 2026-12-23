# WiFi connection and fallback

`WifiManager` connects the device as a station to one of up to five stored networks. When none of them answers, it opens an access point with a captive portal and keeps retrying from there. A board with no stored network starts in that access point.

## The state machine

```mermaid
stateDiagram-v2
  [*] --> Boot
  Boot --> ApOnly: mode ap
  Boot --> StaConnecting: networks stored
  Boot --> ApFallback: no networks
  StaConnecting --> StaConnected: got IP
  StaConnecting --> ApFallback: round failed
  StaConnected --> StaReconnecting: link lost
  StaConnected --> ApFallback: link lost and reconn_timeout is 0
  StaReconnecting --> StaConnected: got IP
  StaReconnecting --> ApFallback: reconn_timeout expired
  ApFallback --> StaConnected: retry round succeeded
  ApOnly --> StaConnecting: mode changed to sta or apsta
  Off --> Boot: setEnabled(true)
```

`setEnabled(false)` leads to `Off` from every state.

The state machine is event driven. WiFi events are queued and handled in `loop()`, and the state machine never polls `WiFi.status()`.

The [mode](../reference/configuration.md#wifi-modes) decides how the two interfaces are used. In `sta` the AP is only a fallback, in `apsta` it is always on next to the station, and in `ap` the station is never used.

## Stored networks and rounds

Up to five networks are stored in slots. Slot 1 is the primary (`sta_ssid`, `sta_pass`), and slots 2 to 5 are backups (`sta2_ssid` and so on).

A round tries every stored network in slot order, each for at most `sta_timeout`. No scan is involved, so hidden networks work.

When a round fails in mode `sta`, the AP comes up and rounds repeat every `ap_retry`. The AP stays up during retries and closes 3 s after the station connects. With several unreachable networks, the first AP appears after about the number of networks times `sta_timeout`.

When the link drops, the network that was connected is retried first with a 1, 2, 4 .. 30 s backoff, rotating through the others, for `reconn_timeout`. After that the AP comes up and rounds continue next to it.

Adding a network while in AP fallback starts a round at once. `wifi set` connects to that network immediately.

The defaults and ranges of the three timers are in [WiFi timers](../reference/configuration.md#wifi-timers).

## The access point and the captive portal

The AP has the SSID `<apSsidPrefix>-XXXX`, from the last two MAC bytes, and the address `192.168.4.1`. It takes up to 4 clients. It is open, or WPA2 when `ap_pass` has 8 to 63 characters.

A DNS server answers every name with the AP address. Connectivity probes from Android, Apple, Windows and Firefox get a redirect to the portal. Requests addressed to the AP IP are served normally.

## One radio

The chip has one radio. While the station scans or connects, the AP pauses for a second or two and follows the router's channel, so portal clients may drop briefly during retries.

One radio operation runs at a time. `startScan()`, `wifi scan` and `POST /api/wifi/scan` file a request from any task, and the loop task starts it:

- A scan is refused while another scan or a connection attempt is in flight. One filed just before an attempt begins, or before the driver's first start, waits for that.
- A connection attempt, a retry round included, waits for a running scan. `esp_wifi_connect()` would abort it.
- `setEnabled()`, either way, waits for a running scan.
- While the radio is off, a scan gets the radio for its own duration, as a station that never connects. That is the only case in which a scan powers the radio down again.

Every accepted scan ends in `onScanDone`. AP start and stop are not part of this arbitration. The AP pauses while the station scans, as described above.

## Radio off

`setEnabled(false)` or `wifi off` drops the station and the AP and stops the WiFi driver. It is for a project that needs the one radio for BLE, or the battery for longer. [How to manage WiFi networks and the radio](../how-to/manage-wifi.md#turn-the-radio-off) lists what stops working while the radio is off.
