// ProjectSettings: a project's own settings, beside the library's. Reached
// through base.settings().
//
// The project names them once, in setup() after EspBase::begin():
//
//   static const SettingDef kMapKey = {.key = "map_key", .label = "Map key", .kind = SettingKind::Secret};
//   base.settings().add(kMapKey);
//   base.settings().onChange([](const char* key) { /* loop task */ });
//   String key = base.settings().get("map_key");
//
//   static const SettingDef kLimit = {.key = "limit", .label = "Limit (C)", .kind = SettingKind::Number,
//                                     .def = "21.5", .min = 5, .max = 35, .decimals = 1};
//   double limit = base.settings().getFloat("limit");
//
// The library stores the values through ConfigStore, shows them in a tab of
// the web page (GET/POST /api/settings) and in the "settings" and "config"
// commands. A Secret is write-only everywhere: only whether it is set is told.
#pragma once

#include <Arduino.h>

#include <atomic>
#include <functional>
#include <vector>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "ConfigStore.h"
#include "SettingsCheck.h"

namespace espbase {

struct SettingDef {
  const char* key = "";      // ConfigStore key: 1..15 of a-z, 0-9, '_', and not one of the library's own
  const char* label = "";    // shown on the page
  SettingKind kind = SettingKind::Text;
  const char* def = "";      // the value while nothing is stored; a Number needs one, a Bool without one is "false"
  const char* choices = "";  // Choice only: "a,b,c"
  const char* hint = "";     // placeholder on the page
  uint16_t maxLen = 63;      // bytes, 1..255
  // Optional extra check. It must be pure: it runs on the loop task and on the
  // web server's task.
  bool (*validate)(const String& value, String& err) = nullptr;
  // Number only: the range, and the digits allowed after the point (0 = whole numbers, at most 6).
  double min = -2147483648.0;
  double max = 2147483647.0;
  uint8_t decimals = 0;
};

class ProjectSettings {
 public:
  static constexpr size_t kMaxSettings = 24;
  static constexpr size_t kMaxQueued = 8;  // requests waiting for loop()

  void begin(ConfigStore& store);
  // Applies the changes handed over by queue(), then runs the change callbacks.
  void loop();

  // Loop task. The definition's strings must outlive this object (literals do).
  // false, with an error in the log, for a bad, duplicate or surplus definition.
  bool add(const SettingDef& def);

  size_t count() const { return _count; }
  const SettingDef* at(size_t i) const { return i < _count ? &_defs[i] : nullptr; }
  const SettingDef* find(const char* key) const;

  // The stored value, else the default; "" for an unknown key. Any task. A
  // stored value the definition no longer allows (an update changed the
  // choices or maxLen) gives the default too.
  String get(const char* key);
  bool isSet(const char* key);
  // get() read as its kind. The checks keep a Number in the plain form and a
  // Bool "true" or "false", so these never see anything else.
  long getInt(const char* key) { return get(key).toInt(); }        // a Number with decimals = 0
  double getFloat(const char* key) { return get(key).toDouble(); }  // a Number
  bool getBool(const char* key) { return get(key) == "true"; }      // a Bool

  // Any task. err becomes "<key>: <reason>".
  bool check(const char* key, const String& value, String& err) const;
  // Loop task: check, store, run the callbacks. Storing the value that is
  // already stored changes nothing and runs no callback.
  bool set(const char* key, const String& value, String& err);
  // Loop task: back to the default, then the callbacks if a value was stored.
  // false for an unknown key or a failed delete (no callback then).
  bool clear(const char* key);

  // Any task: hands checked changes over to loop(), all of them or none. A
  // true in isNull clears that key. false for an unknown key or a full queue.
  // loop() writes them in order; a write that fails there is logged and the
  // others still apply (NVS cannot commit several keys as one).
  bool queue(const char* const* keys, const String* values, const bool* isNull, size_t n);

  // Loop task, after a value changed.
  void onChange(std::function<void(const char* key)> cb) { _onChange.push_back(std::move(cb)); }

 private:
  struct Change {
    const SettingDef* def;
    String value;
    bool clear;
  };

  void notify(const char* key);

  ConfigStore* _store = nullptr;
  SettingDef _defs[kMaxSettings];
  std::atomic<size_t> _count{0};  // raised after the copy: readers on other tasks never see half a definition
  SemaphoreHandle_t _mutex = nullptr;
  std::vector<std::vector<Change>> _queue;  // guarded by _mutex
  std::vector<std::function<void(const char*)>> _onChange;
};

}  // namespace espbase
