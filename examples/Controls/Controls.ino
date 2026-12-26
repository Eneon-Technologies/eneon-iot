// A greenhouse: sensors, every kind of control, an alert, and rules that keep
// working when the internet is down (they run on the board, not on the relay).
#include <EneonIoT.h>

#if __has_include("secrets.h")
#include "secrets.h" // your own, never commit it
#else
#define WIFI_NAME "your-wifi"
#define WIFI_PASSWORD "your-wifi-password"
#define ENEON_TOKEN "edt_your-device-token" // dashboard: Add device, then "Microcontroller"
#endif

const int LAMP = 2, FAN = 4, SOIL = 34; // your pins; on ESP8266 the analog pin is A0

EneonIoT eneon;
bool automatic = true;
float wanted = 24;

float readTemperature() { return 20 + 6 * sin(millis() / 60000.0); } // put your sensor here (DHT22, DS18B20...)

void setFan(int percent) {
  analogWrite(FAN, percent * 255 / 100);
  eneon.set("fan", percent); // the page shows it, whoever changed it
}

void setup() {
  Serial.begin(115200);
  pinMode(LAMP, OUTPUT);
  pinMode(FAN, OUTPUT);
  eneon.debug(Serial);
  eneon.name("Greenhouse", "1.0");

  eneon.group("Climate");
  eneon.gauge("temp", "Temperature", "°C", 0, 50);
  eneon.gauge("soil", "Soil moisture", "%", 0, 100);
  eneon.light("dry", "Too dry");

  eneon.group("Controls");
  eneon.onSwitch("lamp", "Lamp", [](bool on) { digitalWrite(LAMP, on); });
  eneon.onSelect("mode", "Mode", {"automatic", "manual"}, [](const String &m) { automatic = m == "automatic"; });
  eneon.onSlider("fan", "Fan", 0, 100, [](float percent) {
    if (automatic) {
      eneon.fail("the fan runs by itself: choose manual first"); // whoever moved it reads this
      return;
    }
    setFan(percent);
  });
  eneon.onNumber("wanted", "Wanted temperature", [](float t) { wanted = t; });
  eneon.onText("note", "Note", [](const String &text) { Serial.println(text); });
  eneon.onColor("strip", "LED strip", [](uint8_t r, uint8_t g, uint8_t b) { Serial.printf("colour %d %d %d\n", r, g, b); });
  eneon.onButton("restart", "Restart the board", [] {
    ESP.restart();
  });
  eneon.confirm(); // ask first

  // How things are at the start:
  eneon.set("lamp", false);
  eneon.set("mode", "automatic");
  eneon.set("wanted", wanted);

  eneon.begin(WIFI_NAME, WIFI_PASSWORD, ENEON_TOKEN);
}

void loop() {
  eneon.loop();

  static EneonTimer every2s(2000);
  if (every2s.ready()) {
    float temp = readTemperature();
#if defined(ESP32)
    int soil = map(analogRead(SOIL), 0, 4095, 0, 100);
#else
    int soil = map(analogRead(A0), 0, 1023, 0, 100);
#endif
    eneon.set("temp", temp, 1);
    eneon.set("soil", soil);

    static bool dry = false;
    if (dry != (soil < 20)) {
      dry = !dry;
      eneon.set("dry", dry);
      if (dry) eneon.alert("The soil is dry: " + String(soil) + " %");
    }
    if (automatic) setFan(constrain((temp - wanted) * 25, 0, 100));
  }
}
