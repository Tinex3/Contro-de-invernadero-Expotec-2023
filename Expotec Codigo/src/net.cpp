#include "net.h"
#include <WiFi.h>
#include "app_config.h"
#include "log.h"
#include "storage.h"

namespace Net {

void begin() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  const String ssid = Storage::getSsid();
  const String pass = Storage::getPass();
  if (ssid.length()) {
    LOGI("STA connect %s", ssid.c_str());
    WiFi.begin(ssid.c_str(), pass.c_str());
    const unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) delay(300);
  }
  LOGI("AP %s IP:%s STA:%s", AP_SSID, WiFi.softAPIP().toString().c_str(),
       WiFi.localIP().toString().c_str());
}

}  // namespace Net
