// The little JSON this library has to read: objects and lists whose parts
// are found without copying the text or using a JSON library.
#pragma once
#include <Arduino.h>

namespace EneonJson {

inline const char *space(const char *p, const char *end) {
  while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
  return p;
}

// skip gives the place after the value at p, or nullptr if it is broken.
inline const char *skip(const char *p, const char *end) {
  p = space(p, end);
  if (p >= end) return nullptr;
  if (*p == '"') {
    for (p++; p < end; p++) {
      if (*p == '\\') p++;
      else if (*p == '"') return p + 1;
    }
    return nullptr;
  }
  if (*p == '{' || *p == '[') {
    int depth = 0;
    while (p < end) {
      if (*p == '"') {
        p = skip(p, end);
        if (!p) return nullptr;
        continue;
      }
      if (*p == '{' || *p == '[') depth++;
      if (*p == '}' || *p == ']') {
        if (--depth == 0) return p + 1;
      }
      p++;
    }
    return nullptr;
  }
  const char *from = p;
  while (p < end && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') p++;
  return p > from ? p : nullptr;
}

inline String slice(const char *from, const char *to) {
  String s;
  s.reserve(to - from);
  for (; from < to; from++) s += *from;
  return s;
}

// find gives the value of a key in the object at text, as JSON ("" if absent).
inline String find(const char *text, size_t length, const char *key) {
  const char *end = text + length, *p = space(text, end);
  if (p >= end || *p != '{') return "";
  p++;
  while (true) {
    p = space(p, end);
    if (p >= end || *p != '"') return "";
    const char *k = p + 1;
    p = skip(p, end);
    if (!p) return "";
    size_t n = p - 1 - k;
    p = space(p, end);
    if (p >= end || *p != ':') return "";
    const char *v = space(p + 1, end);
    p = skip(v, end);
    if (!p) return "";
    if (n == strlen(key) && memcmp(k, key, n) == 0) return slice(v, p);
    p = space(p, end);
    if (p >= end || *p != ',') return "";
    p++;
  }
}

inline void utf8(String &out, uint32_t c) {
  if (c < 0x80) out += (char)c;
  else if (c < 0x800) { out += (char)(0xC0 | c >> 6); out += (char)(0x80 | (c & 63)); }
  else if (c < 0x10000) { out += (char)(0xE0 | c >> 12); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
  else { out += (char)(0xF0 | c >> 18); out += (char)(0x80 | (c >> 12 & 63)); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
}

inline uint32_t hex4(const String &s, unsigned i) {
  uint32_t v = 0;
  for (unsigned k = i; k < i + 4; k++) {
    char c = k < s.length() ? s[k] : '0';
    v = v << 4 | (c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0');
  }
  return v;
}

// text turns a JSON string into what it says; other values stay as they are.
inline String text(const String &json) {
  if (json.length() < 2 || json[0] != '"') return json == "null" ? String("") : json;
  String out;
  out.reserve(json.length());
  for (unsigned i = 1; i + 1 < json.length(); i++) {
    char c = json[i];
    if (c != '\\') { out += c; continue; }
    switch (c = json[++i]) {
      case 'n': out += '\n'; break;
      case 't': out += '\t'; break;
      case 'r': out += '\r'; break;
      case 'b': out += '\b'; break;
      case 'f': out += '\f'; break;
      case 'u': {
        uint32_t u = hex4(json, i + 1);
        i += 4;
        if (u >= 0xD800 && u < 0xDC00 && i + 6 < json.length() && json[i + 1] == '\\' && json[i + 2] == 'u') {
          u = 0x10000 + ((u - 0xD800) << 10) + (hex4(json, i + 3) - 0xDC00);
          i += 6;
        }
        utf8(out, u);
        break;
      }
      default: out += c;
    }
  }
  return out;
}

} // namespace EneonJson
