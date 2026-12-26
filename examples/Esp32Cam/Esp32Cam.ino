// ESP32-CAM (AI Thinker): live pictures on the dashboard, with the flash
// light and the picture size as controls. Pictures are sent only while
// someone looks. Board: "AI Thinker ESP32-CAM", PSRAM enabled.
#include <EneonIoT.h>
#include <WiFi.h>
#include "esp_camera.h"

#if __has_include("secrets.h")
#include "secrets.h" // your own, never commit it
#else
#define WIFI_NAME "your-wifi"
#define WIFI_PASSWORD "your-wifi-password"
#define ENEON_TOKEN "edt_your-device-token" // dashboard: Add device, then "Microcontroller"
#endif

const int FLASH_LED = 4;

EneonIoT eneon;

bool startCamera() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = 5;
  c.pin_d1 = 18;
  c.pin_d2 = 19;
  c.pin_d3 = 21;
  c.pin_d4 = 36;
  c.pin_d5 = 39;
  c.pin_d6 = 34;
  c.pin_d7 = 35;
  c.pin_xclk = 0;
  c.pin_pclk = 22;
  c.pin_vsync = 25;
  c.pin_href = 23;
  c.pin_sccb_sda = 26;
  c.pin_sccb_scl = 27;
  c.pin_pwdn = 32;
  c.pin_reset = -1;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.jpeg_quality = 12; // 4 (best, largest) to 63
  bool big = psramFound();
  c.frame_size = big ? FRAMESIZE_VGA : FRAMESIZE_QVGA;
  c.fb_count = big ? 2 : 1;
  c.fb_location = big ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  c.grab_mode = big ? CAMERA_GRAB_LATEST : CAMERA_GRAB_WHEN_EMPTY;
  return esp_camera_init(&c) == ESP_OK;
}

void setup() {
  Serial.begin(115200);
  pinMode(FLASH_LED, OUTPUT);
  eneon.debug(Serial);
  eneon.name("ESP32-CAM", "1.0");
  bool ok = startCamera();

  if (ok) {
    eneon.camera("cam", "Camera", [] {
      camera_fb_t *picture = esp_camera_fb_get();
      if (!picture) return;
      eneon.picture(picture->buf, picture->len);
      esp_camera_fb_return(picture);
    }, 15); // pictures a second at most
    eneon.onSelect("size", "Picture", {"320x240", "640x480", "800x600"}, [](const String &s) {
      framesize_t f = s == "320x240" ? FRAMESIZE_QVGA : s == "640x480" ? FRAMESIZE_VGA : FRAMESIZE_SVGA;
      if (f != FRAMESIZE_QVGA && !psramFound()) {
        eneon.fail("this board has no PSRAM for larger pictures");
        return;
      }
      esp_camera_sensor_get()->set_framesize(esp_camera_sensor_get(), f);
    });
    eneon.set("size", psramFound() ? "640x480" : "320x240");
  } else {
    eneon.alert("The camera does not answer: check its cable and the board type");
  }
  eneon.onSwitch("flash", "Flash light", [](bool on) { digitalWrite(FLASH_LED, on); });
  eneon.gauge("signal", "Wi-Fi signal", "dBm", -100, -30);

  eneon.begin(WIFI_NAME, WIFI_PASSWORD, ENEON_TOKEN);
  WiFi.setSleep(false); // steadier pictures
}

void loop() {
  eneon.loop();
  static EneonTimer every10s(10000);
  if (every10s.ready()) eneon.set("signal", WiFi.RSSI());
}
