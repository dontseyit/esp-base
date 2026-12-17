// Host tests for the library's key table (Keys::Defs): pio test -e native
#include <unity.h>

#include "../../src/Keys.cpp"

using namespace espbase;

using Keys::Def;
using Keys::Owner;
using Keys::Type;

void setUp() {}
void tearDown() {}

// A slot key missing from the table could be taken by a project's setting,
// and WifiManager would read that setting as a stored network.
static void test_every_slot_is_listed() {
  char key[16];
  for (uint8_t slot = 1; slot <= Keys::kMaxStaSlots; ++slot) {
    const Def* ssid = Keys::find(Keys::slotSsidKey(slot, key, sizeof(key)));
    TEST_ASSERT_NOT_NULL_MESSAGE(ssid, key);
    TEST_ASSERT_TRUE_MESSAGE(ssid->type == Type::Text && ssid->owner == Owner::Wifi, key);
    const Def* pass = Keys::find(Keys::slotPassKey(slot, key, sizeof(key)));
    TEST_ASSERT_NOT_NULL_MESSAGE(pass, key);
    TEST_ASSERT_TRUE_MESSAGE(pass->type == Type::Secret && pass->owner == Owner::Wifi, key);
  }
}

// Every name in Keys has a row ("log level" looks log_lvl up and uses it).
static void test_every_named_key_is_listed() {
  const char* const names[] = {Keys::Hostname,   Keys::ApPass,     Keys::WebPass,       Keys::LogLevelKey,
                               Keys::WifiModeKey, Keys::StaTimeout, Keys::ReconnTimeout, Keys::ApRetry,
                               Keys::NtpServer, Keys::Timezone, Keys::BootApp};
  for (const char* name : names) {
    TEST_ASSERT_NOT_NULL_MESSAGE(Keys::find(name), name);
  }
}

// config shows a Secret masked: every password key must be one.
static void test_every_password_is_secret() {
  for (const Def* d = Keys::Defs; d->key != nullptr; ++d) {
    const size_t n = strlen(d->key);
    if (n >= 5 && strcmp(d->key + n - 5, "_pass") == 0) {
      TEST_ASSERT_TRUE_MESSAGE(d->type == Type::Secret, d->key);
    }
  }
}

static void test_keys_are_unique_nvs_keys() {
  TEST_ASSERT_TRUE(strlen(Keys::Namespace) <= Keys::kMaxKeyLen);
  for (const Def* d = Keys::Defs; d->key != nullptr; ++d) {
    TEST_ASSERT_TRUE_MESSAGE(*d->key != '\0' && strlen(d->key) <= Keys::kMaxKeyLen, d->key);
    TEST_ASSERT_EQUAL_PTR_MESSAGE(d, Keys::find(d->key), d->key);  // the first match is this one
  }
}

static void test_other_keys_are_not_found() {
  TEST_ASSERT_NULL(Keys::find("map_key"));
  TEST_ASSERT_NULL(Keys::find("sta6_ssid"));
  TEST_ASSERT_NULL(Keys::find(""));
  TEST_ASSERT_NULL(Keys::find(nullptr));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_slot_is_listed);
  RUN_TEST(test_every_named_key_is_listed);
  RUN_TEST(test_every_password_is_secret);
  RUN_TEST(test_keys_are_unique_nvs_keys);
  RUN_TEST(test_other_keys_are_not_found);
  return UNITY_END();
}
