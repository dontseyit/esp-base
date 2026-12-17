// Host stand-ins for the Arduino core, enough for library sources to compile
// unchanged in `pio test -e native`. They do the least
// the tests need; nothing here is used on a device.
#pragma once

#define ESP32 1  // EspBaseConfig.h refuses any other chip family

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <string>
#include <type_traits>

#if defined(__GLIBC__) && (__GLIBC__ < 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 38))
inline size_t strlcpy(char* dst, const char* src, size_t size) {  // glibc has it from 2.38 on
  const size_t n = strlen(src);
  if (size > 0) {
    const size_t k = n < size - 1 ? n : size - 1;
    memcpy(dst, src, k);
    dst[k] = '\0';
  }
  return n;
}
#endif

inline uint32_t fakeMillis = 0;  // the tests move the clock
inline uint32_t millis() { return fakeMillis; }
inline uint32_t micros() { return fakeMillis * 1000; }

class String {
 public:
  String() = default;
  String(const char* s) : _s(s != nullptr ? s : "") {}
  template <typename T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
  explicit String(T v) : _s(std::to_string(v)) {}
  explicit String(char c) : _s(1, c) {}

  const char* c_str() const { return _s.c_str(); }
  size_t length() const { return _s.size(); }
  bool isEmpty() const { return _s.empty(); }
  bool equalsIgnoreCase(const String& o) const { return strcasecmp(c_str(), o.c_str()) == 0; }
  char operator[](size_t i) const { return i < _s.size() ? _s[i] : '\0'; }
  int indexOf(char c) const {
    const size_t p = _s.find(c);
    return p == std::string::npos ? -1 : static_cast<int>(p);
  }
  String substring(size_t from, size_t to = std::string::npos) const {
    String r;
    if (from < _s.size()) {
      r._s = _s.substr(from, to - from);
    }
    return r;
  }
  void trim() {
    while (!_s.empty() && isspace(static_cast<unsigned char>(_s.back()))) {
      _s.pop_back();
    }
    size_t n = 0;
    while (n < _s.size() && isspace(static_cast<unsigned char>(_s[n]))) {
      ++n;
    }
    _s.erase(0, n);
  }
  long toInt() const { return strtol(_s.c_str(), nullptr, 10); }
  void reserve(size_t n) { _s.reserve(n); }
  bool concat(const char* s) { _s += s; return true; }
  bool concat(const char* s, size_t n) { _s.append(s, n); return true; }
  // What ArduinoJson writes through.
  void clear() { _s.clear(); }
  void push_back(char c) { _s.push_back(c); }
  String& append(const char* s) { _s.append(s); return *this; }
  String& append(const char* s, size_t n) { _s.append(s, n); return *this; }

  bool operator==(const String& o) const { return _s == o._s; }
  bool operator==(const char* o) const { return _s == (o != nullptr ? o : ""); }
  bool operator!=(const String& o) const { return !(*this == o); }
  String& operator+=(const String& o) { _s += o._s; return *this; }
  String& operator+=(char c) { _s += c; return *this; }
  template <typename T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
  String& operator+=(T v) { _s += std::to_string(v); return *this; }
  friend String operator+(String a, const String& b) { return a += b; }

 private:
  std::string _s;
};

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; ++i) {
      write(p[i]);
    }
    return n;
  }
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    return n < 0 ? 0 : write(reinterpret_cast<const uint8_t*>(buf), std::min(static_cast<size_t>(n), sizeof(buf) - 1));
  }
  size_t print(const char* s) { return write(reinterpret_cast<const uint8_t*>(s), strlen(s)); }
  size_t print(const String& s) { return print(s.c_str()); }
  size_t println(const char* s = "") { return print(s) + print("\r\n"); }
  size_t println(const String& s) { return println(s.c_str()); }
};

class Stream : public Print {
 public:
  virtual int available() = 0;
  virtual int read() = 0;
};

class IPAddress {
 public:
  IPAddress() = default;
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : _a{a, b, c, d} {}
  String toString() const {
    char s[16];
    snprintf(s, sizeof(s), "%u.%u.%u.%u", _a[0], _a[1], _a[2], _a[3]);
    return String(s);
  }

 private:
  uint8_t _a[4] = {0, 0, 0, 0};
};
