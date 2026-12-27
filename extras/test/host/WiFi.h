// A Wi-Fi radio for a PC: the test says which networks are in the air.
#pragma once
#include <Arduino.h>
#include <map>
#include <vector>
enum { WL_IDLE_STATUS, WL_NO_SSID_AVAIL, WL_SCAN_COMPLETED, WL_CONNECTED, WL_CONNECT_FAILED, WL_CONNECTION_LOST, WL_DISCONNECTED };
enum { WIFI_STA = 1 };
struct FakeWiFi {
  std::map<std::string, std::string> air; // name -> password
  bool any = true;                        // every network is there
  std::vector<std::string> tried;
  int reconnects = 0;
  std::string name, password;
  uint32_t at = 0, takes = 0;
  bool on = false;
  void persistent(bool) {}
  void mode(int) {}
  void setAutoReconnect(bool) {}
  void disconnect() { on = false; }
  void reconnect() { reconnects++; on = true; at = millis(); }
  void begin(const char *n, const char *p) { name = n; password = p ? p : ""; at = millis(); on = true; tried.push_back(name); }
  int status() {
    if (!on || millis() - at < takes) return WL_DISCONNECTED;
    if (any) return WL_CONNECTED;
    auto i = air.find(name);
    return i == air.end() ? WL_NO_SSID_AVAIL : i->second != password ? WL_CONNECT_FAILED : WL_CONNECTED;
  }
  bool isConnected() { return status() == WL_CONNECTED; }
};
inline FakeWiFi WiFi;
