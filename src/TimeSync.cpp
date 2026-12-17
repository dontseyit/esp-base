#include "TimeSync.h"

#include <ctype.h>
#include <esp_sntp.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "Keys.h"
#include "Log.h"

namespace espbase {
namespace {
std::atomic<bool> ntpAnswered{false};

void onSntp(struct timeval*) {  // SNTP task; it has set the clock already
  ntpAnswered = true;
}

// Days from 1970-01-01 (civil calendar; the C library here has no timegm()).
constexpr long daysFromCivil(int y, int m, int d) {
  y -= m <= 2 ? 1 : 0;
  const long era = y / 400;
  const long yoe = y - era * 400;
  const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

// No clock can be right with a time before the firmware was built. __DATE__ is
// the build machine's local date, which can be a day ahead of UTC.
time_t earliestTime() {
  const char* date = __DATE__;  // "Dec 17 2026"
  const char mon[4] = {date[0], date[1], date[2], '\0'};
  static const char kMonths[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const int month = static_cast<int>(strstr(kMonths, mon) - kMonths) / 3 + 1;
  return static_cast<time_t>(daysFromCivil(atoi(date + 7), month, atoi(date + 4)) - 1) * 86400;
}

// ---- POSIX TZ: <name><offset>[<name>[<offset>][,<rule>,<rule>]] ------------

// Up to four digits; moves p past them.
bool number(const char*& p, int lo, int hi, int* out = nullptr) {
  int v = 0;
  int digits = 0;
  for (; isdigit(static_cast<unsigned char>(*p)) && digits < 4; ++p, ++digits) {
    v = v * 10 + (*p - '0');
  }
  if (out != nullptr) {
    *out = v;
  }
  return digits > 0 && v >= lo && v <= hi;
}

bool zoneName(const char*& p) {
  const char* start = p;
  if (*p == '<') {
    for (++p; isalnum(static_cast<unsigned char>(*p)) || *p == '+' || *p == '-'; ++p) {
    }
    return *p == '>' && ++p - start >= 5;  // three characters between the brackets
  }
  while (isalpha(static_cast<unsigned char>(*p))) {
    ++p;
  }
  return p - start >= 3;
}

bool zoneTime(const char*& p, int maxHours) {  // [+-]hh[:mm[:ss]]
  if (*p == '+' || *p == '-') {
    ++p;
  }
  if (!number(p, 0, maxHours)) {
    return false;
  }
  for (int i = 0; i < 2 && *p == ':'; ++i) {
    if (!number(++p, 0, 59)) {
      return false;
    }
  }
  return true;
}

bool zoneRule(const char*& p) {  // ,Mm.w.d[/time] or ,Jn[/time] or ,n[/time]
  if (*p++ != ',') {
    return false;
  }
  bool ok = false;
  if (*p == 'M') {
    ok = number(++p, 1, 12) && *p == '.' && number(++p, 1, 5) && *p == '.' && number(++p, 0, 6);
  } else if (*p == 'J') {
    ok = number(++p, 1, 365);
  } else {
    ok = number(p, 0, 365);
  }
  return ok && (*p != '/' || zoneTime(++p, 167));
}

const char* serverError(const String& server) {
  for (const char* p = server.c_str(); *p != '\0'; ++p) {
    if (!isalnum(static_cast<unsigned char>(*p)) && strchr(".-_:", *p) == nullptr) {
      return "ntp_server must be a host name or an address, \"\" for no NTP";
    }
  }
  return nullptr;
}
}  // namespace

bool TimeSync::validTimezone(const char* tz) {
  const char* p = tz;
  if (p == nullptr || !zoneName(p) || !zoneTime(p, 24)) {
    return false;
  }
  if (*p == '\0') {
    return true;
  }
  if (!zoneName(p) || (*p != ',' && *p != '\0' && !zoneTime(p, 24))) {
    return false;
  }
  return *p == '\0' || (zoneRule(p) && zoneRule(p) && *p == '\0');
}

void TimeSync::begin(const EspBaseConfig& cfg, ConfigStore& store) {
  _cfg = &cfg;
  _store = &store;
  applyTimezone();
  strlcpy(_servers[_server], ntpServer().c_str(), sizeof(_servers[_server]));
  esp_sntp_set_time_sync_notification_cb(onSntp);
  LOG_I("time: ntp %s, tz %s", _servers[_server][0] != '\0' ? _servers[_server] : "off", timezone().c_str());
}

void TimeSync::loop() {
  if (_settingsChanged.exchange(false)) {
    applyTimezone();
    const String server = ntpServer();
    if (server != _servers[_server]) {
      _server ^= 1;
      strlcpy(_servers[_server], server.c_str(), sizeof(_servers[_server]));
      if (_networkUp) {
        startNtp();
      }
    }
  }
  if (ntpAnswered.exchange(false)) {
    synced(TimeSource::Ntp);
  }
  const uint32_t offered = _offered.exchange(0);
  if (offered != 0 && _source != TimeSource::Ntp && !set(static_cast<time_t>(offered), TimeSource::Browser)) {
    LOG_W("time: the browser's clock is before this firmware was built, not used");
  }
}

void TimeSync::onNetworkUp() {
  _networkUp = true;
  startNtp();
}

void TimeSync::applyTimezone() {
  const String tz = timezone();
  if (!validTimezone(tz.c_str())) {
    LOG_W("time: \"%s\" is not a POSIX TZ string, local time is UTC", tz.c_str());
  }
  setenv("TZ", tz.c_str(), 1);
  tzset();
}

// Every (re)connect restarts SNTP, so a sync follows within seconds.
void TimeSync::startNtp() {
  if (_servers[_server][0] != '\0') {
    configTzTime(timezone().c_str(), _servers[_server]);
  } else if (esp_sntp_enabled()) {
    esp_sntp_stop();
  }
}

bool TimeSync::set(time_t utc, TimeSource source) {
  if (utc < earliestTime()) {
    return false;
  }
  struct timeval tv = {};
  tv.tv_sec = utc;
  if (settimeofday(&tv, nullptr) != 0) {
    return false;
  }
  synced(source);
  return true;
}

void TimeSync::synced(TimeSource source) {
  _source = source;
  char now[24];
  format(now, sizeof(now));
  LOG_I("time: %s (%s)", now, sourceName(source));
  const time_t utc = time(nullptr);
  for (const Callback& cb : _onSynced) {
    cb(utc);
  }
}

bool TimeSync::setManual(const char* text, String& err) {
  struct tm want = {};
  err = "use YYYY-MM-DD HH:MM:SS, local time";
  int* const fields[] = {&want.tm_year, &want.tm_mon, &want.tm_mday, &want.tm_hour, &want.tm_min, &want.tm_sec};
  static const char kAfter[] = "-- ::";  // what follows each field; the last one ends the text
  const char* p = text;                  // not sscanf(): that adds 9 KB of flash
  for (size_t i = 0; i < 6; ++i) {
    if (!number(p, 0, 9999, fields[i]) || *p != kAfter[i]) {
      return false;
    }
    if (*p != '\0') {
      ++p;
    }
  }
  want.tm_year -= 1900;
  want.tm_mon -= 1;
  want.tm_isdst = -1;
  struct tm t = want;
  const time_t utc = mktime(&t);
  struct tm got = {};
  localtime_r(&utc, &got);
  // mktime() turns February 30 into March 2: a date that comes back changed was none.
  if (got.tm_year != want.tm_year || got.tm_mon != want.tm_mon || got.tm_mday != want.tm_mday || got.tm_hour != want.tm_hour ||
      got.tm_min != want.tm_min || got.tm_sec != want.tm_sec) {
    return false;
  }
  if (!set(utc, TimeSource::Manual)) {
    err = "refused: that is before this firmware was built";
    return false;
  }
  err = "";
  return true;
}

bool TimeSync::applySetting(const char* key, const String& value, String& err) {
  if (_store == nullptr || key == nullptr) {
    err = "store not ready";
    return false;
  }
  if (strcmp(key, Keys::Timezone) == 0) {
    if (value.length() > 63 || !validTimezone(value.c_str())) {
      err = "tz must be a POSIX TZ string of at most 63 characters, like CET-1CEST,M3.5.0,M10.5.0/3";
      return false;
    }
  } else if (strcmp(key, Keys::NtpServer) == 0) {
    const char* why = value.length() > kMaxServer ? "ntp_server must be at most 63 characters" : serverError(value);
    if (why != nullptr) {
      err = why;
      return false;
    }
  } else {
    err = "not a time setting";
    return false;
  }
  if (!_store->setString(key, value)) {
    err = "write failed";
    return false;
  }
  _settingsChanged = true;
  return true;
}

TimeSource TimeSync::source() const {
  const TimeSource source = _source;
  return source == TimeSource::None && time(nullptr) >= earliestTime() ? TimeSource::Rtc : source;
}

const char* TimeSync::sourceName(TimeSource source) {
  switch (source) {
    case TimeSource::Rtc: return "rtc";
    case TimeSource::Manual: return "manual";
    case TimeSource::Browser: return "browser";
    case TimeSource::Ntp: return "ntp";
    default: return "none";
  }
}

size_t TimeSync::format(char* buf, size_t len) const {
  if (source() == TimeSource::None) {
    buf[0] = '\0';
    return 0;
  }
  const time_t now = time(nullptr);
  struct tm tm;
  localtime_r(&now, &tm);
  return strftime(buf, len, "%Y-%m-%d %H:%M:%S", &tm);
}

// Read from ConfigStore, under its lock: the web server's task asks too.
String TimeSync::timezone() const {
  return _store->getString(Keys::Timezone, _cfg->timezone);
}

String TimeSync::ntpServer() const {
  return _store->getString(Keys::NtpServer, _cfg->ntpServer);
}

void TimeSync::writeJson(JsonObject o) const {
  char now[24];
  format(now, sizeof(now));
  o["time"] = now;  // "" until the clock is set
  o["source"] = sourceName(source());
  o["tz"] = timezone();
  o["ntpServer"] = ntpServer();
}

}  // namespace espbase
