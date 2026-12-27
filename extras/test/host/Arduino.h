// The parts of Arduino that the library uses, for a PC. Only for the test.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#define PROGMEM
using std::isinf;
using std::isnan;
inline uint32_t skipped = 0; // the test turns the clock forward
inline uint32_t millis() {
  static auto t0 = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() + skipped;
}
inline void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
class String {
  std::string s;

public:
  String() {}
  String(const char *c) : s(c ? c : "") {}
  explicit String(int v) : s(std::to_string(v)) {}
  explicit String(long v) : s(std::to_string(v)) {}
  explicit String(unsigned v) : s(std::to_string(v)) {}
  String(float v, unsigned d) : String((double)v, d) {}
  String(double v, unsigned d) { char b[64]; snprintf(b, sizeof b, "%.*f", (int)d, v); s = b; }
  unsigned length() const { return s.size(); }
  void reserve(size_t n) { s.reserve(n); }
  const char *c_str() const { return s.c_str(); }
  char operator[](unsigned i) const { return i < s.size() ? s[i] : 0; }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(const char *o) { s += o; return *this; }
  String &operator+=(char o) { s += o; return *this; }
  bool operator==(const String &o) const { return s == o.s; }
  bool operator==(const char *o) const { return s == o; }
  bool operator!=(const String &o) const { return s != o.s; }
  bool startsWith(const char *p) const { return s.rfind(p, 0) == 0; }
  int indexOf(const char *p) const { auto i = s.find(p); return i == std::string::npos ? -1 : (int)i; }
  int indexOf(char p) const { auto i = s.find(p); return i == std::string::npos ? -1 : (int)i; }
  String substring(int a) const { return s.substr(a).c_str(); }
  String substring(int a, int b) const { return s.substr(a, b - a).c_str(); }
  long toInt() const { return atol(c_str()); }
  float toFloat() const { return atof(c_str()); }
  void trim() { while (!s.empty() && isspace((unsigned char)s.back())) s.pop_back(); while (!s.empty() && isspace((unsigned char)s[0])) s.erase(0, 1); }
  friend String operator+(String a, const String &b) { return a += b; }
  friend String operator+(String a, const char *b) { return a += b; }
  friend String operator+(const char *a, const String &b) { return String(a) += b; }
};
struct Print { void println(const String &s) { puts(s.c_str()); fflush(stdout); } };
