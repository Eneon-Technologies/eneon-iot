// The library on a PC, as a board: ./board http://127.0.0.1:8080 <device token>
// The relay's tests start it (eneon-tunnel, internal/server/iot_library_test.go).
#include "../../src/EneonIoT.h"

EneonIoT eneon;

#define CHECK(x) do { if (!(x)) { printf("FAILED: %s\n", #x); return 1; } } while (0)
#include "../../src/EneonJson.h"
#include <WiFi.h>

int unit() {
  const char *j = " { \"a\" : {\"b\":[1,\"]}\"]} , \"id\":\"x\\\"y\", \"value\" : -1.5e2 ,\"n\":null,\"t\":\"\\u00b0C \\ud83d\\ude00\\n\" } ";
  size_t n = strlen(j);
  CHECK(EneonJson::find(j, n, "a") == "{\"b\":[1,\"]}\"]}");
  CHECK(EneonJson::text(EneonJson::find(j, n, "id")) == "x\"y");
  CHECK(EneonValue(EneonJson::find(j, n, "value")).toFloat() == -150);
  CHECK(EneonValue(EneonJson::find(j, n, "n")).isNull());
  CHECK(EneonJson::text(EneonJson::find(j, n, "t")) == "°C 😀\n");
  CHECK(EneonJson::find(j, n, "b") == "");
  for (size_t cut = 0; cut < n; cut++) EneonJson::find(j, cut, "t"); // broken off anywhere: no crash
  CHECK(EneonIoT::quote("a\"b\\\n°") == "\"a\\\"b\\\\\\u000a°\"");
  CHECK(EneonValue("\"on\"").toBool() && EneonValue("true").toBool() && !EneonValue("false").toBool() && !EneonValue("").toBool());
  return 0;
}

// run lets the board run for so many seconds, on a clock that goes faster.
void run(EneonIoT &e, int seconds) {
  for (int i = 0; i < seconds * 10; i++) { skipped += 100; e.loop(); }
}

// The Wi-Fi: joined again, the next network, a connection of the program's own.
int wifi() {
  const char *nowhere = "http://127.0.0.1:1"; // no relay there
  typedef std::vector<std::string> names;
  WiFi.takes = 2000;
  WiFi.any = false;
  {
    EneonIoT e;
    WiFi.air = {{"home", "secret"}};
    e.begin("home", "secret", "token", nowhere);
    CHECK(WiFi.tried == names({"home"})); // at once, not in loop()
    run(e, 30);
    CHECK(WiFi.isConnected() && WiFi.tried.size() == 1); // left alone while it works
    WiFi.air.clear(); // the router is switched off
    run(e, 60);
    CHECK(!WiFi.isConnected() && WiFi.tried.size() > 5);
    WiFi.air = {{"home", "secret"}};
    run(e, 20);
    CHECK(WiFi.isConnected());
  }
  {
    EneonIoT e;
    WiFi.tried.clear();
    WiFi.air = {{"office", "wrong"}, {"phone", "p"}, {"open", ""}};
    const EneonWiFi list[] = {{"home", "secret"}, {"office", "o"}, {"phone", "p"}, {"open", ""}};
    e.begin(list, "token", nowhere);
    run(e, 25);
    CHECK(WiFi.tried == names({"home", "office", "phone"}) && WiFi.isConnected()); // not there, wrong password, good
    WiFi.air.erase("phone");
    run(e, 15);
    CHECK(WiFi.tried == names({"home", "office", "phone", "phone", "open"}) && WiFi.isConnected()); // the same first, then the next
    WiFi.air["home"] = "secret";
    run(e, 65); // no way to the relay: another network may have one
    CHECK(WiFi.tried.back() == "home" && WiFi.isConnected());
    size_t n = WiFi.tried.size();
    run(e, 110); // longer each time
    CHECK(WiFi.tried.size() == n);
  }
  {
    EneonIoT e; // written in place, and one more
    WiFi.tried.clear();
    WiFi.air = {{"c", "3"}};
    e.addWiFi("a", "1");
    e.begin({{"b", "2"}, {"c", "3"}}, "token", nowhere);
    run(e, 20);
    CHECK(WiFi.tried == names({"a", "b", "c"}) && WiFi.isConnected());
  }
  {
    EneonIoT e; // the program's own Wi-Fi: never begun by the library
    WiFi.tried.clear();
    WiFi.begin("c", "3");
    e.begin(WiFi, "token", nowhere);
    run(e, 30);
    CHECK(WiFi.tried.size() == 1 && WiFi.reconnects == 0);
    WiFi.disconnect();
    run(e, 19);
    CHECK(WiFi.reconnects == 0);
    run(e, 5);
    CHECK(WiFi.tried.size() == 1 && WiFi.reconnects == 1 && WiFi.isConnected());
  }
  {
    struct Cable { int asked = 0; bool hasIP() { asked++; return false; } } cable;
    EneonIoT e, f;
    WiFi.tried.clear();
    WiFi.disconnect();
    e.begin(cable, "token", nowhere);
    run(e, 30);
    int asked = 0;
    f.begin([&asked] { asked++; return false; }, "token", nowhere);
    run(f, 30);
    CHECK(cable.asked > 0 && asked > 0 && WiFi.tried.empty() && WiFi.reconnects == 1); // the Wi-Fi is not touched
  }
  WiFi = FakeWiFi();
  skipped = 0;
  return 0;
}

int main(int argc, char **argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0); // a pipe gets every line at once
  if (unit()) return 1;
  if (argc < 3) { if (wifi()) return 1; puts("ok"); return 0; }
  static Print out;
  eneon.debug(out);
  eneon.name("test board", "7");
  eneon.group("Climate");
  eneon.gauge("temp", "Temperature", "°C", -10, 50);
  eneon.group("");
  eneon.onSwitch("lamp", "Lamp \"big\"", [](bool on) { printf("lamp %d\n", on); });
  eneon.onSlider("fan", "Fan", 0, 100, [](float v) { if (v > 50) eneon.fail("too fast"); else printf("fan %g\n", v); });
  eneon.onSelect("mode", "Mode", {"auto", "off"}, [](const String &m) { printf("mode %s\n", m.c_str()); });
  eneon.onText("note", "Note", [](const String &t) {
    printf("note %s\n", t.c_str());
    if (t == "no wifi") { WiFi.disconnect(); WiFi.takes = 2000; } // the network is away for two seconds
  });
  eneon.onColor("rgb", "Strip", [](uint8_t r, uint8_t g, uint8_t b) { printf("rgb %d %d %d\n", r, g, b); });
  eneon.onButton("go", "Go", [] { eneon.alert("went"); });
  eneon.confirm();
  eneon.onCommand([](const String &k, const EneonValue &v) { eneon.message("extra " + k + " " + v.toString()); });
  static uint8_t jpeg[70000] = {0xff, 0xd8, 0xff};
  eneon.camera("cam", "Camera", [] { eneon.picture(jpeg, sizeof jpeg); }, 20);
  eneon.set("lamp", false);
  eneon.set("fan", 10);
  eneon.set("temp", 21.456, 1);
  eneon.set("broken", NAN);
  eneon.set("text", "says \"hi\"");
  eneon.begin("wifi", "password", argv[2], argv[1]);
  while (true) { eneon.loop(); delay(1); }
}
