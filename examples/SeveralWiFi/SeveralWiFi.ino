// Several Wi-Fi networks: the board uses the first one that works. When it is
// gone, or has no internet, the board tries the next one by itself.
#include <EneonIoT.h>
#if defined(ESP32)
#include <WiFi.h>
#else
#include <ESP8266WiFi.h>
#endif

#if __has_include("secrets.h")
#include "secrets.h" // your own, never commit it
#else
#define ENEON_TOKEN "edt_your-device-token" // dashboard: Add device, then "Microcontroller"
#endif

// The one you like best first. "" as the password: an open network.
const EneonWiFi networks[] = {
  {"home-wifi", "home-password"},
  {"office-wifi", "office-password"},
  {"my-phone", "phone-password"},
};

EneonIoT eneon;

void setup() {
  Serial.begin(115200);
  eneon.debug(Serial); // says which network it tries, and why it leaves one

  eneon.value("wifi", "Wi-Fi");
  eneon.gauge("signal", "Wi-Fi signal", "dBm", -100, -30);

  eneon.begin(networks, ENEON_TOKEN);
}

void loop() {
  eneon.loop(); // also joins the Wi-Fi again: no long delay() anywhere

  static EneonTimer every5s(5000);
  if (every5s.ready() && eneon.connected()) {
    eneon.set("wifi", WiFi.SSID());
    eneon.set("signal", WiFi.RSSI());
  }
}
