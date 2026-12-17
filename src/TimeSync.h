// Wall-clock time: NTP while the station is connected, else the clock of a
// browser that opens the console, else "time set". NTP always wins over the
// browser. Reached through base.timeSync(); a project reads the time with
// time() and localtime_r() as usual and reacts to a sync with
// base.onTimeSynced().
//
// Only the loop task sets the clock and runs callbacks. The SNTP task and the
// web server's task leave a flag or a value for loop().
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <time.h>

#include <atomic>
#include <functional>
#include <vector>

#include "ConfigStore.h"
#include "EspBaseConfig.h"

namespace espbase {

enum class TimeSource : uint8_t {
  None,     // the clock counts from boot
  Rtc,      // it was right before any sync: kept through a reboot, or set by the project
  Manual,   // "time set"
  Browser,  // the console page
  Ntp,
};

class TimeSync {
 public:
  using Callback = std::function<void(time_t utc)>;

  void begin(const EspBaseConfig& cfg, ConfigStore& store);
  void loop();
  void onNetworkUp();  // the station has an address: (re)start SNTP
  // Once per sync, whatever the source, on the loop task.
  void onSynced(Callback cb) { _onSynced.push_back(std::move(cb)); }

  // Any task: the browser's clock. loop() applies it unless NTP has set ours.
  void offerBrowserTime(uint32_t utc) { _offered = utc; }
  // Any task: checks and stores "tz" or "ntp_server"; loop() applies it.
  bool applySetting(const char* key, const String& value, String& err);
  // Loop task: local time as "YYYY-MM-DD HH:MM:SS".
  bool setManual(const char* text, String& err);

  // Any task.
  TimeSource source() const;
  static const char* sourceName(TimeSource source);
  size_t format(char* buf, size_t len) const;  // local time, same form; "" (returns 0) while the source is None
  String timezone() const;                     // the stored value, else the config field
  String ntpServer() const;
  void writeJson(JsonObject o) const;  // {"time","source","tz","ntpServer"}

  // A POSIX TZ string such as "CET-1CEST,M3.5.0,M10.5.0/3". The C library
  // takes anything else, "Europe/Berlin" included, for UTC without a word.
  static bool validTimezone(const char* tz);

 private:
  static constexpr size_t kMaxServer = 63;

  void applyTimezone();
  void startNtp();
  bool set(time_t utc, TimeSource source);
  void synced(TimeSource source);

  const EspBaseConfig* _cfg = nullptr;
  ConfigStore* _store = nullptr;
  std::atomic<TimeSource> _source{TimeSource::None};
  std::atomic<uint32_t> _offered{0};  // seconds since 1970, good until 2106; 0 = none
  std::atomic<bool> _settingsChanged{false};
  bool _networkUp = false;
  // lwIP keeps a pointer to the name and may use it at any time, so a new name
  // goes into the other buffer.
  char _servers[2][kMaxServer + 1] = {};
  uint8_t _server = 0;
  std::vector<Callback> _onSynced;
};

}  // namespace espbase
