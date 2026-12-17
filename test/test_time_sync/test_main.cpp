// Host tests for the wall clock: pio test -e native
//
// TimeSync.cpp is compiled unchanged; only the system clock under it is the
// test's own, so a test run never touches the clock of the machine it runs on.
#include <ArduinoJson.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <time.h>
#include <unity.h>

#include "../../src/ConfigStore.cpp"
#include "../../src/EspBaseConfig.h"
#include "../../src/Keys.cpp"
#include "../../src/Log.cpp"

static time_t fakeClock = 0;
static time_t fakeTime(time_t*) { return fakeClock; }
static int fakeSetTime(const struct timeval* tv) {
  fakeClock = tv->tv_sec;
  return 0;
}
#define time(p) fakeTime(p)
#define settimeofday(tv, tz) fakeSetTime(tv)
#include "../../src/TimeSync.cpp"

using namespace espbase;

static constexpr time_t kNow = 2000000000;  // 2033-05-18 03:33:20 UTC
static EspBaseConfig cfg;
static ConfigStore store;
static int synced;
static time_t syncedAt;

void setUp() {
  fakeNvs.clear();
  fakeSntp = FakeSntp();
  fakeClock = 12;  // seconds since boot: not set
  cfg = EspBaseConfig();
  store.begin();
  synced = 0;
  syncedAt = 0;
}
void tearDown() {}

static void boot(TimeSync& t) {
  t.begin(cfg, store);
  t.onSynced([](time_t utc) {
    ++synced;
    syncedAt = utc;
  });
  t.loop();
}

// What the SNTP client does on its own task: set the clock, then tell.
static void ntpAnswers(time_t utc) {
  fakeClock = utc;
  struct timeval tv = {};
  tv.tv_sec = utc;
  fakeSntp.callback(&tv);
}

static const char* shown(const TimeSync& t) {
  static char buf[24];
  t.format(buf, sizeof(buf));
  return buf;
}

#define ASSERT_SOURCE(name, t) TEST_ASSERT_EQUAL_STRING(name, TimeSync::sourceName((t).source()))

static void test_ntp_starts_with_the_network_and_reports_on_the_loop() {
  TimeSync t;
  boot(t);
  TEST_ASSERT_FALSE(fakeSntp.enabled);
  ASSERT_SOURCE("none", t);
  TEST_ASSERT_EQUAL_STRING("", shown(t));
  t.onNetworkUp();
  TEST_ASSERT_TRUE(fakeSntp.enabled);
  TEST_ASSERT_EQUAL_STRING("pool.ntp.org", fakeSntp.server);
  ntpAnswers(kNow);
  TEST_ASSERT_EQUAL(0, synced);  // still on the SNTP task
  t.loop();
  TEST_ASSERT_EQUAL(1, synced);
  TEST_ASSERT_TRUE(syncedAt == kNow);
  ASSERT_SOURCE("ntp", t);
  TEST_ASSERT_EQUAL_STRING("2033-05-18 03:33:20", shown(t));
  t.loop();
  TEST_ASSERT_EQUAL(1, synced);  // once per sync
  ntpAnswers(kNow + 10800);
  t.loop();
  TEST_ASSERT_EQUAL(2, synced);
}

static void test_an_empty_server_starts_no_client() {
  cfg.ntpServer = "";
  TimeSync t;
  boot(t);
  t.onNetworkUp();
  TEST_ASSERT_EQUAL(0, fakeSntp.starts);
}

static void test_the_browser_sets_the_clock_without_ntp() {
  TimeSync t;
  boot(t);
  t.offerBrowserTime(kNow);
  TEST_ASSERT_TRUE(fakeClock == 12);  // the web server's task only hands it over
  t.loop();
  TEST_ASSERT_TRUE(fakeClock == kNow);
  ASSERT_SOURCE("browser", t);
  TEST_ASSERT_EQUAL(1, synced);
}

static void test_ntp_wins_over_the_browser() {
  TimeSync t;
  boot(t);
  t.offerBrowserTime(kNow);
  t.loop();
  t.onNetworkUp();
  ntpAnswers(kNow + 100);
  t.loop();
  ASSERT_SOURCE("ntp", t);
  t.offerBrowserTime(kNow - 5000);
  t.loop();
  TEST_ASSERT_TRUE(fakeClock == kNow + 100);
  ASSERT_SOURCE("ntp", t);
  TEST_ASSERT_EQUAL(2, synced);
  // Both waiting for the same pass: NTP is looked at first.
  ntpAnswers(kNow + 200);
  t.offerBrowserTime(kNow);
  t.loop();
  TEST_ASSERT_TRUE(fakeClock == kNow + 200);
}

static void test_times_before_the_build_are_refused() {
  TimeSync t;
  boot(t);
  t.offerBrowserTime(1500000000);  // 2017
  t.loop();
  TEST_ASSERT_TRUE(fakeClock == 12);
  String err;
  TEST_ASSERT_FALSE(t.setManual("2017-07-14 02:40:00", err));
  TEST_ASSERT_FALSE(err.isEmpty());
  ASSERT_SOURCE("none", t);
  TEST_ASSERT_EQUAL(0, synced);
}

// The build date is checked to the day: a machine east of UTC is ahead of it.
static void test_the_build_moment_itself_is_accepted() {
  TimeSync t;
  boot(t);
  t.offerBrowserTime(static_cast<uint32_t>((time)(nullptr)));  // the real clock: just after this was compiled
  t.loop();
  ASSERT_SOURCE("browser", t);
}

static void test_set_by_hand_is_local_time() {
  cfg.timezone = "CET-1CEST,M3.5.0,M10.5.0/3";
  TimeSync t;
  boot(t);
  String err;
  TEST_ASSERT_TRUE(t.setManual("2033-05-18 05:33:20", err));  // summer: UTC+2
  TEST_ASSERT_TRUE(fakeClock == kNow);
  TEST_ASSERT_EQUAL_STRING("2033-05-18 05:33:20", shown(t));
  ASSERT_SOURCE("manual", t);
  TEST_ASSERT_EQUAL(1, synced);
  const char* bad[] = {"", "now", "2033-05-18", "2033-02-30 10:00:00", "2033-13-01 10:00:00", "2033-05-18 24:00:00", "2033-05-18 10:00:00 x"};
  for (const char* s : bad) {
    TEST_ASSERT_FALSE_MESSAGE(t.setManual(s, err), s);
  }
  TEST_ASSERT_TRUE(fakeClock == kNow);
}

// A project restores the time from its RTC before begin(), and the ESP32's own
// clock runs through a reboot.
static void test_a_clock_that_was_already_right_is_reported() {
  fakeClock = kNow;
  TimeSync t;
  boot(t);
  ASSERT_SOURCE("rtc", t);
  TEST_ASSERT_EQUAL_STRING("2033-05-18 03:33:20", shown(t));
  TEST_ASSERT_EQUAL(0, synced);
}

static void test_the_zone_changes_at_once_and_survives_a_reboot() {
  fakeClock = kNow;
  String err;
  {
    TimeSync t;
    boot(t);
    TEST_ASSERT_TRUE(t.applySetting("tz", "JST-9", err));
    t.loop();
    TEST_ASSERT_EQUAL_STRING("2033-05-18 12:33:20", shown(t));
    TEST_ASSERT_FALSE(t.applySetting("tz", "Asia/Tokyo", err));
    TEST_ASSERT_EQUAL_STRING("JST-9", t.timezone().c_str());
  }
  setenv("TZ", "UTC0", 1);
  tzset();
  TimeSync t;
  boot(t);
  TEST_ASSERT_EQUAL_STRING("2033-05-18 12:33:20", shown(t));
}

static void test_the_server_changes_without_a_reboot() {
  TimeSync t;
  boot(t);
  String err;
  TEST_ASSERT_TRUE(t.applySetting("ntp_server", "192.168.1.1", err));
  t.loop();
  TEST_ASSERT_EQUAL(0, fakeSntp.starts);  // no network yet
  t.onNetworkUp();
  TEST_ASSERT_EQUAL_STRING("192.168.1.1", fakeSntp.server);
  TEST_ASSERT_TRUE(t.applySetting("ntp_server", "time.example.org", err));
  t.loop();
  TEST_ASSERT_EQUAL(2, fakeSntp.starts);
  TEST_ASSERT_EQUAL_STRING("time.example.org", fakeSntp.server);
  TEST_ASSERT_TRUE(t.applySetting("tz", "JST-9", err));
  t.loop();
  TEST_ASSERT_EQUAL(2, fakeSntp.starts);  // a new zone needs no new sync
  TEST_ASSERT_TRUE(t.applySetting("ntp_server", "", err));
  t.loop();
  TEST_ASSERT_FALSE(fakeSntp.enabled);
  t.onNetworkUp();
  TEST_ASSERT_FALSE(fakeSntp.enabled);
  TEST_ASSERT_FALSE(t.applySetting("ntp_server", "not a host", err));
  TEST_ASSERT_FALSE(t.applySetting("ntp_server", "a234567890123456789012345678901234567890123456789012345678901234", err));  // 64
  TEST_ASSERT_FALSE(t.applySetting("hostname", "x", err));
}

static void test_zones() {
  const char* good[] = {"UTC0", "CET-1CEST,M3.5.0,M10.5.0/3", "EST5EDT", "EST5EDT,M3.2.0,M11.1.0", "IST-5:30", "<+03>-3", "<-03>3<-02>,M3.5.0/-2,M10.5.0/-1",
                        "IST-1GMT0,M10.5.0,M3.5.0/1", "AAA3BBB,J60/0,300"};
  for (const char* tz : good) {
    TEST_ASSERT_TRUE_MESSAGE(TimeSync::validTimezone(tz), tz);
  }
  const char* bad[] = {"", "UTC", "Europe/Berlin", "CET-1CEST,M3.5.0", "CET-1CEST,M13.5.0,M10.5.0", "CET-1 CEST", "+1", "<+03-3", "UTC0x", "CET-1,M3.5.0,M10.5.0"};
  for (const char* tz : bad) {
    TEST_ASSERT_FALSE_MESSAGE(TimeSync::validTimezone(tz), tz);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ntp_starts_with_the_network_and_reports_on_the_loop);
  RUN_TEST(test_an_empty_server_starts_no_client);
  RUN_TEST(test_the_browser_sets_the_clock_without_ntp);
  RUN_TEST(test_ntp_wins_over_the_browser);
  RUN_TEST(test_times_before_the_build_are_refused);
  RUN_TEST(test_the_build_moment_itself_is_accepted);
  RUN_TEST(test_set_by_hand_is_local_time);
  RUN_TEST(test_a_clock_that_was_already_right_is_reported);
  RUN_TEST(test_the_zone_changes_at_once_and_survives_a_reboot);
  RUN_TEST(test_the_server_changes_without_a_reboot);
  RUN_TEST(test_zones);
  return UNITY_END();
}
