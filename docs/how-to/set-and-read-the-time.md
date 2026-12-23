# How to set and read the time

The device sets its clock from NTP while the station is connected. Until NTP has set it, the clock of a browser that opens the console page is used. You set the time zone, and you can set the clock by hand or from an RTC chip.

## Set the time zone

The time zone is a POSIX TZ string, `CET-1CEST,M3.5.0,M10.5.0/3` for Berlin. Set it in one of these ways:

- `cfg.timezone` before `base.begin()`
- the **WiFi** tab
- `config set tz <string>`

Names like `Europe/Berlin` are refused, because the C library would take them for UTC. A change applies without a reboot.

## Choose the NTP server

Set `cfg.ntpServer`, or store one with `config set ntp_server <host>` or the **WiFi** tab. The default is `pool.ntp.org`. An empty value turns NTP off.

## Set the clock by hand

```
time set 2026-12-17 18:30:00
```

The time is local. `time` alone prints the clock and its source.

## Read the time in code

Read it with `time()` and `localtime_r()`.

## Use an RTC chip

Set the system time from the chip with `settimeofday()` before `base.begin()`. To keep the chip right, write it back after each sync:

```cpp
base.onTimeSynced([](time_t utc) { rtc.write(utc); });   // your RTC chip
```

The callback runs on the loop task once per sync.

## Check where the time came from

`time`, `info` and `/api/info` name the source. [TimeSync](../reference/api.md#timesync) lists the sources and which one wins.
