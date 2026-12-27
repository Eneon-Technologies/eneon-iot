// A small WebSocket client with the interface of the "WebSockets" library, for a PC. Only for the test.
#pragma once
#include <Arduino.h>
#include <arpa/inet.h>
#include <functional>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>
enum WStype_t { WStype_DISCONNECTED, WStype_CONNECTED, WStype_TEXT, WStype_BIN };
class WebSocketsClient {
  std::function<void(WStype_t, uint8_t *, size_t)> on;
  std::string host, path, extra, in;
  int port = 0, fd = -1;
  uint32_t interval = 500, last = 0;
  bool ready = false;
  void drop() { if (fd >= 0) close(fd); fd = -1; ready = false; in.clear(); last = millis(); on(WStype_DISCONNECTED, nullptr, 0); }
  bool frame(int op, const uint8_t *p, size_t n) {
    if (fd < 0) return false;
    std::string f(1, (char)(0x80 | op));
    if (n < 126) f += (char)(0x80 | n);
    else if (n < 65536) { f += (char)(0x80 | 126); f += (char)(n >> 8); f += (char)n; }
    else { f += (char)(0x80 | 127); for (int i = 7; i >= 0; i--) f += (char)((uint64_t)n >> (8 * i)); }
    f += std::string(4, '\0'); // a mask of zeros
    f.append((const char *)p, n);
    for (size_t at = 0; at < f.size();) { ssize_t w = send(fd, f.data() + at, f.size() - at, MSG_NOSIGNAL); if (w <= 0) return false; at += w; }
    return true;
  }

public:
  void onEvent(std::function<void(WStype_t, uint8_t *, size_t)> f) { on = f; }
  void begin(const char *h, uint16_t p, const char *u, const char *) { host = h; port = p; path = u; last = millis() - 100000; }
  void setExtraHeaders(const char *h) { extra = h; }
  void setReconnectInterval(uint32_t ms) { interval = ms; }
  void disconnect() { if (fd >= 0) drop(); }
  void enableHeartbeat(uint32_t, uint32_t, uint8_t) {}
  bool sendTXT(String &s) { return frame(1, (const uint8_t *)s.c_str(), s.length()); }
  bool sendBIN(const uint8_t *p, size_t n) { return frame(2, p, n); }
  void loop() {
    if (fd < 0) {
      if (millis() - last < interval) return;
      last = millis();
      fd = socket(AF_INET, SOCK_STREAM, 0);
      sockaddr_in a{};
      a.sin_family = AF_INET;
      a.sin_port = htons(port);
      inet_pton(AF_INET, host.c_str(), &a.sin_addr);
      if (connect(fd, (sockaddr *)&a, sizeof a)) { drop(); return; }
      std::string r = "GET " + path + " HTTP/1.1\r\nHost: " + host + ":" + std::to_string(port) + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nOrigin: file://\r\n" + extra + "\r\n\r\n";
      send(fd, r.data(), r.size(), MSG_NOSIGNAL);
    }
    pollfd p{fd, POLLIN, 0};
    if (poll(&p, 1, 0) > 0) {
      char b[65536];
      ssize_t n = recv(fd, b, sizeof b, 0);
      if (n <= 0) { drop(); return; }
      in.append(b, n);
    }
    if (!ready) {
      auto e = in.find("\r\n\r\n");
      if (e == std::string::npos) return;
      if (in.compare(9, 3, "101")) { printf("refused: %s\n", in.substr(9, 3).c_str()); fflush(stdout); drop(); return; }
      in.erase(0, e + 4);
      ready = true;
      on(WStype_CONNECTED, nullptr, 0);
    }
    while (fd >= 0 && in.size() >= 2) {
      size_t n = in[1] & 127, h = 2;
      if (n == 126) { if (in.size() < 4) return; n = (uint8_t)in[2] << 8 | (uint8_t)in[3]; h = 4; }
      if (in.size() < h + n) return;
      int op = in[0] & 15;
      std::string m = in.substr(h, n);
      in.erase(0, h + n);
      if (op == 1) on(WStype_TEXT, (uint8_t *)m.data(), m.size());
      if (op == 9) frame(10, (const uint8_t *)m.data(), m.size());
      if (op == 8) { drop(); return; }
    }
  }
};
