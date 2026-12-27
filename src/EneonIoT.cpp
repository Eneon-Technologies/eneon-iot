#include "EneonIoT.h"
#include "EneonJson.h"
#include "EneonRoots.h"

#include <WebSocketsClient.h>
#if defined(ESP32)
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#elif defined(ESP8266)
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>
#elif defined(ENEON_HOST_TEST)
#include <WiFi.h>
#else
#error "EneonIoT is for ESP32 and ESP8266. For other boards see docs/PROTOCOL.md: it is plain JSON."
#endif

static WebSocketsClient ws; // one connection per board

#if defined(ESP8266)
static BearSSL::X509List *roots() {
  static BearSSL::X509List list(ENEON_ROOT_CAS);
  return &list;
}
#endif

// ---- values from commands ----------------------------------------------------

bool EneonValue::toBool() const {
  if (json_ == "true") return true;
  if (json_ == "false" || isNull()) return false;
  String t = toString();
  return t == "true" || t == "on" || t == "1" || t.toFloat() != 0;
}

float EneonValue::toFloat() const {
  if (json_ == "true") return 1;
  return toString().toFloat();
}

String EneonValue::toString() const { return EneonJson::text(json_); }

String EneonIoT::quote(const String &text) {
  String out = "\"";
  out.reserve(text.length() + 8);
  for (unsigned i = 0; i < text.length(); i++) {
    char c = text[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c < 0x20) {
      char b[8];
      snprintf(b, sizeof b, "\\u%04x", c);
      out += b;
    } else {
      out += c;
    }
  }
  out += '"';
  return out;
}

// ---- the page ------------------------------------------------------------------

void EneonIoT::add(const char *key, const char *label, const char *type, const String &more, std::function<void(const EneonValue &)> run, bool keeps) {
  Widget w;
  w.key = key;
  w.type = keeps ? 'k' : ' ';
  w.run = run;
  w.json = String("{\"key\":") + quote(key) + ",\"type\":\"" + type + "\"";
  if (label && *label) w.json += ",\"label\":" + quote(label);
  if (group_.length()) w.json += ",\"group\":" + quote(group_);
  w.json += more; // without the closing brace: confirm() may add to it
  for (auto &o : widgets_) {
    if (o.key == w.key) {
      o = w;
      return;
    }
  }
  widgets_.push_back(w);
}

static String range(float min, float max) { return ",\"min\":" + String(min, 3) + ",\"max\":" + String(max, 3); }

void EneonIoT::group(const char *name) { group_ = name; }
void EneonIoT::confirm() {
  if (!widgets_.empty()) widgets_.back().json += ",\"confirm\":true";
}

void EneonIoT::value(const char *key, const char *label, const char *unit) {
  add(key, label, "value", *unit ? ",\"unit\":" + quote(unit) : String(""), nullptr, false);
}
void EneonIoT::gauge(const char *key, const char *label, const char *unit, float min, float max) {
  add(key, label, "gauge", ",\"unit\":" + quote(unit) + range(min, max), nullptr, false);
}
void EneonIoT::light(const char *key, const char *label) { add(key, label, "light", "", nullptr, false); }

void EneonIoT::onButton(const char *key, const char *label, std::function<void()> f) {
  add(key, label, "button", "", [f](const EneonValue &) { f(); }, false);
}
void EneonIoT::onSwitch(const char *key, const char *label, std::function<void(bool)> f) {
  add(key, label, "switch", "", [f](const EneonValue &v) { f(v.toBool()); }, true);
}
void EneonIoT::onSlider(const char *key, const char *label, float min, float max, std::function<void(float)> f, float step) {
  add(key, label, "slider", range(min, max) + ",\"step\":" + String(step, 3), [f, min, max](const EneonValue &v) {
    float x = v.toFloat();
    f(x < min ? min : x > max ? max : x); // never outside, whatever was sent
  }, true);
}
void EneonIoT::onNumber(const char *key, const char *label, std::function<void(float)> f) {
  add(key, label, "number", "", [f](const EneonValue &v) { f(v.toFloat()); }, true);
}
void EneonIoT::onText(const char *key, const char *label, std::function<void(const String &)> f) {
  add(key, label, "text", "", [f](const EneonValue &v) { f(v.toString()); }, true);
}
void EneonIoT::onSelect(const char *key, const char *label, std::initializer_list<const char *> options, std::function<void(const String &)> f) {
  String list = ",\"options\":[";
  std::vector<String> all;
  for (const char *o : options) {
    if (!all.empty()) list += ",";
    list += quote(o);
    all.push_back(o);
  }
  add(key, label, "select", list + "]", [this, f, all](const EneonValue &v) {
    String s = v.toString();
    for (auto &o : all) {
      if (o == s) {
        f(s);
        return;
      }
    }
    fail("unknown choice: " + s);
  }, true);
}
void EneonIoT::onColor(const char *key, const char *label, std::function<void(uint8_t, uint8_t, uint8_t)> f) {
  add(key, label, "color", "", [f](const EneonValue &v) {
    String s = v.toString(); // "#rrggbb"
    long c = strtol(s.c_str() + (s.startsWith("#") ? 1 : 0), nullptr, 16);
    f(c >> 16 & 255, c >> 8 & 255, c & 255);
  }, true);
}
void EneonIoT::camera(const char *key, const char *label, std::function<void()> take, float fps) {
  add(key, label, "camera", "", nullptr, false);
  take_ = take;
  frameMs_ = fps > 0 ? (uint32_t)(1000 / fps) : 1000;
}

// ---- sending -------------------------------------------------------------------

void EneonIoT::number(const char *key, double v, int decimals) {
  if (isnan(v) || isinf(v)) return; // a sensor that did not answer
  put(key, String(v, (unsigned)decimals));
}

void EneonIoT::put(const char *key, const String &json) {
  for (auto &v : values_) {
    if (v.key == key) {
      v.json = json;
      v.pending = true;
      return;
    }
  }
  Value v;
  v.key = key;
  v.json = json;
  v.pending = true;
  values_.push_back(v);
}

// values gives what is to be sent, up to about limit bytes at once.
String EneonIoT::values(bool all, size_t limit) {
  String out;
  for (auto &v : values_) {
    if (!(v.pending || all) || (out.length() && out.length() + v.json.length() > limit)) continue;
    out += out.length() ? "," : "{";
    out += quote(v.key) + ":" + v.json;
    v.pending = false;
  }
  return out.length() ? out + "}" : out;
}

void EneonIoT::say(const String &text, const char *level) {
  if (messages_.size() >= 10) messages_.erase(messages_.begin()); // the oldest, after long without a connection
  messages_.push_back("\"text\":" + quote(text) + ",\"level\":\"" + level + "\"}");
}

bool EneonIoT::picture(const uint8_t *jpeg, size_t length) {
  if (!online_ || !length) return false;
  return ws.sendBIN(jpeg, length);
}

void EneonIoT::log(const String &text) {
  if (debug_) debug_->println("[eneon] " + text);
}

String EneonIoT::hello(bool withType) const {
  String board = board_;
  if (!board.length()) {
#if defined(ESP32)
    board = ESP.getChipModel();
#elif defined(ESP8266)
    board = "ESP8266";
#else
    board = "test";
#endif
  }
  String out = withType ? "{\"type\":\"hello\"," : "{";
  out.reserve(200 + widgets_.size() * 100);
  out += "\"board\":" + quote(board) + ",\"firmware\":" + quote(firmware_) + ",\"library\":\"EneonIoT " ENEON_IOT_VERSION "\",\"ping\":true,\"widgets\":[";
  for (size_t i = 0; i < widgets_.size(); i++) {
    if (i) out += ",";
    out += widgets_[i].json + "}";
  }
  return out + "]}";
}

// ---- connecting ------------------------------------------------------------------

void EneonIoT::server(const char *address) {
  host_ = address;
  secure_ = !host_.startsWith("http://");
  int from = host_.indexOf("://");
  if (from >= 0) host_ = host_.substring(from + 3);
  int slash = host_.indexOf('/');
  if (slash >= 0) host_ = host_.substring(0, slash);
  port_ = secure_ ? 443 : 80;
  int colon = host_.indexOf(':');
  if (colon >= 0) {
    port_ = host_.substring(colon + 1).toInt();
    host_ = host_.substring(0, colon);
  }
}

void EneonIoT::begin(const char *wifi, const char *password, const char *token, const char *address) {
  addWiFi(wifi, password);
  begin(token, address);
}

void EneonIoT::begin(const char *token, const char *address) {
  token_ = token;
  token_.trim();
  auth_ = "Authorization: Bearer " + token_;
  server(address);
#if defined(ESP8266)
  configTime(0, 0, "pool.ntp.org", "time.google.com"); // needed to check the relay's certificate
#endif
  if (!networks_.empty() && !joining_) join(0);
}

void EneonIoT::addWiFi(const char *name, const char *password) {
  if (!name || !*name) return;
  Network n;
  n.name = name;
  n.password = password ? password : "";
  networks_.push_back(n);
}

void EneonIoT::use(std::function<bool()> isUp, const void *net) {
  up_ = net == (const void *)&WiFi ? std::function<bool()>() : isUp; // the Wi-Fi is looked after, see network()
}

// ---- the Wi-Fi -----------------------------------------------------------------------

static const uint32_t JOIN_MS = 15000;       // so long a network has to let us in
static const uint32_t NOT_THERE_MS = 6000;   // so long until "not found" counts: before, it can be about the last one
static const uint32_t SETTLE_MS = 500;       // so long the state can still be that of the last one
static const uint32_t MAX_RELAY_MS = 600000; // at most so long on a network without internet

void EneonIoT::join(size_t i) {
  if (!joining_) {
    joining_ = true;
    WiFi.persistent(false); // the flash wears out with every write
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false); // network() does that: both at once get in each other's way
  } else {
    WiFi.disconnect();
  }
  network_ = i % networks_.size();
  joined_ = false;
  joinAt_ = millis();
  const Network &n = networks_[network_];
  log("joining Wi-Fi " + n.name);
  WiFi.begin(n.name.c_str(), n.password.length() ? n.password.c_str() : nullptr);
}

// network says whether there is a connection to the network, and sees to it
// that there is one again. It never waits.
bool EneonIoT::network() {
  if (up_) return up_();
  uint32_t now = millis();
  int status = WiFi.status();
  bool on = status == WL_CONNECTED;
  if (networks_.empty()) { // the program's own Wi-Fi: only a push when it stays away
    if (on) {
      joined_ = true;
      lastWiFi_ = now;
    } else if (joined_ && now - lastWiFi_ > 20000) {
      lastWiFi_ = now;
      log("the Wi-Fi is still gone, joining it again");
      WiFi.reconnect();
    }
    return on;
  }
  if (!joining_) return false; // before begin()
  const String &name = networks_[network_].name;
  if (joined_ && !on) {
    log("Wi-Fi " + name + " lost");
    join(network_); // often it is back at once
    return false;
  }
  if (now - joinAt_ < SETTLE_MS) return false;
  if (!on) {
    bool refused = status == WL_NO_SSID_AVAIL || status == WL_CONNECT_FAILED;
    if (now - joinAt_ > (refused ? NOT_THERE_MS : JOIN_MS)) {
      log("cannot join Wi-Fi " + name + (status == WL_NO_SSID_AVAIL ? ": not found" : status == WL_CONNECT_FAILED ? ": is the password right?" : ""));
      join(network_ + 1);
    }
    return false;
  }
  if (!joined_) {
    joined_ = true;
    relayAt_ = now;
    log("Wi-Fi " + name + " joined");
  }
  if (online_) {
    relayAt_ = now;
    relayWait_ = 60000;
  } else if (networks_.size() > 1 && now - relayAt_ > relayWait_) {
    // It may have no internet. When no network gets there, it is not the
    // Wi-Fi: stay longer each time.
    relayWait_ = relayWait_ * 2 > MAX_RELAY_MS ? MAX_RELAY_MS : relayWait_ * 2;
    log("no connection to the dashboard through Wi-Fi " + name + ", trying the next one");
    join(network_ + 1);
    return false;
  }
  return true;
}

// ready: there is a network, and what else a connection needs.
bool EneonIoT::ready() {
  if (!network()) return false;
#if defined(ESP8266)
  return ::time(nullptr) > 1600000000;
#else
  return true;
#endif
}

void EneonIoT::connect() {
  started_ = true;
  ws.onEvent([this](WStype_t type, uint8_t *payload, size_t length) {
    switch (type) {
      case WStype_CONNECTED: {
        online_ = true;
        failures_ = 0;
        ws.setReconnectInterval(3000);
        log("connected to " + host_);
        String h = hello(true);
        ws.sendTXT(h);
        for (auto &v : values_) v.pending = true;
        lastSend_ = millis() - 1000;
        break;
      }
      case WStype_DISCONNECTED:
        if (online_) log("connection lost, trying again");
        online_ = watched_ = false;
        // More slowly when it keeps being refused.
        if (++failures_ == 4) log("still not connected: is the device token right, and the device not removed?");
        ws.setReconnectInterval(failures_ > 10 ? 30000 : failures_ > 3 ? 15000 : 3000);
        break;
      case WStype_TEXT:
        received((const char *)payload, length);
        break;
      default:
        break;
    }
  });
  static const char path[] = "/_eneon/ws/iot";
  // HTTPS with the relay's certificate checked: the token goes to nobody else.
  if (!secure_) {
    ws.begin(host_.c_str(), port_, path, "");
  } else {
#if defined(ESP8266)
    ws.beginSslWithCA(host_.c_str(), port_, path, roots(), "");
#elif defined(ESP32)
    ws.beginSslWithCA(host_.c_str(), port_, path, ENEON_ROOT_CAS, "");
#endif
  }
  ws.setExtraHeaders(auth_.c_str());
  ws.enableHeartbeat(10000, 5000, 2); // a connection that is dead is given up after about 20 seconds
  ws.setReconnectInterval(0);         // the first time at once
  ws.loop();
  ws.setReconnectInterval(3000);
}

void EneonIoT::loop() {
  if (!token_.length()) return;
  if (!ready()) {
    if (linkUp_) { // what was open is of no use any more: do not wait until that is noticed
      linkUp_ = false;
      if (started_) ws.disconnect();
      online_ = watched_ = false;
    }
    return;
  }
  if (!linkUp_) {
    linkUp_ = true;
    failures_ = 0;
    if (started_) ws.setReconnectInterval(500);
  }
  if (!started_) connect();
  ws.loop();
  uint32_t now = millis();
  if (!online_) return;

  if (now - lastSend_ >= 100) {
    lastSend_ = now;
    String v = values(false, 1500);
    if (v.length()) {
      v = "{\"type\":\"data\",\"values\":" + v + "}";
      ws.sendTXT(v);
    }
    if (!messages_.empty()) {
      String m = "{\"type\":\"message\"," + messages_.front();
      messages_.erase(messages_.begin());
      ws.sendTXT(m);
    }
  }
  if (watched_ && take_ && now - lastFrame_ >= frameMs_) {
    lastFrame_ = now;
    take_();
  }
}

void EneonIoT::received(const char *text, size_t length) {
  String type = EneonJson::text(EneonJson::find(text, length, "type"));
  if (type == "command") {
    String id = EneonJson::find(text, length, "id");
    bool ok = command(text, length);
    String r = "{\"type\":\"result\",\"id\":" + (id.length() ? id : String("\"\"")) + ",\"ok\":" + (ok ? "true" : "false") + ",\"text\":" + quote(answer_) + "}";
    ws.sendTXT(r);
    lastSend_ = millis() - 1000; // the new value goes along at once
  } else if (type == "ping") { // is this program still running? A proxy on the way cannot answer that
    String r = "{\"type\":\"pong\"}";
    ws.sendTXT(r);
  } else if (type == "watch") {
    watched_ = EneonJson::find(text, length, "on") == "true";
    lastFrame_ = millis() - frameMs_;
    log(watched_ ? "someone looks at the camera" : "nobody looks at the camera");
  } else if (type == "welcome") {
    timeAt_ = strtoul(EneonJson::find(text, length, "time").c_str(), nullptr, 10);
    timeMs_ = millis();
  } else if (type == "error") {
    log("the relay says: " + EneonJson::text(EneonJson::find(text, length, "text")));
  }
}

// command runs what someone pressed. A control keeps the value it was set
// to, so the page shows it; when that failed, the page gets the old one back.
bool EneonIoT::command(const char *text, size_t length) {
  String key = EneonJson::text(EneonJson::find(text, length, "key"));
  EneonValue v(EneonJson::find(text, length, "value"));
  failed_ = false;
  answer_ = "";
  log("command " + key + " " + v.json());
  for (size_t i = 0; i < widgets_.size(); i++) {
    if (widgets_[i].key != key || !widgets_[i].run) continue;
    auto run = widgets_[i].run; // the handler may add widgets
    bool keeps = widgets_[i].type == 'k';
    String before;
    for (auto &x : values_) {
      if (x.key == key) before = x.json;
    }
    if (keeps && !v.isNull()) put(key.c_str(), v.json()); // first: the handler may set() what it really did
    run(v);
    if (failed_ && keeps && before.length()) put(key.c_str(), before);
    return !failed_;
  }
  if (any_) {
    any_(key, v);
    return !failed_;
  }
  answer_ = "the board's program has nothing for \"" + key + "\"";
  return false;
}

// ---- boards that sleep -------------------------------------------------------------

bool EneonIoT::report(uint32_t timeoutMs) {
  uint32_t from = millis();
  while (!ready()) {
    if (millis() - from > timeoutMs) {
      log("no Wi-Fi");
      return false;
    }
    delay(50);
  }
#if defined(ENEON_HOST_TEST)
  return false;
#else
  String body = "{\"hello\":" + hello(false);
  String v = values(true, 8000);
  if (v.length()) body += ",\"values\":" + v;
  if (!messages_.empty()) {
    body += ",\"messages\":[";
    for (size_t i = 0; i < messages_.size(); i++) body += (i ? ",{" : "{") + messages_[i];
    body += "]";
  }
  body += "}";

  WiFiClientSecure tls;
  WiFiClient plain;
  HTTPClient http;
  if (secure_) {
#if defined(ESP8266)
    tls.setTrustAnchors(roots());
#else
    tls.setCACert(ENEON_ROOT_CAS);
#endif
  }
  String url = String(secure_ ? "https://" : "http://") + host_ + ":" + String(port_) + "/_eneon/iot/data";
  http.setTimeout(10000);
  if (!http.begin(secure_ ? (WiFiClient &)tls : plain, url)) return false;
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", "Bearer " + token_);
  int code = http.POST(body);
  String reply = code > 0 ? http.getString() : String("");
  http.end();
  if (code != 200) {
    log("the report was not taken: " + String(code) + " " + reply);
    return false;
  }
  messages_.clear();
  timeAt_ = strtoul(EneonJson::find(reply.c_str(), reply.length(), "time").c_str(), nullptr, 10);
  timeMs_ = millis();
  String error = EneonJson::text(EneonJson::find(reply.c_str(), reply.length(), "error"));
  if (error.length()) log("the relay says: " + error);
  String list = EneonJson::find(reply.c_str(), reply.length(), "commands");
  const char *p = list.c_str(), *end = p + list.length();
  for (p++; p < end;) { // after the [
    p = EneonJson::space(p, end);
    if (p >= end || *p != '{') break;
    const char *next = EneonJson::skip(p, end);
    if (!next) break;
    command(p, next - p);
    p = EneonJson::space(next, end);
    if (p < end && *p == ',') p++;
  }
  return true;
#endif
}
