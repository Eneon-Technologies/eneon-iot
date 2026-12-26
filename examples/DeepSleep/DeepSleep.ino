// For batteries: wake up, report once, sleep again. What you press on the
// dashboard meanwhile waits, and runs at the next report.
#include <EneonIoT.h>

#if __has_include("secrets.h")
#include "secrets.h" // your own, never commit it
#else
#define WIFI_NAME "your-wifi"
#define WIFI_PASSWORD "your-wifi-password"
#define ENEON_TOKEN "edt_your-device-token" // dashboard: Add device, then "Microcontroller"
#endif

const int MINUTES = 10;

EneonIoT eneon;

void setup() {
  Serial.begin(115200);
  eneon.debug(Serial);

  eneon.value("battery", "Battery", "V");
  eneon.onSwitch("valve", "Valve", [](bool open) { Serial.println(open ? "open" : "closed"); });

#if defined(ESP32)
  eneon.set("battery", analogReadMilliVolts(34) * 2 / 1000.0); // through two equal resistors
#else
  eneon.set("battery", analogRead(A0) * 4.2 / 1023);
#endif

  eneon.begin(WIFI_NAME, WIFI_PASSWORD, ENEON_TOKEN);
  eneon.report();

#if defined(ESP32)
  esp_deep_sleep(MINUTES * 60ULL * 1000000ULL);
#else
  ESP.deepSleep(MINUTES * 60ULL * 1000000ULL); // connect D0 to RST, or it does not wake up
#endif
}

void loop() {}
