// Your program already makes the connection, for example with a fixed address,
// WiFiManager or your own code: give it to Eneon instead of a name and password.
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

  // Your own Wi-Fi code, as you have it.
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_NAME, WIFI_PASSWORD);

  eneon.value("uptime", "Running for", "s");

  // Eneon uses that connection. It does not have to be up yet.
  eneon.begin(WiFi, ENEON_TOKEN);

  // An ESP32 with a network cable:   eneon.begin(ETH, ENEON_TOKEN);
  // Anything else, say when it is up: eneon.begin([] { return modemIsUp(); }, ENEON_TOKEN);
}

void loop() {
  eneon.loop();

  static EneonTimer every5s(5000);
  if (every5s.ready()) eneon.set("uptime", millis() / 1000);
}
