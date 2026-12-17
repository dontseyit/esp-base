// Persisted keys of the "espbase" NVS namespace and the helpers around them.
// Pure C++, no Arduino dependency, so they are unit tested on the host.
//
// The key names are API: a stored value survives firmware updates, so a
// renamed key loses settings on devices in the field. Renames are major
// releases with a migration.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace espbase {
namespace Keys {

constexpr const char* Namespace = "espbase";
constexpr const char* StaSsid = "sta_ssid";  // slot 1 (primary network)
constexpr const char* StaPass = "sta_pass";
constexpr const char* Hostname = "hostname";
constexpr const char* ApPass = "ap_pass";
constexpr const char* WebPass = "web_pass";  // console password, applied after reboot
constexpr const char* LogLevelKey = "log_lvl";
constexpr const char* WifiModeKey = "wifi_mode";         // sta | ap | apsta
constexpr const char* StaTimeout = "sta_timeout";        // ms per connect attempt
constexpr const char* ReconnTimeout = "reconn_timeout";  // ms of retries after link loss before AP fallback, 0 = AP immediately
constexpr const char* ApRetry = "ap_retry";              // ms between retry rounds in AP mode, 0 = never
constexpr const char* NtpServer = "ntp_server";          // "" = no NTP
constexpr const char* Timezone = "tz";                   // POSIX TZ string
constexpr const char* BootApp = "boot_app";              // root app id restored by AppManager::start()

constexpr size_t kMaxKeyLen = 15;  // NVS limit for keys and namespaces

// Stored networks live in slots 1..kMaxStaSlots. Slot 1 uses sta_ssid/sta_pass,
// slots 2.. use sta<n>_ssid/sta<n>_pass (e.g. sta2_ssid). Tried in slot order.
constexpr uint8_t kMaxStaSlots = 5;

// The library's keys, one entry each in Defs[]. "config list|get|set" go by
// it, and a project's own setting may not take one of these keys.
enum class Type : uint8_t {
  Text,
  Secret,  // config shows it masked
  Ms,      // int32_t milliseconds
  Level,   // a LogLevel, stored as a uint8_t
};
// The module whose applySetting() checks, stores and applies "config set".
enum class Owner : uint8_t { Base, Wifi, Time, Apps };
struct Def {
  const char* key;
  Type type;
  Owner owner;
  bool atReboot = false;  // a new value applies after a reboot
};
// In "config list" order; the last entry's key is nullptr.
extern const Def Defs[];
// The key's entry, nullptr when the key is not one of the library's.
const Def* find(const char* key);

// The rule for every *_pass key, by length: empty, or 8..63 characters (WPA2).
bool validPassword(size_t length);

const char* slotSsidKey(uint8_t slot, char* buf, size_t len);
const char* slotPassKey(uint8_t slot, char* buf, size_t len);
// Recognises slot keys; sets slot (1..kMaxStaSlots) and whether it is the password key.
bool isSlotKey(const char* key, uint8_t& slot, bool& isPass);

}  // namespace Keys
}  // namespace espbase
