// EneonIoT: your ESP32 or ESP8266 on the Eneon Tunnels dashboard.
//
// Say what your board measures and what can be pressed, then set() values
// from your own program. The page on the dashboard builds itself.
//
//   #include <EneonIoT.h>
//   EneonIoT eneon;
//
//   void setup() {
//     eneon.gauge("temp", "Temperature", "°C", 0, 50);
//     eneon.onSwitch("lamp", "Lamp", [](bool on) { digitalWrite(2, on); });
//     eneon.begin("wifi name", "wifi password", "device token");
//   }
//   void loop() {
//     eneon.loop();
//     static EneonTimer t(5000);
//     if (t.ready()) eneon.set("temp", readTemperature());
//   }
//
// Every function, with examples:
// https://github.com/Eneon-Technologies/eneon-iot/blob/master/docs/REFERENCE.md
//
// MIT license. https://tunnels.eneontechnologies.com
#pragma once

#include <Arduino.h>
#include <functional>
#include <type_traits>
#include <vector>

#define ENEON_IOT_VERSION "1.1.1"
#define ENEON_IOT_SERVER "tunnels.eneontechnologies.com"

// EneonTimer is ready() once every so many milliseconds, and at the start.
class EneonTimer {
public:
  explicit EneonTimer(uint32_t ms) : ms_(ms) {}
  bool ready() {
    uint32_t now = millis();
    if (ran_ && now - last_ < ms_) return false;
    ran_ = true;
    last_ = now;
    return true;
  }

private:
  uint32_t ms_, last_ = 0;
  bool ran_ = false;
};

// EneonValue is what came with a command: a number, true/false, text or nothing.
class EneonValue {
public:
  explicit EneonValue(const String &json) : json_(json) {}
  bool isNull() const { return json_.length() == 0 || json_ == "null"; }
  bool toBool() const;
  float toFloat() const;
  long toInt() const { return lroundf(toFloat()); }
  String toString() const;
  const String &json() const { return json_; }

private:
  String json_;
};

// EneonWiFi is one Wi-Fi network, for a list of them in begin().
struct EneonWiFi {
  const char *name;
  const char *password; // "" for a network without one
};

class EneonIoT {
public:
  // ---- what is on the page: call these in setup(), before begin() ----
  // key: up to 40 letters, digits, _ and -. It is the name in set().

  void value(const char *key, const char *label = "", const char *unit = "");            // a number or text
  void gauge(const char *key, const char *label, const char *unit, float min, float max); // a number on a scale
  void light(const char *key, const char *label = "");                                   // on or off

  void onButton(const char *key, const char *label, std::function<void()> pressed);
  void onSwitch(const char *key, const char *label, std::function<void(bool)> changed);
  void onSlider(const char *key, const char *label, float min, float max, std::function<void(float)> changed, float step = 1);
  void onNumber(const char *key, const char *label, std::function<void(float)> entered);
  void onText(const char *key, const char *label, std::function<void(const String &)> entered);
  void onSelect(const char *key, const char *label, std::initializer_list<const char *> options, std::function<void(const String &)> chosen);
  void onColor(const char *key, const char *label, std::function<void(uint8_t r, uint8_t g, uint8_t b)> chosen);

  // A camera: take is called to send one picture(), up to fps times a
  // second, only while someone looks at it.
  void camera(const char *key, const char *label, std::function<void()> take, float fps = 10);

  void group(const char *name); // what follows is shown together under this name
  void confirm();               // the control before asks "are you sure?" first

  // For controls that you add on the dashboard and not here.
  void onCommand(std::function<void(const String &key, const EneonValue &value)> any) { any_ = any; }

  void name(const char *board, const char *firmware = "") { board_ = board; firmware_ = firmware; } // optional

  // ---- connecting ----
  // The library joins the Wi-Fi, and joins it again whenever it was lost.
  void begin(const char *wifi, const char *password, const char *token, const char *server = ENEON_IOT_SERVER);

  // Several networks: the first that works is used, and the next one when it
  // is gone or has no internet.
  //   const EneonWiFi networks[] = {{"home", "password"}, {"phone", "password"}};
  //   eneon.begin(networks, "device token");
  template <size_t N>
  void begin(const EneonWiFi (&networks)[N], const char *token, const char *server = ENEON_IOT_SERVER) {
    for (const EneonWiFi &w : networks) addWiFi(w.name, w.password);
    begin(token, server);
  }
  void addWiFi(const char *name, const char *password = ""); // one more network, e.g. from your settings

  // Your program makes the connection itself, before or after this. Say
  // which one it is, or nothing for the board's Wi-Fi.
  void begin(const char *token, const char *server = ENEON_IOT_SERVER);
  //   eneon.begin(WiFi, "device token");   or ETH, on an ESP32 with a cable
  template <typename Net>
  auto begin(Net &net, const char *token, const char *server = ENEON_IOT_SERVER) -> decltype((void)net.isConnected()) {
    use([&net] { return (bool)net.isConnected(); }, &net);
    begin(token, server);
  }
  template <typename Net>
  auto begin(Net &net, const char *token, const char *server = ENEON_IOT_SERVER) -> decltype((void)net.hasIP()) {
    use([&net] { return (bool)net.hasIP(); }, &net);
    begin(token, server);
  }
  //   eneon.begin([] { return modemIsUp(); }, "device token");   anything else
  void begin(std::function<bool()> isUp, const char *token, const char *server = ENEON_IOT_SERVER) {
    use(isUp, nullptr);
    begin(token, server);
  }

  void loop();                                                         // call it often: no long delay() in loop()
  bool connected() const { return online_; }                          // to the dashboard
  bool watched() const { return watched_; }                           // someone looks at the camera
  uint32_t time() const { return timeAt_ ? timeAt_ + (millis() - timeMs_) / 1000 : 0; } // seconds since 1970 (UTC), 0: not known yet
  void debug(Print &out) { debug_ = &out; }                            // says what happens, e.g. debug(Serial)

  // ---- sending ----
  // The newest value of each key is sent within a moment; nothing is lost
  // when the connection is down for a while except the values in between.
  template <typename T>
  typename std::enable_if<std::is_arithmetic<T>::value && !std::is_same<T, bool>::value>::type
  set(const char *key, T v, int decimals = 2) {
    if (std::is_integral<T>::value) put(key, String((long)v));
    else number(key, (double)v, decimals);
  }
  void set(const char *key, bool v) { put(key, v ? "true" : "false"); }
  void set(const char *key, const char *v) { put(key, quote(v)); }
  void set(const char *key, const String &v) { put(key, quote(v)); }

  void message(const String &text) { say(text, "info"); } // a line in the board's messages
  void warning(const String &text) { say(text, "warning"); }
  void alert(const String &text) { say(text, "alert"); }

  // Inside a handler: tell whoever pressed that it did not work.
  void fail(const String &why) { failed_ = true; answer_ = why; }

  bool picture(const uint8_t *jpeg, size_t length);

  // ---- for boards that sleep ----
  // report() does everything once: joins the Wi-Fi given to begin(), sends
  // what was set(), runs the commands that waited. Then go to sleep. Do not
  // call loop() in such a program.
  bool report(uint32_t timeoutMs = 20000);

  static String quote(const String &text); // text as JSON

private:
  struct Widget {
    String key, json;
    char type;
    std::function<void(const EneonValue &)> run;
  };
  struct Value {
    String key, json;
    bool pending;
  };
  struct Network {
    String name, password;
  };
  void add(const char *key, const char *label, const char *type, const String &more, std::function<void(const EneonValue &)> run, bool keeps);
  void put(const char *key, const String &json);
  void number(const char *key, double v, int decimals);
  void say(const String &text, const char *level);
  void log(const String &text);
  String hello(bool withType) const;
  String values(bool all, size_t limit);
  void use(std::function<bool()> isUp, const void *net);
  void join(size_t network);
  bool network();
  bool ready();
  void connect();
  void received(const char *text, size_t length);
  bool command(const char *text, size_t length);
  void server(const char *address);

  std::vector<Widget> widgets_;
  std::vector<Value> values_;
  std::vector<String> messages_;
  std::vector<Network> networks_; // empty: the program makes the connection
  std::function<bool()> up_;      // is there a connection? empty: ask the Wi-Fi
  size_t network_ = 0;
  bool joining_ = false, joined_ = false, linkUp_ = false;
  uint32_t joinAt_ = 0, relayAt_ = 0, relayWait_ = 60000;
  std::function<void(const String &, const EneonValue &)> any_;
  std::function<void()> take_;
  uint32_t frameMs_ = 100, lastFrame_ = 0;
  String group_, board_, firmware_, token_, host_, auth_;
  uint16_t port_ = 443;
  bool secure_ = true;
  bool started_ = false, online_ = false, watched_ = false, failed_ = false;
  String answer_;
  uint32_t lastSend_ = 0, lastWiFi_ = 0, timeAt_ = 0, timeMs_ = 0, failures_ = 0;
  Print *debug_ = nullptr;
};
