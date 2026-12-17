// Host stand-in for SNTP and the core's configTzTime(). Like lwIP it keeps the
// server's pointer, not a copy. The tests play the server with fakeSntp.sync().
#pragma once

#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

struct FakeSntp {
  bool enabled = false;
  const char* server = nullptr;
  int starts = 0;
  void (*callback)(struct timeval*) = nullptr;
};
inline FakeSntp fakeSntp;

inline void esp_sntp_set_time_sync_notification_cb(void (*cb)(struct timeval*)) { fakeSntp.callback = cb; }
inline bool esp_sntp_enabled() { return fakeSntp.enabled; }
inline void esp_sntp_stop() { fakeSntp.enabled = false; }
inline void configTzTime(const char* tz, const char* server) {
  fakeSntp.enabled = true;
  fakeSntp.server = server;
  ++fakeSntp.starts;
  setenv("TZ", tz, 1);
  tzset();
}
