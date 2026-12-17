#include "EspBase.h"

#include <esp_arduino_version.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <time.h>

#include "WebGuard.h"

namespace espbase {
namespace {
// Network slot (1..) of a sta*_ssid / sta*_pass key, 0 for any other key.
uint8_t slotOf(const char* key) {
  uint8_t slot = 0;
  bool isPass = false;
  return Keys::isSlotKey(key, slot, isPass) ? slot : 0;
}

// RFC 1123 label: the hostname becomes the DHCP and mDNS name and is matched against Host headers.
bool validHostname(const String& value) {
  const size_t n = value.length();
  if (n == 0 || n > 32 || value[0] == '-' || value[n - 1] == '-') {
    return false;
  }
  for (size_t i = 0; i < n; ++i) {
    if (!isalnum(static_cast<unsigned char>(value[i])) && value[i] != '-') {
      return false;
    }
  }
  return true;
}

const char* resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt wdt";
    case ESP_RST_TASK_WDT: return "task wdt";
    case ESP_RST_WDT: return "wdt";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO: return "sdio";
    default: return "other";
  }
}

// Local time as "YYYY-MM-DD HH:MM:SS"; empty (returns 0) until SNTP has set the clock.
size_t timeString(char* buf, size_t len) {
  const time_t now = time(nullptr);
  if (now < 1000000000) {  // 2001: the clock still counts from boot
    buf[0] = '\0';
    return 0;
  }
  struct tm tm;
  localtime_r(&now, &tm);
  return strftime(buf, len, "%Y-%m-%d %H:%M:%S", &tm);
}

void onTimeSynced(struct timeval*) {  // SNTP task
  char buf[24];
  timeString(buf, sizeof(buf));
  LOG_I("time: synced, %s", buf);
}
}  // namespace

bool EspBase::begin(const EspBaseConfig& cfg) {
  if (_begun) {
    return true;
  }
  const uint32_t t0 = millis();
  _cfg = cfg;

  Log.begin(_cfg.logBufferBytes, _cfg.logOutput);
  Log.setLevel(_cfg.logLevel);
  _store.begin(EspBaseKeys::Namespace);
  _settings.begin(_store);
  _status.begin();
  if (_store.has(EspBaseKeys::LogLevelKey)) {
    const uint8_t lvl = _store.getUChar(EspBaseKeys::LogLevelKey, static_cast<uint8_t>(_cfg.logLevel));
    if (lvl <= static_cast<uint8_t>(LogLevel::Debug)) {
      Log.setLevel(static_cast<LogLevel>(lvl));
    }
  }

  LOG_I("esp-base %s | %s rev %u, %d core(s) @ %lu MHz | fw %s built %s", ESPBASE_VERSION, ESP.getChipModel(), ESP.getChipRevision(),
        ChipInfo::cores(), static_cast<unsigned long>(ESP.getCpuFreqMHz()), _cfg.fwVersion, __DATE__);
  LOG_I("arduino %s, idf %s | flash %lu KB, heap %lu KB free, psram %lu KB", ESP_ARDUINO_VERSION_STR, ESP.getSdkVersion(),
        static_cast<unsigned long>(ESP.getFlashChipSize() / 1024), static_cast<unsigned long>(ESP.getFreeHeap() / 1024),
        static_cast<unsigned long>(ESP.getPsramSize() / 1024));

  if (_cfg.statusLedPin >= 0) {
    pinMode(_cfg.statusLedPin, OUTPUT);
    digitalWrite(_cfg.statusLedPin, _cfg.statusLedActiveLow ? HIGH : LOW);
  }

  _wifi.begin(_cfg, _store);
  registerBuiltins();
#ifndef ESPBASE_NO_WEB
  _web.attachSettings(_settings);
  _web.attachStatus(_status);
  _web.begin(*this, _store.getString(Keys::WebPass, _cfg.webPassword));
#endif
#ifndef ESPBASE_NO_OTA
  _ota.begin(_cfg, _wifi.hostname());
#ifndef ESPBASE_NO_WEB
  _ota.serveUploads(_web);
#endif
  _cfg.otaEnabled = _ota.enabled();
  _wifi.onConnected([this]() { _ota.onNetworkUp(_wifi.mdnsRunning()); });
  _wifi.onApStarted([this]() { _ota.onNetworkUp(_wifi.mdnsRunning()); });
#endif
  if (!_cfg.ntpServer.isEmpty()) {
    // configTzTime() restarts SNTP, so every (re)connect re-arms it; the sync itself is asynchronous.
    esp_sntp_set_time_sync_notification_cb(onTimeSynced);
    _wifi.onConnected([this]() { configTzTime(_cfg.timezone.c_str(), _cfg.ntpServer.c_str()); });
    LOG_I("time: ntp %s, tz %s", _cfg.ntpServer.c_str(), _cfg.timezone.c_str());
  }
#ifndef ESPBASE_NO_APPS
  _apps.attach(*this);
#endif

  _begun = true;
  LOG_I("esp-base: ready in %lu ms", static_cast<unsigned long>(millis() - t0));
  return true;
}

void EspBase::loop() {
  if (!_begun) {
    return;
  }
  _wifi.loop();
  _settings.loop();
#ifndef ESPBASE_NO_WEB
  _web.loop();
#endif
#ifndef ESPBASE_NO_APPS
  _apps.loop();
#endif
#ifndef ESPBASE_NO_OTA
  _ota.loop();
#endif
  updateStatusLed();
  if (_rebootAt != 0 && static_cast<int32_t>(millis() - _rebootAt) >= 0) {
    _rebootAt = 0;
    LOG_I("esp-base: rebooting");
    delay(100);  // one-off: let the serial sink drain before restart
    ESP.restart();
  }
}

void EspBase::reboot(uint32_t delayMs) {
#ifndef ESPBASE_NO_OTA
  _ota.keep();  // a requested restart is not a failed trial
#endif
  _rebootAt = millis() + (delayMs == 0 ? 1 : delayMs);
}

void EspBase::factoryReset() {
  LOG_W("esp-base: factory reset");
  _store.erase();
  reboot(500);
}

void EspBase::updateStatusLed() {
  if (_cfg.statusLedPin < 0) {
    return;
  }
  uint32_t period = 200, onMs = 100;  // connecting / reconnecting: fast blink
  switch (_wifi.state()) {
    case WifiState::StaConnected:
      period = 3000;  // short blink every 3 s
      onMs = 50;
      break;
    case WifiState::ApFallback:
    case WifiState::ApOnly:
      period = 1000;  // slow blink
      onMs = 500;
      break;
    case WifiState::Off:
      onMs = 0;  // dark
      break;
    default: break;
  }
  const bool on = (millis() % period) < onMs;
  if (on != _ledOn) {
    _ledOn = on;
    digitalWrite(_cfg.statusLedPin, (on != _cfg.statusLedActiveLow) ? HIGH : LOW);
  }
}

void EspBase::writeInfo(JsonObject o) {
  o["chip"] = ESP.getChipModel();
  o["target"] = ChipInfo::name();
  o["rev"] = ESP.getChipRevision();
  o["cores"] = ChipInfo::cores();
  o["cpuMhz"] = ESP.getCpuFreqMHz();
  o["flash"] = ESP.getFlashChipSize();
  JsonObject heap = o["heap"].to<JsonObject>();
  heap["free"] = ESP.getFreeHeap();
  heap["min"] = ESP.getMinFreeHeap();
  heap["maxAlloc"] = ESP.getMaxAllocHeap();
  heap["total"] = ESP.getHeapSize();
  if (ESP.getPsramSize() > 0) {
    JsonObject psram = o["psram"].to<JsonObject>();
    psram["size"] = ESP.getPsramSize();
    psram["free"] = ESP.getFreePsram();
  }
  JsonObject sketch = o["sketch"].to<JsonObject>();
  sketch["size"] = ESP.getSketchSize();
  sketch["free"] = ESP.getFreeSketchSpace();
  o["uptime"] = millis() / 1000;
  char now[24];
  timeString(now, sizeof(now));
  o["time"] = now;  // "" until synced
  o["hostname"] = _wifi.hostname();
  o["mac"] = _wifi.macAddress();
  _wifi.writeJson(o["wifi"].to<JsonObject>());
  o["fw"] = _cfg.fwVersion;
  o["build"] = __DATE__ " " __TIME__;
  o["lib"] = ESPBASE_VERSION;
  o["core"] = ESP_ARDUINO_VERSION_STR;
  o["idf"] = ESP.getSdkVersion();
  o["reset"] = resetReasonName(esp_reset_reason());
  const WifiState state = _wifi.state();
  if ((state == WifiState::ApFallback || state == WifiState::ApOnly) &&
      (_cfg.apLandingTab == "wifi" ||
       (_cfg.apLandingTab == "settings" && _settings.count() > 0) ||
       (_cfg.apLandingTab == "device" && !_status.empty()))) {
    o["landing"] = _cfg.apLandingTab;
  }
  if (!_cfg.appPage.isEmpty() && WebGuard::appPath(_cfg.appPage.c_str())) {
    JsonObject app = o["app"].to<JsonObject>();
    app["path"] = _cfg.appPage;
    app["title"] = _cfg.appPageTitle.isEmpty() ? String("App") : _cfg.appPageTitle;
  }
#ifdef ESPBASE_NO_OTA
  o["ota"] = false;
#else
  o["ota"] = _cfg.otaEnabled;
#endif
#ifndef ESPBASE_NO_WEB
  o["ws"] = _web.clients();
#endif
  o["log"] = LogClass::levelName(Log.level());
}

void EspBase::registerBuiltins() {
  _console.addCommand(
      "settings",
      [this](const CmdArgs&, Print& out) {
        if (_settings.count() == 0) {
          out.println("the project defines no settings");
        }
        for (size_t i = 0; i < _settings.count(); ++i) {
          showSetting(*_settings.at(i), out);
        }
      },
      "the project's own settings (change them with: config set <key> <value>)");

  _console.addCommand(
      "help", [this](const CmdArgs&, Print& out) { _console.printHelp(out); }, "list commands");

  _console.addCommand(
      "info",
      [this](const CmdArgs&, Print& out) {
        JsonDocument doc;
        writeInfo(doc.to<JsonObject>());
        serializeJsonPretty(doc, out);
        out.println();
      },
      "chip, memory, network and version summary (JSON, same as GET /api/info)");

  _console.addCommand(
      "heap",
      [](const CmdArgs&, Print& out) {
        out.printf("heap:  free %lu, min %lu, largest block %lu, total %lu\r\n", static_cast<unsigned long>(ESP.getFreeHeap()),
                   static_cast<unsigned long>(ESP.getMinFreeHeap()), static_cast<unsigned long>(ESP.getMaxAllocHeap()),
                   static_cast<unsigned long>(ESP.getHeapSize()));
        if (ESP.getPsramSize() > 0) {
          out.printf("psram: free %lu, total %lu\r\n", static_cast<unsigned long>(ESP.getFreePsram()),
                     static_cast<unsigned long>(ESP.getPsramSize()));
        }
      },
      "heap statistics");

  _console.addCommand(
      "time",
      [this](const CmdArgs&, Print& out) {
        char now[24];
        if (timeString(now, sizeof(now)) > 0) {
          out.printf("%s (%s)\r\n", now, _cfg.timezone.c_str());
        } else {
          out.println(_cfg.ntpServer.isEmpty() ? "time sync disabled (cfg.ntpServer is empty)" : "not synced yet (needs a station connection)");
        }
      },
      "local time from NTP");

  _console.addCommand(
      "reboot",
      [this](const CmdArgs&, Print& out) {
        out.println("rebooting");
        reboot(500);
      },
      "restart the device");

  _console.addCommand(
      "factory-reset",
      [this](const CmdArgs&, Print& out) {
        out.println("erasing stored settings and rebooting");
        factoryReset();
      },
      "erase WiFi credentials and settings, then reboot");

  _console.addCommand(
      "wifi", [this](const CmdArgs& a, Print& out) { wifiCommand(a, out); }, "wifi status|list|scan|set|add|remove|forget|reconnect|mode|on|off");

  _console.addCommand("config", [this](const CmdArgs& a, Print& out) { configCommand(a, out); }, "config list|get <key>|set <key> <value>");

  _console.addCommand(
      "log",
      [this](const CmdArgs& a, Print& out) {
        if (a.is(0, "level")) {
          if (!a.has(1)) {
            out.printf("log level: %s\r\n", LogClass::levelName(Log.level()));
            return;
          }
          String err;
          if (setConfig(*EspBaseKeys::find(EspBaseKeys::LogLevelKey), a[1], err)) {
            out.printf("log level set to %s (persisted)\r\n", LogClass::levelName(Log.level()));
          } else {
            out.println(err);
          }
        } else if (a.is(0, "dump")) {
          Log.dump(out);
        } else {
          out.println("usage: log level [e|w|i|d] | log dump");
        }
      },
      "log level [e|w|i|d] | log dump");
}

void EspBase::wifiCommand(const CmdArgs& a, Print& out) {
  if (!a.has(0) || a.is(0, "status")) {
    _wifi.printStatus(out);
  } else if (a.is(0, "list")) {
    _wifi.printNetworks(out);
  } else if (a.is(0, "scan")) {
    out.println(_wifi.startScan() ? "scan started, results appear in the log" : "scan not started (busy or already running)");
  } else if (a.is(0, "set")) {
    if (!a.has(1)) {
      out.println("usage: wifi set <ssid> [password]   (quote names with spaces; stores slot 1 and connects)");
    } else if (_wifi.setCredentials(a[1], a[2], 1)) {
      out.printf("slot 1 set to \"%s\", connecting\r\n", a[1].c_str());
    } else {
      out.println("rejected: ssid 1..32 chars, password empty or 8..63 chars");
    }
  } else if (a.is(0, "add")) {
    if (!a.has(1)) {
      out.printf("usage: wifi add <ssid> [password]   (stores in the first free of %u slots)\r\n", WifiManager::kMaxSlots);
      return;
    }
    const uint8_t slot = _wifi.addCredentials(a[1], a[2]);
    if (slot > 0) {
      out.printf("\"%s\" stored in slot %u\r\n", a[1].c_str(), slot);
    } else {
      out.printf("not stored: all %u slots in use, or ssid/password length invalid\r\n", WifiManager::kMaxSlots);
    }
  } else if (a.is(0, "remove")) {
    const long slot = a.toInt(1, 0);
    if (slot >= 1 && slot <= WifiManager::kMaxSlots && _wifi.removeCredentials(static_cast<uint8_t>(slot))) {
      out.printf("slot %ld removed\r\n", slot);
    } else {
      out.printf("usage: wifi remove <slot 1..%u>\r\n", WifiManager::kMaxSlots);
    }
  } else if (a.is(0, "forget")) {
    _wifi.forgetCredentials();
    out.println("all stored networks removed, switching to AP mode");
  } else if (a.is(0, "reconnect")) {
    const long slot = a.toInt(1, 0);
    _wifi.reconnect(static_cast<uint8_t>(slot > 0 && slot <= WifiManager::kMaxSlots ? slot : 0));
    out.println("reconnecting");
  } else if (a.is(0, "mode")) {
    String err;
    if (!a.has(1)) {
      out.printf("wifi mode: %s   (sta = station with AP fallback, ap = AP only, apsta = AP always on)\r\n",
                 WifiManager::modeName(_wifi.settings().mode));
    } else if (_wifi.applySetting(Keys::WifiModeKey, a[1], err)) {
      out.printf("wifi mode set to %s\r\n", a[1].c_str());
    } else {
      out.println(err);
    }
  } else if (a.is(0, "off")) {
    // Over the network this is the last thing the console hears: say so first.
    out.println("radio off until \"wifi on\" (serial) or a reboot; this console goes with it");
    _wifi.setEnabled(false);
  } else if (a.is(0, "on")) {
    _wifi.setEnabled(true);
    out.println("radio on");
  } else {
    out.println("usage: wifi status|list|scan|set <ssid> [pass]|add <ssid> [pass]|remove <slot>|forget|reconnect [slot]|mode [sta|ap|apsta]|on|off");
  }
}

void EspBase::showConfigKey(const EspBaseKeys::Def& def, bool skipUnset, Print& out) {
  using EspBaseKeys::Type;
  const char* key = def.key;
  if (!_store.has(key)) {
    if (!skipUnset) {
      out.printf("  %-14s (unset)\r\n", key);
    }
  } else if (def.type == Type::Level) {
    out.printf("  %-14s %s\r\n", key, LogClass::levelName(static_cast<LogLevel>(_store.getUChar(key))));
  } else if (def.type == Type::Ms) {
    out.printf("  %-14s %ld ms\r\n", key, static_cast<long>(_store.getInt(key)));
  } else if (def.type == Type::Secret) {
    out.printf("  %-14s ******** (%u chars)\r\n", key, static_cast<unsigned>(_store.getString(key).length()));
  } else {
    out.printf("  %-14s %s\r\n", key, _store.getString(key).c_str());
  }
}

// "config set" of a library key. The module that owns the key checks, stores
// and applies the value; EspBase owns the rest.
bool EspBase::setConfig(const EspBaseKeys::Def& def, const String& value, String& err) {
  using EspBaseKeys::Owner;
  using EspBaseKeys::Type;
  if (def.owner == Owner::Wifi) {
    return _wifi.applySetting(def.key, value, err);
  }
#ifndef ESPBASE_NO_APPS
  if (def.owner == Owner::Apps) {
    return _apps.applySetting(def.key, value, err);
  }
#endif
  bool ok = false;
  if (def.type == Type::Level) {
    LogLevel lvl;
    if (!LogClass::parseLevel(value.c_str(), lvl)) {
      err = String(def.key) + " must be one of e w i d";
      return false;
    }
    Log.setLevel(lvl);
    ok = _store.setUChar(def.key, static_cast<uint8_t>(lvl));
  } else if (def.type == Type::Secret) {
    if (!EspBaseKeys::validPassword(value.length())) {
      err = String(def.key) + " must be empty or 8..63 chars";
      return false;
    }
    ok = _store.setString(def.key, value);
  } else if (def.type == Type::Text) {
    if (strcmp(def.key, EspBaseKeys::Hostname) == 0 && !validHostname(value)) {
      err = "hostname must be 1..32 letters, digits or '-', not starting or ending with '-'";
      return false;
    }
    ok = _store.setString(def.key, value);
  } else {
    err = String(def.key) + ": EspBase has no check for this type";  // a range belongs to the module that owns it
    return false;
  }
  if (!ok) {
    err = "write failed";
  }
  return ok;
}

// One line for a project setting. A Secret never shows its value.
void EspBase::showSetting(const SettingDef& def, Print& out) {
  if (def.kind == SettingKind::Secret) {
    out.printf("  %-14s %s\r\n", def.key, _settings.isSet(def.key) ? "(set)" : "(not set)");
  } else {
    out.printf("  %-14s %s\r\n", def.key, _settings.get(def.key).c_str());
  }
}

void EspBase::configCommand(const CmdArgs& a, Print& out) {
  if (!a.has(0) || a.is(0, "list")) {
    for (const EspBaseKeys::Def* d = EspBaseKeys::Defs; d->key != nullptr; ++d) {
      showConfigKey(*d, slotOf(d->key) > 1, out);  // unset backup slots are noise
    }
    for (size_t i = 0; i < _settings.count(); ++i) {
      showSetting(*_settings.at(i), out);
    }
    out.printf("  (namespace \"%s\", %u free entries)\r\n", _store.ns(), static_cast<unsigned>(_store.freeEntries()));
    return;
  }
  if (!(a.is(0, "get") || a.is(0, "set")) || !a.has(1)) {
    out.println("usage: config list | config get <key> | config set <key> <value>");
    return;
  }
  if (a.is(0, "set") && a.has(3)) {  // else every word after the first would be dropped
    out.println("one value only: quote one with spaces, config set <key> \"<value>\"");
    return;
  }
  const String& key = a[1];
  if (const SettingDef* def = _settings.find(key.c_str())) {  // a project setting
    if (a.is(0, "get")) {
      showSetting(*def, out);
    } else if (a[2].isEmpty()) {
      out.printf(_settings.clear(def->key) ? "%s cleared\r\n" : "%s: clear failed\r\n", def->key);
    } else {
      String err;
      if (_settings.set(def->key, a[2], err)) {
        out.printf("%s saved\r\n", def->key);
      } else {
        out.println(err);
      }
    }
    return;
  }
  const EspBaseKeys::Def* entry = EspBaseKeys::find(key.c_str());
  if (entry == nullptr) {
    out.println("unknown key (see: config list)");
    return;
  }
  if (a.is(0, "get")) {
    showConfigKey(*entry, false, out);
    return;
  }
  String err;
  if (!setConfig(*entry, a[2], err)) {
    out.println(err);
  } else if (entry->atReboot) {
    out.printf("%s saved (takes effect after reboot)\r\n", entry->key);
  } else {
    out.printf("%s saved%s\r\n", entry->key, slotOf(entry->key) > 0 ? " (use \"wifi reconnect\" or \"wifi set\" to connect now)" : "");
  }
}

}  // namespace espbase
