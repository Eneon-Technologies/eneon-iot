// The library on a PC, as a board: ./board http://127.0.0.1:8080 <device token>
// The relay's tests start it (eneon-tunnel, internal/server/iot_library_test.go).
#include "../../src/EneonIoT.h"

EneonIoT eneon;

#define CHECK(x) do { if (!(x)) { printf("FAILED: %s\n", #x); return 1; } } while (0)
#include "../../src/EneonJson.h"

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

int main(int argc, char **argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0); // a pipe gets every line at once
  if (unit()) return 1;
  if (argc < 3) { puts("ok"); return 0; }
  static Print out;
  eneon.debug(out);
  eneon.name("test board", "7");
  eneon.group("Climate");
  eneon.gauge("temp", "Temperature", "°C", -10, 50);
  eneon.group("");
  eneon.onSwitch("lamp", "Lamp \"big\"", [](bool on) { printf("lamp %d\n", on); });
  eneon.onSlider("fan", "Fan", 0, 100, [](float v) { if (v > 50) eneon.fail("too fast"); else printf("fan %g\n", v); });
  eneon.onSelect("mode", "Mode", {"auto", "off"}, [](const String &m) { printf("mode %s\n", m.c_str()); });
  eneon.onText("note", "Note", [](const String &t) { printf("note %s\n", t.c_str()); });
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
