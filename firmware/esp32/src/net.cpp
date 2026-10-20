#include "net.h"
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>

namespace net {
namespace {
bool ap_mode = false;
uint32_t sta_started = 0;
String sta_ssid;

void start_ap() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  ap_mode = true;
  MDNS.begin(HOSTNAME);
  MDNS.addService("http", "tcp", 80);
}
}  // namespace

void begin() {
  Preferences p;
  p.begin("wifi", true);
  sta_ssid = p.getString("ssid", "");
  const String pass = p.getString("pass", "");
  p.end();
  WiFi.setHostname(HOSTNAME);
  if (sta_ssid.isEmpty()) {
    start_ap();
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.begin(sta_ssid.c_str(), pass.c_str());
  sta_started = millis();
}

void loop() {
  static bool announced = false;
  if (ap_mode) return;
  if (WiFi.status() == WL_CONNECTED) {
    if (!announced) {
      announced = true;
      MDNS.begin(HOSTNAME);
      MDNS.addService("http", "tcp", 80);
      configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
    }
    return;
  }
  if (!announced && millis() - sta_started > 15000) start_ap();
}

bool is_ap() { return ap_mode; }

String ip() { return ap_mode ? WiFi.softAPIP().toString() : WiFi.localIP().toString(); }

String ssid() { return ap_mode ? String(AP_SSID) : sta_ssid; }

void save(const String& s, const String& pass) {
  Preferences p;
  p.begin("wifi", false);
  p.putString("ssid", s);
  p.putString("pass", pass);
  p.end();
  delay(200);
  ESP.restart();
}
}  // namespace net
