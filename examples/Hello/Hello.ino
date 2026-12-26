// The smallest one: two values on the dashboard and a button.
// No sensor needed: it shows the Wi-Fi signal and how long the board runs.
#include <EneonIoT.h>
#if defined(ESP32)
#include <WiFi.h>
#else
#include <ESP8266WiFi.h>
#endif

#if __has_include("secrets.h")
#include "secrets.h" // your own, never commit it
#else
#define WIFI_NAME "your-wifi"
#define WIFI_PASSWORD "your-wifi-password"
#define ENEON_TOKEN "edt_your-device-token" // dashboard: Add device, then "Microcontroller"
#endif

EneonIoT eneon;

void setup() {
  Serial.begin(115200);
  eneon.debug(Serial);

  eneon.gauge("signal", "Wi-Fi signal", "dBm", -100, -30);
  eneon.value("uptime", "Running for", "s");
  eneon.onButton("hello", "Say hello", [] { eneon.message("Hello from the board!"); });

  eneon.begin(WIFI_NAME, WIFI_PASSWORD, ENEON_TOKEN);
}

void loop() {
  eneon.loop(); // always, and no long delay() anywhere

  static EneonTimer every5s(5000);
  if (every5s.ready()) {
    eneon.set("signal", WiFi.RSSI());
    eneon.set("uptime", millis() / 1000);
  }
}
